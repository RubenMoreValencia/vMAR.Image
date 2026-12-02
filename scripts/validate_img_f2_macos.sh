#!/bin/sh
# Full ecosystem C23 QA + R original PNG oracle when configured.
# Usage: VMAR_PROTOTYPES_ROOT=... VMAR_R32_PROJECT_DIR=... sh scripts/validate_img_f2_macos.sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
PROTO_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"}
if [ ! -f "$PROTO_ROOT/CMakeLists.txt" ]; then
  printf '%s\n' "ERROR: VMAR_PROTOTYPES_ROOT must point to the C23 Prototypes repo" >&2
  exit 2
fi
if ! command -v python3 >/dev/null 2>&1; then
  printf '%s\n' "ERROR: Python3 required for deterministic and R↔C23 IMG-F2 QA" >&2
  exit 2
fi

cmake -S "$PROTO_ROOT" -B "$ROOT/build-prototypes-imgf2" \
  -DVMAR_PROTO_BUILD_TESTS=ON -DVMAR_PROTO_BUILD_EXAMPLES=ON
cmake --build "$ROOT/build-prototypes-imgf2" --parallel
ctest --test-dir "$ROOT/build-prototypes-imgf2" --output-on-failure
cmake --install "$ROOT/build-prototypes-imgf2" --prefix "$ROOT/stage-imgf2"

cmake -S "$ROOT" -B "$ROOT/build-image-imgf2" \
  -DCMAKE_PREFIX_PATH="$ROOT/stage-imgf2" \
  -DVMAR_IMAGE_BUILD_TESTS=ON -DVMAR_IMAGE_BUILD_SHARED=ON
cmake --build "$ROOT/build-image-imgf2" --parallel
ctest --test-dir "$ROOT/build-image-imgf2" --output-on-failure
cmake --install "$ROOT/build-image-imgf2" --prefix "$ROOT/stage-imgf2"

cmake -S "$ROOT/examples/consumer" -B "$ROOT/build-consumer-imgf2" \
  -DCMAKE_PREFIX_PATH="$ROOT/stage-imgf2"
cmake --build "$ROOT/build-consumer-imgf2" --parallel
"$ROOT/build-consumer-imgf2/vmar_image_external_consumer"

python3 "$ROOT/scripts/test_img_f2_integration.py" \
  --binary "$ROOT/build-image-imgf2/img3232_experiment"

if [ -n "${VMAR_R32_PROJECT_DIR:-}" ] && command -v Rscript >/dev/null 2>&1; then
  VMAR_IMAGE_R_ORACLE_DIR="$ROOT/build-oracle-imgf2" \
    Rscript "$ROOT/reference/run_in_RStudio_IMG_F2.R"
  if [ -f "$ROOT/build-image-imgf2/libvmar_image.dylib" ]; then
    LIB="$ROOT/build-image-imgf2/libvmar_image.dylib"
  else
    LIB="$ROOT/build-image-imgf2/libvmar_image.so"
  fi
  python3 "$ROOT/reference/compare_img_f2.py" \
    --library "$LIB" --oracle-dir "$ROOT/build-oracle-imgf2"
else
  printf '%s\n' "IMG-F2 independent R-C23 REAL PNG oracle: PENDING (VMAR_R32_PROJECT_DIR + Rscript)"
fi
printf '%s\n' "IMG-F2 CMake installation, consumer and synthetic QA PASS"
