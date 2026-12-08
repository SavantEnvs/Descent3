// Project asserts stay compiled in (no RELEASE, no NDEBUG): ddebug/pserror.h expands ASSERT(x) to
// SDL_assert(x) and Int3()/DEBUG_BREAK() to SDL_assert(false). SDL's default handler would prompt on
// stdin, so the harnesses install this one from LLVMFuzzerInitialize:
//  - a failed ASSERT(cond) aborts, so libFuzzer/Mayhem report it as a crash with its own frames;
//  - SDL_assert(false) is upstream's Int3() debugger trap, which it also hits on ordinary bad input
//    (e.g. an unknown bitmap type in bm_AllocLoadFileBitmap); it continues, as the game does
//    without a debugger attached.
#pragma once
#include <SDL3/SDL_assert.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static SDL_AssertState fuzz_assert_handler(const SDL_AssertData *d, void *) {
  if (d->condition && strcmp(d->condition, "false") == 0)
    return SDL_ASSERTION_IGNORE;
  fprintf(stderr, "ASSERT failed: (%s) in %s at %s:%d\n", d->condition ? d->condition : "?",
          d->function ? d->function : "?", d->filename ? d->filename : "?", d->linenum);
  abort();
}

static inline void fuzz_install_assert_handler() { SDL_SetAssertionHandler(fuzz_assert_handler, nullptr); }
