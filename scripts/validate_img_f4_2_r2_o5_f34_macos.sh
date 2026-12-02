#!/bin/sh
# O5-F34 bounded exploration. No training, no promotion.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
PT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"}
ML=${VMAR_ML_ROOT:-"$(dirname "$ROOT")/vMAR.ML"}
: "${VMAR_IMAGE_O5E_EVIDENCE:?Set O5-E continuity directory}"
: "${VMAR_IMAGE_O5_CATALOG:?Set validated parent C/D catalog}"
: "${VMAR_IMAGE_O5F12_EVIDENCE:?Set validated F12 observation directory}"
: "${VMAR_IMAGE_F42_R2_PNG_ROOT:?Set development PNG root}"
REQUEST=${VMAR_IMAGE_O5F34_REQUEST:-"$ROOT/examples/o5f34_request.json"}
command -v Rscript >/dev/null 2>&1 || { echo 'Rscript required for independent oracle' >&2;exit 2; }
BUILD="$ROOT/build-o5f34"; mkdir -p "$BUILD" "$ROOT/evidence-imgf42r2o5f34"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2o5f34/run-XXXXXX")
JOBS=${VMAR_BUILD_JOBS:-4}
cmake -S "$PT" -B "$BUILD/pt" -DCMAKE_INSTALL_PREFIX="$BUILD/stage" -DBUILD_TESTING=ON
cmake --build "$BUILD/pt" --parallel "$JOBS"
ctest --test-dir "$BUILD/pt" --output-on-failure --timeout 120
cmake --install "$BUILD/pt"
cmake -S "$ML" -B "$BUILD/ml" -DVMAR_ML_BUILD_SHARED=ON -DBUILD_TESTING=ON
cmake --build "$BUILD/ml" --parallel "$JOBS"
ctest --test-dir "$BUILD/ml" --output-on-failure --timeout 120
case "$(uname -s)" in Darwin) NATIVE="$BUILD/ml/libvmar_ml.dylib";; Linux) NATIVE="$BUILD/ml/libvmar_ml.so";; *) echo 'Unsupported host' >&2;exit 2;; esac
cmake -S "$ROOT" -B "$BUILD/image" -DCMAKE_PREFIX_PATH="$BUILD/stage" -DBUILD_TESTING=ON -DVMAR_IMAGE_BUILD_SHARED=ON -DVMAR_IMAGE_ML_OBSERVER_LIBRARY="$NATIVE"
cmake --build "$BUILD/image" --parallel "$JOBS"
ctest --test-dir "$BUILD/image" --output-on-failure --timeout 120
cmake --install "$BUILD/image" --prefix "$BUILD/stage"
python3 "$ROOT/scripts/vmar_image_intervention.py" --evidence "$VMAR_IMAGE_O5E_EVIDENCE" --observation "$VMAR_IMAGE_O5F12_EVIDENCE" --parent-catalog "$VMAR_IMAGE_O5_CATALOG" --reader "$BUILD/image/vmar_image_snapshot" --checkpoint-reader "$BUILD/image/vmar_image_checkpoint" --request "$REQUEST" --png-root "$VMAR_IMAGE_F42_R2_PNG_ROOT" --output "$RUN/intervention"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O5_F34.R" "$RUN/intervention" > "$RUN/intervention_R_oracle.log"
cat "$RUN/intervention_R_oracle.log"
printf '%s\n' "IMG-F4.2-R2-O.5 F34 EXPLORATION PASS: $RUN"
