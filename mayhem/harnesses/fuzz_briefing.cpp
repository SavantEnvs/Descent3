// Briefing scripts (.brf, Descent3/BriefingParse.cpp): CBriefParse::ParseBriefing tokenizes screens and
// text/bitmap/movie/sound/button/poly effects. The callbacks the game installs (TelCom rendering)
// are left unset; the parser checks each before calling it.
#include "BriefingParse.h"
#include "cfile.h"
#include "fuzz_common.h"
#include "fuzz_assert.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string path = fuzz_write_file("fuzz.brf", data, size);
  CBriefParse p;
  tBriefParseCallbacks cb{};
  p.SetCallbacks(&cb);
  try {
    p.ParseBriefing(path.c_str());
  } catch (cfile_error *) {
  }
  return 0;
}
