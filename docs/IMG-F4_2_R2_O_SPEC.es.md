# IMG-F4.2-R2-O — Optimización exploratoria multirresolución

Estado: candidato de desarrollo 0.4.3. Base: IMG-F4.2-R2, Image 0.4.2; motor candidato Prototypes 0.3.3 a partir de 0.3.2. No se modifica R2 ni se publica automáticamente el motor. No requiere nuevos datos hasta R3.

## Diagnóstico y objetivos

La auditoría R2 encontró geometrías observables coincidentes en la representación espacial de 16 y 32 píxeles, y 17/18 clases candidatas correctas para la representación mixta en cada resolución final. Los resultados alternativos finales son retrospectivos; NO son datos para seleccionar R2-O. R2-O explora exclusivamente train/cal/dev/novelty_dev de R2 y no lee PNG finales. Los valores originales de R2 y su selección sellada se mantienen.

Objetivos: aumentar cobertura correctamente aceptada; reducir falsas aceptaciones y errores conocidos; distinguir cautela de rechazo estricto. La comparación final será R3 con orígenes y clases de novedad nuevos, políticas congeladas y baseline pareado.

## R2-O1: diagnóstico de atributos

El consumidor informa dimensión, número de columnas constantes y casi constantes (rango positivo <= 1e-12 * max(1, |min|, |max|)), y multiplicador de cada bloque. Cuenta vectores distintos y pares con igualdad exacta entre clases, tras MinMax y ponderación, por partición activa. No modifica la máscara histórica ni corrige silenciosamente las columnas casi constantes. El diagnóstico exacto cuadrático se omite para particiones de más de 2000 filas; no se afirma que las representaciones sean escalables indefinidamente.

## R2-O2: ponderación

Los extractores históricos se mantienen y MinMax se ajusta exclusivamente en TRAIN. Para una representación mixta de dimensión D, B familias y dimensión d_b de cada familia, se transforma cada coordenada normalizada por f_b. Legacy: f_b=1. Balanced: f_b=sqrt(D/(B*d_b)). Color_focus: factor balanced multiplicado por 2 para color. Structure_focus: balanced multiplicado por 2 para espacio y bloques. Estos son perfiles iniciales experimentales, no valores óptimos. La contribución euclidiana cuadrática de cada familia queda multiplicada por f_b^2. Balanced iguala la contribución esperada por dimensión de familia bajo igual variación por coordenada; no garantiza igual varianza real. Los perfiles focales aumentan también la escala global, por eso se explora temperatura y se recalibra cada configuración. Las ponderaciones se aplican por igual a TRAIN, CAL y DEV. El schema añade un sufijo específico para cada perfil; el esquema histórico se conserva en legacy.

Familias: 16: píxeles 768, color 33, espacio 12; 32: 3072, 22, 10; 128: color 22, espacio 10, bloques4 48, bloques8 192. Color y spatial se ensayan sin ponderación adicional. No se incorpora un extractor nuevo de fotografías naturales ni un motor de aprendizaje adicional. Se estudiará si hace falta después de la auditoría real de colisiones.

## R2-O3: política geométrica general

En Prototypes se añade `vmar_proto_decide_geometric(model, calibration, query, lambda, out)`. Primero llama a `vmar_proto_decide`; si acepta con confianza, exige además d <= lambda*r. Si falla, devuelve REJECT y razón 5 (`VMAR_PROTO_REASON_GEOMETRIC_GATE`). Cautela y rechazo heredados permanecen intactos. Por tanto lambda no relaja una cautela previa ni transforma por sí mismo una cautela en aceptación. Lambda debe ser finito y positivo; 0 es una opción del consumidor experimental para invocar la política original, no un lambda válido en la API. Radio cero admite distancia cero para aceptación. No modifica modelos, calibración, puntuaciones ni clase candidata. La nueva API se limita a modelos estáticos calibrados: no se extiende aún a revisiones incrementales. Se conserva la estructura ABI existente y se agrega un valor de razón, sin renumerar valores anteriores. Se trata de una ampliación candidata del motor general, no de una regla matemática propiedad de Image.

## R2-O4: exploración

`core` evalúa seis perfiles (color/spatial legacy, mixed legacy/balanced/color_focus/structure_focus), temperaturas 0.5,1,2; políticas base (0.25,0.25,0.90) y conservative (0.40,0.40,0.70); lambda 0,1,1.25. Total: 108 invocaciones, hasta 324 resultados resolución-configuración. `extended`: 6*5*6*5=900 invocaciones, hasta 2700 resultados (temperatura .25,.5,1,2,4 y lambda 0,.75,1,1.25,1.5; las seis políticas R2). `smoke` solo 36 invocaciones (temperatura 1). El orquestador Python compara resultados y no aprende modelos. El motor nativo ajusta, calibra y decide. La calibración exige mínimo cuatro aciertos en CAL según R2. Si el motor devuelve estado no válido al calibrar, se registra la invocación completa como no elegible. Otros errores detienen el flujo. Se conserva resultado por configuración, tiempo de pared de la invocación completa (no latencia individual), logs y frontera Pareto por resolución. La frontera maximiza cobertura correcta y rechazo estricto, minimiza falsa aceptación y aceptación errónea conocida. Conserva empates y no elige automáticamente un óptimo. Los extremos de métricas no necesariamente pertenecen a la misma configuración. La comparación de baselines legacy ejecutados verifica conteos y schema con la selección R2. R2-O no evalúa TEST ni NOVELTY finales, ni ajusta a partir de sus imágenes; la prueba final previamente observada motivó hipótesis, no confirmación.

## Evidencias

SHA-256 de selección y manifiesto, plan completo, manifiesto limitado a desarrollo, hashes de todos los PNG activos, logs, results.csv, pareto.csv, ineligible.json y report.es.md. El manifiesto completo se usa únicamente para comprobar su hash y separar filas; los archivos de imágenes finales no se leen. Las pruebas del candidato eliminan los PNG finales sintéticos antes de ejecutar el explorador. La auditoría de la ponderación y del veto comprueba coeficientes y decisiones a partir de registros. Los oráculos originales en R se conservan como regresión; no representan una equivalencia histórica del nuevo perfil ponderado.

## Cierre y siguientes pasos

CMake/CTest de ambos motores, consumidor externo, regresiones R y ejecución real DEV son puertas del candidato. Luego analizar los logs BLOCK y VECTOR; comparar perfiles y restricciones operativas; evaluar repetición por orígenes y más clases novedosas; estudiar una máscara fotográfica diferente solo si los datos la justifican. R2-O5 (refuerzo/observación dinámica), R3 y extensión incremental de la política quedan pendientes. No se publica Prototypes 0.3.3 hasta validar su contrato y decidir promoción separadamente.
