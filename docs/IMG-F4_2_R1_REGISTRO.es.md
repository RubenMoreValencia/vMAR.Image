# IMG-F4.2-R1 — Registro congelado del primer experimento real

**Investigador:** Dr. Rubén Alexander More Valencia  
**Fecha:** 1 de diciembre de 2026  
**Base:** Caltech-101, fotografías originales derivadas a 16×16, 32×32 y 128×128.  
**Estado:** ejecutado y auditado; hallazgos exploratorios conservados, no optimizados sobre la prueba.

## Datos y correspondencia

- **135 fotografías** seleccionadas de la fuente pública, con sus 405 imágenes PNG derivadas.
- Por cada resolución: `train=60`, `cal=30`, `test=30`, `novelty=15`; catálogo `10,20,30` y clase novedosa `99`.
- Catálogo de clases conocidas del kit Caltech: aviones, motocicletas y girasoles; novedad: cámaras.
- SHA-256 del manifiesto auditado: `5092e9dbe26775dfa2d122a68f641209e148328b2ba52333a81bf8d82583f325`.
- QA matemática original IMG-F4.1 conservada: 582.890 comparaciones R↔C23, error máximo `1.02e-13`.

## Resultado observado, sin reinterpretar

| Resolución | Conocidas aceptadas con confianza | Correctas entre esas aceptaciones | Desconocidas aceptadas con confianza | Desconocidas en cautela | Desconocidas rechazadas | Exactitud selectiva global |
|---|---:|---:|---:|---:|---:|---:|
| 16×16 | 20/30 | 19/20 | 13/15 | 1/15 | 1/15 | 57,58 % |
| 32×32 | 20/30 | 17/20 | 11/15 | 3/15 | 1/15 | 54,84 % |
| 128×128 | 16/30 | 13/16 | 12/15 | 1/15 | 2/15 | 46,43 % |

La métrica `selective_accuracy` se define como **aceptaciones confiadas correctas de clases conocidas / todas las aceptaciones confiadas**; no equivale al acierto condicionado solo a conocidas. La baja tasa de rechazo de novedad y la frecuente aceptación confiada de fotografías de cámaras son el problema funcional registrado para R2.

Las representaciones cromáticas no son dimensionalmente idénticas: 16×16 tiene 33 atributos; 32×32 y 128×128 tienen 22 y contratos R específicos. Los resultados no permiten atribuir exclusivamente a la resolución una diferencia observada.

## Invariantes

1. **No modificar ni reentrenar sobre la prueba R1.** Esta evidencia es la referencia observada.
2. R1 no demuestra generalización universal; solo una primera medición sobre categorías seleccionadas, una clase novedosa y grupos de foto-origen sin garantía de independencia de sesión.
3. Los criterios PT-F2 R1 originales (`score=.25`, `margin=.25`, `radius=.90`) no se ajustarán retrospectivamente usando su prueba.
4. R2 requerirá nuevas fotografías originales (SHA-256 disjunta), desarrollo y prueba final separados, y novedad de una clase distinta en cada uno.

**Decisión de investigación:** abrir IMG-F4.2-R2 — Optimización de representación, calibración y rechazo, preservando esta línea base sin sobrescribir sus resultados.
