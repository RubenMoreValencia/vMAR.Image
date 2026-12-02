#!/bin/sh
# IMG-F4.2 macOS: preserve F1–F4.1 R/C23 regression, then audit external corpus.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
sh "$ROOT/scripts/validate_img_f4_macos.sh"

if [ -z "${VMAR_IMAGE_F42_ANNOTATIONS:-}" ] || \
   [ -z "${VMAR_IMAGE_F42_PNG_ROOT:-}" ]; then
  printf '%s\n' 'IMG-F4.2 C23 synthetic QA PASS through CTest; real experiment PENDING.'
  printf '%s\n' 'Define VMAR_IMAGE_F42_ANNOTATIONS and VMAR_IMAGE_F42_PNG_ROOT with investigator-reviewed real images.'
  exit 0
fi

OUT="$ROOT/build-experiment-imgf42"
mkdir -p "$OUT"
python3 "$ROOT/scripts/prepare_img_f4_2_manifest.py" \
  --annotations "$VMAR_IMAGE_F42_ANNOTATIONS" \
  --png-root "$VMAR_IMAGE_F42_PNG_ROOT" \
  --output "$OUT/audited.tsv" > "$OUT/audit.log"
sed -n '1,20p' "$OUT/audit.log"

"$ROOT/build-image-imgf3/img_f4_2_real_experiment" \
  "$OUT/audited.tsv" "$VMAR_IMAGE_F42_PNG_ROOT" \
  "${VMAR_IMAGE_F42_REP:-color}" > "$OUT/experiment.log"
grep 'IMG-F4.2 REPORT\|IMG-F4.2 EXPERIMENT COMPLETED' "$OUT/experiment.log"

printf '%s\n' 'IMG-F4.2 external images evaluated. Interpret rates with the sample counts, grouped origin splits and source evidence.'
