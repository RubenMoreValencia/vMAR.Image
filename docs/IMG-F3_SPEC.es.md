# IMG-F3 — Decisión visual calibrada, rechazo y promoción incremental revisada

**Biblioteca:** `vMAR.Image` · **Versión candidata:** 0.3.0 · **Fecha:** 1 de diciembre de 2026  
**Autor y base científica:** Dr. Rubén Alexander More Valencia · Filosofía DSNeuralRNAS  
**Estado final al 1 de diciembre de 2026: IMG-F3 CERRADO Y VALIDADO.** AppleClang/macOS: 10/10 pruebas Prototypes, 6/6 pruebas Image, instalación y consumidor externo correctos. La primera auditoría R↔C23 detectó la mala condición numérica del corpus sintético, que fue corregida; **la segunda auditoría R↔C23 superó 41 comparaciones (máximo absoluto `1.4e-13`)**, y la regresión IMG-F2 sobre imágenes originales pasó **102.322 comparaciones** (máximo `8.13e-14`). Se conserva el registro del primer fallo como antecedente de trazabilidad. Véase el acta `IMG-F3_CIERRE.es.md`.

## 1. Objetivo y frontera arquitectónica

IMG-F3 incorpora tres comportamientos visuales sobre el contrato IMG-F2: (A) emisión de decisiones calibradas según la evidencia disponible, (B) rechazo y reporte de posibles novedades, (C) promoción incremental **de ejemplos revisados de clases ya conocidas**, con revisión versionada de la calibración. `vMAR.Image` no implementa distancias, centroides, softmax, cuantiles, radio, calibración ni actualización matemática: invoca `vMAR.Prototypes` mediante su API pública C23. `zlib` sigue siendo exclusivamente una dependencia del transporte de PNG. R se utiliza como referencia científica independiente, no como motor en producción.

El precedente en R se encuentra en `Img3232.DSNeuralRNAS`: `05_representaciones_img3232.R`, `08_decision_calibrada_img3232.R`, `09_diagnostico_novedad_img3232.R` y `10_incremental_img3232.R`. Se conserva la finalidad científica y la semántica de aceptación/revisión/rechazo, **pero no se presupone que las reglas históricas R08 sean algebraicamente idénticas al motor PT-F2 de `vMAR.Prototypes`**. En particular, R08 permite calibrar sobre `test`; IMG-F3 separa obligatoriamente `train`, `cal` y `test`.

## 2. Matriz de responsabilidades

| Capacidad | Responsable | Función C23 o contrato | Regla |
|---|---|---|---|
| Lectura PNG y cinco representaciones | Image F1/F2 | `vmar_image3232_png_read`, `vmar_image3232_extract` | IMG-F2 congelado |
| MinMax de atributos | Image F2 | `vmar_image3232_minmax_*` | Solo `train`; escalador congelado |
| Procedencia y grupos de origen | Image F2/F3 | Manifiesto y `vmar_image3232_manifest_ledger_ids` | Evitar fuga de origen |
| Centroides y predicción | Prototypes PT-F1 | `vmar_proto_fit_new`, `vmar_proto_predict_batch` | Sin implementación en Image |
| Calibración inicial | Prototypes PT-F2 | `vmar_proto_calibrate_new` | Entrenamiento y calibración independientes |
| Decisión calibrada | Prototypes PT-F2 | `vmar_proto_decide` | Aceptar, cautela, rechazar |
| Resumen experimental visual | Image F3 | `vmar_image3232_evaluate_decisions` | Solo conteos/métricas posteriores |
| Estado incremental y eventos | Prototypes PT-F3 | `vmar_proto_incremental_from_model`, `vmar_proto_incremental_update_new` | Revisiones inmutables y ledger |
| Control de revisión/grupo | Image F3 | `vmar_image3232_reviewed_incremental_update_new` | Autorizar datos, **sin matemática duplicada** |
| Recalibración por revisión | Prototypes PT-F3-F2 | `vmar_proto_incremental_recalibrate_new` | Referencia completa del estado |
| Decisión revisada | Prototypes PT-F3-F2 | `vmar_proto_incremental_decide_calibrated` | Calibración ligada a revisión exacta |

## 3. Contrato matemático que consume Image

La cadena IMG-F2 produce el vector \(z=\operatorname{MinMax}_{T}(\varphi(\operatorname{PNG}(I)))\), donde \(T\) es únicamente entrenamiento; \(\varphi\) es una de cinco representaciones ya verificadas R↔C23. El esquema del modelo incorpora la huella del escalador. **IMG-F3 conserva esos parámetros incluso después de incorporar imágenes nuevas.** Cambiar la transformación exige una nueva línea de modelo y un protocolo de equivalencia, no una actualización silenciosa.

Los centroides, distancias, puntuaciones normalizadas y probabilidades relativas del prototipo proceden de `vMAR.Prototypes`. Para una clase ganadora \(k^*\):

- \(q\): puntuación normalizada del ganador.
- \(\Delta=q-q_{(2)}\): margen respecto de la segunda puntuación.
- \(d\): distancia al centroide ganador.
- \(r_{k^*}\): radio geométrico calibrado de su clase.

Con el contrato actual de `vMAR.Prototypes`, se utilizan los cuantiles **tipo 7** de R: \(Q_{0.25}\) de los valores \(q\) y \(\Delta\) entre predicciones **correctas de `cal`**, y \(Q_{0.90}\) de distancias dentro de cada clase de `train` para obtener \(r_k\). El ejemplo solicita al menos cuatro aciertos de calibración. La regla es:

| Situación | Resultado del motor |
|---|---|
| \(q\ge q_{\min}\) **y** \(\Delta\ge\Delta_{\min}\) | `ACCEPT` (aceptación confiada) |
| No satisface los dos umbrales, pero se habilitó cautela y \(d\le r_{k^*}\) | `CAUTIOUS_ACCEPT` (revisión) |
| Ninguna de las dos situaciones | `REJECT` (fuera de la política) |

**Precisión interpretativa:** un rechazo **no prueba** que exista una clase nueva; también puede reflejar frontera, desplazamiento de datos, insuficiencia de calibración o ruido. Asimismo, la política PT-F2 actual no aplica un veto geométrico universal cuando puntuación y margen son suficientes. La seguridad en conjuntos abiertos debe **medirse experimentalmente**, nunca inferirse solo del ejemplo.

## 4. Métricas visuales de decisión

El nuevo objeto `vmar_image3232_decision_report` agrega los resultados emitidos por Prototypes. Nunca recalcula las puntuaciones ni sustituye la decisión del motor:

- `known_confident_coverage`: proporción de casos **conocidos** que reciben `ACCEPT` sin cautela.
- `novelty_rejection_rate`: proporción de casos etiquetados externamente como desconocidos que reciben `REJECT`.
- `selective_accuracy`: precisión entre todos los **aceptados con confianza**; un desconocido aceptado cuenta como desacierto, y un `CAUTIOUS_ACCEPT` se excluye del denominador.
- Conteos separados de `ACCEPT`, `CAUTIOUS_ACCEPT` y `REJECT` para conocidos y desconocidos.

Las etiquetas `known`/`unknown` de la evaluación son **verdad de referencia experimental**, nunca se deducen de la propia predicción. Una prueba de novedad sin etiquetas verificadas debe reportarse como observación, no como tasa de detección validada.

## 5. Identidad, procedencia y seguridad incremental

Hay **dos niveles diferentes** de identidad:

1. `origin_id` del manifiesto IMG-F2: identifica un **grupo de procedencia** y evita que derivados de una misma imagen atraviesen `train`, `cal` y `test`.
2. `sample_id`: identifica una **fila concreta** y se mapea a un `uint64_t` determinista mediante FNV-1a con prefijo `vmar.image.imgf3.sample.v1:` para el ledger del motor Prototypes. Se verifica que las claves resulten distintas y no nulas. FNV no es criptográfico; la comprobación de colisión es obligatoria.

En una promoción, la función Image F3 requiere:

- `reviewed_flags[i] == 1` para **todas** las filas. Son declaraciones del consumidor: no acreditan por sí solas firma, identidad ni autorización institucional; un despliegue real deberá conservar el comprobante de revisión.
- Un `candidate_origin_group` no vacío, distinto entre muestras del lote y ausente del catálogo de **grupos excluidos** (train/cal/test, consultas reservadas y promociones previas).
- Un **universo histórico completo** de grupos excluidos entregado por el consumidor. Un catálogo incompleto dejaría una posibilidad de fuga; por eso el escenario demuestra explícitamente cómo construirlo y ampliarlo.
- Identificadores de muestra y `event_id` no utilizados. El motor controla la no reutilización y rechaza eventos repetidos.
- `class_id` ya existente en el catálogo. Una etiqueta inédita devuelve `VMAR_PROTO_ERR_CLASS`; **no se autoriza inventar una clase por un rechazo**.

Una actualización confirmada es transaccional y copia el estado. El registro anterior permanece inmutable. Después de cada evento, el estado incremental lleva `calibration_state = STALE`; hasta contar con un objeto independiente `vmar_proto_revision_calibration` ligado **exactamente** a esa revisión no debe emitirse decisión calibrada. El objeto de calibración separado no cambia retroactivamente la marca informativa `STALE` del estado.

## 6. Protocolo reproducible de IMG-F3

El generador `scripts/generate_img_f3_fixtures.py` crea 15 PNG8 RGB 32×32 y un manifiesto de 10 filas:

- `train`: cuatro imágenes, dos por clase conocida (10 y 20).
- `cal`: cuatro imágenes independientes de las mismas clases.
- `test`: dos imágenes conocidas reservadas.
- Dos imágenes etiquetadas de control como novedosas, fuera del catálogo.
- Dos imágenes de promoción a **clases existentes**, declaradas revisadas, más una tercera para verificar invalidación de calibración por una nueva revisión.

Los filtros PNG 0–4 se alternan intencionadamente; la fuente visual pasa por los módulos PNG y `color_resumen` de Image. **Corrección del corpus (1-12-2026):** los PNG de prueba son ahora imágenes RGB con variación espacial y cromática determinista. La primera versión usaba tonos grises uniformes y producía desviaciones estándar de orden `1e-14` en algunas componentes, que MinMax transformaba en diferencias de escala entre lenguajes. La nueva versión evita esa prueba numéricamente mal condicionada sin modificar el algoritmo científico de ninguno de los dos lenguajes. El experimento C23 comprueba como puerta adicional que las 22 columnas de entrenamiento tengan una amplitud de al menos `1e-4`; la amplitud mínima observada es `0.0024681905581508401`.

El motor matemático utiliza únicamente Prototypes. La promoción aumenta el modelo de cuatro a seis casos; la recalibración reconstruye el **entrenamiento completo** (no centroides inventados) y la partición de calibración original. El segundo evento crea revisión 2 y comprueba que el calibrador ligado a revisión 1 produce `VMAR_PROTO_ERR_STATE`.

SHA-256 del manifiesto de control local (**solo la lista CSV, que no cambió en la corrección**):

```text
5cae77788b767f697b7cd246ec1ffe373b1b76d92f527b63f9130fa7c1cbd41d
```

SHA-256 del **contenido completo de los 15 PNG corregidos**, con el nombre de cada archivo y un separador nulo, ordenados lexicográficamente:

```text
d514a9a89799e20c21c42855ee470a5ff743e6930fe447e7018d41051612de9c
```

El generador produce `manifest.sha256` y `png_corpus.sha256`; conservar ambos permite detectar cambios de píxeles incluso si el manifiesto permanece idéntico.

## 7. Evidencia C23 disponible

| Prueba | Resultado local | Estado |
|---|---|---|
| Regresión IMG-F1 | 9.463 aserciones | **PASS** |
| Regresión IMG-F2 | 197 aserciones | **PASS** |
| Contrato IMG-F3 | 33 aserciones de identidad, métricas y promoción | **PASS** |
| Corpus F3 | 10 base + 2 novedades + 3 promociones, PNG generado con semilla fija de valores | **PASS** |
| Condición numérica del control F3 | Amplitud mínima entre las 22 columnas `0.0024681905581508401` (`>= 1e-4`) | **PASS local con corpus corregido** |
| Calibración inicial | 4 aciertos de 4 en `cal` | **PASS** |
| Test conocido | 1 `ACCEPT`, 1 `CAUTIOUS_ACCEPT` | **PASS** |
| Dos novedades de prueba | 2 `REJECT`; tasa de rechazo 1,0 | **PASS del control sintético** |
| Exactitud selectiva | 1,0; cobertura de aceptación sin cautela 0,5 | **PASS del control sintético** |
| Promoción humana declarada | Se rechaza sin revisión, con grupo protegido o clase nueva | **PASS** |
| Evento incremental | Revisión 0→1, seis casos de entrenamiento | **PASS** |
| Recalibración | Calibración independiente ligada a revisión 1 | **PASS** |
| Event replay y política obsoleta | Rechazo de evento repetido, rechazo de calibración 1 en revisión 2 | **PASS** |
| Controles negativos del manifiesto | Cuatro anomalías bloqueadas | **PASS** |
| Antifuga MinMax | Cambiar test/cal no cambia la huella del escalador | **PASS** |
| AddressSanitizer y UndefinedBehaviorSanitizer | Contrato F3 y experimento integral | **PASS local** |
| Paridad de decisiones R↔C23 F3 | Segundo intento con corpus RGB corregido: 41 comparaciones, error absoluto máximo `1.4e-13` | **PASS Mac/R; F3 CERRADO** |
| CMake/macOS y consumidor externo | AppleClang 17, 10/10 tests Prototypes, 6/6 tests Image, instalación y consumidor | **PASS según registro aportado** |
| Regresión IMG-F2 real dentro de script F3 | 102.322 comparaciones, error absoluto máximo `8.13e-14` | **PASS Mac/R** |

**Interpretación:** las tasas 1,0 de rechazo y de exactitud selectiva se obtienen de **dos ejemplos de novedad y dos conocidos**. Son importantes como control determinista de integración, pero no deben presentarse como rendimiento general en escenarios abiertos, con etiquetas ambiguas o ruido real. La clase conocida que resultó `CAUTIOUS_ACCEPT` ilustra precisamente el valor de mantener una salida revisable, en vez de forzar el binario acierto/error.

## 8. Oráculo independiente de R

`reference/run_in_RStudio_IMG_F3.R` utiliza el **código original en R** para leer PNG, extraer los 22 atributos cromáticos y aplicar MinMax aprendido solo en `train`. La regla PT-F2 se reexpresa por separado en R como **oráculo matemático de la especificación pública Prototypes**, porque la función histórica `emitir_decision_calibrada_img3232` no implementa idénticamente radios y política revisionada.

El script R reconstruye centroides y cuantiles tipo 7 de la especificación PT en dos momentos (base y revisión 1), emite cinco decisiones y dos filas de calibración. `reference/compare_img_f3.py` contrasta con el log C23 **41 valores** entre etiquetas de decisión, puntuación, margen, distancias, radios, umbrales y recuentos correctos, con tolerancia absoluta `2e-10` para los continuos y coincidencia exacta para identificadores y decisiones. **El primer contraste en el Mac falló con el corpus de grises uniformes** (`test_dark`, puntuación C `0.95446169357227328` frente a R `0.95501866265375801`). La auditoría científica identificó una degeneración de amplitudes en variables de desviación estándar, corrigió únicamente los datos sintéticos y añadió un control preventivo. **El segundo contraste en R/macOS confirmó paridad: 41/41 comparaciones, máximo `1.4e-13`.** No se relajó la tolerancia ni se modificó Prototypes.

El script integral para macOS vuelve a ejecutar la paridad real IMG-F2 (**102.322 comparaciones**) como regresión de la base visual ya cerrada. La paridad IMG-F3 no debe describirse como un reemplazo de esa evidencia previa.

## 9. Ejecución única en macOS / CLion

Descomprimir el candidato, contrastar y fusionar con la carpeta del proyecto sin sobrescribir cambios personales no revisados. Después:

```sh
export VMAR_PROTOTYPES_ROOT="$HOME/Desktop/vMAR.Prototypes"
export VMAR_R32_PROJECT_DIR="$HOME/Desktop/SYJ/Img3232.DSNeuralRNAS"
cd "$HOME/Desktop/vMAR_Proyecto/vMAR.Image"
sh scripts/validate_img_f3_macos.sh
```

El procedimiento compila e instala el motor Prototypes y la biblioteca Image, ejecuta todas las pruebas CTest/QA, verifica un consumidor independiente, genera el corpus, conserva logs y realiza el oráculo IMG-F3 junto con la regresión real IMG-F2 cuando `Rscript` está instalado.

Requisitos: AppleClang con C23, CMake 3.21+, `zlib` del sistema, Python 3 y R con el paquete `png`. No se incorpora ningún motor de aprendizaje ajeno a vMAR.

## 10. Condiciones para aprobar el cierre IMG-F3

1. CMake, `ctest`, consumidor externo, PNG y estados PT pasan en AppleClang.
2. R original + especificación PT independiente confirman 41 comparaciones de decisiones/calibración; **decisiones y razones deben coincidir exactamente**.
3. La regresión R↔C23 IMG-F2 mantiene la correspondencia de 102.322 valores.
4. La identidad de origen y la separación train/cal/test se mantienen aun con promociones, y se informa que las revisiones no permiten clases inéditas.
5. Se documenta el tamaño limitado del corpus sintético y la naturaleza contextual de la política de rechazo.

### Próximas propuestas, fuera de IMG-F3

- Entrenamiento y prueba con conjuntos **reales etiquetados y orígenes independientes**, más clase abierta explícita, intervalos de confianza y análisis por representación.
- Trazabilidad verificable de la revisión humana (quién, cuándo, por qué, evidencia, decisión), registro durable de eventos y persistencia conjunta de modelo/escalador/calibradores.
- Evolución explícita del catálogo para **clases nuevas** (nuevo modelo, nueva versión de esquema y comparación temporal) sin violar la API de actualización de prototipos existentes.
- Generalización de tamaños de imagen (16×16, 128×128) y lectura por lotes/streaming, sin duplicar los motores del ecosistema.
