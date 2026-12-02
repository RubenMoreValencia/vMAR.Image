# IMG-F4.2-R2-O.3 — Representaciones naturales y estabilidad agrupada

**Estado:** candidato vMAR.Image 0.4.5. vMAR.Prototypes 0.3.3 sin cambios. O.2 cerrado en su alcance exploratorio según auditoría del 1 de diciembre de 2026. R3 permanece reservado.

## 1. Motivación y alcance

La evidencia de O.2 encontró 13/36 vectores espaciales distintos en 16×16 y 18/36 en 32×32; los pares idénticos entre clases fueron 143 y 90, respectivamente. La representación mixta histórica conservó 36/36 vectores distintos. El objetivo de O.3-A no es sustituir esa matemática histórica, sino comparar una representación alternativa de fotografías naturales que no dependa de una máscara de fondo claro. O.3-B estudia sensibilidad a la composición de las bases. O.3-C (vMAR.ML, vMAR.ADTR, meta-control e incremental) no se incorpora todavía.

## 2. Contratos nuevos

Los valores RGB finitos en [0,1] se interpretan como intensidad codificada, no luminancia fotométrica lineal. Para cada lado s ∈ {16,32,128}, se divide la imagen en 4×4 bloques disjuntos; cada bloque de lado b=s/4. Se usa Y=(R+G+B)/3. En cada bloque B:

- media μ = ΣY/b²;
- desviación poblacional σ = sqrt(Σ(Y−μ)²/b²);
- gradiente horizontal H = Σ|Y(r,c+1)−Y(r,c)|/[b(b−1)], sin cruces de bloque;
- gradiente vertical V = Σ|Y(r+1,c)−Y(r,c)|/[b(b−1)], sin cruces de bloque.

Se concatenan (μ,σ,H,V) por bloques en orden fila-columna (64 coordenadas). `NATURAL_RGB112` conserva las primeras 64 y agrega las medias R,G,B por cada bloque en ese mismo orden (48 más). La desviación y diferencias absolutas son descriptores elementales de textura y variación; no constituyen un detector semántico, segmentación, HOG ni invariancia demostrada. La reducción a 4×4 celdas conserva posición relativa, no todos los detalles. La magnitud de diferencias entre vecinos depende de la resolución; no se transfieren modelos o escaladores entre tamaños aun con igual dimensión. Se mantiene el mismo preprocesado PNG de R2.

| API/representación | Dim | ID por lado s |
|---|---:|---|
| `VMAR_IMAGE_REP_NATURAL64` (11), `natural` | 64 | `img{s}_natural64_v1` |
| `VMAR_IMAGE_REP_NATURAL_RGB112` (12), `natural_rgb` | 112 | `img{s}_naturalrgb112_v1` |

Ambos usan `vmar_image_multi_feature_dim`, `vmar_image_multi_schema_id`, `vmar_image_multi_extract`. Se conserva validación de layout R planar / HWC, capacidad, dimensiones, no solapamiento y valores finitos; sin escritura parcial en fallos. Media por desplazamiento respecto al primer píxel para evitar SD artificial en regiones uniformes. Contrato histórico no se cambia. No se agregan bibliotecas de aprendizaje externas. En el consumidor experimental se aplica MinMax histórico (entrenamiento exclusivo, truncado [0,1]) y ponderación `legacy` para estas nuevas representaciones. Las columnas constantes y casi constantes se reportan, no se alteran automáticamente. Prototypes ajusta centroides, calibra y decide.

## 3. Oráculos y regresiones

`tests/emit_img_f4_2_r2_o3.c`: seis patrones (blanco uniforme, rampa horizontal, rampa vertical, tablero, RGB variable, color uniforme) por cada resolución. Verifica ambos layouts, prefijo de 64, casos analíticos y fallos de contrato. `reference/compare_img_f4_2_r2_o3.py` es oráculo independiente escalar; `reference/run_in_RStudio_IMG_F4_2_R2_O3.R` es una implementación nueva en R base, no una atribución a las librerías R históricas. 2.016 comparaciones (18×112), tolerancia absoluta 2e-12. R se ejecuta obligatoriamente en el script de macOS. Las regresiones históricas F2/F3/F4 se mantienen. QA Linux no sustituye AppleClang/R ni valida rendimiento real.

## 4. Protocolo O.3-B

El manifiesto R2 original se verifica contra su lock; se comprueban SHA-256 de los PNG activos y equivalencia del manifiesto con O.2. Se descartan filas finales antes de abrir los PNG. Los 82 orígenes activos (72 conocidos y 10 de novedad de desarrollo) se mantienen agrupados en las tres resoluciones. El ejecutor rechaza orígenes incompletos, clases inconsistentes, hashes duplicados, y fuentes compartidas entre orígenes distintos (en ese caso se necesita un protocolo de componentes conexos, no dividir grupos arbitrariamente). Cada clase conocida mantiene 12 train, 6 cal, 6 dev, en cada resolución. Se evalúa partición original y cinco redivisiones estratificadas, ordenadas determinísticamente por SHA-256 de semilla/clase/origen. Semillas: 101, 211, 307, 401, 503. Novedad de desarrollo permanece fija; no es evaluación de diversidad novedosa. Todas las particiones se materializan y sellan en el plan antes de entrenar. No se incorporan los 28 orígenes finales R2 ni corpus R3.

### Diseño fijo comparativo

Se evalúan cuatro representaciones (spatial, mixed, natural, natural_rgb) bajo tres políticas O.2 y ponderación legacy; se añade spatial/base histórica (T=1, cuantiles .25,.25,.90, lambda=0 identificador de política original). No se realiza una búsqueda adicional de parámetros en esta fase.

| Política | T | qs | qm | qr | lambda |
|---|---:|---:|---:|---:|---:|
| o2_0073 | 0.5 | .25 | .25 | .90 | .7375 |
| o2_0058 | 0.5 | .25 | .25 | .90 | .775 |
| o2_0041 | 0.5 | .25 | .25 | .95 | .85 |

13 configuraciones × 6 particiones × 3 resoluciones = 234 intentos por resolución/configuración/partición (39 por partición). Se comprueban las nueve evaluaciones originales de las tres políticas mixtas contra O.2 antes de aceptar el informe. Cada nuevo modelo aprende y calibra exclusivamente con sus conjuntos designados; ninguna imagen final se consulta. `vMAR.Prototypes` exige al menos cuatro aciertos de calibración; si la calibración devuelve estado inválido, el ejecutor registra no elegibilidad por lado, no un valor cero. Otros fallos detienen el estudio. Se conservan ejecuciones válidas de otros lados. Los valores de exactitud selectiva sin ninguna aceptación se marcan indefinidos en el resumen.

## 5. Análisis

Métricas: exactitud de clase candidata (antes del filtro), cobertura correctamente aceptada (CC), rechazo estricto (RN), falsa aceptación de novedad (FA), error conocido confiado, exactitud selectiva (ES), cautela, clase, colisiones y condicionamiento. Se reconstruyen decisiones por imagen y comparan con los conteos nativos. Medias, desviación muestral y extremos sobre las cinco redivisiones elegibles, no sobre el original. Si hay un solo valor elegible, SD reportada 0 por convención descriptiva; no representa estabilidad demostrada. `paired_deltas.csv` contiene diferencia nueva − histórica bajo la misma partición y política (comparaciones contra mixed y spatial); se incluyen solo pares elegibles. Exigir cobertura de elegibilidad y revisar cada clase, no solo promedios. La reutilización de fotografías y de la clase novedosa produce dependencia entre resultados: no calcular intervalos inferenciales asumiendo 5 muestras independientes; no es validación externa ni nueva evaluación R3. No se elige automáticamente ganador. No se anticipa que las nuevas representaciones superen la mixta.

## 6. Evidencias y puertas de cierre

- `new_R_oracle.log` y `natural_fixture_c.csv` (nuevo contrato).
- `optimization/stability_plan.json`, `development_only.tsv`, `partitions/*.tsv` (protocolo).
- `results.csv`, `stability_summary.csv`, `paired_deltas.csv` (métricas y comparaciones).
- `classes.csv`, `vectors.csv`, `blocks.csv`, `ineligible.json`, `logs/`, `report.es.md` (diagnóstico).

Cierre técnico: compilación, CTest, consumidor, oráculos históricos y nuevo R↔C23; nueve reejecuciones O.2. Cierre exploratorio: auditoría de las 234 oportunidades y los resultados por clase/partición, inclusive no elegibilidad. Una posible mejora debe compararse emparejada, analizar colisiones y sensibilidad; si es insuficiente, mantener la mixta y estudiar otras representaciones o refinamiento. R3: nueva prueba final con orígenes independientes, más categorías de novedad y política congelada. Las bibliotecas publicadas no deben promoverse automáticamente.
