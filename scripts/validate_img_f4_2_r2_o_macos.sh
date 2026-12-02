#!/bin/sh
# Separate candidate: no R2 final or R1 photo evaluation.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
VMAR_PROTOTYPES_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"}
export VMAR_PROTOTYPES_ROOT
if ! grep -q vmar_proto_decide_geometric "$VMAR_PROTOTYPES_ROOT/include/vmar_prototypes/calibration.h"; then
  echo 'ERROR: use the bundled Prototypes 0.3.3 candidate, not the published 0.3.2 source' >&2; exit 2
fi
# All previous gates use only synthetic fixtures and the historical R oracles.
VMAR_IMAGE_F42_ANNOTATIONS= VMAR_IMAGE_F42_PNG_ROOT= \
  sh "$ROOT/scripts/validate_img_f4_2_macos.sh"
if [ -z "${VMAR_IMAGE_R2_EVIDENCE:-}" ] || [ -z "${VMAR_IMAGE_F42_R2_PNG_ROOT:-}" ]; then
  echo 'IMG-F4.2-R2-O technical QA PASS; real DEV optimization PENDING.'
  echo 'Set VMAR_IMAGE_R2_EVIDENCE (R2 run folder with audited.tsv and selection/) and VMAR_IMAGE_F42_R2_PNG_ROOT.'
  exit 0
fi
mkdir -p "$ROOT/evidence-imgf42r2o"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2o/run-XXXXXX")
python3 "$ROOT/scripts/run_img_f4_2_r2_o.py" \
 --binary "$ROOT/build-image-imgf3/img_f4_2_r2_o_experiment" \
 --audited "$VMAR_IMAGE_R2_EVIDENCE/audited.tsv" \
 --lock "$VMAR_IMAGE_R2_EVIDENCE/selection/selection.lock.json" \
 --png-root "$VMAR_IMAGE_F42_R2_PNG_ROOT" --grid "${VMAR_IMAGE_R2O_GRID:-core}" \
 --output "$RUN/optimization"
cat "$RUN/optimization/report.es.md"
echo "IMG-F4.2-R2-O evidence: $RUN/optimization"
