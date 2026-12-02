# O.5-F.1/F.2 — Observación dinámica de revisiones confirmadas

Candidato vMAR.Image 0.4.10. Se mantiene vMAR.Prototypes 0.3.5 y el código fuente de vMAR.ML 0.1.0 aportado en vMAR_Proyecto.zip, sin cambios matemáticos. La copia de ML incluida es el proyecto aportado (sin archivos .DS_Store); su presencia no implica una publicación nueva ni un cambio en su ABI.

## Principio arquitectónico

Observar no es intervenir. X_t=(centroides, conteos), K_t=(umbrales, radios), U_t=política, Y_t=(reconocimiento candidato, cobertura correcta, rechazo estricto, falsa aceptación, error conocido confiado, exactitud selectiva). Las tres primeras estructuras se recuperan de las proyecciones nativas verificadas mediante checkpoints; Y_t se reconstruye a partir de las decisiones de desarrollo ya registradas. No se leen PNG ni datos finales/R3. Los seis indicadores tienen orientación diferente: la norma del cambio no equivale a mejora.

## Contrato público

`scripts/vmar_image_observation.py` es un módulo importable, instalable en `share/vmar_image/explore` mediante CMake. `NativeObserver(library)` llama al símbolo C `vmar_ml_norm2` usando ctypes; valida los vectores y contrasta cada salida con `math.hypot`. `observe_revisions(root,reader,checkpoint_reader,library,output,parent_catalog,profiles=None,sides=None)` verifica el linaje, el catálogo padre, la recuperación de cada checkpoint y su proyección; usa únicamente estados confirmados con calibración, espacio y política fijos, misma evaluación y clases ordenadas. `--profile` y `--side` repetibles. Filtrar no modifica los resultados originales. Se exige directorio de salida nuevo, ajeno a las fuentes. Las huellas son controles de integridad, no autenticación criptográfica.

El contrato de `vmar_ml_trace` exige intentos con requested_step/effective_step positivos. Los eventos incrementales no registran esos pasos; no fabricamos intentos, gradientes, pérdida, energía, tiempo de optimizador ni etiquetas de régimen. La integración F12 usa el cálculo nativo existente de normas y construye una capa de observación específica de revisiones confirmadas. No es una ejecución de M03/M05, meta-control ni intervención. Se podrá diseñar posteriormente un contrato genérico de eventos observados sin esos requisitos.

## Magnitudes

- Desplazamiento global ||P_t-P_(t-1)||_2, por clase y familia. Las contribuciones cuadráticas de las familias cierran la norma cuadrática de la clase. Familia de peso nulo: desplazamiento nulo. La norma absoluta de P_t también se registra descriptivamente.
- Desplazamiento de radios y umbrales: normas independientes, sin mezclar sus unidades con centroides.
- Cambio del vector Y: diferencias firmadas, norma descriptiva solo sobre componentes definidos en ambos estados; la exactitud selectiva sin aceptaciones se mantiene ausente, no cero. No se atribuye causalidad a una magnitud aislada.
- Por observación: q-q_min, m-m_min, G=lambda*r-d, d/r si r>0. Si lambda=0 (compuerta desactivada), G no se define. Bajo política fija, delta G=lambda*delta r-delta d; si cambia clase candidata, cambia la frontera comparada y se marca explícitamente.
- Diferencia de separación entre pares de clases y contribuciones por familia. Solo se observa la fotografía de referencia explicada en O.5-E de cada trayectoria; no se inventan explicaciones para el resto.
- Los índices de revisión indican orden de eventos, no tiempo físico ni tiempo de optimización.

## Evidencia de salida

`states.json`, `transitions.csv`, `class_telemetry.csv`, `family_telemetry.csv`, `state_cases.csv`, `paired_cases.csv`, `separation.csv`, `norm_inputs.csv`, `observation_receipt.json`. La última conserva las huellas de código binario/linaje/plan y archivos generados. Las normas registran sus vectores de entrada, dimensión, valor nativo y referencia Python. El oráculo base R `reference/run_in_RStudio_IMG_F4_2_R2_O5_F12.R` reconstruye normas mediante suma de cuadrados escalada, métricas emparejadas, identidades de descomposición y márgenes. No usa un motor de aprendizaje.

## Evidencia local real

Fuente: `run-mX0CCx/continuity` y catálogo padre `run-T9xgad/catalog`. 18 estados, 12 transiciones, 36 cambios de centroide por clase, 180 desplazamientos por familia, 396 filas de decisión, 264 pares, 36 separaciones temporales, 282 normas ML nativas. Máximo error frente a Python 8.881784197001252e-15. Una selección aislada (sin vertical, 128) conserva 3 estados, 2 transiciones, 66 filas de decisión, 44 pares, 47 normas. La prueba sintética con dos representaciones (64 y 112) incluye 264 normas y 108 pares; rechaza vectores no finitos, evidencia alterada y sobrescritura.

Rscript no está instalado en el entorno Linux de preparación; el oráculo R está preparado pero no ejecutado aquí. Ejecutar el wrapper macOS para cerrar la portabilidad y el oráculo. F.3 diagnóstico formal, F.4 intervención sobre políticas, F.5 persistencia de alternativas, F.6 nuevas trayectorias permanecen pendientes.
