#!/bin/sh
# O5 A/B: validate native contracts, historical oracles and reconstruct/retain
# explicit DEV snapshots. Existing O4 evidence and R2 lock stay read-only.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
VMAR_PROTOTYPES_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"};export VMAR_PROTOTYPES_ROOT
: "${VMAR_R16_PROJECT_DIR:?Set R Img1616 root}"
: "${VMAR_R32_PROJECT_DIR:?Set R Img3232 root}"
: "${VMAR_R128_PROJECT_DIR:?Set R Img128128 root}"
: "${VMAR_IMAGE_R2_EVIDENCE:?Set sealed R2 run folder}"
: "${VMAR_IMAGE_R2O4_EVIDENCE:?Set O4 optimization folder}"
: "${VMAR_IMAGE_F42_R2_PNG_ROOT:?Set R2 PNG root}"
command -v Rscript >/dev/null 2>&1 || { echo 'Rscript required' >&2;exit 2; }
VMAR_IMAGE_F42_ANNOTATIONS= VMAR_IMAGE_F42_PNG_ROOT= sh "$ROOT/scripts/validate_img_f4_2_macos.sh"
"$ROOT/build-consumer-imgf3/vmar_image_persistence_consumer"
mkdir -p "$ROOT/evidence-imgf42r2o5"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2o5/run-XXXXXX")
"$ROOT/build-image-imgf3/emit_img_f4_2_r2_o3" > "$RUN/natural_fixture_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O3.R" "$RUN/natural_fixture_c.csv" > "$RUN/new_R_oracle.log";cat "$RUN/new_R_oracle.log"
"$ROOT/build-image-imgf3/test_img_exploration" --emit > "$RUN/weights_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O4.R" "$RUN/weights_c.csv" > "$RUN/weights_R_oracle.log";cat "$RUN/weights_R_oracle.log"
if [ "$#" -eq 0 ]; then set -- --all; fi
python3 "$ROOT/scripts/archive_o4_models.py" --binary "$ROOT/build-image-imgf3/img_f4_2_r2_o_experiment" --reader "$ROOT/build-image-imgf3/vmar_image_snapshot" --previous "$VMAR_IMAGE_R2O4_EVIDENCE" --png-root "$VMAR_IMAGE_F42_R2_PNG_ROOT" --r2-evidence "$VMAR_IMAGE_R2_EVIDENCE" --output "$RUN/archive" "$@"
echo "IMG-F4.2-R2-O.5 A/B DEV ARCHIVE evidence: $RUN"
