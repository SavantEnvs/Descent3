// INF text format (dedicated-server config, music themes .omf, ...): InfFile::Open/ReadLine/ParseLine.
#include <cstring>
#include "inffile.h"
#include "fuzz_common.h"
#include "fuzz_assert.h"

int paged_in_count, paged_in_num;

static const char *kCmds[] = {"name", "level", "port", "set", "theme", "region", "song", "loop", nullptr};
static int lexfn(const char *command) {
  for (int i = 0; kCmds[i]; i++)
    if (!strcmp(command, kCmds[i])) return i;
  return INFFILE_ERROR;
}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string path = fuzz_write_file("fuzz.inf", data, size);
  InfFile inf;
  if (!inf.Open(path, "[fuzz]", lexfn)) return 0;
  char operand[INFFILE_LINELEN];
  int lines = 0;
  while (inf.ReadLine() && lines++ < 100000) {
    int cmd;
    while ((cmd = inf.ParseLine(operand, INFFILE_LINELEN)) > INFFILE_ERROR) {
    }
  }
  inf.Close();
  return 0;
}
