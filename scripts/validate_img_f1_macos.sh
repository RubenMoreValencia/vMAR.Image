#!/bin/sh
# Clean CMake installation/consumer gate and optional independent R oracle.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
PROTO_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"}
if [ ! -f "$PROTO_ROOT/CMakeLists.txt" ]; then
  printf '%s\n' "ERROR: set VMAR_PROTOTYPES_ROOT to the vMAR.Prototypes source directory" >&2
  exit 2
fi

cmake -S "$PROTO_ROOT" -B "$ROOT/build-prototypes-imgf1" \
  -DVMAR_PROTO_BUILD_TESTS=ON -DVMAR_PROTO_BUILD_EXAMPLES=ON
cmake --build "$ROOT/build-prototypes-imgf1" --parallel
ctest --test-dir "$ROOT/build-prototypes-imgf1" --output-on-failure
cmake --install "$ROOT/build-prototypes-imgf1" --prefix "$ROOT/stage-imgf1"

cmake -S "$ROOT" -B "$ROOT/build-image-imgf1" \
  -DCMAKE_PREFIX_PATH="$ROOT/stage-imgf1" \
  -DVMAR_IMAGE_BUILD_TESTS=ON -DVMAR_IMAGE_BUILD_SHARED=ON
cmake --build "$ROOT/build-image-imgf1" --parallel
ctest --test-dir "$ROOT/build-image-imgf1" --output-on-failure
cmake --install "$ROOT/build-image-imgf1" --prefix "$ROOT/stage-imgf1"

cmake -S "$ROOT/examples/consumer" -B "$ROOT/build-consumer-imgf1" \
  -DCMAKE_PREFIX_PATH="$ROOT/stage-imgf1"
cmake --build "$ROOT/build-consumer-imgf1" --parallel
"$ROOT/build-consumer-imgf1/vmar_image_external_consumer"

if [ -n "${VMAR_R32_PROJECT_DIR:-}" ] && command -v Rscript >/dev/null 2>&1; then
  VMAR_IMAGE_R_ORACLE_DIR="$ROOT/build-oracle-imgf1" \
    Rscript "$ROOT/reference/run_in_RStudio_IMG_F1.R"
  if [ -f "$ROOT/build-image-imgf1/libvmar_image.dylib" ]; then
    LIB="$ROOT/build-image-imgf1/libvmar_image.dylib"
  else
    LIB="$ROOT/build-image-imgf1/libvmar_image.so"
  fi
  python3 "$ROOT/reference/compare_img_f1.py" \
    --library "$LIB" --oracle-dir "$ROOT/build-oracle-imgf1"
else
  printf '%s\n' "IMG-F1 R-C23 oracle: PENDING (set VMAR_R32_PROJECT_DIR and install Rscript)"
fi

printf '%s\n' "IMG-F1 CMake installation and external consumer PASS"
