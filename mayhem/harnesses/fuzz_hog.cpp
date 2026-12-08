// HOG2 archive (.hog / .mn3 mission packs): cf_OpenLibrary parses the header + entry table, then every
// entry is opened through cfopen (library lookup) and read with the CFILE primitives.
#include <filesystem>
#include <vector>
#include "cfile.h"
#include "fuzz_common.h"
#include "fuzz_assert.h"

int paged_in_count, paged_in_num;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  static bool inited = false;
  if (!inited) {
    cf_AddBaseDirectory(fuzz_scratch_dir());
    inited = true;
  }
  fuzz_write_file("fuzz.hog", data, size);
  int h = cf_OpenLibrary("fuzz.hog");
  if (!h) return 0;
  std::vector<std::filesystem::path> names;
  cf_DoForeachFileInLibrary(h, "", [&](std::filesystem::path p) { names.push_back(p); });
  std::vector<uint8_t> buf(4096);
  for (auto &n : names) {
    CFILE *cf = cfopen(n, "rb");
    if (!cf) continue;
    try {
      int len = cfilelength(cf);
      while (!cfeof(cf) && len > 0) {
        int r = cf_ReadBytes(buf.data(), (int)buf.size(), cf);
        if (r <= 0) break;
        len -= r;
      }
    } catch (cfile_error *) {
      // short read: the documented error path of cf_ReadBytes
    }
    cfclose(cf);
  }
  cf_CloseLibrary(h);
  return 0;
}
