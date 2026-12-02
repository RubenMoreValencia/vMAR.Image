# Pinned independent ecosystem dependencies

The archives in this directory are complete unchanged source snapshots of the two independent MIT-licensed libraries delivered with the O.5-F56 candidate. `lock.json` identifies their exact SHA-256 and file count. They are included only to reproduce the validated Image build independently of the availability of matching upstream tags. No data or trained model files are required. Each archive carries its own LICENSE; see the upstream repositories listed in the root README. Do not edit these snapshots in Image. Future synchronization should replace them only through a verified dependency release.

`python3 scripts/bootstrap_release_dependencies.py NEW_DIRECTORY` verifies and extracts them. The core CMake build still uses `find_package(vmar_prototypes 0.3.5 CONFIG REQUIRED)`; ML is an optional observer dependency, not a mandatory Image link dependency.
