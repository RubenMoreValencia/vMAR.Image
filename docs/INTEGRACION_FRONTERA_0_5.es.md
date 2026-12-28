# vMAR.Image 0.5.0 · Candidato de integración

## Alcance

La base es vMAR.Image 0.4.12, referencia GitHub
`8321d4f88e1a77959ce49d54443e63109999b293`. El candidato incorpora
frontera B02–B09 al motor C, mantiene la decisión nativa y añade consumo
Python y R. Los formatos persistentes existentes se conservan. La versión
0.5.0 es un número candidato para compilación, sin etiqueta Git ni publicación.

## API

- `vmar_image_boundary_evidence_build` ordena distancias y conserva el candidato.
- `vmar_image_boundary_policy_preset` recupera b09_0, b09_1 o b09_2.
- `vmar_image_boundary_decide` devuelve acción, estado, clase aceptada y cautela.
- `vmar_image_model_boundary_decide` opera sobre un modelo cargado y obtiene
  internamente el radio de su calibración. Requiere buffers para todas las clases.
- `vmar_image_boundary_select` selecciona sobre desarrollo con restricciones.
- `vmar_image_boundary_temporal_step` filtra decisiones en orden temporal.
- `vmar_image_temporal_step` calcula cambio visual descriptivo. Los episodios
  y esquemas deben mantenerse separados por el consumidor.
- `vmar_image_boundary_risk_action` usa probabilidades y pérdidas externas.
- `vmar_image_boundary_adtr_append` registra eventos o revisiones al enlazar
  `vmar_image::boundary_adtr`, con VMAR_IMAGE_WITH_ADTR=ON.
- `vmar_image3232_reviewed_incremental_update_new` conserva el contrato
  de actualización revisada. Recalibrar por revisión mediante Prototypes.

Las estructuras de frontera siguen ABI candidata 0.x. El consumidor debe usar
cabeceras y bibliotecas de la misma compilación. Los buffers pertenecen al
consumidor. El adaptador de evidencia de bajo nivel no certifica la procedencia
del radio. Preferir la función de modelo para vincularlo con su calibración.
Consultar boundary.h para errores, umbrales y enumeraciones.

## Regla de frontera

La separación es d2 - d1 y la razón d1/d2. La distancia normalizada es
q = d1/R. Sin calibración se difiere. Se difiere si candidato y vecino
discrepan. Si q supera el radio de rechazo se rechaza. Después se comprueba
ambigüedad por empate, separación o razón. Con evidencia suficiente se
acepta hasta el radio de aceptación. En la franja restante se difiere o se
acepta con cautela según el permiso explícito. Un rechazo no demuestra novedad.

b09_2 permite cautela y usa 1.5, 3, .01 y .95. Es una referencia experimental.
Los datos sintéticos E1 registraron 191/300 novedades aceptadas por b09_2.
La evaluación nativa estricta de E1 usó la decisión base sin puerta lambda.
Se incluye una prueba funcional separada de la puerta lambda. La validación
científica externa y la selección de política por dominio siguen pendientes.

## Construcción y aceptación local

Ejecutar `REQUIRE_R=1 CC=clang sh scripts/validate_boundary_release.sh` desde
la raíz. Requiere CMake, Python 3.10+, Rscript, compilador C23 y zlib. Usa
un directorio nuevo build-boundary; para repetir pasar otra ruta inexistente.
El script verifica los archivos de dependencias fijados en lock.json, compila
y prueba los motores, instala Image y ejecuta consumidores. Dos pruebas
upstream ADTR F10 se excluyen si faltan sus artefactos de investigación.
Las pruebas propias de integración ADTR sí se ejecutan.

El oráculo R compara 1000 casos con la biblioteca C compartida.
En RStudio se puede asignar VMAR_IMAGE_BOUNDARY_LIBRARY a la ruta absoluta
de libvmar_image.dylib dentro de build-boundary/image y ejecutar
`source("reference/run_in_RStudio_BOUNDARY.R")` desde la raíz.

## Python

El módulo python/vmar_image_boundary.py usa ctypes y una biblioteca C compartida
instalada. No se distribuye el binario dentro del paquete Python. Desde la raíz
se puede instalar el adaptador con `python3 -m pip install ./python`.
La ruta de libvmar_image debe corresponder a la misma versión y arquitectura.
El adaptador expone Boundary, Policy, B09_FROZEN y NativePresets. La extracción,
entrenamiento y persistencia aún se consumen mediante la API C o los scripts
existentes. La publicación en PyPI requiere preparación de wheels y validación
de carga en cada plataforma.
