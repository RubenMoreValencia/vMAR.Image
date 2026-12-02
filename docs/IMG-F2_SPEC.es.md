# IMG-F2 — Ingesta PNG, normalización aprendida y evaluación visual reproducible

**Proyecto:** vMAR.Image · **Versión candidata:** 0.2.0 · **Fecha:** 1 de diciembre de 2026  
**Marco científico:** DSNeuralRNAS, referencia original `Img3232.DSNeuralRNAS` en R  
**Estado de cierre actualizado:** **IMG-F2 PASS en macOS** según el registro aportado por el investigador: instalación/consumidor CMake correctos y paridad R↔C23 de **102.322 comparaciones**, diferencia absoluta máxima `8,13e-14`. El documento conserva las condiciones históricas de aceptación del hito.

## 1. Principio fundacional y responsabilidades

`vMAR.Image` es una biblioteca C23 independiente en cuanto a dominio y ciclo de vida, **consumidora del ecosistema vMAR**. Su responsabilidad abarca la lectura y validación de imágenes, la construcción de representaciones visuales, la normalización de atributos con parámetros aprendidos, la procedencia de muestras y los informes de evaluación. El aprendizaje por centroides, los cálculos de distancias, puntuaciones y predicciones permanecen **exclusivamente en `vMAR.Prototypes`**.

La dependencia `zlib` es un componente de transporte para descomprimir PNG (DEFLATE) y verificar CRC/Adler32; **no es un motor matemático de aprendizaje**. Python genera fixtures y ejecuta comparadores de control; R constituye el oráculo científico independiente, no una dependencia de ejecución de la biblioteca C23.

## 2. Entregables C23

| Unidad | API / programa | Responsabilidad | Límite |
|---|---|---|---|
| Ingesta PNG | `png3232.h` | PNG 32×32 → RGB01 en orden R | PNG 8 bits, no entrelazado |
| Representación | `features3232.h` (IMG-F1) | Cinco vectores de 3072, 22, 10, 3094, 3104 componentes | Sin modelos |
| Manifiesto | `dataset3232.h` | Identificadores, origen, partición, clase, ruta | CSV de cinco columnas |
| Normalización | `dataset3232.h` | Fit MinMax desde entrenamiento, aplicar, guardar/cargar | Parámetros inmutables |
| Evaluación | `evaluation.h` | Exactitud, macro-F1, matriz de confusión | Sin alterar prototipos |
| Experimento | `examples/img3232_experiment.c` | Orquestar pipeline y llamar API pública de Prototypes | Ejemplo, no motor duplicado |
| Verificación | `tests/`, `scripts/`, `reference/` | QA, fixtures, fuga de datos, oracle R original | Requiere Mac con R para cierre total |

## 3. Contrato PNG y equivalencia con R

La función original `leer_png_img3232` del módulo R recibe PNG, replica canales si la entrada es gris, compone transparencia sobre fondo blanco y valida una matriz 32×32×3 con valores en `[0,1]`.

La capa C23 conserva ese comportamiento bajo el contrato explícito:

- 32×32, profundidad de **8 bits** y PNG **no entrelazado**; acepta tipos PNG gris (0), RGB (2), paleta (3), gris+alpha (4), RGBA (6), con `tRNS` cuando aplique.
- Implementa los filtros PNG 0, 1, 2, 3 y 4; comprueba CRC de cada bloque y zlib/Adler32 del IDAT.
- Un canal transparente se compone sobre blanco: \(c_{final}=\alpha c+(1-\alpha)\), con \(c,\alpha\in[0,1]\).
- Orden de salida invariable: **canal RGB en planos, columnas X, filas Y**. Un vector `R[, , 1]`, después `G`, después `B`; compatible con `as.numeric(img)` en R.
- Datos incorrectos, no soportados, no íntegros y dimensiones distintas devuelven códigos de error; **no alteran el búfer de salida en caso de error**.
- PNG de 16 bits, entrelazado o tamaños diferentes deben devolverse como no soportados (o dimensión incorrecta); no se realiza conversión silenciosa de resolución ni de profundidad.

**Escalabilidad:** se mantiene la API versionada `3232` para reproducibilidad; formatos 16×16, 64×64, 128×128 y superiores requerirán un subsistema visual parametrizado posterior, no cinco nuevas implementaciones de los motores matemáticos.

## 4. Procedencia, particiones y prevención de fuga

El CSV requerido tiene exactamente:

```csv
sample_id,origin_id,split,class_id,png_path
dark_a,dark_a_origin,train,10,dark_a.png
bright_a,bright_a_origin,train,20,bright_a.png
dark_cal,dark_cal_origin,cal,10,dark_cal.png
bright_test,bright_test_origin,test,20,bright_test.png
```

Es un manifiesto mínimo válido para verificar el formato, pero **no sirve para estimar resultados científicos**: cada clase debería estar suficientemente representada en entrenamiento y prueba. Para generar el CSV completo de control ver `scripts/generate_img_f2_fixtures.py`.

Los campos no tienen comillas ni comas internas; el orden del archivo se mantiene como orden explícito de muestras. `class_id` es `uint32_t`, no un índice inferido a partir del nombre del fichero. Debe existir al menos una fila `train` y una `test`.

Reglas de integridad:

1. `sample_id` único en toda la experiencia.
2. Un mismo `origin_id` puede aparecer repetido **dentro de una sola partición**, pero nunca repartido entre `train`, `cal` y `test`.
3. Toda clase de `cal` o `test` debe existir entre las clases de entrenamiento.
4. La partición es **explícita** y fija; no se realiza `sample()` ni remezcla implícita.
5. Se conserva el CSV exacto y se recomienda guardar SHA-256 de CSV e imágenes, versiones, representación, semilla usada para construirlo y parámetros del experimento.

La comparación de identificadores y origen se valida en tiempo aproximadamente \(O(N\log N)\) mediante ordenación de punteros. El procesamiento por lote se efectúa con almacenamiento suministrado por el consumidor; todavía no dispone de una API de *streaming* para corpus masivos.

## 5. Normalización MinMax por atributo, sin fuga

Para cada atributo \(j\), y **solo** para filas de entrenamiento \(T\):

\[
m_j=\min_{i\in T} x_{ij},\qquad M_j=\max_{i\in T} x_{ij},\qquad
d_j=\begin{cases}M_j-m_j& M_j>m_j\\1& M_j=m_j\end{cases}.
\]

El conjunto externo de calibración, prueba o inferencia usa **los mismos** \(m_j,M_j\), sin reestimar:

\[
\hat x_{ij}=\operatorname{clip}_{[0,1]}\left(\frac{x_{ij}-m_j}{d_j}\right).
\]

Este comportamiento corresponde a `normalizar_minmax_img3232()` y `aplicar_normalizacion_minmax_img3232()` de la referencia R, con la mejora metodológica de restringir el ajuste a `train`. Si la fuente R normaliza el dataset completo antes de dividirlo, ese flujo puede tener **fuga de información**; en IMG-F2 se considera no admisible.

El objeto `vmar_image3232_minmax` almacena dimensión, esquema de origen, mínimos y máximos. Se serializa a un texto versionado `VMAR_IMAGE_MINMAX_V1`, con 17 cifras significativas por valor; al cargarlo se comprueban la dimensión y el esquema. `vmar_image3232_minmax_model_schema` genera otro identificador para `vMAR.Prototypes`: esquema visual original + huella FNV-1a de los parámetros MinMax. La huella es un control de identidad reproducible, **no una firma criptográfica**.

**Importante:** la normalización no es aprendizaje por prototipos; la función `fit` aquí significa **ajuste de parámetros descriptivos de escala**, no entrenamiento de un modelo alternativo.

## 6. Consumo del motor vMAR.Prototypes

El consumidor de ejemplo:

1. Lee y valida el manifiesto, decodifica PNG y extrae exactamente una de las cinco representaciones IMG-F1.
2. Selecciona estrictamente filas `train`; calcula y guarda el escalador.
3. Normaliza `train` y `test` con el escalador entrenado. **No utiliza `cal`** para optimizar ni para medir exactitud.
4. Genera el esquema versionado con huella del escalador para impedir un cruce accidental de parámetros entre modelos.
5. Llama a `vmar_proto_fit_new` para entrenar prototipos y a `vmar_proto_predict_batch` para predecir.
6. Calcula en Image una **métrica** sobre predicciones terminadas: exactitud, macro-F1 y matriz de confusión (filas reales, columnas predichas).

No se programan centroides, distancias, softmax, calibración, rechazo, aprendizaje incremental ni meta-control en Image. La calibración/rechazo y actualización incremental podrán orquestarse desde Image llamando las **APIs públicas de `vMAR.Prototypes`** cuando la fase experimental lo justifique.

La macro-F1 es la media sobre **todas las clases del catálogo de entrenamiento**; la F1 de una clase sin soporte o predicciones tiene valor cero. Esto debe declararse al comparar experimentos con distribución de clases distinta.

## 7. Resultado de QA disponible

| Puerta | Resultado local 2026-12-01 | Estado |
|---|---|---|
| Regresión contrato IMG-F1 | 9463 aserciones | **PASS** |
| Contrato PNG/MinMax/métricas IMG-F2 | 197 aserciones | **PASS** |
| PNG reales de la fuente R | 6 de 6 archivos RGBA | **PASS de lectura**, no paridad numérica R |
| Experimento sintético de extremos cromáticos | 5 representaciones, 8 PNG, train=4, cal=2, test=2 | **PASS de ejecución** |
| Exactitud / macro-F1 del sintético | color, píxeles y mixtas: 1.0; solo espacial: 0.5 / 0.3333 | **Control de integración, no generalización** |
| Rechazos del manifiesto | duplicidad, cruce de origen, clase desconocida, PNG inexistente | **PASS 4 de 4** |
| Correspondencia C23 con R original | 6 PNG reales × 5 representaciones; incluye MinMax, 102.322 comparaciones, máximo `8,13e-14` | **PASS Mac/R** |
| CMake install/consumer AppleClang F2 | Compilación e instalación limpia | **PASS Mac** |

El corpus sintético utiliza valores de gris homogéneos: la señal cromática separa las clases, pero la representación espacial no debe poder separarlas porque sus ocupaciones y momentos son iguales. Reportar esta diferencia evita interpretar un programa que corre como si fuese una validación científica del clasificador.

## 8. Oráculo R original independiente

El script `reference/run_in_RStudio_IMG_F2.R` carga funciones directamente de la biblioteca R original y procesa seis **PNG reales** (`yin_yang`, `triskel_celta`, `cruz_hermes`, `luna_alquimica`, `fuego_alquimico`, `espiral_vida`). Para cada representación genera:

- Vector de características original R: 6 filas × D.
- Mínimos y máximos calculados exclusivamente de las primeras 3 imágenes.
- Transformación externa R de las últimas 3 imágenes mediante esos mínimos y máximos.

El comparador `reference/compare_img_f2.py` decodifica **esos mismos PNG en C23**, extrae sus cinco vectores, vuelve a ajustar MinMax en C23 solo con las primeras 3 muestras, **guarda y recarga** el escalador, transforma las tres externas y contrasta valor a valor contra los CSV originales de R. Total teórico: \(11\times9302=102322\) comparaciones, tolerancia absoluta de \(2\cdot10^{-11}\).

Es una auditoría de correspondencia **visual y matemática**; no reemplaza la futura evaluación de exactitud sobre etiquetas científicamente verificadas y muestras nuevas. El comparador no llama a Python/NumPy como motor de aprendizaje.

## 9. Ejecución reproducible en macOS / CLion

Tras instalar el paquete entregado en la ruta de vMAR.Image, ejecutar en la terminal de CLion:

```sh
export VMAR_PROTOTYPES_ROOT="$HOME/Desktop/vMAR.Prototypes"
export VMAR_R32_PROJECT_DIR="$HOME/Desktop/SYJ/Img3232.DSNeuralRNAS"
cd "$HOME/Desktop/vMAR_Proyecto/vMAR.Image"
sh scripts/validate_img_f2_macos.sh
```

El script instala `vMAR.Prototypes` con CMake en un prefijo privado, compila los módulos IMG-F1 y IMG-F2, ejecuta pruebas, comprueba instalación y consumidor externo, genera un corpus sintético estable, ejecuta experimentos, contrasta rechazos y, si existen `Rscript` y `VMAR_R32_PROJECT_DIR`, corre automáticamente el **oráculo independiente R↔C23 de seis imágenes originales**.

Requisitos: AppleClang compatible con C23, CMake 3.21+, zlib del sistema, Python 3 y R con el paquete `png` instalado para el oráculo.

Prueba manual adicional:

```sh
python3 scripts/generate_img_f2_fixtures.py --output build-fixtures-imgf2
./build-image-imgf2/img3232_experiment \
  build-fixtures-imgf2/manifest.csv build-fixtures-imgf2 \
  color_resumen build-fixtures-imgf2/minmax.txt
```

El archivo `minmax.txt` debe conservarse junto con los artefactos de aprendizaje del motor `vMAR.Prototypes` y el hash del manifiesto; no contiene centroides ni constituye por sí solo un modelo completo.

## 10. Condiciones de cierre y siguiente hito

IMG-F2 se definió como cerrable una vez se obtuviera en el Mac un log reproducible con:

1. `ctest` de `vMAR.Prototypes` y `vMAR.Image` sin fallos.
2. Instalación CMake, enlace del consumidor externo y carga de zlib correctos.
3. 102322 comparaciones del oráculo R↔C23 bajo tolerancia, sin discrepancias silenciosas.
4. Validación de que la ruta R y PNG reales corresponden exactamente a la actualización de fuentes del proyecto.
5. Registro del manifiesto real de experimento y partición por grupos de origen, cuando se pase del control sintético a un ensayo científico.

**Cierre confirmado:** el investigador ejecutó satisfactoriamente esas puertas en AppleClang/R; la precisión de correspondencia fue `8,13e-14` frente a tolerancia de `2e-11`. IMG-F3 avanza por separado con calibración, rechazo y actualización incremental mediante la API `vMAR.Prototypes`; las evaluaciones de generalización real, almacenamiento conjunto del modelo y escalamiento de resolución siguen sujetas a hitos posteriores. El meta-control de `vMAR.ML` o `vMAR.MLP` se incorporaría solo con justificación científica concreta y sin duplicar motores en Image.
