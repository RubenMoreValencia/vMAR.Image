#!/usr/bin/env sh
# Clean build of the integrated candidate. No git commit or push.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
B=${1:-"$ROOT/build-boundary"}
for tool in cmake ctest python3 "${CC:-cc}"; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Falta $tool" >&2; exit 1; }
done
if [ "${REQUIRE_R:-0}" = 1 ]; then
  command -v Rscript >/dev/null 2>&1 || { echo "Falta Rscript en PATH" >&2; exit 1; }
fi
mkdir "$B"
B=$(CDPATH= cd -- "$B" && pwd)
STAGE="$B/stage"
JOBS=${VMAR_BUILD_JOBS:-4}
if [ "$(uname -s)" = Darwin ]; then
  export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-$(sw_vers -productVersion | cut -d. -f1,2)}"
fi
python3 "$ROOT/scripts/bootstrap_release_dependencies.py" "$B/deps"
build_dep() {
  name=$1
  shift
  cmake -S "$B/deps/$name" -B "$B/$name" -DCMAKE_INSTALL_PREFIX="$STAGE" \
    -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_TESTING=ON "$@"
  cmake --build "$B/$name" --parallel "$JOBS"
  if [ "$name" = vMAR.ADTR ] && [ ! -f "$B/deps/vMAR.ADTR/evidencia/F9_Final/extended/linux-final/equdif_rl.adtrar" ]; then
    echo "ADTR F10: se excluyen dos pruebas upstream sin artefactos de evidencia incluidos."
    ctest --test-dir "$B/$name" --output-on-failure --timeout 180 -E '^adtr_f10_consumer_'
  else
    ctest --test-dir "$B/$name" --output-on-failure --timeout 180
  fi
  cmake --install "$B/$name"
}
build_dep vMAR.Prototypes
build_dep vMAR.ML -DVMAR_ML_BUILD_SHARED=ON
# GCC 14 warns about indentation in the unchanged upstream ADTR snapshot.
ADTR_FLAGS=""
if "${CC:-cc}" --version | head -1 | grep -Eiq 'gcc|Debian|Ubuntu|Free Software Foundation'; then
  ADTR_FLAGS="-Wno-error=misleading-indentation"
fi
build_dep vMAR.ADTR "-DCMAKE_C_FLAGS=$ADTR_FLAGS"
case "$(uname -s)" in
  Darwin) ML="$B/vMAR.ML/libvmar_ml.dylib";;
  Linux) ML="$B/vMAR.ML/libvmar_ml.so";;
  *) echo "Plataforma no validada" >&2; exit 1;;
esac
cmake -S "$ROOT" -B "$B/image" -DCMAKE_PREFIX_PATH="$STAGE" \
  -DCMAKE_INSTALL_PREFIX="$STAGE" -DBUILD_TESTING=ON \
  -DVMAR_IMAGE_BUILD_SHARED=ON -DVMAR_IMAGE_WITH_ADTR=ON \
  -DVMAR_IMAGE_ML_OBSERVER_LIBRARY="$ML"
cmake --build "$B/image" --parallel "$JOBS"
ctest --test-dir "$B/image" --output-on-failure --timeout 180
cmake --install "$B/image"
cmake -S "$ROOT/examples/consumer" -B "$B/consumer" -DCMAKE_PREFIX_PATH="$STAGE"
cmake --build "$B/consumer" --parallel "$JOBS"
"$B/consumer/vmar_image_external_consumer"
"$B/consumer/vmar_image_persistence_consumer"
cmake -S "$ROOT/examples/boundary_consumer" -B "$B/boundary_consumer" -DCMAKE_PREFIX_PATH="$STAGE"
cmake --build "$B/boundary_consumer" --parallel "$JOBS"
"$B/boundary_consumer/boundary_consumer"
if command -v Rscript >/dev/null 2>&1; then
  echo "C/Python/R: verifique img_boundary_r_oracle en CTest."
else
  echo "R pendiente. Ejecute con REQUIRE_R=1 y Rscript en PATH para el cierre completo."
fi
printf 'Candidato compilado e instalado en %s\n' "$STAGE"
