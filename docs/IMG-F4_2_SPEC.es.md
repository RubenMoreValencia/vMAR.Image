# IMG-F4.2 — Aprendizaje visual multirresolución sobre conjuntos experimentales reales

**Investigador:** Dr. Rubén Alexander More Valencia  
**Ecosistema:** Filosofía DSNeuralRNAS → `vMAR.Image` C23 + `vMAR.Prototypes` C23  
**Fecha:** 1 de diciembre de 2026  
**Implementación candidata:** `vMAR.Image` 0.4.1  
**Estado:** IMPLEMENTACIÓN Y QA TÉCNICA LOCAL VERIFICADAS; EXPERIMENTO REAL EXTERNO PENDIENTE.

## 1. Justificación, hipótesis y límites

IMG-F4.1 verificó los contratos matemáticos R↔C23 de 16×16/128×128 en **582.890 comparaciones, error máximo `1.02e-13`**, más los hitos previos. IMG-F4.2 no reimplementa esos contratos: evalúa el *comportamiento de aprendizaje* de `vMAR.Prototypes` alimentado por características de `vMAR.Image` para imágenes originales cuya procedencia, etiquetas y grupos sean auditables.

Hipótesis a contrastar, no a presumir: con clases y fuentes independientes y una política calibrada únicamente en `cal`, las representaciones multirresolución producen un patrón medible de cobertura, acierto condicionado a aceptación y rechazo de clases fuera del catálogo. Los resultados son **por resolución y por esquema**, no se suman sin normalización estadística ni se interpretan como una red neuronal o una clasificación universal.

`zlib` se utiliza exclusivamente para el transporte PNG. Python 3 realiza la **auditoría experimental del manifiesto**, no aprende, ni extrae vectores, ni decide etiquetas. `vMAR.Prototypes` es el único motor de ajuste de centroides, calibración y decisión. `vMAR.Image` administra los archivos, rasgos, MinMax aprendido en entrenamiento y métricas visuales. La adaptación incremental continúa utilizando el protocolo ya demostrado en IMG-F3: solo clases existentes, eventos revisados y recalibración ligada a revisión; este candidato F4.2 **no declara entrenamiento incremental real ejecutado**.

## 2. Auditoría del material actualmente disponible

| Fuente suministrada | Material relevante | Utilidad verificable | Limitación para IMG-F4.2 |
|---|---|---|---|
| `Img1616.DSNeuralRNAS.zip` | Diez PNG de emoticonos 16×16 | Correspondencia visual y ensayo de transporte | Un ejemplar por categoría nominal: no permite entrenamiento/calibración/prueba independientes por clase. Iconos, no fotos de campo. |
| `Img3232.DSNeuralRNAS.zip` | PNG de símbolos y variantes | Referencia R↔C23 y análisis de familias de origen | Verificar originales, copias/transformaciones y etiquetas antes de formar grupos; no adjudicar independencia a variantes. |
| `Img128128.DSNeuralRNAS.zip` | Código de experiencia R, sin PNG en el ZIP | Oráculo matemático de extracción | No suministra un corpus experimental real etiquetado. |
| `RostroApp_v0.zip` | 12 máscaras de dos identidades y otra máscara de predicción | Ejemplo de procedencia y necesidad de agrupar por sujeto | Solo dos sujetos; imágenes son máscaras, faltan fotos originales en el ZIP. No dividir máscaras correlacionadas del mismo sujeto entre train/cal/test. Los datos biométricos no se redistribuyen. |
| `ImgV1/V2.DSNeuralRNAS.zip` | Artefactos gráficos/sintéticos | Ensayos complementarios y examen de transformaciones | No confundir variantes derivadas con muestras originales independientes. |

**Diagnóstico:** Las fuentes son útiles para continuidad científica, pero no justifican aún una estimación de generalización real multirresolución con grupos independientes y novedad etiquetada. La solución es aceptar un corpus externo **curado por el investigador** sin inventar ejemplos o fotografiar etiquetas como si fueran independientes.

## 3. Contrato único de anotaciones

Crear un CSV UTF-8 con encabezado literal:

```csv
sample_id,origin_id,source_id,side,split,class_id,png_path,provenance,label_reviewed
```

| Columna | Significado y requisito |
|---|---|
| `sample_id` | Identidad única de la muestra-derivación (alfanumérica segura; una por archivo). |
| `origin_id` | Mismo objeto/sujeto/captura **original** a través de todas sus versiones y tamaños. No puede cruzar particiones ni cambiar de clase. |
| `source_id` | Sesión, adquisición, lote o fuente **de dependencia**: no debe cruzar particiones. No equivale necesariamente a la clase. |
| `side` | Dimensión cuadrada nativa del PNG: `16`, `32` o `128`; debe coincidir con IHDR. |
| `split` | `train`, `cal`, `test` o `novelty`. La partición la asigna el investigador, nunca el algoritmo. |
| `class_id` | Entero positivo; clases de `cal`/`test` deben existir en `train`, mientras `novelty` contiene clases realmente fuera del catálogo de esa resolución. |
| `png_path` | Ruta relativa bajo un `png-root` definido, sin escapes, symlinks fuera de la raíz ni rutas absolutas. |
| `provenance` | Registro no vacío de colección, adquisición/licencia o referencia al protocolo de captura. |
| `label_reviewed` | `yes` exclusivamente tras revisión humana verificable en el expediente externo; el programa no verifica la identidad del revisor. |

Ejemplo **ilustrativo, no registro de un experimento ejecutado**:

```csv
sample_id,origin_id,source_id,side,split,class_id,png_path,provenance,label_reviewed
foto001_s16,adquisicion001,sesionA,16,train,10,16/foto001.png,lote-campo-2026,yes
foto001_s128,adquisicion001,sesionA,128,train,10,128/foto001.png,lote-campo-2026,yes
```

**Independencia:** las dos filas de ejemplo son la *misma* observación, aunque tengan distinta resolución. El manifiesto admite ambas solo en la misma partición. Las transformaciones de una imagen y los cuadros adyacentes de un video pertenecen al mismo `origin_id`. Todas las imágenes de un mismo individuo, cuando se mida identificación o generalización por persona, deben compartir grupo de origen y partición.

## 4. Criterios de aceptación del corpus

El auditor `scripts/prepare_img_f4_2_manifest.py` aplica, por cada resolución con datos:

1. Al menos **dos clases** conocidas y, por clase, **dos orígenes de entrenamiento**, **dos orígenes de calibración** y **un origen de prueba**; todas las clases del entrenamiento deben tener representación en calibración y prueba.
2. Al menos **un PNG de novedad revisada** de clase ajena al catálogo; se requieren orígenes/sesiones independientes.
3. Separación estricta por `origin_id` **y por `source_id`** en **todas las resoluciones**, incluso si la imagen se redujo o transformó.
4. Ningún `sample_id` repetido, archivo PNG idéntico según SHA-256, clase contradictoria para un mismo origen, etiqueta sin revisión o ruta fuera de la raíz. Control de 8 bits, no entrelazado, ancho y alto exactos; la decodificación C23 verifica además integridad PNG y CRC.
5. El programa no autoajusta las particiones para conseguir una exactitud deseada. El test y la novedad quedan reservados hasta finalizar el entrenamiento y la calibración.

Estas son puertas **mínimas técnicas, no una regla de potencia estadística**. Diez imágenes por clase siguen siendo insuficientes para conclusiones clínicas, industriales o de alto riesgo. Un experimento sólido debe ampliar sujetos, fuentes y sesiones, registrar confusores y proporcionar incertidumbre estimada por grupos independientes.

## 5. Secuencia del experimento C23

1. **Preauditoría Python**, sin aprendizaje: revisa etiquetas, procedencia y PNG; escribe `audited.tsv` determinista y muestra hash SHA-256 del manifiesto.
2. **Extracción en C23**: `vmar_image_multi_png_read` y `vmar_image_multi_extract`. Primera comparación: representación **cromática** de 33 atributos (16) y 22 (32/128). El CLI admite también `spatial` para experimentos secundarios, siempre con su esquema propio. No se mezclan dimensiones.
3. **MinMax**: `vmar_image3232_minmax_fit` solamente con `train`; se congela y transforma `train`, `cal`, `test`, `novelty` con huella en el identificador de esquema.
4. **Aprendizaje**: API pública `vmar_proto_fit_new` sobre `train`; catálogo construido únicamente desde las clases presentes en `train`.
5. **Calibración**: API pública `vmar_proto_calibrate_new` exclusivamente con filas `cal`. Parámetros iniciales PT-F2: cuantiles `0.25` (score y margen), `0.90` (radio), mínimo **4 aciertos de calibración** y cautela permitida. Son parámetros **pre-registrados** en este candidato, no una optimización sobre test.
6. **Evaluación congelada**: `vmar_proto_decide` para las muestras reservadas. `vmar_image3232_evaluate_decisions` calcula cobertura confiada en clases conocidas, rechazo de novedad, exactitud selectiva y conteos de cautela. Se conservan tamaño del corpus, clase original y esquema. No se reentrena después de ver el resultado.

La clasificación de clases desconocidas mediante etiquetas de `novelty` es una hipótesis contrastada contra un **etiquetado de referencia externo**. El rechazo en sí mismo no descubre automáticamente una clase nueva. No se admiten incrementos de catálogo sin protocolo de revisión.

## 6. Escalamiento sin motor externo

| Dimensión | Estado IMG-F4.2 | Evolución prevista |
|---|---|---|
| 16 / 32 / 128 | Evaluación aislada por resolución, IDs de esquema distintos | Diseños pareados por origen, agregación estadística a nivel de sujeto y no a nivel de copia. |
| Representaciones | `color` es comparación primaria, `spatial` exploratoria | Preespecificar `mixed`, bloques, multiescala y costos antes de inspeccionar el test. |
| Volumen | Auditor de hasta 50.000 PNG; lectura secuencial de imágenes, matrices compactas de 22/33 atributos | Iteradores por lotes, presupuestos explícitos de memoria y tiempos p50/p95 según hardware. |
| No linealidad | Solo motor Prototypes (acuerdo del ecosistema) | Integrar `vMAR.MLP` en experimento separado, nunca código neuronal embebido ni motores de terceros. |
| Rechazo | Calibración PT-F2 por resolución | Ampliar novedad y comparar cobertura/riesgo con intervalos de confianza por sujetos independientes. |
| Incrementalidad | IMG-F3 ofrece promoción conocida revisada y recálculo por revisión | Estudiar sus transferencias por resolución, solo con aprobación humana y nuevos orígenes independientes, nunca actualizar con test. |
| Nuevas dimensiones | El lector estricto rechaza medidas no soportadas | Crear schemas nuevos y comparar con oráculo R; no interpolar y atribuir el mismo contrato sin validación. |

## 7. Ejecutar en macOS

Con una copia **nueva** del paquete F4.2 que contenga `scripts/validate_img_f4_2_macos.sh`:

```sh
export VMAR_PROTOTYPES_ROOT="$HOME/Desktop/vMAR.Prototypes"
export VMAR_R32_PROJECT_DIR="$HOME/Desktop/SYJ/Img3232.DSNeuralRNAS"
export VMAR_R16_PROJECT_DIR="$HOME/Desktop/SYJ/Img1616.DSNeuralRNAS"
export VMAR_R128_PROJECT_DIR="$HOME/Desktop/SYJ/Img128128.DSNeuralRNAS"
cd "$HOME/Desktop/vMAR_Proyecto/IMG-F4.2/vMAR.Image"
sh scripts/validate_img_f4_2_macos.sh
```

Primera ejecución sin corpus externo: corre la **regresión técnica completa** R↔C23 y la QA F4.2 sintética incorporada a CTest; informa explícitamente `real experiment PENDING`.

Para realizar el experimento sobre el conjunto real, crear el CSV indicado y definir las siguientes rutas adicionales antes de repetir el script:

```sh
export VMAR_IMAGE_F42_ANNOTATIONS="$HOME/Desktop/DatosVisuales/annotations.csv"
export VMAR_IMAGE_F42_PNG_ROOT="$HOME/Desktop/DatosVisuales/png"
export VMAR_IMAGE_F42_REP="color"
sh scripts/validate_img_f4_2_macos.sh
```

Los paths `DatosVisuales` son **ejemplos**: deben existir realmente en tu equipo y contener capturas/etiquetas revisadas. Los resultados se conservan en `build-experiment-imgf42/audit.log`, `audited.tsv` y `experiment.log`. Archivar conjuntamente anotaciones originales, condiciones de adquisición, autorización de uso y huella del manifiesto.

**Ejecución directa alternativa:** si F4.1 está ya instalado, compilar el binario `img_f4_2_real_experiment` y ejecutar `python3 scripts/prepare_img_f4_2_manifest.py --annotations ... --png-root ... --output audited.tsv`; después `img_f4_2_real_experiment audited.tsv png-root color`. El script automatizado es preferible: vuelve a auditar la fuente inmediatamente antes de su consumo.

## 8. QA y criterio de cierre F4.2

La prueba local `scripts/test_img_f4_2_integration.py` generó **33 PNG sintéticos** (11 por resolución), verificó las tres evaluaciones por Prototypes y **12 puertas negativas**: dos tipos de fugas por origen/fuente, ID repetido, hash PNG repetido, archivo ausente, etiqueta sin revisión, procedencia vacía, novedad mal etiquetada, clase de prueba inédita, entrenamiento con origen insuficiente, clase contradictoria por origen y resolución equivocada. La cifra corresponde a validación de ingeniería y no debe citarse como exactitud real.

F4.2 solo se podrá **cerrar científicamente** cuando:

- Se proporcione un corpus original suficiente y autorizado para cada resolución objetivo; etiquetas y grupos estén revisados de forma externa.
- La validación en el Mac del investigador pase CTest, regresiones IMG-F1 a IMG-F4.1 y la auditoría R↔C23 sin desviaciones.
- Se ejecute el experimento real sobre `train`, `cal`, `test` y `novelty`, con particiones y parámetros predefinidos, sin filtraciones y con un informe de incertidumbre por origen independiente.
- Quede documentada la escala del corpus, la validez externa, las confusiones, la cobertura, la tasa de rechazo, los tiempos de ejecución y las limitaciones de las etiquetas.

**Resultado actual:** el protocolo C23 y sus puertas de integridad están listos para que el investigador aporte un corpus admisible. La validez experimental del aprendizaje visual real permanece abierta. IMG-F4.1 se conserva cerrado.
