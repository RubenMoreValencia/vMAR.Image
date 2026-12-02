#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
VMAR_PROTOTYPES_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"}
export VMAR_PROTOTYPES_ROOT
: "${VMAR_R16_PROJECT_DIR:?Set R Img1616 root}"
: "${VMAR_R32_PROJECT_DIR:?Set R Img3232 root}"
: "${VMAR_R128_PROJECT_DIR:?Set R Img128128 root}"
: "${VMAR_IMAGE_R2_EVIDENCE:?Set R2 run folder}"
: "${VMAR_IMAGE_R2O3_EVIDENCE:?Set O3 optimization folder}"
: "${VMAR_IMAGE_F42_R2_PNG_ROOT:?Set original R2 PNG root}"
command -v Rscript >/dev/null 2>&1 || { echo 'Rscript required' >&2; exit 2; }
VMAR_IMAGE_F42_ANNOTATIONS= VMAR_IMAGE_F42_PNG_ROOT= sh "$ROOT/scripts/validate_img_f4_2_macos.sh"
mkdir -p "$ROOT/evidence-imgf42r2o4"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2o4/run-XXXXXX")
"$ROOT/build-image-imgf3/emit_img_f4_2_r2_o3" > "$RUN/natural_fixture_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O3.R" "$RUN/natural_fixture_c.csv" > "$RUN/new_R_oracle.log"
cat "$RUN/new_R_oracle.log"
"$ROOT/build-image-imgf3/test_img_exploration" --emit > "$RUN/weights_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O4.R" "$RUN/weights_c.csv" > "$RUN/weights_R_oracle.log"
cat "$RUN/weights_R_oracle.log"
set -- --binary "$ROOT/build-image-imgf3/img_f4_2_r2_o_experiment" --audited "$VMAR_IMAGE_R2_EVIDENCE/audited.tsv" --lock "$VMAR_IMAGE_R2_EVIDENCE/selection/selection.lock.json" --previous "$VMAR_IMAGE_R2O3_EVIDENCE" --png-root "$VMAR_IMAGE_F42_R2_PNG_ROOT" --output "$RUN/optimization" --budget "${VMAR_IMAGE_R2O4_BUDGET:-12}"
if [ -n "${VMAR_IMAGE_R2O4_PROFILES:-}" ]; then set -- "$@" --profiles "$VMAR_IMAGE_R2O4_PROFILES"; fi
if [ -n "${VMAR_IMAGE_R2O4_OBJECTIVES:-}" ]; then set -- "$@" --objectives "$VMAR_IMAGE_R2O4_OBJECTIVES"; fi
if [ "${VMAR_IMAGE_R2O4_SAVE_MODELS:-0}" = 1 ]; then set -- "$@" --save-models; fi
python3 "$ROOT/scripts/run_img_f4_2_r2_o4.py" "$@"
if [ -n "${VMAR_ML_LIBRARY:-}" ]; then python3 "$ROOT/scripts/observe_o4_vmar_ml.py" --library "$VMAR_ML_LIBRARY" --evidence "$RUN/optimization"; fi
cat "$RUN/optimization/report.es.md"
echo "IMG-F4.2-R2-O.4 evidence: $RUN"
