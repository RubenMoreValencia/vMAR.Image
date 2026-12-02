# Inventario funcional consolidado O.5 (0.4.12)

## Motores C23

| Biblioteca | Contratos públicos | Responsabilidad |
|---|---|---|
| Prototypes 0.3.5 | prototypes.h, calibration.h | Ajuste, descripción, predicción, calibración y decisiones |
| Prototypes | persistence.h | Snapshot estático VMARPT01, lectura/escritura, identidad |
| Prototypes | incremental.h, recalibration.h, checkpoint.h | Ledger, actualización copy-on-write, calibración por revisión, checkpoint completo |
| Image 0.4.12 | features3232.h, multires.h, png3232.h, png_multi.h, dataset3232.h | Transporte, representación y normalización |
| Image | decision3232.h, evaluation.h, exploration.h | Integración visual, decisiones, métricas, perfiles y pesos |
| Image | persistence.h | VMARIM01, descripción, transformación y decisión; decide_lambda y save_lambda |
| Image | interpretation.h | Explicaciones y separación discriminativa |
| Image | checkpoint.h | VMARIE01, begin/update/recalibrate/save/load/export |
| ML 0.1.0 | metrics.h, trace.h, regimes.h, frontier.h, base.h, evaluation.h, ffi.h, meta_control.h, meta_execution.h | Contratos propios; en O.5-F se utiliza norm2 para observación de revisiones confirmadas, no trazas inventadas de optimización |

Los encabezados detail/ son internos. APIs completas y firmas en headers; compilación CMake; consumidor externo en examples/consumer. Las funciones públicas se utilizan sin motores externos de aprendizaje. ZLIB transporta PNG, Python coordina contratos y R actúa como oráculo independiente.

## Gestión funcional Python (módulos instalados en share/vmar_image/explore)

| Módulo | Entradas públicas principales | Salidas |
|---|---|---|
| vmar_image_explore | profile, evaluate, summarize, pareto, paired_compare | Experimentos finitos, resultados y frontera |
| vmar_image_catalog | build_catalog, Catalog.query/select/retrieve/export/verify/detail/compare/explain/save_selection | Generaciones estáticas, métricas por ámbito y consultas |
| vmar_image_revisions | RevisionLibrary.query/retrieve/compare/verify, run | Checkpoints y linaje incremental |
| vmar_image_observation | NativeObserver.norm, observe_revisions | Estados, transiciones, telemetría de clases/familias, fronteras |
| vmar_image_intervention | diagnose_transition, diagnose_boundaries, geometric_feasible_interval, replay_policy, diagnose_policy_sensitivity, select_alternatives, explore | Diagnóstico, propuestas finitas y evaluación nativa o de evidencia |
| vmar_image_policy_library | build_policy_library, PolicyLibrary.query/select/retrieve/export/verify, compare_trajectories | Alternativas estáticas persistidas, evidencias, trayectorias explícitas y selección |

## Consumidor de ejemplo

```python
from vmar_image_policy_library import PolicyLibrary, compare_trajectories
from vmar_image_revisions import RevisionLibrary
p = PolicyLibrary('policy_library', 'stage/bin/vmar_image_snapshot')
print(p.verify())
print(p.query())
print(p.select(['natural_rgb_ablate_3',128,2], [['correct_coverage','max']], {'false_accept':{'max':0}}))
archivo = p.retrieve('sin_v_r2')
p.export('sin_v_r2','modelo_operativo.vmar')  # destino nuevo
```

Los IDs son específicos de la solicitud de ejemplo. Para una comparación posterior, consultar `request.json` de la generación, construir `RevisionLibrary` con el linaje original y ambos lectores y llamar `compare_trajectories(lib,p,solicitud_de_grupo)`. El consumidor puede conservar el resultado como nueva evidencia. No debe editar generaciones cerradas. La política alternativa se recupera como `.vmar`; continuar aprendizaje utiliza el `.vmei` padre y su contrato propio. Para persistir una política arbitraria sin evidencia experimental, usar la API nativa `save_lambda`; para registrarla sin métricas verificadas usar `build_catalog(...,standalone=[...])`.

## Regla de evolución

Una configuración nueva no exige una función nueva. Una nueva investigación tampoco obliga a versionar el motor. Solo nuevas operaciones matemáticas generales reutilizables o correcciones de contratos justifican ampliar el núcleo. Publicar y versionar los repositorios requiere un acto separado. El cierre funcional no es evidencia de superioridad general ni de confirmación R3.
