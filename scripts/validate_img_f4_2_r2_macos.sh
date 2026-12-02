#!/bin/sh
# IMG-F4.2-R2: regression + independent originals + sealed DEV policy selection.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)

# Do not re-evaluate the already observed R1 corpus during regression.
VMAR_IMAGE_F42_ANNOTATIONS= VMAR_IMAGE_F42_PNG_ROOT= \
  sh "$ROOT/scripts/validate_img_f4_2_macos.sh"

if [ -z "${VMAR_IMAGE_F42_R2_ANNOTATIONS:-}" ] || \
   [ -z "${VMAR_IMAGE_F42_R2_PNG_ROOT:-}" ] || \
   [ -z "${VMAR_IMAGE_F42_R1_SELECTION:-}" ]; then
  printf '%s\n' 'IMG-F4.2-R2 LOCAL QA PASS; external R2 experiment PENDING.'
  printf '%s\n' 'Set VMAR_IMAGE_F42_R2_ANNOTATIONS, VMAR_IMAGE_F42_R2_PNG_ROOT and VMAR_IMAGE_F42_R1_SELECTION.'
  exit 0
fi

DATA_ROOT="$VMAR_IMAGE_F42_R2_PNG_ROOT"
R1_SELECTION="$VMAR_IMAGE_F42_R1_SELECTION"

python3 "$ROOT/scripts/check_img_f4_2_r2_r1_overlap.py" \
  --r1-selection "$R1_SELECTION" \
  --r2-selection "$DATA_ROOT/selection.json" \
  --annotations "$VMAR_IMAGE_F42_R2_ANNOTATIONS"

mkdir -p "$ROOT/evidence-imgf42r2"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2/run-XXXXXX")
printf 'IMG-F4.2-R2 NEW EXPERIMENT FOLDER: %s\n' "$RUN"

python3 "$ROOT/scripts/prepare_img_f4_2_manifest.py" \
  --protocol r2 \
  --annotations "$VMAR_IMAGE_F42_R2_ANNOTATIONS" \
  --png-root "$DATA_ROOT" \
  --output "$RUN/audited.tsv" > "$RUN/audit.log"
sed -n '1,10p' "$RUN/audit.log"

python3 "$ROOT/scripts/run_img_f4_2_r2_selection.py" \
  --binary "$ROOT/build-image-imgf3/img_f4_2_r2_experiment" \
  --audited "$RUN/audited.tsv" \
  --png-root "$DATA_ROOT" \
  --output "$RUN/selection" > "$RUN/selection_stdout.log"

grep 'IMG-F4.2-R2 FINAL\|policy LOCKED' "$RUN/selection_stdout.log"
printf 'IMG-F4.2-R2 SEALED REPORT: %s\n' "$RUN/selection/final_report.es.md"
