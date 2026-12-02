#!/bin/sh
# O5-E: preserve old V1 artifacts, recover and continue only DEV knowledge.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
VMAR_PROTOTYPES_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"};export VMAR_PROTOTYPES_ROOT
: "${VMAR_IMAGE_O5_CATALOG:?Set validated O5 C/D catalog directory}"
: "${VMAR_IMAGE_R2_EVIDENCE:?Set sealed R2 evidence directory}"
: "${VMAR_IMAGE_F42_R2_PNG_ROOT:?Set R2 PNG root}"
: "${VMAR_R16_PROJECT_DIR:?Set historical R16 project}"
: "${VMAR_R32_PROJECT_DIR:?Set historical R32 project}"
: "${VMAR_R128_PROJECT_DIR:?Set historical R128 project}"
command -v Rscript >/dev/null 2>&1 || { echo 'Rscript required' >&2;exit 2; }
VMAR_IMAGE_F42_ANNOTATIONS= VMAR_IMAGE_F42_PNG_ROOT= sh "$ROOT/scripts/validate_img_f4_2_macos.sh"
"$ROOT/build-consumer-imgf3/vmar_image_persistence_consumer"
mkdir -p "$ROOT/evidence-imgf42r2o5e"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2o5e/run-XXXXXX")
"$ROOT/build-image-imgf3/emit_img_f4_2_r2_o3" > "$RUN/natural_fixture_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O3.R" "$RUN/natural_fixture_c.csv" > "$RUN/new_R_oracle.log";cat "$RUN/new_R_oracle.log"
"$ROOT/build-image-imgf3/test_img_exploration" --emit > "$RUN/weights_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O4.R" "$RUN/weights_c.csv" > "$RUN/weights_R_oracle.log";cat "$RUN/weights_R_oracle.log"
python3 "$ROOT/scripts/vmar_image_revisions.py" --reader "$ROOT/build-image-imgf3/vmar_image_snapshot" --checkpoint-reader "$ROOT/build-image-imgf3/vmar_image_checkpoint" --catalog "$VMAR_IMAGE_O5_CATALOG" --png-root "$VMAR_IMAGE_F42_R2_PNG_ROOT" --r2-evidence "$VMAR_IMAGE_R2_EVIDENCE" --output "$RUN/continuity" "$@"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O5_E.R" "$RUN/continuity" > "$RUN/incremental_R_oracle.log";cat "$RUN/incremental_R_oracle.log"
printf '%s\n' "IMG-F4.2-R2-O.5 E CONTINUITY PASS: $RUN"
