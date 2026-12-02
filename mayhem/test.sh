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

# Known-answer checks on the normal-flags elastix/transformix executables that build.sh produced
# (upstream's own CLI tests and data in Testing/Data): registration must recover the known
# translation (1,-2) between the two square images, and transformix must move the unit-square
# corner points by a given translation.
BIN="$SRC/mayhem/build-test/bin"
for x in elastix transformix; do
  [ -x "$BIN/$x" ] || { echo "missing $BIN/$x — build.sh did not build it" >&2; emit_ctrf elastix-cli 0 1; exit 1; }
done
export LD_LIBRARY_PATH="$SRC/mayhem/build-test/bin:$SRC/mayhem/build-test/lib:${LD_LIBRARY_PATH:-}"
D="$SRC/Testing/Data"
W="$(mktemp -d "${TMPDIR:-/tmp}/elxtest.XXXXXX")"
trap 'rm -rf "$W"' EXIT
pass=0 fail=0
ok()  { echo "PASS: $1"; pass=$((pass+1)); }
bad() { echo "FAIL: $1"; fail=$((fail+1)); }

# 1) elastix registration recovers Translation(1,-2) (cf. Testing/Data/Translation(1,-2)).
mkdir -p "$W/reg"
"$BIN/elastix" -f "$D/2D_2x2_square_object_at_(1,3).mhd" -m "$D/2D_2x2_square_object_at_(2,1).mhd" \
  -p "$D/parameters.2D.NC.translation.ASGD.txt" -out "$W/reg" > "$W/reg.log" 2>&1
tp=$(sed -n 's/^(TransformParameters \(.*\))$/\1/p' "$W/reg/TransformParameters.0.txt" 2>/dev/null)
echo "registration TransformParameters: $tp"
if [ -n "$tp" ] && awk -v t="$tp" 'BEGIN{split(t,a," "); d1=a[1]-1; d2=a[2]+2; exit !(d1*d1<0.01 && d2*d2<0.01)}'; then
  ok "elastix translation registration = (1,-2)"; else bad "elastix translation registration"; fi
[ -f "$W/reg/result.0.mhd" ] && ok "elastix result image written" || bad "elastix result image written"

# 2) transformix moves points by a known TranslationTransform.
mkdir -p "$W/tfx"
cat > "$W/tp.txt" <<'TP'
(Transform "TranslationTransform")
(NumberOfParameters 2)
(TransformParameters 1.5 -2)
(InitialTransformParameterFileName "NoInitialTransform")
(HowToCombineTransforms "Compose")
(FixedImageDimension 2)
(MovingImageDimension 2)
(FixedInternalImagePixelType "float")
(MovingInternalImagePixelType "float")
(Size 5 6)
(Index 0 0)
(Spacing 1 1)
(Origin 0 0)
(Direction 1 0 0 1)
(UseDirectionCosines "true")
(ResampleInterpolator "FinalLinearInterpolator")
(Resampler "DefaultResampler")
(DefaultPixelValue 0)
(ResultImageFormat "mhd")
(ResultImagePixelType "float")
TP
"$BIN/transformix" -def "$D/2D_unit_square_corner_points.txt" -tp "$W/tp.txt" -out "$W/tfx" > "$W/tfx.log" 2>&1
got=$(sed -n 's/.*OutputPoint = \[ \([^]]*\) \].*/\1/p' "$W/tfx/outputpoints.txt" 2>/dev/null | awk '{printf "%g %g;", $1, $2}')
want="1.5 -2;1.5 -1;2.5 -2;2.5 -1;"
echo "transformix OutputPoints: $got"
[ "$got" = "$want" ] && ok "transformix point translation" || bad "transformix point translation (want $want)"

emit_ctrf elastix-cli "$pass" "$fail" 0
