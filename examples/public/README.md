# Public consumers / Consumidores públicos

Run the complete clean gate from the project root: `CC=clang sh scripts/validate_release.sh`. It creates `build-release/demo-synthetic/` with generated training, calibration, development and novelty PNGs, the catalog, checkpoints, observation, bounded intervention and policy library. The example explicitly persists one of two evaluated policies, not necessarily an optimum. All output is synthetic educational evidence.

## C23: Image + Prototypes + ML

```sh
B="$PWD/build-release"
"$B/public/recognize_and_observe" "$B/demo-synthetic/export.vmar" "$B/demo-synthetic/red_11_32.png"
```

`recognize_and_observe.c` uses only installed public headers; it loads the model, extracts the exact stored feature space, calls native explanation and computes each centroid distance via ML's norm utility. No training or model mutation occurs. For a model of your own, pass its `.vmar` path and a compatible PNG. With a separate installed stage, configure `cmake -S examples/public -B consumer-public -DCMAKE_PREFIX_PATH=/path/to/stage`; build and run the executable. ML's exported archive is located explicitly because this validated ML release exports targets without a package config.

## Python: knowledge library

```sh
python3 examples/public/use_policy_library.py --stage "$B/stage" \
  --library "$B/demo-synthetic/policy_library" --id demo_policy \
  --export "$B/demo-synthetic/another_export.vmar" \
  --png "$B/demo-synthetic/red_11_32.png"
```

The destination must not exist. Omit `--id`, `--export` and `--png` for read-only listing and verification. The module uses the installed Python management API plus the native reader. It does not implement classification itself.

## End-to-end workflow / Flujo integral

Read `demo_synthetic.py` for manifest generation, fitting through the native experiment CLI, catalog creation, continuation with fixed representation, ML observation, explicit two-value exploration, persistence and paired trajectory evaluation. Change parameters in a new consumer, not the core library. Generated outputs and research data must not be committed. Real O.5 evidence is described in the closure document and remains with the investigator. No R3 validation is implied.
