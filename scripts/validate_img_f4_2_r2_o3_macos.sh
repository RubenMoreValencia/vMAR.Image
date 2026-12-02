#!/bin/sh
# O3 requires all historical oracles plus the independent NEW R contract.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
VMAR_PROTOTYPES_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"}
export VMAR_PROTOTYPES_ROOT
: "${VMAR_R16_PROJECT_DIR:?Set R Img1616 root}"
: "${VMAR_R32_PROJECT_DIR:?Set R Img3232 root}"
: "${VMAR_R128_PROJECT_DIR:?Set R Img128128 root}"
: "${VMAR_IMAGE_R2_EVIDENCE:?Set R2 run folder}"
: "${VMAR_IMAGE_R2O2_EVIDENCE:?Set O2 optimization folder}"
: "${VMAR_IMAGE_F42_R2_PNG_ROOT:?Set original R2 PNG root}"
command -v Rscript >/dev/null 2>&1 || { echo 'ERROR: Rscript is required for scientific validation' >&2; exit 2; }
VMAR_IMAGE_F42_ANNOTATIONS= VMAR_IMAGE_F42_PNG_ROOT= sh "$ROOT/scripts/validate_img_f4_2_macos.sh"
mkdir -p "$ROOT/evidence-imgf42r2o3"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2o3/run-XXXXXX")
"$ROOT/build-image-imgf3/emit_img_f4_2_r2_o3" > "$RUN/natural_fixture_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O3.R" "$RUN/natural_fixture_c.csv" > "$RUN/new_R_oracle.log"
cat "$RUN/new_R_oracle.log"
python3 "$ROOT/scripts/run_img_f4_2_r2_o3.py" \
  --binary "$ROOT/build-image-imgf3/img_f4_2_r2_o_experiment" \
  --audited "$VMAR_IMAGE_R2_EVIDENCE/audited.tsv" \
  --lock "$VMAR_IMAGE_R2_EVIDENCE/selection/selection.lock.json" \
  --previous "$VMAR_IMAGE_R2O2_EVIDENCE" \
  --png-root "$VMAR_IMAGE_F42_R2_PNG_ROOT" \
  --output "$RUN/optimization"
cat "$RUN/optimization/report.es.md"
echo "IMG-F4.2-R2-O.3 evidence: $RUN"
