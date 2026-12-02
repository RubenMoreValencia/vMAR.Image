#!/bin/sh
# Mac/CLion IMG-F4: run closed IMG-F1–F3 gates, then multires C23 and original R.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
if ! command -v python3 >/dev/null 2>&1; then
  printf '%s\n' "ERROR: Python3 is required" >&2
  exit 2
fi

# The previous scientific milestones must remain demonstrably unchanged.
sh "$ROOT/scripts/validate_img_f3_macos.sh"

if [ -f "$ROOT/build-image-imgf3/libvmar_image.dylib" ]; then
  LIB="$ROOT/build-image-imgf3/libvmar_image.dylib"
elif [ -f "$ROOT/build-image-imgf3/libvmar_image.so" ]; then
  LIB="$ROOT/build-image-imgf3/libvmar_image.so"
else
  printf '%s\n' "ERROR: IMG-F4 requires the shared C23 library" >&2
  exit 2
fi

python3 "$ROOT/scripts/test_img_f4_integration.py" \
  --library "$LIB" \
  --binary "$ROOT/build-image-imgf3/img_multires_prototypes" \
  --evidence-dir "$ROOT/build-oracle-imgf4"
python3 "$ROOT/scripts/generate_img_f4_fixtures.py" \
  --output "$ROOT/build-fixtures-imgf4"

if [ -n "${VMAR_R16_PROJECT_DIR:-}" ] && \
   [ -n "${VMAR_R128_PROJECT_DIR:-}" ] && \
   command -v Rscript >/dev/null 2>&1; then
  VMAR_IMAGE_F4_FIXTURE_DIR="$ROOT/build-fixtures-imgf4" \
  VMAR_IMAGE_R_ORACLE_DIR="$ROOT/build-oracle-imgf4" \
    Rscript "$ROOT/reference/run_in_RStudio_IMG_F4.R"
  python3 "$ROOT/reference/compare_img_f4.py" \
    --library "$LIB" \
    --fixtures "$ROOT/build-fixtures-imgf4" \
    --oracle-dir "$ROOT/build-oracle-imgf4"
  printf '%s\n' "IMG-F4 multires original R-C23 audit PASS"
else
  printf '%s\n' "IMG-F4 original R-C23 audit PENDING: define VMAR_R16_PROJECT_DIR, VMAR_R128_PROJECT_DIR and Rscript"
fi
printf '%s\n' "IMG-F4 C23 multires transport, feature and Prototypes integration PASS"
