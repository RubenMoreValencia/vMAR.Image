# vMAR.Image 0.5.0-rc.1 · Candidato integrado

La actualización integra políticas de frontera en C y consumidores Python/R.
ADTR es opcional mediante VMAR_IMAGE_WITH_ADTR=ON. Se mantienen los formatos
VMARIM01 y VMARIE01. Consulte docs/INTEGRACION_FRONTERA_0_5.es.md.

Ejecute REQUIRE_R=1 CC=clang sh scripts/validate_boundary_release.sh en macOS
antes de publicar. La política B09 permanece experimental. El resultado
sintético E1 no valida generalización con imágenes reales.

## Historial

# vMAR.Image 0.4.12 — O.5 stable functional release

## Highlights

- C23 multiresolution image representations (16×16, 32×32, 128×128), PNG transport, train-only scaling, Natural64/RGB112 and configurable family weights.
- Native vMAR.Prototypes 0.3.5 learning, calibration and revision-bound reviewed updates.
- Static visual snapshots and incremental checkpoints, catalog/query/select/export, geometric explanation and discriminative separation.
- vMAR.ML 0.1.0 norm-based observation of confirmed revisions, finite caller-directed diagnostics and intervention, immutable geometric policy variants and explicit paired trajectory comparisons.
- Bilingual documentation, public API inventory, independent source dependency snapshots, clean build/CTest/installed consumers and GitHub Actions workflow.

## Validation and scope

The final investigator macOS run restored 3 real alternative policies and reproduced 66 fresh PNG decisions. The independent R oracle checked 264 records, 12 states and 96 aggregates (max error 1.11e-16). The tested development results are not independent R3 confirmation. No external learning framework or automatic model promotion is required.

## Installation

`CC=clang sh scripts/validate_release.sh` from the source root. It verifies the exact dependency source archives, builds and tests the three engines, installs them and runs a small synthetic workflow. See README.md / README.es.md.

The source release contains no real photos or learned research artifacts. MIT license. Cite using CITATION.cff.
