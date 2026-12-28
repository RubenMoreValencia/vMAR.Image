# vMAR.Image

> **0.5.0-rc.1 · Integration candidate**. C boundary API, optional ADTR,
> Python adapter and R oracle. See [integration guide](docs/INTEGRACION_FRONTERA_0_5.es.md).
> Run `REQUIRE_R=1 CC=clang sh scripts/validate_boundary_release.sh` from the root.

**Base 0.4.12 — historical O.5 release.**  
Author: Dr. Rubén Alexander More Valencia · Scientific origin: DSNeuralRNAS (System Dynamics, Neural Regressors and Simple Architectures).

[Español](README.es.md) · [Public API inventory](docs/IMG-F4_2_R2_O5_API.es.md) · [Release closure](docs/O5_RELEASE_CLOSURE.md) · [MIT license](LICENSE)

vMAR.Image is a C23 visual-domain library for learning, calibrated recognition, novelty handling, interpretation, persistent knowledge and reviewed incremental evolution. It orchestrates the ecosystem's own mathematical engines rather than reimplementing them. It supports 16×16, 32×32 and 128×128 RGB images, resolution-specific legacy descriptors and natural64/RGB112 descriptors, train-only MinMax and configurable family weights.

| Engine | Validated version | Role |
|---|---|---|
| vMAR.Image | 0.4.12 | Image representation, normalization, visual decisions, interpretation, persistence and functional orchestration |
| [vMAR.Prototypes](https://github.com/RubenMoreValencia/vMAR.Prototypes) | 0.3.5 | Centroid fitting, scoring, calibration, revision-bound incremental learning and checkpoints; required |
| [vMAR.ML](https://github.com/RubenMoreValencia/vMAR.ML) | 0.1.0 | Native norm-based observation of confirmed revisions; optional for Image core, required for observation demos |

Zlib is a PNG transport dependency, not a learning engine. Python (3.10+) coordinates functional requests using the standard library; R provides independent scientific oracles, not runtime inference. vMAR.MLP is a separate engine, not required here. No third-party learning framework is used.

## Quick start: reproducible source build

Prerequisites: macOS or Linux, a C23-capable compiler (AppleClang 17 or Clang 17 tested), CMake >= 3.21, Python >= 3.10, zlib development headers. On macOS install Xcode Command Line Tools and CMake; on Linux install clang, cmake, python3 and zlib development headers. Run from the source root:

```sh
CC=clang sh scripts/validate_release.sh
```

The script creates a new `build-release/`, verifies the exact source archives in `dependencies/lock.json`, installs Prototypes and ML, builds Image with all tests, installs the public headers/CLI and runs external C23 and Python consumers on generated synthetic PNGs. It never downloads a dataset or accesses an earlier research directory. A second run must use a new destination, e.g. `CC=clang sh scripts/validate_release.sh build-release-2`.

The included compressed dependency snapshots are independent original projects, with their licenses and exact candidate sources retained. See [ecosystem compatibility](docs/ECOSYSTEM_COMPATIBILITY.md). They are not additional implementations in Image. This makes the Image release buildable while upstream tags are synchronized. Advanced consumers may use separately installed compatible engines; the validated versions above are recommended.

## Use existing knowledge (no refit)

```sh
STAGE="$PWD/build-release/stage"
"$STAGE/bin/vmar_image_snapshot" inspect modelo.vmar
"$STAGE/bin/vmar_image_snapshot" decide modelo.vmar imagen.png
"$STAGE/bin/vmar_image_snapshot" explain modelo.vmar imagen.png
"$STAGE/bin/vmar_image_checkpoint" inspect estado.vmei
```

The PNG must match the model's stored resolution and accepted transport contract. `.vmar` is an immutable static visual model (VMARIM01, nested VMARPT01); `.vmei` is an incremental checkpoint (VMARIE01). A model-only snapshot supports candidate interpretation but not calibrated decision. Alternative policies can be saved explicitly with `save-lambda`; this does not create a new learning revision.

## Public consumers

- `examples/public/recognize_and_observe.c`: load an autonomous snapshot, transform a PNG, explain its response and compare every native Prototypes distance to `vmar_ml_norm2` via installed C23 headers and archives. After quick start: `build-release/public/recognize_and_observe build-release/demo-synthetic/export.vmar build-release/demo-synthetic/red_11_32.png`.
- `examples/public/use_policy_library.py`: verify/query a policy library, explicitly retrieve/export an ID, optionally infer on a PNG. See [consumer guide](examples/public/README.md).
- `examples/public/demo_synthetic.py`: finite end-to-end example of catalog, reviewed continuation, native observation, bounded intervention, explicit policy persistence and paired trajectory comparison. The quick start runs it automatically; generated models and evidence stay in the build directory.
- `examples/consumer_persistence.c` and `examples/consumer/`: public C23 persistence/checkpoint contracts and external CMake consumer.

## Scope and evidence

O.5 is functionally closed in the tested development scenario: 540 catalog records / 510 unique binary objects, 18 real incremental checkpoints, 282 native ML norms, 3 persistent alternative policies and 66 fresh real-PNG decisions from recovered alternatives. The last macOS R trajectory oracle checked 264 records, 12 states and 96 aggregates (maximum error 1.11e-16). No universal superiority, R3 confirmation or clinical use is claimed. These are repeated development observations, not independent samples. See the release closure for evidence scope and historical specifications in `docs/`.

Learning, calibration, policy, and provenance remain distinct. Consumers choose their data, objectives, constraints, explicit interventions and finite budgets. No automatic promotion, infinite exploration or automatic new-class learning is performed. A new experiment does not require a new library function.
