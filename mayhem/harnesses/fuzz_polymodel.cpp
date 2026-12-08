// OOF polygon models (model/polymodel.cpp LoadPolyModel -> ReadNewModelFile): the chunked model
// format (OHDR/SOBJ/TXTR/GPNT/ATCH/PANI/RANI/... chunks, submodel geometry, keyframes), in-process.
//
// Precondition (library contract): ReadNewModelFile requires the 4-byte 'OPSP' id (stored little-endian,
// bytes "PSPO") and calls Error("Bad ID in model file!") otherwise (model/polymodel.cpp, ReadNewModelFile).
// Error() is upstream's fatal error: on Linux it ends the process with SIGTRAP (Debug_ErrorBox ->
// SDL_TriggerBreakpoint). Inputs without the id are rejected with -1; nothing else is filtered.
// LoadPolyModel picks the format from the file name (only ".oof" sets new_style, which ReadNewModelFile
// asserts), so the input is written to "<scratch>/fuzz.oof".
// The texture tables are left empty, as in the editor before a level is loaded: TXTR names that are
// not found map to texture 0, which the loader handles itself.
//
// State reset per input: a cfile_error thrown out of ReadNewModelFile skips LoadPolyModel's cfclose and
// leaves the model slot used, so the harness closes the thrown file and frees every used Poly_models[]
// slot with upstream's FreePolyModel after each input. The page-in counters LoadPolyModel adds to are
// zeroed per input.
#include <cstring>
#include "polymodel.h"
#include "cfile.h"
#include "fuzz_common.h"
#include "fuzz_assert.h"

extern int paged_in_count, paged_in_num; // Descent3/gamesequence.cpp, advanced by LoadPolyModel

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 4 || memcmp(data, "PSPO", 4) != 0)
    return -1; // 'OPSP' id: anything else is Error() (fatal) in ReadNewModelFile
  std::string path = fuzz_write_file("fuzz.oof", data, size);
  try {
    LoadPolyModel(path.c_str(), 0);
  } catch (cfile_error *e) {
    if (e->file)
      cfclose(e->file);
  }
  for (int i = 0; i < MAX_POLY_MODELS; i++)
    while (Poly_models[i].used > 0)
      FreePolyModel(i);
  paged_in_count = paged_in_num = 0;
  return 0;
}
