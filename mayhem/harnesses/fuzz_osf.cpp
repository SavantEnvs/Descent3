// OSF stream-audio archive (stream_audio/osfarchive.cpp): header/trailer parsing, then the data
// blocks are read back the way AudioStream::Open does.
#include "streamaudio.h"
#include "fuzz_common.h"
#include "fuzz_assert.h"

int paged_in_count, paged_in_num;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string path = fuzz_write_file("fuzz.osf", data, size);
  OSFArchive a;
  try {
    if (!a.Open(path)) return 0;
    (void)a.StreamType(); (void)a.StreamLength(); (void)a.StreamName();
    static uint8_t blk[4096];
    for (int i = 0; i < 4096 && a.Read(blk, sizeof(blk)) > 0; i++) {
    }
  } catch (cfile_error *) {
    // short read: the documented error path of the CFILE primitives
  }
  a.Close();
  return 0;
}
