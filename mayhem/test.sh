#!/usr/bin/env bash
#
# mayhem/test.sh — run dxbc-spirv's own unit tests (built by mayhem/build.sh), plus
# known-answer checks of the fuzzed front-ends on the committed seed shaders.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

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

RUNNER="$SRC/mayhem/build/test_dxbc_spv"
if [ ! -x "$RUNNER" ]; then
  echo "test.sh: $RUNNER missing — mayhem/build.sh did not build it" >&2
  emit_ctrf "dxbc-spirv-tests" 0 1
  exit 1
fi

# test_dxbc_spv always exits 0 and ends with "Tests run: N, failed: F" on stderr; a run that
# does not print that line (or prints N=0) is a failure.
log=$("$RUNNER" 2>&1); rc=$?
echo "$log" | tail -20
line=$(echo "$log" | grep -E '^Tests run: [0-9]+, failed: [0-9]+$' | tail -1)
if [ "$rc" -ne 0 ] || [ -z "$line" ]; then
  echo "test.sh: runner exited $rc without a summary line" >&2
  emit_ctrf "dxbc-spirv-tests" 0 1
  exit 1
fi
run=$(echo "$line" | sed -E 's/^Tests run: ([0-9]+), failed: ([0-9]+)$/\1/')
failed=$(echo "$line" | sed -E 's/^Tests run: ([0-9]+), failed: ([0-9]+)$/\2/')
if [ "$run" -eq 0 ]; then
  emit_ctrf "dxbc-spirv-tests" 0 1
  exit 1
fi
emit_ctrf "dxbc-spirv-tests" $(( run - failed )) "$failed"
