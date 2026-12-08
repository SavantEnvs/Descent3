#!/usr/bin/env bash
#
# mayhem/build.sh — build the Descent3 module libraries sanitized and link one libFuzzer harness (+ a
# -standalone reproducer) per parser; build upstream's GTest suite with normal flags for test.sh.
# Runs in the commit image as `mayhem` in /mayhem; idempotent and offline (deps are apt packages).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
B="$SRC/mayhem/build-fuzz"
T="$SRC/mayhem/build-tests"
# SanCov on the library too (not only the harness TU), unconditionally. -fno-sanitize=function: the
# network layer stores its handlers (void return) in a table of `void *(*)(uint8_t *, int,
# network_address *)` and calls them through it (networking.cpp nw_DoReceiveCallbacks); that UBSan
# check fires on every packet and hides everything after it. All other ASan/UBSan checks stay halting.
FFLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link -fno-sanitize=function -DSDL_ASSERT_LEVEL=2 $DEBUG_FLAGS"
LIBS=(cfile bitmap libmve unzip networking AudioEncode stream_audio ddio ddebug logger misc linux vecmat module)

# 1) Upstream CMake build of the module static libs, instrumented, in upstream's default (Debug)
#    config: RELEASE stays undefined, so the project's ASSERT/Int3 (SDL_assert, ddebug/pserror.h) are
#    compiled in, and -DSDL_ASSERT_LEVEL=2 keeps SDL_assert live at -O1. CMAKE_<LANG>_FLAGS_DEBUG is set
#    to -O1 (speed); -DNDEBUG is never added, so standard assert() stays live too. The harnesses install
#    an SDL assertion handler (harnesses/fuzz_assert.h) that aborts on a failed ASSERT(cond) and lets
#    Int3()/DEBUG_BREAK() (SDL_assert(false), upstream's interactive debugger trap) continue, as the
#    game does when run without a debugger.
# cpp-httplib: Debian's 0.18 lacks the API the game's netcon modules use; the Dockerfile vendors the
# pinned 0.26.0 header under /opt/toolchains/deps (upstream finds it on the include path).
HTTPLIB_INC=/opt/toolchains/deps/cpp-httplib-0.26.0/include
cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_INCLUDE_PATH="$HTTPLIB_INC" -DCMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES="$HTTPLIB_INC" \
  -DCMAKE_C_FLAGS_DEBUG="-O1" -DCMAKE_CXX_FLAGS_DEBUG="-O1" \
  -DCMAKE_C_FLAGS="$FFLAGS" -DCMAKE_CXX_FLAGS="$FFLAGS"
cmake --build "$B" -j"$MAYHEM_JOBS" --target "${LIBS[@]}" Descent3
# libacm (third_party, C): its bit reader does `byte << 24` on int (decode.c GET_BITS), which UBSan's
# shift-base check rejects on every input with a high byte; relaxed for this one file only.
$CC $FFLAGS -fno-sanitize=shift-base -c "$SRC/third_party/libacm/decode.c" -o "$B/libacm_decode.o"
rm -f "$B/libacm_fuzz.a" && ar rcs "$B/libacm_fuzz.a" "$B/libacm_decode.o"

# 2) Harnesses.
INC=(-DPOSIX -D__LINUX__ -D_DEBUG -I"$SRC/lib" -I"$SRC/cfile" -I"$B/cfile" -I"$B/lib" -I"$SRC/bitmap"
     -I"$SRC/ddebug" -I"$SRC/misc" -I"$SRC/logger" -I"$SRC/libmve" -I"$SRC/unzip" -I"$SRC/linux" -I"$SRC/AudioEncode" -I"$SRC/stream_audio" -I"$SRC/sndlib" -I"$SRC/fix" -I"$SRC/vecmat"
     -I"$SRC/mayhem/harnesses" -I/usr/include/SDL3)
A=()
for l in "${LIBS[@]}"; do A+=("$(find "$B/$l" -maxdepth 1 -name 'lib*.a' | head -1)"); done
LINK=(-Wl,--start-group "${A[@]}" "$B/libacm_fuzz.a" -Wl,--end-group -lSDL3 -lz -lpthread -ldl -lm)

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$B/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
for h in hog inffile mve bitmap zip network acm osf; do
  $CXX -std=c++17 $FFLAGS "${INC[@]}" -c "$SRC/mayhem/harnesses/fuzz_$h.cpp" -o "$B/fuzz_$h.o"
  $CXX $FFLAGS $LIB_FUZZING_ENGINE "$B/fuzz_$h.o" "$B/lsan_off.o" "${LINK[@]}" -o "$SRC/fuzz_$h"
  $CXX $FFLAGS "$B/standalone_main.o" "$B/fuzz_$h.o" "$B/lsan_off.o" "${LINK[@]}" -o "$SRC/fuzz_$h-standalone"
done

# 2b) Game-level loaders live in the Descent3 executable's own sources (no library target upstream):
#     link those harnesses against the executable's objects minus the one holding main()
#     (Descent3/sdlmain.cpp) plus every module library, like the executable's own link line.
GAME_OBJS=()
while IFS= read -r o; do GAME_OBJS+=("$o"); done < <(find "$B/Descent3/CMakeFiles/Descent3.dir" -name '*.o' ! -name 'sdlmain.cpp.o' | LC_ALL=C sort)
ALL_LIBS=()
while IFS= read -r a; do ALL_LIBS+=("$a"); done < <(find "$B" -name 'lib*.a' ! -path "$B/Descent3/*" | LC_ALL=C sort)
GINC=("${INC[@]}" -I"$SRC/Descent3" -I"$SRC/model" -I"$SRC/grtext" -I"$SRC/renderer" -I"$SRC/manage" -I"$SRC/physics" -I"$SRC/ui" -I"$SRC/2dlib" -I"$SRC/music" -I"$SRC/module" -I"$B/Descent3")
GLINK=(-Wl,--start-group "${GAME_OBJS[@]}" "${ALL_LIBS[@]}" -Wl,--end-group -lSDL3 -lz -lpthread -ldl -lm)
for h in strtable briefing sound mission polymodel gamespy; do
  $CXX -std=c++17 $FFLAGS "${GINC[@]}" -c "$SRC/mayhem/harnesses/fuzz_$h.cpp" -o "$B/fuzz_$h.o"
  $CXX $FFLAGS $LIB_FUZZING_ENGINE "$B/fuzz_$h.o" "$B/lsan_off.o" "${GLINK[@]}" -o "$SRC/fuzz_$h"
  $CXX $FFLAGS "$B/standalone_main.o" "$B/fuzz_$h.o" "$B/lsan_off.o" "${GLINK[@]}" -o "$SRC/fuzz_$h-standalone"
done

# 3) Upstream's GTest suite, normal flags, separate tree (test.sh only runs it).
env -u CFLAGS -u CXXFLAGS cmake -S . -B "$T" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DCMAKE_INCLUDE_PATH="$HTTPLIB_INC" -DCMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES="$HTTPLIB_INC" \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$T" -j"$MAYHEM_JOBS" --target byteswap_tests cfile_tests ddio_tests chrono_timer_tests mock_timer_tests md5_tests misc_tests \
  porting-tests gamespyutils_tests
