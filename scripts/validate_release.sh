#!/bin/sh
# Clean release gate, no real photo corpus or external learning engine required.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
B=${1:-"$ROOT/build-release"}; mkdir "$B"; B=$(CDPATH= cd -- "$B" && pwd)
JOBS=${VMAR_BUILD_JOBS:-4}; STAGE="$B/stage"
python3 "$ROOT/scripts/bootstrap_release_dependencies.py" "$B/deps"
cmake -S "$B/deps/vMAR.Prototypes" -B "$B/pt" -DCMAKE_INSTALL_PREFIX="$STAGE" -DBUILD_TESTING=ON
cmake --build "$B/pt" --parallel "$JOBS"
ctest --test-dir "$B/pt" --output-on-failure --timeout 180
cmake --install "$B/pt"
cmake -S "$B/deps/vMAR.ML" -B "$B/ml" -DCMAKE_INSTALL_PREFIX="$STAGE" -DBUILD_TESTING=ON -DVMAR_ML_BUILD_SHARED=ON
cmake --build "$B/ml" --parallel "$JOBS"
ctest --test-dir "$B/ml" --output-on-failure --timeout 180
cmake --install "$B/ml"
case "$(uname -s)" in Darwin) ML="$B/ml/libvmar_ml.dylib";; Linux) ML="$B/ml/libvmar_ml.so";; *) exit 2;; esac
cmake -S "$ROOT" -B "$B/image" -DCMAKE_PREFIX_PATH="$STAGE" -DBUILD_TESTING=ON -DVMAR_IMAGE_BUILD_SHARED=ON -DVMAR_IMAGE_ML_OBSERVER_LIBRARY="$ML"
cmake --build "$B/image" --parallel "$JOBS"
ctest --test-dir "$B/image" --output-on-failure --timeout 180
cmake --install "$B/image" --prefix "$STAGE"
cmake -S "$ROOT/examples/consumer" -B "$B/consumer" -DCMAKE_PREFIX_PATH="$STAGE"
cmake --build "$B/consumer" --parallel "$JOBS"
"$B/consumer/vmar_image_external_consumer"
"$B/consumer/vmar_image_persistence_consumer"
cmake -S "$ROOT/examples/public" -B "$B/public" -DCMAKE_PREFIX_PATH="$STAGE"
cmake --build "$B/public" --parallel "$JOBS"
python3 "$ROOT/examples/public/demo_synthetic.py" --build "$B" --ml-library "$ML"
printf '%s\n' "VMAR IMAGE 0.4.12 RELEASE PASS: $B"
