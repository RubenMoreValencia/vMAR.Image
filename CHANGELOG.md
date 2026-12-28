# Changelog

## 0.5.0-rc.1 — frontera integrada (candidato)

- API C de evidencia, políticas, selección, riesgo y memoria temporal.
- Adaptador opcional ADTR, flujo visual y puente de modelo con radio asociado.
- Consumidores Python y R, pruebas de puerta lambda y actualización revisada.
- Formatos persistentes existentes conservados. Validación científica externa pendiente.


## 0.4.12 — O.5 stable functional release (2026-12-02)

- Persist explicit geometric policy variants in the existing VMARIM01 format; compare consumer-defined paired operational trajectories.
- F56 validated on macOS: 3 restored policies, 66 fresh real PNG decisions; independent R oracle: 264 cases, 12 states, 96 aggregates.
- Consolidate bilingual public documentation, citation metadata, pinned independent dependency source snapshots, clean build gate and C23/Python consumers. No change to the validated numerical source or persistent format.
- R3 remains independent and reserved.

## 0.4.11 — IMG-F4.2-R2-O.5-F.3/F.4 candidate

- Caller-bounded diagnostics, explicit lambda alternatives, optional feasible-interval midpoint, constraints and lexicographic objectives.
- Native immutable `vmar_image_model_decide_lambda` and CLI `decide-lambda`; independent evidence replay and R oracle.
- F12 closure; no automatic promotion, recursive exploration, new fitting or changes to Prototypes/ML.

## 0.4.10 — IMG-F4.2-R2-O.5-F.1/F.2 candidate

- Close O5-E on real macOS/R and recovered checkpoint evidence.
- Install read-only confirmed-revision observation module using native vMAR.ML norm2; signed metrics, class/family drift, thresholds, radii, paired boundary slack, discriminative separation; auditable norm inputs.
- Optional CTest integration with actual ML shared library, independent R oracle, Mac/Linux wrapper; no invented optimizer attempts, no policy intervention, no R3.
- Prototypes and ML source unchanged. Existing static/checkpoint formats unchanged.

## 0.4.9 — O.5-E

- Persistent incremental checkpoint VMARIE01, revision-bound recalibration, lineage and discriminative explanation.

## 0.4.8 — O.5-C/D

- Knowledge catalog, explicit selection, retrieval and per-family geometry.

## 0.4.7 / HF1 — O.5-A/B

- Static mathematical and visual snapshots; exact replay, Darwin portability fix.

## 0.4.6 — IMG-F4.2-R2-O.4 candidate

- Public natural feature family weighting, ablations, canonical schemas, and configurable reference policy adapters.
- Installable native experiment CLI and importable Python robust exploration, paired comparison, adaptive proposals, and Pareto reporting.
- Optional vMAR.ML native objective-displacement observer. No meta-control or R3 evaluation.
- Preserve Prototypes 0.3.3 and historical feature contracts.

## 0.4.5 — IMG-F4.2-R2-O.3 candidate

- Add mask-free natural64 and natural_rgb112 descriptors with versioned per-resolution schemas.
- Add independent Python and R mathematical references.
- Add fixed paired grouped development stability protocol; final partitions excluded.
- Preserve all legacy representations and Prototypes 0.3.3.


## 0.4.4 — R2-O.2 candidate

- Adaptive development-only Pareto search with historical replay, bounded rounds, relative normalized family weights and paired sensitivity reports. Prototypes 0.3.3 unchanged. New descriptors and independent validation pending.


## 0.4.3 — R2-O candidate

- Exploratory R2-O consumer, family weighting, feature degeneracy diagnostics and development-only Pareto search. Requires candidate Prototypes 0.3.3 for CMake.


## 0.4.2 — IMG-F4.2-R2 experiment candidate — 2026-12-01

- Registered frozen real-photo R1 results in `docs/IMG-F4_2_R1_REGISTRO.es.md`: 135 original Caltech photographs, 405 resolution-derived PNG, manifest SHA-256, known coverage, novelty acceptance and selective accuracy per side; R1 is not reused for tuning.
- Added protocol extension to `scripts/prepare_img_f4_2_manifest.py` (`--protocol r2`) with **six partitions**, independent calibration, known development, first-class novelty development, final known and a **different final novelty class**; original `--protocol f42` defaults and all prior validation remain unchanged.
- Added C23 R2 experiment consumer (`img_f4_2_r2_experiment`) for `color`, `spatial` and `mixed` original-R representation families in 16/32/128, configurable predeclared PT-F2 quantiles, per-sample score/margin/distance/radius and per-known-class decision counts. **All learning/calibration/decisions still owned by `vMAR.Prototypes`**.
- Added preregistered six-policy search, development-only harmonic decision-quality criterion and **selection.lock.json emitted before final-test images are read**; separate frozen final category, per-candidate logs, schema/manifest/binary hashes, elapsed execution time and Markdown/JSON reports.
- Added R1/R2 original-photo SHA-256 non-overlap gate plus separate Caltech-101-R2 corpus kit. The kit requires the prior R1 `selection.json`, preserves R1 input/output untouched and only performs offline image transport/resizing with Pillow.
- Local QA: strict C23 build and IMG-F1–IMG-F4.2 regressions PASS; R2 synthetic 20-origin/60-PNG controls, two novelty classes, dev-test isolation, three representations × six policies × three sizes and final freeze PASS. Separate R2 kit 20-origin/60-PNG QA plus R1 overlap gate PASS. **Real R2 Mac/Caltech evaluation remains pending**.

## 0.4.1 — IMG-F4.2 auditable real-image experiment candidate — 2026-12-01

- **Closes IMG-F4.1** on investigator's macOS evidence: original R16/R128 ↔ C23 `582,890` checked values, maximum absolute error `1.02e-13`; CMake installation, consumer and all regressions PASS. See `docs/IMG-F4_1_CIERRE.es.md`.
- Adds investigator-supplied PNG real dataset protocol with human-reviewed class annotation, capture/origin grouping, four holdout splits, SHA-256 duplicate gate, independent training-group minima and explicit unseen labels.
- Adds external manifest preauditor `scripts/prepare_img_f4_2_manifest.py` and C23 `img_f4_2_real_experiment` consuming only `vMAR.Prototypes` for fit/calibration/decisions. Trains separate models/schemas for 16, 32 and 128; reports coverage, selective accuracy, novelty rejection, cautious decisions and sample-level outcomes.
- Adds macOS validation script, CTest integration and 33 synthetic PNG / 12 negative-gate QA. Synthetic controls are **not** external generalization evidence.
- Audit finds current uploaded R project assets insufficient for an independently grouped real-world benchmark. **Scientific closure of IMG-F4.2 is pending original image corpus, labels, independent subjects/origins and macOS/R validation.** No external learning engines introduced.

## 0.4.0 — IMG-F4.1 multiresolution candidate — 2026-12-01

- Formal closure of IMG-F3 documented in `docs/IMG-F3_CIERRE.es.md`: independent original-R/C23 41 checks PASS (max `1.4e-13`) and IMG-F2 real-PNG 102,322 regression checks PASS (max `8.13e-14`), both on macOS/AppleClang.
- Resolution-specific feature contracts and immutable schema IDs for historical R Img1616 (5 representations), frozen Img3232 (5), and historical R Img128128 (8). This is not a reinterpretation of different spatial feature definitions as one formula.
- C23 multiresolution PNG decoder preserves the original frozen IMG-F2 32×32 implementation and adds 16×16/128×128 transport with CRC and zlib integrity checks.
- C23 local F4 contract 51,292 assertions PASS; deterministic 20-image fixture 499,200 channel checks PASS and two `vMAR.Prototypes` consumers PASS on reserved synthetic examples.
- Independent original-R feature audit prepared for 582,890 R/C23 comparisons (13 representations); macOS/R execution is **pending**. `vMAR.MLP` remains the designated future motor for R16 MLP experiments.

## 0.3.0 — IMG-F3 candidate — 2026-12-01

- **QA corpus correction (same scientific API version):** First AppleClang/macOS report passed both CTest suites (10/10 Prototypes, 6/6 Image) and external consumer, but F3 original-R decision oracle failed on uniform-gray SD noise amplified by train-only MinMax. Replaced only the synthetic F3 PNGs with deterministic textured/chromatic RGB, added the `>=1e-4` training-feature-spread gate, and a separate content SHA-256 of all PNGs. Updated expected deterministic fixture decisions and QA evidence. C23 and sanitizer-local regressions pass; **re-run of the corrected R/C23 oracle remains necessary**. No engine logic, scientific threshold, or parity tolerance was modified.

- Calibrated image decisions and revisioned known-class promotions exclusively through the existing `vMAR.Prototypes` PT-F2/PT-F3 API.
- C23 visual outcome reports (coverage, novelty rejection and selective accuracy), deterministic per-sample ledger keys, and explicit reviewed-group provenance exclusion gate.
- Synthetic 32×32 PNG scenario with train/cal/test/unknown partitioning, calibrated accept/cautious/reject, incremental event audit, revision-1 recalibration and revision-2 stale-policy rejection.
- F3 domain contract 33 assertions; automated negative/leakage checks; local ASan/UBSan passes; IMG-F1 and IMG-F2 regressions preserved.
- Independent original-R visual plus R PT-F2 contract oracle prepared: 41 cross-language decision/calibration checks. Requires Mac/R validation before closing IMG-F3.
- IMG-F2 original-R real PNG oracle confirmed PASS by investigator: 102,322 comparisons, max absolute error 8.13e-14.

## 0.2.0 — IMG-F2 C23 implementation candidate — 2026-12-01

- Strict PNG32 reader with 8-bit RGB/gray/palette/alpha, white compositing and integrity checks using only system zlib.
- CSV manifest including sample ID, origin group and split/class provenance with leakage safeguards.
- Immutable training-only feature MinMax; v1 serialization, schema/dimension checks and deterministic scaler fingerprint model-schema IDs.
- Held-out image experiment using the public `vMAR.Prototypes` fit/predict calls, plus accuracy, macro-F1 and confusion matrix.
- Five synthetic representation end-to-end passes; negative provenance/error tests; six real source PNG decoded.
- Original-R independent real PNG/MinMax oracle available for macOS verification; not yet executed on the investigator's Mac.
- Preserves original IMG-F1 C23 tests; the investigator previously reported IMG-F1 R–C23 parity PASS.

## 0.1.0 — IMG-F1 candidate — 2026-12-01

- Initial C23, domain-separated `vMAR.Image` source package.
- Full Img3232 representation family and public versioned feature schemas.
- CMake consumer dependency on installed `vMAR.Prototypes` 0.3.2.
- C23 tests, ecosystem integration example and independent R comparison scripts.
- Pending gates: RStudio oracle and CMake installation/consumer on macOS.
