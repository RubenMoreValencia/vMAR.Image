#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
VMAR_PROTOTYPES_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"}
export VMAR_PROTOTYPES_ROOT
if ! grep -q vmar_proto_decide_geometric "$VMAR_PROTOTYPES_ROOT/include/vmar_prototypes/calibration.h"; then
  echo 'ERROR: use bundled Prototypes 0.3.3' >&2; exit 2
fi
# Run all inherited gates without rerunning either real R1 or R2-O.
VMAR_IMAGE_F42_ANNOTATIONS= VMAR_IMAGE_F42_PNG_ROOT= sh "$ROOT/scripts/validate_img_f4_2_macos.sh"
: "${VMAR_IMAGE_R2_EVIDENCE:?Set original R2 run folder}"
: "${VMAR_IMAGE_R2O_EVIDENCE:?Set previous R2-O optimization folder}"
: "${VMAR_IMAGE_F42_R2_PNG_ROOT:?Set original R2 PNG root}"
mkdir -p "$ROOT/evidence-imgf42r2o2"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2o2/run-XXXXXX")
python3 "$ROOT/scripts/run_img_f4_2_r2_o2.py" \
 --binary "$ROOT/build-image-imgf3/img_f4_2_r2_o_experiment" \
 --audited "$VMAR_IMAGE_R2_EVIDENCE/audited.tsv" \
 --lock "$VMAR_IMAGE_R2_EVIDENCE/selection/selection.lock.json" \
 --previous "$VMAR_IMAGE_R2O_EVIDENCE" --png-root "$VMAR_IMAGE_F42_R2_PNG_ROOT" \
 --budget "${VMAR_IMAGE_R2O2_BUDGET:-72}" --rounds "${VMAR_IMAGE_R2O2_ROUNDS:-3}" \
 --output "$RUN/optimization"
cat "$RUN/optimization/report.es.md"
echo "IMG-F4.2-R2-O.2 evidence: $RUN/optimization"
