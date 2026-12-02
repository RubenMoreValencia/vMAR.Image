#!/bin/sh
# macOS gate: Prototypes + Image F1-F3 + installed consumer + original R oracle.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
PROTO_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"}
if [ ! -f "$PROTO_ROOT/CMakeLists.txt" ]; then
  printf '%s\n' "ERROR: VMAR_PROTOTYPES_ROOT must point to the C23 Prototypes source" >&2
  exit 2
fi
if ! command -v python3 >/dev/null 2>&1; then
  printf '%s\n' "ERROR: Python3 required for QA fixtures and R↔C23 comparison" >&2
  exit 2
fi

cmake -S "$PROTO_ROOT" -B "$ROOT/build-prototypes-imgf3" \
  -DVMAR_PROTO_BUILD_TESTS=ON -DVMAR_PROTO_BUILD_EXAMPLES=ON
cmake --build "$ROOT/build-prototypes-imgf3" --parallel
ctest --test-dir "$ROOT/build-prototypes-imgf3" --output-on-failure
cmake --install "$ROOT/build-prototypes-imgf3" --prefix "$ROOT/stage-imgf3"

cmake -S "$ROOT" -B "$ROOT/build-image-imgf3" \
  -DCMAKE_PREFIX_PATH="$ROOT/stage-imgf3" \
  -DVMAR_IMAGE_BUILD_TESTS=ON -DVMAR_IMAGE_BUILD_SHARED=ON
cmake --build "$ROOT/build-image-imgf3" --parallel
ctest --test-dir "$ROOT/build-image-imgf3" --output-on-failure
cmake --install "$ROOT/build-image-imgf3" --prefix "$ROOT/stage-imgf3"

cmake -S "$ROOT/examples/consumer" -B "$ROOT/build-consumer-imgf3" \
  -DCMAKE_PREFIX_PATH="$ROOT/stage-imgf3"
cmake --build "$ROOT/build-consumer-imgf3" --parallel
"$ROOT/build-consumer-imgf3/vmar_image_external_consumer"

python3 "$ROOT/scripts/test_img_f3_integration.py" \
  --binary "$ROOT/build-image-imgf3/img3232_decision_experiment" \
  --evidence-dir "$ROOT/build-oracle-imgf3"
python3 "$ROOT/scripts/generate_img_f3_fixtures.py" \
  --output "$ROOT/build-fixtures-imgf3"
"$ROOT/build-image-imgf3/img3232_decision_experiment" \
  "$ROOT/build-fixtures-imgf3/manifest.csv" "$ROOT/build-fixtures-imgf3" \
  > "$ROOT/build-oracle-imgf3/img_f3_c_decisions.log"

if [ -n "${VMAR_R32_PROJECT_DIR:-}" ] && command -v Rscript >/dev/null 2>&1; then
  VMAR_IMAGE_F3_FIXTURE_DIR="$ROOT/build-fixtures-imgf3" \
  VMAR_IMAGE_R_ORACLE_DIR="$ROOT/build-oracle-imgf3" \
    Rscript "$ROOT/reference/run_in_RStudio_IMG_F3.R"
  python3 "$ROOT/reference/compare_img_f3.py" \
    --c-log "$ROOT/build-oracle-imgf3/img_f3_c_decisions.log" \
    --oracle-dir "$ROOT/build-oracle-imgf3"

  # Preserve the already-closed IMG-F2 real PNG R↔C23 parity as regression.
  VMAR_IMAGE_R_ORACLE_DIR="$ROOT/build-oracle-imgf3/f2_real_png" \
    Rscript "$ROOT/reference/run_in_RStudio_IMG_F2.R"
  if [ -f "$ROOT/build-image-imgf3/libvmar_image.dylib" ]; then
    LIB="$ROOT/build-image-imgf3/libvmar_image.dylib"
  else
    LIB="$ROOT/build-image-imgf3/libvmar_image.so"
  fi
  python3 "$ROOT/reference/compare_img_f2.py" \
    --library "$LIB" --oracle-dir "$ROOT/build-oracle-imgf3/f2_real_png"
else
  printf '%s\n' "IMG-F3 original R-C23 visual decision oracle: PENDING (VMAR_R32_PROJECT_DIR + Rscript)"
fi

printf '%s\n' "IMG-F3 C23, consumer, provenance, rejection and revision QA PASS"
