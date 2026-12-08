// Bitmap loaders through bm_AllocLoadFileBitmap: OGF/TGA (incl. Outrage compressed), PCX and IFF/ILBM.
// The first input byte picks the file extension (the loader dispatches on name + magic), the rest
// is the file.
#include "bitmap.h"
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
    bm_InitBitmaps();
    inited = true;
  }
  if (size < 1) return -1;
  static const char *kNames[] = {"fuzz.tga", "fuzz.ogf", "fuzz.pcx", "fuzz.iff"};
  std::string path = fuzz_write_file(kNames[data[0] & 3], data + 1, size - 1);
  for (int mipped = 0; mipped < 2; mipped++) {
    int h = bm_AllocLoadFileBitmap(path.c_str(), mipped);
    if (h > 0) bm_FreeBitmap(h);
  }
  return 0;
}
