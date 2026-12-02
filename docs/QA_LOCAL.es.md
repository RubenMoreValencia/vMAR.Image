# IMG-F1 — Evidencia de comprobación local

**Fecha:** 1 de diciembre de 2026. **Sistema de prueba:** Linux con GCC 14.2.0. Esta acta documenta el prototipo IMG-F1, no un cierre final de correspondencia R↔C23.

## Pruebas realizadas

- GCC C23 con `-Wall -Wextra -Wpedantic -Werror`: compilación PASS.
- `make check` enlazando la fuente de `vMAR.Prototypes`: contrato de características PASS, 9463 comprobaciones; ejemplo integrado `vMAR.Image -> vMAR.Prototypes` PASS, clase 10 y score normalizado 0.92620619708351848.
- Comparación numérica independiente del vector cromático de un gradiente 32×32 contra NumPy: PASS, diferencia absoluta máxima `1.83e-15`.
- Compilación con AddressSanitizer/UndefinedBehaviorSanitizer: ambas pruebas PASS con comprobación de fugas desactivada por limitación del entorno de ejecución supervisado. Esto no constituye evidencia de ausencia de fugas.
- La biblioteca general `vMAR.Prototypes` fue verificada previamente por separado: 161 aserciones C23 y 2 ejemplos generales PASS; el paquete IMG-F1 no altera sus ocho archivos matemáticos.

## Pendiente de cierre

- Compilación CMake/CTest e instalación/consumidor externo en macOS (la máquina de comprobación local carece de `cmake`).
- Ejecución independiente de los seis fixtures de representación mediante la biblioteca `Img3232.DSNeuralRNAS` en RStudio y comparación automática de los cinco CSV por `reference/compare_img_f1.py`.
- Prueba con imágenes reales de Img3232 y normalización reproducida desde el entrenamiento. No es parte de la puerta matemática mínima IMG-F1.

**Resultado de etapa:** candidato implementado y verificado en GCC. **No declarar IMG-F1 totalmente cerrado hasta completar las dos primeras comprobaciones pendientes.**
