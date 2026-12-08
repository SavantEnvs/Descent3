#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# Upstream's own GoogleTest suites (built by build.sh with normal flags under mayhem/build-tests):
# all 9 binaries upstream CI runs through ctest: byte-order helpers, the cfile layer (HOG/file lookup
# against upstream's fixture files), ddio (key/joystick helpers, chrono and mock timers), md5 known
# answers, misc string helpers, the porting helpers and the GameSpy utils. Counts come from GoogleTest's own summary
# lines, so a neutered binary (no output) counts as a failure.
T="$SRC/mayhem/build-tests"
passed=0 failed=0
run_suite() { # <binary> <workdir>
  local bin="$1" dir="$2" out total ok
  if [ ! -x "$bin" ]; then echo "missing test runner $bin (build.sh bug)" >&2; failed=$((failed + 1)); return; fi
  out=$(cd "$dir" && "$bin" 2>&1); echo "$out"
  total=$(sed -n 's/^\[==========\] \([0-9]*\) tests\? from .* ran\..*/\1/p' <<<"$out" | tail -1)
  ok=$(sed -n 's/^\[  PASSED  \] \([0-9]*\) tests\?\..*/\1/p' <<<"$out" | tail -1)
  if [ -z "$total" ] || [ "$total" -eq 0 ]; then failed=$((failed + 1)); return; fi
  ok=${ok:-0}
  passed=$((passed + ok)); failed=$((failed + total - ok))
}
run_suite "$T/tests/byteswap_tests" "$SRC"
run_suite "$T/cfile/tests/cfile_tests" "$SRC/cfile/tests"
run_suite "$T/ddio/tests/ddio_tests" "$SRC"
run_suite "$T/ddio/tests/chrono_timer_tests" "$SRC"
run_suite "$T/ddio/tests/mock_timer_tests" "$SRC"
run_suite "$T/md5/tests/md5_tests" "$SRC"
run_suite "$T/misc/tests/misc_tests" "$SRC"
run_suite "$T/Descent3/tests/porting-tests" "$SRC"
run_suite "$T/Descent3/tests/gamespyutils_tests" "$SRC"
emit_ctrf "gtest" "$passed" "$failed" 0
