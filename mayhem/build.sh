#!/usr/bin/env bash
# mayhem/build.sh — elastix: sanitized+coverage-instrumented elastix libs (2D float only, to keep
# the template-heavy build short) + the fuzz harnesses in mayhem/fuzz, and a separate normal-flags
# build of the elastix/transformix executables that mayhem/test.sh runs. Re-runnable and offline:
# ITK comes from apt, toml++ is vendored upstream, nothing is fetched.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX
cd "$SRC"

B="$SRC/mayhem"
COMMON=(-G Ninja -DELASTIX_IMAGE_DIMENSIONS=2 -DELASTIX_IMAGE_2D_PIXELTYPES=float
        -DBUILD_TESTING=OFF -DELASTIX_USE_GTEST=OFF)

# 1) elastix itself, instrumented (ASan+UBSan halting, libFuzzer coverage, DWARF 3).
FUZZ_FLAGS="-O1 $SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
cmake -S "$SRC" -B "$B/build-fuzz" "${COMMON[@]}" -DCMAKE_BUILD_TYPE=None \
  -DELASTIX_BUILD_EXECUTABLE=OFF \
  -DCMAKE_C_FLAGS="$FUZZ_FLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_FLAGS"
cmake --build "$B/build-fuzz" -j"$MAYHEM_JOBS" --target elastix_lib transformix_lib param

# 2) the harnesses, each as a libFuzzer binary and a run-once -standalone reproducer.
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/build-fuzz/standalone_main.o"
cmake -S "$B/fuzz" -B "$B/build-harness" -G Ninja -DCMAKE_BUILD_TYPE=None \
  -DElastix_DIR="$B/build-fuzz" -DSTANDALONE_MAIN="$B/build-fuzz/standalone_main.o" \
  -DLSAN_OFF="$SRC/mayhem/lsan_off.cc" \
  -DCMAKE_C_FLAGS="$FUZZ_FLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_FLAGS" \
  -DCMAKE_EXE_LINKER_FLAGS="$SANITIZER_FLAGS"
cmake --build "$B/build-harness" -j"$MAYHEM_JOBS"
for h in fuzz_parameter_text fuzz_parameter_toml fuzz_parameter_object fuzz_transformix fuzz_point_set fuzz_elastix; do
  install -m 755 "$B/build-harness/$h" "/mayhem/$h"
  install -m 755 "$B/build-harness/$h-standalone" "/mayhem/$h-standalone"
done

# 3) the executables test.sh runs, with the project's normal flags.
cmake -S "$SRC" -B "$B/build-test" "${COMMON[@]}" -DCMAKE_BUILD_TYPE=Release \
  -DELASTIX_BUILD_EXECUTABLE=ON \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$B/build-test" -j"$MAYHEM_JOBS" --target elastix_exe transformix_exe
