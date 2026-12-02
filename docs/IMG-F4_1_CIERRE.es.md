# IMG-F4.1 — Acta de cierre científico-técnico

**Investigador principal:** Dr. Rubén Alexander More Valencia  
**Fecha del registro:** 1 de diciembre de 2026  
**Biblioteca:** vMAR.Image C23 0.4.0  
**Estado:** CERRADO Y VALIDADO a partir del registro de ejecución de macOS aportado por el investigador.

## Evidencia efectivamente informada

| Control | Evidencia registrada | Estado |
|---|---|---|
| `vMAR.Prototypes` CTest en macOS | 10/10 | PASS |
| `vMAR.Image` CTest en macOS | 8/8 | PASS |
| Instalación CMake + consumidor externo | Instala, compila, enlaza y ejecuta | PASS |
| Auditoría R↔C23 IMG-F3 | 41 comparaciones, máximo absoluto `1.4e-13` | PASS |
| Regresión R↔C23 IMG-F2 con PNG originales | 102.322 comparaciones, máximo `8.13e-14` | PASS |
| Auditoría R↔C23 IMG-F4.1, fuentes R 16/128 | 582.890 comparaciones sobre 13 representaciones, máximo `1.02e-13` | PASS |
| Transporte / extracción / consumo de Prototypes | QA sintética y puertas de rechazo | PASS |

Este cierre certifica **correspondencia de representaciones originales R↔C23 y aptitud de integración**, no tasas de generalización ni rendimiento de reconocimiento de imágenes naturales. La validación de generalización externa forma parte de IMG-F4.2.

## Invariantes del cierre

1. Los esquemas 16×16, 32×32 y 128×128 son distintos y versionados.
2. IMG-F1/F2/F3 mantienen sus API y contratos previos.
3. `vMAR.Image` extrae y prepara rasgos; `vMAR.Prototypes` es propietario exclusivo de centroides, ajuste, calibración y políticas de decisión.
4. Los experimentos MLP R16 que correspondan serán consumidores de `vMAR.MLP`; no se incorpora un motor MLP paralelo.

**Nota sobre la evidencia:** El registro corresponde a la salida de consola comunicada por el investigador. No se adjunta en esta acta el binario ni una firma criptográfica independiente de la ejecución macOS. El candidato F4.2 conserva el script para repetir íntegramente estas comprobaciones.
