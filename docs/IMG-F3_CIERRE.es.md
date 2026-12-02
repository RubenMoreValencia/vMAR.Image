# Acta técnica y científica de cierre — IMG-F3

**Ecosistema:** DSNeuralRNAS / vMAR · **Biblioteca:** `vMAR.Image` · **Versión del hito:** 0.3.0  
**Investigador:** Dr. Rubén Alexander More Valencia · **Fecha de validación:** 1 de diciembre de 2026  
**Resolución:** **IMG-F3 CERRADO Y VALIDADO** para el alcance experimental y funcional definido.

## Trazabilidad de la evidencia macOS/CLion

Fuente: segundo registro independiente de ejecución aportado por el investigador, `Markdown pegado(20261201-141948).md`.

| Control de cierre | Evidencia recibida | Dictamen |
|---|---|---|
| AppleClang y `vMAR.Prototypes` | CTest 10/10 | PASS |
| AppleClang y `vMAR.Image` | CTest 6/6 | PASS |
| Instalación CMake y consumidor externo | `vmar_image_external_consumer` con predicción válida | PASS |
| Condicionamiento del corpus F3 | 22 columnas, amplitud mínima `0.0024681905581508401` | PASS |
| Oráculo matemático R↔C23 F3 | **41 comparaciones**, máximo absoluto `1.4e-13` | PASS |
| Regresión F2 sobre seis PNG originales | **102.322 comparaciones**, máximo absoluto `8.13e-14` | PASS |
| Decisión visual | 1 aceptación, 1 aceptación cautelosa, 2 rechazos de novedad | PASS del control |
| Grupos de origen, IDs y antigüedad de calibración | Cuatro anomalías bloqueadas; dos puertas antifuga; revisión 2 rechaza política 1 | PASS |

La tolerancia preestablecida del oráculo F3 fue `2e-10`; no se modificó para alcanzar el resultado. El corpus de control tiene contenido reproducible con huella SHA-256 de PNG:

```text
d514a9a89799e20c21c42855ee470a5ff743e6930fe447e7018d41051612de9c
```

## Capacidades que se declaran verificadas

Se cierran PNG 32×32, cinco representaciones visuales, MinMax aprendido en `train`, calibración separada en `cal`, decisión `ACCEPT`/`CAUTIOUS_ACCEPT`/`REJECT`, detección operativa de casos rechazados, actualización incremental revisada de clases conocidas, recalibración por revisión y bloqueo de decisiones con política obsoleta. Todas las operaciones matemáticas de aprendizaje se delegan exclusivamente en la API C23 de **`vMAR.Prototypes`**.

## Alcance y límites

Los porcentajes perfectos del pequeño corpus sintético constituyen controles de integración, no medidas de generalización. Una predicción rechazada puede deberse a novedad, ambigüedad o desplazamiento de datos; no crea una clase automáticamente. La incorporación de clases nuevas y la validación con conjuntos reales son experimentos posteriores. El hito IMG-F3 queda cerrado **sin transferir esas cuestiones a brechas de F3**: se incorporan como objetivos explícitos de IMG-F4 y sucesores.

**Decisión de continuidad:** inicia IMG-F4 como ampliación experimental multirresolución con referencias originales R de Img1616 e Img128128, preservando la base IMG-F1–F3.
