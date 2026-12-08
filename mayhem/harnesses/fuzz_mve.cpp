// Interplay MVE movies: MVE_rmPrepMovie parses the container, MVE_rmStepMovie runs every segment
// handler (8/16-bit video decoders, palette, audio). I/O goes through the library's own read callback.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "mvelib.h"
#include "fuzz_assert.h"

int paged_in_count, paged_in_num;

struct MemStream {
  const uint8_t *data;
  size_t size, pos;
};

static unsigned int mem_read(void *stream, void *buffer, unsigned int count) {
  MemStream *s = (MemStream *)stream;
  size_t n = s->size - s->pos;
  if (n > count) n = count;
  memcpy(buffer, s->data + s->pos, n);
  s->pos += n;
  return (unsigned int)n;
}
static void *mem_alloc(unsigned int size) { return malloc(size); }
static void mem_free(void *p) { free(p); }
static void show_frame(unsigned char *, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int,
                       unsigned int, unsigned int, unsigned int, unsigned int) {}
static void set_palette(const unsigned char *, unsigned int, unsigned int) {}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  static bool inited = false;
  if (!inited) {
    MVE_ioCallbacks(mem_read);
    MVE_memCallbacks(mem_alloc, mem_free);
    MVE_sfCallbacks(show_frame);
    MVE_palCallbacks(set_palette);
    MVE_sndInit(false);
    inited = true;
  }
  MemStream s{data, size, 0};
  MVESTREAM *mve = MVE_rmPrepMovie(&s, -1, -1, 0);
  if (!mve) return 0;
  for (int i = 0; i < 10000 && MVE_rmStepMovie(mve) == 0; i++) {
  }
  MVE_rmEndMovie(mve);
  return 0;
}
