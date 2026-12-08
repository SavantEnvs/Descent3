// InterPlay ACM audio decoder (AudioEncode/adecode.cpp over third_party/libacm), used for OSF music
// streams and compressed sounds. Bytes come through the decoder's own read callback.
#include <cstdint>
#include <cstring>
#include "adecode.h"
#include "fuzz_assert.h"

struct MemStream {
  const uint8_t *data;
  size_t size, pos;
};

static int32_t mem_read(void *p, void *buf, uint32_t amount) {
  MemStream *s = (MemStream *)p;
  size_t n = s->size - s->pos;
  if (n > amount) n = amount;
  memcpy(buf, s->data + s->pos, n);
  s->pos += n;
  return (int32_t)n;
}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  MemStream s{data, size, 0};
  uint32_t ch = 0, rate = 0, count = 0;
  AudioDecoder::IAudioDecoder *d = AudioDecoder::CreateDecoder(mem_read, &s, ch, rate, count);
  if (!d) return 0;
  static uint8_t out[16384];
  for (int i = 0; i < 4096 && d->Read(out, sizeof(out)) > 0; i++) {
  }
  delete d;
  return 0;
}
