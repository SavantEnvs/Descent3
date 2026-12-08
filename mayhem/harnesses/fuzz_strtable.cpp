// Localized string tables (.str, Descent3/localization.cpp): CreateStringTable parses the language
// sections, escapes and string slots. The language is set once to English, as the game does at
// startup (Localization_SetLanguage from the configured language); CreateStringTable ASSERTs it is set.
#include "localization.h"
#include "cfile.h"
#include "fuzz_common.h"
#include "fuzz_assert.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  Localization_SetLanguage(LANGUAGE_ENGLISH);
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string path = fuzz_write_file("fuzz.str", data, size);
  char **table = nullptr;
  int n = 0;
  try {
    if (CreateStringTable(path.c_str(), &table, &n)) DestroyStringTable(table, n);
  } catch (cfile_error *) {
  }
  return 0;
}
