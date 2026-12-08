// Shared helpers for the Descent3 file-input harnesses: the loaders under test take a file NAME
// (cfopen/fopen), not a buffer, so each input is written to a private scratch directory.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

static std::string fuzz_scratch_dir() {
  static std::string dir;
  if (dir.empty()) {
    const char *t = getenv("TMPDIR");
    std::string tmpl = std::string(t && *t ? t : "/tmp") + "/d3fuzz.XXXXXX";
    char *buf = strdup(tmpl.c_str());
    if (!mkdtemp(buf)) abort();
    dir = buf;
    free(buf);
  }
  return dir;
}

// Writes data to <scratch>/<name>, returns the full path.
static std::string fuzz_write_file(const char *name, const uint8_t *data, size_t size) {
  std::string path = fuzz_scratch_dir() + "/" + name;
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) abort();
  if (size && fwrite(data, 1, size, f) != size) abort();
  fclose(f);
  return path;
}
