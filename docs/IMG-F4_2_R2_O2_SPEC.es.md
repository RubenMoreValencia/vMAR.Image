# IMG-F4.2-R2-O.2 — Especificación científica y técnica

## 1. Antecedente congelado

R2-O inicial: 108 configuraciones, 324 evaluaciones, 54 registros Pareto (18 objetivos distintos: 7, 5 y 6 para 16, 32 y 128), ninguna configuración no elegible. Las evidencias suministradas (`plan.json`, `results.csv`, `development_only.tsv`, `selection.lock.json`) se comprobaron localmente: 324 filas válidas y 14 configuraciones semilla distintas. Esta fase usa exclusivamente los 82 orígenes activos de R2: entrenamiento 36, calibración 18, desarrollo conocido 18, novedad de desarrollo 10. Se excluyen los 28 orígenes finales. La separación por origen se conserva entre escalas.

## 2. Hipótesis

H1: una exploración local de parámetros alrededor de soluciones no dominadas puede encontrar puntos no dominados nuevos en el mismo escenario de desarrollo. H2: ajustar contribuciones relativas de familias puede reducir solapamiento de prototipos. H3: una frontera geométrica parametrizada puede evitar falsas aceptaciones manteniendo cobertura. Son hipótesis, no resultados confirmados. R2-O.2 no estima generalización por sí mismo.

## 3. Ponderación relativa normalizada

Para el vector MinMax (ajustado exclusivamente con entrenamiento) compuesto de bloques de dimensiones d_b y D=sum(d_b), asignar multiplicadores m_b>0. El modo `custom_AAA_BBB_CCC` usa enteros canónicos de 25 a 400 (centésimas), para contenido (píxeles o ambos bloques), color, espacio, respectivamente. Para cada bloque:

    f_b = m_b sqrt(D / (d_b sum_j m_j^2))
    z_b = f_b * phi_b
    sum_b d_b f_b^2 = D

El peso de contenido es compartido por ambos bloques en 128; cada bloque contribuye por separado al denominador. Mantener esta identidad no garantiza varianzas reales iguales, pero elimina cambios de escala dimensional global introducidos por el nuevo perfil. Los perfiles históricos legacy, balanced, color_focus y structure_focus no cambian; su conversión a custom es una transición de perfil, no necesariamente una perturbación pura de un único coeficiente. El sufijo canónico del esquema distingue la transformación. No se altera la definición de descriptores R.

## 4. Búsqueda adaptativa determinista

Recrear el manifiesto activo desde R2 y contrastar hash con el plan anterior; comprobar todas las claves de configuración y la contabilidad de resultados. Recalcular dominancia por resolución sobre los cuatro objetivos: maximizar cobertura correcta y rechazo estricto, minimizar falsa aceptación novedosa y error conocido confiado. Conservar un representante determinista por vector de objetivos, desempate lexicográfico de parámetros; deduplicar configuraciones entre escalas. Reejecutar cada semilla en C23 y contrastar esquema, dimensión y ocho métricas con tolerancia absoluta 1e-12. Ningún candidato histórico no reproducido ingresa en la frontera actual.

Cada ronda usa una instantánea de los líderes Pareto de las ejecuciones reproducidas/nuevas; alterna resoluciones y líderes, rota ejes de perturbación, propone vecinos no ensayados, excluye configuraciones históricas elegibles y respeta el presupuesto. Los ejes son temperatura, cuantiles independientes de score/margen/radio, lambda y pesos relativos por familia. La primera ronda emplea pasos de 0.10 en cuantiles y 0.15 en lambda (y propuestas absolutas desde política original), temperaturas multiplicadas/divididas por dos, pesos en pasos de 50 centésimas. Se refina el paso por ronda con mínimos establecidos en código. Los candidatos se evalúan siempre en las tres resoluciones; los padres de sensibilidad provienen de la ronda anterior o semillas. El parámetro `lambda=0` significa política original, no radio cero. Los límites de búsqueda son decisiones iniciales: T [0.125,8], cuantiles [0.025,0.975], lambda positivo [0.5,1.5], pesos [0.25,4].

El resultado actual es una frontera de configuraciones efectivamente ejecutadas. El informe también calcula nuevos puntos no dominados en la unión con el historial, una comparación descriptiva. No se impone una función escalar ganadora ni se usa la prueba final para selección. Un presupuesto finito no garantiza un óptimo global. Empates agregados no implican igualdad caso a caso.

## 5. Diagnóstico y trazabilidad

`trace.json` registra cada intento, padre, eje, ronda, parámetros, estado y resolución que motivó la propuesta. `sensitivity.csv` contiene diferencias emparejadas de ocho métricas por resolución; el cambio de un perfil ponderado puede modificar simultáneamente varios factores efectivos. `blocks.csv` y `vectors.csv` conservan conteos de atributos constantes/casi constantes y colisiones exactas de vectores ponderados por partición; el límite cuadrático del auditor se mantiene. `classes.csv` registra decisiones por clase. Los logs contienen decisiones individuales. Los fallos de calibración se registran; otros errores detienen el procedimiento. Plan, binario y archivos históricos tienen huellas SHA-256 registradas; estas no prueban por sí solas la autenticidad de datos anteriores a su registro.

## 6. Validación y límites

La prueba sintética genera datos, ejecuta R2 y R2-O smoke, elimina físicamente los PNG finales antes de la optimización, ejecuta dos búsquedas O.2 idénticas de 18 intentos y tres rondas y verifica igualdad de rastros, ausencia de repetición de configuraciones históricas elegibles y de intentos duplicados, precedencia de padres y los 10 factores de bloque de un perfil custom mediante fórmula independiente. Se rechazan pesos inválidos. Las pruebas heredadas de Prototypes e Image se mantienen. La fuente de Prototypes 0.3.3 permanece sin cambios; la ampliación C23 se encuentra en el consumidor experimental Image, no en la API pública de la biblioteca.

Cierre local: compilación Linux y regresiones CTest. Puerta siguiente: AppleClang/macOS, oráculos R↔C23 y ejecución del corpus real R2 con el manifiesto activo. La evaluación de estabilidad sobre nuevas particiones agrupadas de desarrollo, nuevos descriptores espaciales de fotografía natural, refuerzo incremental y observación/meta-control vMAR.ML quedan pendientes. No se declara R3 cerrado ni se publica ninguna biblioteca.
