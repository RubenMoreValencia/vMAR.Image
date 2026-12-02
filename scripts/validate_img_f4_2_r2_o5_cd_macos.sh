#!/bin/sh
# O5 C/D: native regression + catalog construction/verification; never fit real models.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
VMAR_PROTOTYPES_ROOT=${VMAR_PROTOTYPES_ROOT:-"$(dirname "$ROOT")/vMAR.Prototypes"};export VMAR_PROTOTYPES_ROOT
: "${VMAR_IMAGE_O5_ARCHIVE_FULL:?Set full O5 archive directory}"
: "${VMAR_IMAGE_O5_ARCHIVE_SELECTIVE:?Set selective O5 archive directory}"
: "${VMAR_IMAGE_O5_DIRECT:?Set direct O4 optimization directory}"
# Validate inherited native APIs and R oracles (synthetic fixtures, not the real corpus).
VMAR_IMAGE_F42_ANNOTATIONS= VMAR_IMAGE_F42_PNG_ROOT= sh "$ROOT/scripts/validate_img_f4_2_macos.sh"
"$ROOT/build-consumer-imgf3/vmar_image_persistence_consumer"
mkdir -p "$ROOT/evidence-imgf42r2o5cd"
RUN=$(mktemp -d "$ROOT/evidence-imgf42r2o5cd/run-XXXXXX")
READER="$ROOT/build-image-imgf3/vmar_image_snapshot"
API="$ROOT/scripts/vmar_image_catalog.py"
"$ROOT/build-image-imgf3/emit_img_f4_2_r2_o3" > "$RUN/natural_fixture_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O3.R" "$RUN/natural_fixture_c.csv" > "$RUN/new_R_oracle.log";cat "$RUN/new_R_oracle.log"
"$ROOT/build-image-imgf3/test_img_exploration" --emit > "$RUN/weights_c.csv"
Rscript "$ROOT/reference/run_in_RStudio_IMG_F4_2_R2_O4.R" "$RUN/weights_c.csv" > "$RUN/weights_R_oracle.log";cat "$RUN/weights_R_oracle.log"
python3 "$API" --reader "$READER" build --output "$RUN/catalog" --source "$VMAR_IMAGE_O5_ARCHIVE_FULL" --source "$VMAR_IMAGE_O5_ARCHIVE_SELECTIVE" --source "$VMAR_IMAGE_O5_DIRECT" > "$RUN/build.json"
cat "$RUN/build.json"
python3 "$API" --reader "$READER" verify --catalog "$RUN/catalog" --native > "$RUN/verify.json";cat "$RUN/verify.json"
python3 "$ROOT/scripts/demo_o5_catalog.py" --reader "$READER" --catalog "$RUN/catalog" --output "$RUN/demo" ${VMAR_IMAGE_O5_DEMO_SKIP_PNG:+--skip-png}
printf '%s\n' "IMG-F4.2-R2-O.5 C/D CATALOG PASS: $RUN"
