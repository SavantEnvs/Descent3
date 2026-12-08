// RIFF/WAV sound files (sndlib/soundload.cpp LoadSoundFile -> ddsoundload.cpp SoundLoadWaveFile): the
// chunk walker, the PCM format checks and the 8/16-bit sample loaders. f_get_data=true so the sample
// data is actually read, as the editor and the sound pager do. The slot it fills is freed after every
// input, so the sound-file table (and its name cache) is empty again before the next one.
#include "soundload.h"
#include "ssl_lib.h"
#include "cfile.h"
#include "fuzz_common.h"
#include "fuzz_assert.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  fuzz_install_assert_handler();
  InitSounds();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string path = fuzz_write_file("fuzz.wav", data, size);
  try {
    LoadSoundFile(path.c_str(), 1.0f, true);
  } catch (cfile_error *) {
    // cf_Read* threw past LoadSoundFile's own cleanup; the slot it allocated is released below.
  }
  for (int i = 0; i < MAX_SOUND_FILES; i++)
    if (SoundFiles[i].used)
      FreeSoundFile(i);
  return 0;
}
