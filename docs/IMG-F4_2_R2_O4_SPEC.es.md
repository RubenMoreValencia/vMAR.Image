# IMG-F4.2-R2-O.4 — Contrato de exploración funcional y optimización robusta

**Candidato 0.4.6; Prototypes 0.3.3 sin cambios.** La experimentación forma parte de las capacidades reutilizables del ecosistema. Los perfiles de referencia de O.2/O.3 son configuraciones editables, no resultados óptimos universales. R3 sigue reservado.

## Responsabilidades y API

- `vmar_image_multi_feature_dim`, `vmar_image_multi_schema_id`, `vmar_image_multi_extract`: representación (histórica y natural64/RGB112).
- `vmar_image3232_minmax_fit/apply/model_schema`: transformación ajustada solo en TRAIN. No se modifica el contrato de MinMax histórico.
- `vmar_image_natural_weights_parse`, `vmar_image_natural_weight_factors`, `vmar_image_natural_weight_apply`, `vmar_image_natural_weight_schema`: pesos por familia, aplicado **después** de MinMax en TRAIN/CAL/DEV/consulta. El esquema incorpora los pesos y la identidad del MinMax ajustado. El mismo transformador se aplica a todas las observaciones.
- `vmar_image_policy_preset/validate/model_config/calibration/decide`: perfiles, controles explícitos y adaptadores de Prototypes. Inicialice `struct_size` en todos los structs. `model_config` toma prestado catálogo y esquema; el consumidor debe conservarlos hasta que `vmar_proto_fit_new` los consuma. `vmar_image_policy_decide` aplica solo la política de decisión (lambda); no modifica retrospectivamente temperatura ni cuantiles del modelo/calibración. Cambiar representación, pesos o temperatura exige reconstruir ajuste/calibración; cambiar cuantiles/min_correct/allow_cautious exige recalibrar; cambiar únicamente lambda puede reutilizar un modelo calibrado.
- `vmar_proto_fit_new`, `vmar_proto_calibrate_new`, `vmar_proto_calibration_describe`, `vmar_proto_decide`/`vmar_proto_decide_geometric`: matemática del aprendizaje y decisión, en Prototypes. Las puntuaciones no se reinterpretan como probabilidades calibradas.
- `vmar_image_evaluate` y `vmar_image3232_evaluate_decisions`: evaluación. La matriz de confusión y las decisiones individuales se conservan en logs.

API nueva instalada: `<vmar_image/exploration.h>`. El ejecutor nativo `img_f4_2_r2_o_experiment` se instala incluso con pruebas desactivadas. Los módulos Python de orquestación se instalan en `share/vmar_image/explore`; Python no entrena, no calcula centroides ni decide.

## Ponderación natural

Orden canónico de multiplicadores: media local, desviación local, gradiente horizontal, gradiente vertical, RGB local. Cada número es entero de 0 a 400 (centésimas). Natural64 exige RGB=0. Al menos un multiplicador es positivo. Ejemplo: `nw_100_100_150_075_000` = (1,1,1.5,.75,0). Cero permite ablación. En RGB112 la familia RGB tiene 48 coordenadas; las otras cuatro, 16 cada una. En Natural64 las cuatro tienen 16. Para cada familia b:

`f_b = m_b * sqrt(D / (d_b * sum_j m_j^2))`, `z_i=f_b*x_i`.

Se preserva `sum_b d_b*f_b^2 = D`, no la norma real ni la varianza de cada imagen. Los cuatro atributos por bloque están intercalados, los 48 RGB están al final. `legacy` significa identidad, no se reescribe su esquema. Pesos equivalentes por un factor común pueden generar esquemas distintos (no se confunden silenciosamente). Los factores no son aprendizaje supervisado en sí; se exploran a partir de las métricas.

## Perfiles y exploración

- `o2_0073`: T=.5, qs=qm=.25, qr=.9, lambda=.7375.
- `o2_0058` (perfil de partida para `profile()` en Natural64): T=.5, qs=qm=.25, qr=.9, lambda=.775.
- `o2_0041`: T=.5, qs=qm=.25, qr=.95, lambda=.85.
- `r2_base`: T=1, qs=qm=.25, qr=.9, lambda=0 (regla histórica sin veto).
- Todos tienen `min_correct=4`, `allow_cautious=1` por defecto. No se promueve un perfil por los resultados de un único fold. El usuario controla todos estos valores; `lambda=0` es un selector de política, no un radio físico cero.

`examples/o4_profiles.json` contiene 24 configuraciones iniciales editables: 9 referencias O.3, 6 variaciones geométricas, 9 ablaciones. `--profiles` reemplaza el conjunto inicial; use identificadores nuevos cuando cambie un perfil histórico. `--budget 0` solo evalúa la lista; por defecto 12 propuestas adicionales, una por iteración, a partir de líderes Pareto con selección determinista de resolución, objetivo y perturbación. Puede agotarse antes si no hay propuestas nuevas o candidatos completos. No garantiza el óptimo global. Las propuestas de cambio de perfil legacy→ponderado alteran más de una contribución; los pesos normalizados comparten denominador. Los objetivos se editan con `--objectives`, diccionario JSON `nombre: min|max`. Nombres permitidos: correct_mean, correct_min, reject_mean, false_max, wrong_max, candidate_mean, correct_sd, selective_mean. El perfil y la dirección de objetivos no se infieren de la prueba final.

## Protocolo robusto O4 real

Verifica la huella del R2 lock, filtra R2 a DEV, verifica las imágenes activas, reconstruye y compara SHA256 de las cinco particiones O3. Repite 9 perfiles históricos × 5 folds × 3 resoluciones (135 filas si se usa la lista por defecto y las anteriores elegibles). No usa la partición original para optimizar, ni los 28 orígenes finales R2. El ejecutor se niega a recibir test/novelty finales. Los diez orígenes de novedad son los mismos en todos los folds. No se interpretan los folds como independientes. No se modifica el motor para forzar elegibilidad.

Por defecto: 24 configuraciones iniciales + hasta 12 adaptativas, 5 folds, 3 resoluciones = hasta 540 oportunidades. Se registra toda calibración no elegible. Solo candidatos completos en los cinco folds de la resolución entran en su frontera de Pareto. Se maximizan correct_mean, correct_min y reject_mean; se minimizan false_max y wrong_max. Los resúmenes parciales son diagnósticos, no competitivos. Exactitud selectiva indefinida cuando no hay aceptaciones: se registra el número de folds definidos; no se imputa. Si se elige selective_mean como objetivo se usa únicamente cuando existe valor definido, revisar su denominador. Los extremos de una frontera pueden pertenecer a perfiles diferentes.

## Funcionalidad importable

`vmar_image_explore.profile`, `validate`, `weight_name`, `evaluate`, `summarize`, `pareto`, `paired_compare`, `proposals`; `run_img_f4_2_r2_o4.execute` admite candidatos, semillas, presupuesto, objetivos y manifiesto activo. `evaluate` espera manifiestos auditados agrupados DEV con las tres resoluciones, verifica hashes activos y retorna 5 colecciones: resultados, fallos, clases, vectores, bloques/familias. El consumidor controla el directorio de logs y la procedencia; para el experimento R2 real se debe usar el CLI de O4, que también comprueba las huellas históricas y la exclusión de finales. No es aún un empaquetado pip ni una API pública de persistencia de modelos. Para otros dominios se consume Prototypes directamente; no se duplica su implementación.

## Observación vMAR.ML

`observe_o4_vmar_ml.py` es opcional. Utiliza `vmar_ml_norm2` del contrato `vmar_ml/metrics.h`, validado contra la norma independiente, sobre los cambios de objetivos robustos de una configuración hija respecto a su padre. Conserva también las diferencias firmadas. No confunde la norma con mejora ni con desplazamiento de parámetros del modelo, gradiente, tiempo de integración, pérdida de entrenamiento o control. La API `vmar_ml_trace_append_attempt/state` requiere estados confirmados y propuestas aceptadas/rechazadas; el árbol Pareto no define aún esa semántica. Regímenes, trazas M03-M05 e intervención quedan para un contrato explícito posterior. No se cambia ni se incluye un motor ML nuevo; el adaptador consume la biblioteca compartida existente.

## Evidencia y límites

`plan.json`, `profiles.json`, `trace.json`, `results.csv`, `robust_summary.csv`, `pareto.csv`, `paired_deltas.csv`, `sensitivity.csv`, `classes.csv`, `vectors.csv`, `blocks.csv`, `ineligible.json`, manifiestos y logs. Opcional `ml_observations.json`. No hay promoción automática ni lock R3. Los resultados reales O4 requieren ejecución en el equipo investigador y un nuevo corpus independiente para R3. El oráculo R nuevo debe ejecutarse en macOS; QA Linux usa comparaciones independientes en Python y contratos C23. La integración incremental de nuevos esquemas ponderados requiere validación específica antes de producción. La CI remota heredada depende de una revisión publicada de Prototypes compatible; esta entrega no publica ni actualiza repositorios remotos.

## Perfiles operativos de referencia por finalidad (O3)

`vmar_image_reference_profile` y `reference_profile(side,intent)` retornan una configuración editable, sin aprendizaje implícito. Por defecto Python usa `intent='reference'`: Natural64 en 16/32 y Natural RGB112 en 128, política o2_0058. En las cinco redivisiones O3, CC media=43,33/43,33/33,33%, FA máxima=0/0/0%, error conocido máximo=5,56/5,56/0%. El objetivo `selective` usa mixta o2_0073: cero FA y error conocido en las cinco redivisiones de cada resolución; cobertura media 24,44/24,44/25,56%. El objetivo `coverage` usa Natural64 o2_0041: CC media 57,78/52,22/54,44%, FA máxima 30/20/20%. Se eligen como referencias explícitas por finalidad, no como óptimos absolutos ni garantías en imágenes futuras. Todos retornan ponderación identidad (`legacy`). Los consumidores pueden construir políticas nuevas o redefinir la finalidad. R3 requiere congelación y validación independientes.
