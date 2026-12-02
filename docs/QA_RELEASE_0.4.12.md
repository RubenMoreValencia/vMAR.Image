# Public release QA — vMAR.Image 0.4.12

Date: 2026-12-02. Clean Linux Clang 17 / CMake 3.31.6 build from this release source, verifying both independent dependency archives before configuration. No original research photographs required. No R execution on this host.

| Gate | Result |
|---|---|
| Prototypes CTest | 12/12 PASS |
| ML CTest | 11/11 PASS |
| Image CTest | 23/23 PASS |
| Installed external persistence consumer | PASS |
| Installed C23 Image + Prototypes + ML consumer | PASS |
| Python policy-library consumer | PASS |
| Finite synthetic workflow | PASS |

The numerical C source and public header files (21) match the accepted Image candidate byte for byte. All 74 Prototypes and 144 ML files in the dependency archives match the accepted candidate byte for byte. Release metadata, examples, CI and packaging are consolidated separately. macOS F56 acceptance and its independent R result are recorded in `O5_RELEASE_CLOSURE.md`; the new public CI workflow has not yet run remotely.

## Synthetic consumer workflow

Three confirmed checkpoints in one 32×32 trajectory; 27 fresh incremental decisions. Two explicitly requested alternatives at revision 1; one explicitly persisted, nine fresh decisions from the saved alternative; two operational trajectories compared. The deliberately chosen alternative need not be optimal. Synthetic examples are not real-world performance evidence.

```text
100% tests passed, 0 tests failed out of 12
100% tests passed, 0 tests failed out of 11
100% tests passed, 0 tests failed out of 23
O5E CONTINUITY PASS: {"revisions": 3, "native_recovered": 3, "base_catalog_verified": true, "exact_fresh_decisions": 27, "max_abs_refit": 4.440892098500626e-16, "max_abs_recurrence": 0.0, "final_origins_excluded": 1}
class=10 distance=0.39205286062322681 ml_norm=0.39205286062322681 score=0.99999964537014641
class=20 distance=8.1890014364245989 ml_norm=8.1890014364246024 score=1.6891038883489849e-07
class=30 distance=8.1415669609462658 ml_norm=8.141566960946264 score=1.8571946485206309e-07
decision=3 reason=5 score=0.99999964537014641 margin=0.9999994596506816 radius=0.34897298254478243
Image + Prototypes + ML consumer PASS
PUBLIC SYNTHETIC CONSUMERS PASS: <build-release>/demo-synthetic
VMAR IMAGE 0.4.12 RELEASE PASS: <build-release>
```

Persisted-policy verification:

```json
{
  "alternatives": 1,
  "native_reloaded": 1,
  "source_link_verified": true,
  "fresh_png_cases": 9,
  "comparisons": 1,
  "trajectories": 2,
  "comparison_sha256": "b2eed58ca531283ca615e73739545b86f463f590487c077d235a5a21af774d7f",
  "library_sha256": "649ccb2f26037c7576cea52a066473e500f175a12c8be597513e7b36ce41e6d6"
}
```
