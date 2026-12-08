// In-tree ZIP reader (downloaded mission zips): end-of-central-directory search, central directory
// entries, local headers and the stored/inflate extraction paths.
#include <vector>
#include "unzip.h"
#include "fuzz_common.h"
#include "fuzz_assert.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string path = fuzz_write_file("fuzz.zip", data, size);
  ZIP z;
  if (!z.OpenZip(path.c_str())) return 0;
  zipentry *ent;
  int n = 0;
  while ((ent = z.ReadNextZipEntry()) != nullptr && n++ < 1000) {
    // the archive declares the size; cap it so a huge claim is not a memory hog
    if (ent->uncompressed_size > (1u << 24)) continue;
    std::vector<char> out(ent->uncompressed_size + 1);
    z.ReadFile(ent, out.data());
  }
  z.CloseZip();
  return 0;
}
