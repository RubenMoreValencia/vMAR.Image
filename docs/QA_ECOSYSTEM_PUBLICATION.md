# QA — integración de los repositorios independientes

2026-12-02, Linux/Clang 17/CMake 3.31.6.

- Instalaciones independientes de Prototypes 0.3.5 y ML C23 0.1.0 en prefijo común, compilación Image 0.4.12 mediante CMake.
- CTest Prototypes 12/12, ML 11/11, Image 23/23. ML Python dev2 8/8 sobre la biblioteca instalada.
- Consumidor externo Image → Prototypes, persistencia, interpretación, checkpoints, políticas y consumidor integrado Image + Prototypes + ML PASS.
- PUBLIC SYNTHETIC CONSUMERS PASS; VMAR ECOSYSTEM STANDALONE INTEGRATION PASS.
- Los 21 archivos nativos/encabezados Image y los dos ZIP fijados de `dependencies/` conservan su identidad.

No se requirieron fotografías reales. No se reejecutaron oráculos R ni GitHub Actions. El nuevo conjunto de carpetas se valida con el script del directorio padre; el procedimiento público propio de Image conserva sus dependencias fijadas.
