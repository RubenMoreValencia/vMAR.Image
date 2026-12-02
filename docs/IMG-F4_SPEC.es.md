# IMG-F4 — Escalabilidad visual y validación experimental multirresolución

**Biblioteca:** `vMAR.Image` · **Candidata C23:** 0.4.0 · **Fecha:** 1 de diciembre de 2026  
**Investigador y base científica:** Dr. Rubén Alexander More Valencia · Filosofía DSNeuralRNAS  
**Estado:** **IMG-F4.1 implementado con QA C23 local PASS; paridad independiente de R16/R128 y ejecución AppleClang/macOS pendientes.** El hito IMG-F3 (0.3.0) está **CERRADO Y VALIDADO**; acta en `docs/IMG-F3_CIERRE.es.md`.

## 1. Alcance y principio de arquitectura

IMG-F4 amplía el dominio visual de `vMAR.Image` a **16×16, 32×32 y 128×128**, sin promover ninguna representación a una supuesta fórmula universal cuando los programas R originales tienen definiciones distintas. El tamaño es parte de la identidad del esquema, no un simple hiperparámetro oculto. La biblioteca C23 continúa siendo propietaria únicamente del dominio visual, su transporte, representación y orquestación.

- **Aprendizaje por prototipos:** `vMAR.Prototypes` sigue siendo su único motor, con las mismas API públicas de ajuste y predicción; no se reproduce su matemática dentro de Image.
- **Redes neuronales:** Img1616 incluye experiencias con MLP; cuando se incorporen como comportamiento aprendido, su consumidor será **`vMAR.MLP`**, previa auditoría de correspondencia y sin duplicar redes dentro de Image. El smoke de este primer corte prueba solo un clasificador por prototipos, no sustituye ni demuestra equivalencia del MLP original.
- **Meta-control:** solo se invocará mediante los motores existentes cuando una política visual lo justifique; no es requisito nuevo para las representaciones.
- **Dependencia de `zlib`:** transporte y validación de PNG, no procesamiento de aprendizaje.

## 2. Correspondencia científica exacta

| Experiencia original R | Representaciones en el contrato | Dimensiones | Rasgo específico |
|---|---|---|---|
| `Img1616.DSNeuralRNAS` | `pixeles`, `color_resumen`, `espacial_resumen`, `pixeles_color_resumen`, `mixta` | 768, 33, 12, 801, 813 | Máscara por cualquier canal, cuantiles cromáticos, proporciones dominantes y simetrías |
| `Img3232.DSNeuralRNAS` | Las cinco representaciones del contrato F1/F2 | 3072, 22, 10, 3094, 3104 | **Motor visual C23 F1/F2 intacto**, máscaras de gris/cuadrantes/bordes |
| `Img128128.DSNeuralRNAS` | `pixeles`, `color_resumen`, `espacial_resumen`, `bloques_4x4`, `bloques_8x8`, `downsample_32`, `downsample32_color`, `mixta_multiescala` | 49152, 22, 10, 48, 192, 3072, 3094, 272 | Región de objeto, caja envolvente, densidad, simetría, bloques multiescala y muestreo 32×32 |

**Advertencias de identidad:** el vector de 10 atributos espaciales de 32×32 **no** es el mismo del tamaño 128×128. La representación `mixta` de 16 incluye píxeles; `mixta_multiescala` de 128 contiene solo 272 resúmenes. Aunque el vector `color_resumen` de 32 y 128 tenga 22 elementos, se conservan esquemas distintos (`img3232_...` frente a `img128128_...`) y el conjunto de imágenes de entrenamiento de cada modelo queda independiente.

## 3. API pública de IMG-F4.1

Archivo `include/vmar_image/multires.h`:

- `vmar_image_multi_feature_dim(side, rep, &dimension)` valida **16, 32 o 128** y comprueba compatibilidad de cada representación.
- `vmar_image_multi_schema_id(side, rep)` devuelve una etiqueta C23 estable, con tamaño y definición matemática, que identifica las representaciones ante `vMAR.Prototypes`.
- `vmar_image_multi_extract(view, rep, output, capacity)` recibe valores RGB en `[0,1]` y dos disposiciones permitidas: plana column-major de R o RGB intercalada row-major. Valida dimensiones, rango y capacidad, prohíbe solapamiento de entrada/salida y entrega un resultado **atómico**.

Archivo `include/vmar_image/png_multi.h`:

- `vmar_image_multi_png_read` / `vmar_image_multi_png_decode`: PNG8 sin entrelazado, CRC e integridad zlib, normalizado al orden de R. Para tamaño **32×32** delega en la implementación congelada `vmar_image3232_png_*`.

La implementación de 16×16 reconoce las características de cuantiles `Q25/Q75` con interpolación tipo 7 de R. Si una máscara contiene un único píxel de objeto, el R original produce una desviación estándar indefinida (`NA`); el contrato C23 lo informa con un error de estado, sin contaminar con valores no finitos un motor de aprendizaje. Ese caso requiere una política explícita de imputación o rechazo en una futura fase, nunca un cero silencioso.

**No se ofrece todavía una API universal de lotes, `resize` o conversión entre esquemas.** Esos contratos requieren una especificación de memoria, procedencia e identidad matemática adicional en IMG-F4.2/F4.3.

## 4. Corpus experimental controlado y procedencia

`scripts/generate_img_f4_fixtures.py` genera **20 PNG RGB con variación geométrica y cromática**, diez por resolución nueva. Por cada tamaño: cuatro `train`, cuatro `cal` reservadas y dos `test`. Hay dos clases etiquetadas de control (rojo/azul) y un `origin_id` distinto por muestra. No se autoriza compartir imágenes derivadas entre particiones; una comparación real posterior deberá agrupar los derivados de una misma fuente aunque cambien de resolución.

La prueba mide el transporte PNG, los filtros 0–4 y el ajuste/predicción con el motor de prototipos, **no una tasa real de generalización**. La regresión de 32×32 sigue separada y conserva el corpus IMG-F3.

**SHA-256 del manifiesto CSV F4:**

```text
ef839e6eeae0a349a75df9c1862f155acf4285e55822b55f068b49ee52eaa8e4
```

**SHA-256 del contenido de los 20 PNG** (nombre, byte nulo y contenido, ordenados lexicográficamente):

```text
ff4d06a87997488ab35c049acff6ddbbeb59b887ff19d4348a83a4a0a7f8c027
```

## 5. Evidencia disponible

| Puerta | Resultado actual | Interpretación |
|---|---|---|
| IMG-F1 contrato C23 | 9.463 aserciones PASS | Sin regresión |
| IMG-F2 contrato C23 | 197 aserciones PASS | Sin regresión |
| IMG-F3 contrato C23 | 33 aserciones PASS | Sin regresión |
| IMG-F4 contratos C23 | **51.292 aserciones PASS** | Dimensiones, esquemas, matemáticas conocidas, HWC/planar, atomicidad |
| IMG-F4 PNG real de control | 20 PNG; **499.200 comparaciones de canales PASS** | Cada byte reconstruido en orden R planar |
| IMG-F4 puertas negativas de transporte | Dos dimensiones erróneas y dos CRC alterados rechazados | PASS local |
| IMG-F4 consumo de Prototypes | 16×16: 2/2 test; 128×128: 2/2 test | PASS de integración sintética; `cal` reservada |
| Contraste independiente R↔C23 IMG-F4 | **582.890 valores** para 13 representaciones | **PENDIENTE Mac/R16/R128** |
| AppleClang, CMake/CTest, instalación y consumidor F4 | Candidato 0.4.0 | **PENDIENTE Mac** |

El oráculo `reference/run_in_RStudio_IMG_F4.R` **carga directamente las fuentes originales** `R/02_dataset_representaciones.R` de Img1616 y `R/04_representaciones_img128128.R` de Img128128; el comparador Python calcula de manera separada los atributos sobre los mismos PNG con la biblioteca C23. Se exige tolerancia absoluta **`2e-10`**, esquema y dimensión correctos, orden idéntico y ausencia de valores no finitos. No existe ninguna tabla de atributos R inventada por C. La comparación previa IMG-F3 (41 valores) y IMG-F2 (102.322 valores) continúa como regresión obligatoria.

## 6. Procedimiento reproducible en macOS / CLion

1. Conservar una copia del paquete `vMAR.Image` anterior (v0.3.0, IMG-F3 cerrado).
2. Integrar el candidato 0.4.0 en un proyecto separado o fusionar sus cambios inspeccionando modificaciones locales, sin reemplazar el trabajo vigente por accidente.
3. Confirmar las **rutas reales** a los paquetes originales de R 16×16 y 128×128 (las siguientes son referenciales):

```sh
export VMAR_PROTOTYPES_ROOT="$HOME/Desktop/vMAR.Prototypes"
export VMAR_R32_PROJECT_DIR="$HOME/Desktop/SYJ/Img3232.DSNeuralRNAS"
export VMAR_R16_PROJECT_DIR="$HOME/Desktop/SYJ/Img1616.DSNeuralRNAS"
export VMAR_R128_PROJECT_DIR="$HOME/Desktop/SYJ/Img128128.DSNeuralRNAS"
cd "$HOME/Desktop/vMAR_Proyecto/vMAR.Image"
sh scripts/validate_img_f4_macos.sh
```

El ejecutor vuelve a validar IMG-F3 y la regresión IMG-F2, realiza CMake/CTest e integración C23, genera el corpus F4 y, si dispone de R y de ambas rutas, exporta las funciones R originales y contrasta los **582.890 valores**. R requiere el paquete `png`. Sin esas referencias, la prueba F4 queda explícitamente **pendiente**.

## 7. Hoja de ruta escalable

| Fase | Objetivo | Criterio de cierre |
|---|---|---|
| **F4.1 (actual)** | Contrato multirresolución, 16/128, integración Prototypes y oráculo original R | R↔C23 582.890 PASS; AppleClang y regresiones F1–F3 PASS |
| **F4.2** | Entrenamiento, calibración, rechazo e incremental por tamaño usando corpus real y grupos de origen | Particiones train/cal/test independientes; trazabilidad y comparaciones por tamaño |
| **F4.3** | Eficiencia de memoria/tiempo, lectura por lotes y streaming, estudio de costes de 16/32/128 | Benchmark repetible, límites de memoria, no mutación de esquemas congelados |
| **F4.4** | Adaptadores visuales a `vMAR.MLP` para las experiencias MLP de Img1616 | Auditoría R–C23 de los modelos MLP y equivalencia numérica antes de adopción |
| **F4.5** | Transferencia entre resoluciones y experiencias reales multiescala | Agrupación por imagen de origen y comparaciones que separen arquitectura de escala |

El conjunto sintético rojo/azul no es un sustituto de bases reales y el 2/2 observado en ambos tamaños no debe presentarse como desempeño abierto. IMG-F3 queda cerrado; IMG-F4 se amplía por fases, sin reiniciar el proyecto ni incorporar motores ajenos al ecosistema.
