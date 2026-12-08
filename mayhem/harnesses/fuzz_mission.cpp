// Mission files (.msn, Descent3/Mission.cpp LoadMission): the line/keyword parser for the mission
// header (NAME/AUTHOR/URL/SHIP/HOG/NUMLEVELS) and the per-level blocks (LEVEL/MINE/BRIEFING/BRANCH/...).
// Dedicated_server is set, as the game does with -dedicated, so a parse error is printed to the
// console instead of opening a UI message box (there is no renderer). ResetMission() frees the
// parsed mission after every input, so the next one starts from the same empty state.
#include "Mission.h"
#include "cfile.h"
#include "fuzz_common.h"

#include "dedicated_server.h"
#include "fuzz_assert.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  Dedicated_server = true;
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string path = fuzz_write_file("fuzz.msn", data, size);
  try {
    LoadMission(path);
  } catch (cfile_error *) {
  }
  ResetMission();
  return 0;
}
