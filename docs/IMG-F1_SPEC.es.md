# IMG-F1 — Especificación de contrato y puerta de aceptación

**Proyecto:** Filosofía DSNeuralRNAS, Fase 4.  
**Autor:** Dr. Rubén Alexander More Valencia.  
**Motor consumidor:** `vMAR.Prototypes`, CMake `0.3.2`; commit de referencia `d6d79db9fb85d1970327901ce463afdfd8a27c3b`.  
**Motor visual:** `vMAR.Image`, propuesta inicial `0.1.0`.

## IMG-F1.1 — Responsabilidades

| Tarea | Responsable | Alcance IMG-F1 |
|---|---|---|
| Datos de imagen y dimensiones | vMAR.Image | Matriz RGB 32×32×3 normalizada |
| Representaciones y su versión | vMAR.Image | Cinco representaciones originales de Img3232 |
| Entrenamiento de centroides | vMAR.Prototypes | `vmar_proto_fit_new` |
| Distancias, puntuaciones y clase | vMAR.Prototypes | `vmar_proto_predict_batch` |
| Calibración, rechazo, incrementalidad | vMAR.Prototypes | API existente, pendiente de conexión visual IMG-F3/IMG-F4 |
| Política, etiquetas y persistencia | Consumidor vMAR.Image | Diseño futuro, no incluido en IMG-F1 |
| R de Img3232 | Oráculo independiente | Verificación de correspondencia, no motor de producción |

## IMG-F1.2 — Entrada canónica

Cada imagen tiene exactamente 3072 componentes de precisión doble y valores finitos en `[0,1]`. `VMAR_IMAGE3232_R_PLANAR_COLUMN_MAJOR` sigue el aplanamiento `as.numeric(array(x, dim=c(32,32,3)))` de R: todos los píxeles R, luego G, luego B; dentro de un canal se recorre primero la fila y después la columna. Un adaptador de entrada alternativo acepta doubles HWC RGB intercalados con filas consecutivas y genera exactamente el mismo vector de características.

La conversión de bytes RGB a doubles está implementada; no forma parte de una dependencia PNG. El contrato de IMG-F1 no contiene fórmulas de normalización min–max aprendidas desde todo el dataset. Un consumidor debe suministrar valores ya normalizados con una receta común de entrenamiento, calibración e inferencia, documentada como parte del manifiesto externo.

## IMG-F1.3 — Representaciones y ecuaciones

| Nombre R | Dimensión | Componentes |
|---|---:|---|
| `pixeles` | 3072 | Vector RGB canónico |
| `color_resumen` | 22 | Tres medias, tres desviaciones estándar muestrales, mínimos, máximos, contrastes, balances RG/RB/GB, intensidad promedio y tres proporciones cromáticas |
| `espacial_resumen` | 10 | Centroide del objeto, área relativa, cuatro cuadrantes, dos desviaciones de coordenadas y proporción del borde exterior |
| `pixeles_color_resumen` | 3094 | Concatenación de píxeles y color |
| `mixta` | 3104 | Concatenación de píxeles, color y resumen espacial |

El resumen cromático usa `sd` muestral con denominador `n−1`, no desviación poblacional. Los tres canales relativos se obtienen promediando `R/max(R+G+B,1e-8)` y sus equivalentes verde/azul por píxel. El resumen espacial utiliza la máscara gris `< 0.98`; coordenadas de píxel basadas en 1; ventanas cuadrantes 16×16; desviación de la ubicación de los píxeles objeto, cero cuando no existe variación calculable; y proporción de máscara en el contorno externo respecto de 1024 píxeles.

**Precisión:** cualquier cambio de escala, umbral, fórmula, orden o regla de valores ausentes constituye otra representación y requiere otro `schema_id`. Dos modelos de dimensión igual no son necesariamente compatibles.

## IMG-F1.4 — Identidad de representación

`schema_id` es una cadena corta y estable, compatible con `VMAR_PROTO_SCHEMA_MAX=96`:

| Identificador | Dimensión |
|---|---:|
| `img3232_rgb01_rpixels3072_v1` | 3072 |
| `img3232_rgb01_rcolor22_v1` | 22 |
| `img3232_rgb01_rspatial10_v1` | 10 |
| `img3232_rgb01_rpixelscolor3094_v1` | 3094 |
| `img3232_rgb01_rmixed3104_v1` | 3104 |

El identificador no es una huella criptográfica. El consumidor deberá almacenar también nombre del extractor, versión, fuente R, normalización, clase/etiquetas, partición por grupo, orden de variables y archivo fuente congelado.

## IMG-F1.5 — Seguridad y estado

- `struct_size=sizeof(...)` en toda vista.
- Error en dimensión, disposición, finitud o rango detiene la extracción; la salida no se modifica.
- El modo por lotes primero valida todos los registros para evitar una salida parcialmente emitida por una entrada inválida al final.
- Los buffers de entrada y salida no pueden superponerse.
- No se guardan centroids ni se modifica el estado del prototipo en el extractor.
- Los resultados se almacenan por filas; `output_stride_doubles` y capacidades se declaran explícitamente.
- Se rechazan tamaños y strides que desborden `size_t`.

## IMG-F1.6 — Evidencia y límites

1. Compilación C23 con `-Wall -Wextra -Wpedantic -Werror`.
2. Pruebas C23 con patrones sintéticos: blanco, negro, esquina negra, gradientes, equivalencia planar/HWC, transformación RGB8 y errores de datos.
3. Ejemplo de integración C23 `vMAR.Image` → `vMAR.Prototypes`: clase, scores y `schema_id`.
4. Comparación independiente en RStudio de cinco representaciones sobre seis imágenes sintéticas, con `abs_tol=rel_tol=1e-12` propuesto.
5. Paquete CMake instalable y consumidor externo en macOS/Ubuntu; integración CI ofrecida pero no ejecutada en este entorno.

**Estado de aceptación:** los elementos 1–3 se comprueban localmente mediante GNU Make; los elementos 4–5 permanecen pendientes de ejecución completa en el equipo con R/CMake. No se declara cierre IMG-F1 sin ambos resultados.

## IMG-F1.7 — Evolución que no debe anticiparse

- IMG-F2: ingestión PNG desacoplada, normalización entrenada y correspondencia con imágenes reales 32×32.
- IMG-F3: entrenamiento, evaluación y calibración de conjuntos visuales; entrenamiento, calibración y prueba final independientes por identificador de origen grupal.
- IMG-F4: rechazo, refuerzo etiquetado y actualización incremental ligada a revisión/calibración válida.
- IMG-F5: representaciones 128×128 y escalabilidad, manteniendo los 272 atributos mixtos de referencia.
- IMG-F6: experiencias 8×8/16×16 con motores vMAR.MLP según su método R; no sustitución silenciosa por prototipos.

## IMG-F1.8 — Riesgos de correspondencia identificados

La representación R original se define en `Img3232.DSNeuralRNAS/R/05_representaciones_img3232.R`, que debe congelarse por versión y SHA. Su R contiene redefiniciones internas; deberá usarse el archivo canónico efectivo con orden de carga explícito. El modelo R `max.col` puede utilizar desempate aleatorio, mientras `vMAR.Prototypes` desempata por orden fijo del catálogo. Esto afecta el contrato de predicción, no la extracción implementada aquí. Las métricas de exactitud visual, rechazo abierto y generalización quedan fuera del alcance de IMG-F1 hasta disponer de imágenes de evaluación independientes.
