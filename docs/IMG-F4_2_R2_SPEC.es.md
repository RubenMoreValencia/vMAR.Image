# IMG-F4.2-R2 — Optimización auditable de representación, calibración y rechazo

**Investigador:** Dr. Rubén Alexander More Valencia  
**Biblioteca:** `vMAR.Image` C23 candidato `0.4.2`, consumidora de `vMAR.Prototypes` C23.  
**Fecha:** 1 de diciembre de 2026  
**Estado:** implementación y QA local sintética satisfactoria; comparación independiente con fotografías Caltech-101 nuevas y AppleClang/macOS **pendientes**.

## 1. Objetivo y relación con R1

El primer experimento real [IMG-F4.2-R1](IMG-F4_2_R1_REGISTRO.es.md) identificó una brecha: múltiples imágenes de la categoría novedosa *cámara* fueron aceptadas como conocidas. La correspondencia R↔C23, la integración de `vMAR.Prototypes` y los invariantes de IMG-F1 a IMG-F4.1 permanecen congelados. R2 no pretende modificar los motores; define un experimento de **selección controlada** de representaciones y cuantiles de decisión usando exclusivamente los resultados del motor matemático existente.

La hipótesis a contrastar es que la combinación de representación y política PT-F2 seleccionada mediante un conjunto de desarrollo puede mejorar el equilibrio entre reconocimiento confiado y **no aceptación confiada** de una categoría ajena, respecto a una política predefinida. Los resultados deben interpretarse por resolución y con la misma advertencia de independencia fotográfica de Caltech-101. No se supone de antemano qué representación o tamaño será superior.

## 2. Seis particiones obligatorias

El protocolo de anotaciones conserva el encabezado CSV:

```csv
sample_id,origin_id,source_id,side,split,class_id,png_path,provenance,label_reviewed
```

Las particiones aceptadas en `--protocol r2` son:

| `split` | Intervención permitida | Restricción |
|---|---|---|
| `train` | Entrena prototipos y ajusta MinMax | Clases conocidas, al menos 2 orígenes/clase. |
| `cal` | Calibra PT-F2 desde conocidas | Al menos 2 orígenes/clase; nunca entrena MinMax. |
| `dev` | Compara representaciones y políticas con conocidas | Al menos 1 origen/clase; no participa en fitting/calibración. |
| `novelty_dev` | Compara no aceptación confiada de la primera clase novedosa | Clase fuera del catálogo de entrenamiento. |
| `test` | Prueba final de conocidas tras sellar la política | Al menos 1 origen/clase; permanece inaccesible al evaluador durante desarrollo. |
| `novelty` | Prueba final con clase novedosa **distinta de la de desarrollo** | Clase fuera del catálogo y distinta de `novelty_dev`. |

El auditor exige grupos de origen y de fuente disjuntos entre particiones, SHA-256 sin duplicados de PNG y etiquetas revisadas. El **nuevo preparador Caltech-101 R2** obliga a aportar `R1 selection.json`; excluye mediante el SHA-256 original cada fotografía usada en R1 y conserva su hash de exclusión. Un verificador adicional compara el listado de fuentes con las anotaciones y exige las tres versiones por cada nueva fotografía.

### Corpus de partida propuesto

| Categoría | Clases | Train | Cal | Dev | Test final | Novedad dev | Novedad final |
|---|---|---:|---:|---:|---:|---:|---:|
| Aviones | `10` | 12 | 6 | 6 | 6 | — | — |
| Motocicletas | `20` | 12 | 6 | 6 | 6 | — | — |
| Girasoles | `30` | 12 | 6 | 6 | 6 | — | — |
| Cámaras | `90` | — | — | — | — | 10 | — |
| Relojes | `99` | — | — | — | — | — | 10 |
| **Total de fotos originales** | | **36** | **18** | **18** | **18** | **10** | **10** |

Se esperan **110 originales nuevos**, y tres resoluciones por origen = **330 PNG**. Estas cantidades se encuentran por debajo de las cuotas experimentales que debe verificar el preparador con los archivos realmente disponibles después de excluir R1. No se deben rellenar grupos mediante duplicados si faltan fotografías suficientes.

## 3. Representaciones y políticas preinscritas

El ejecutor `examples/img_f4_2_r2_experiment.c` admite:

| Nombre | 16×16 | 32×32 | 128×128 |
|---|---:|---:|---:|
| `color` | 33 | 22 | 22 |
| `spatial` | 12 | 10 | 10 |
| `mixed` | 813 (R16 mixta) | 3.104 (R32 mixta) | 272 (R128 mixta multiescala) |

Los esquemas mantienen sus definiciones matemáticas originales R y los identificadores versionados. La categoría `mixed` es una *familia experimental* de tres fórmulas diferentes, no una misma función supuesta a distintas escalas. La normalización MinMax permanece **entrenamiento-exclusiva**.

Las seis políticas de calibración PT-F2 preinscritas conservan `min_correct=4` y cautela permitida:

| Política | Cuantil score | Cuantil margen | Cuantil radio |
|---|---:|---:|---:|
| `base` | 0,25 | 0,25 | 0,90 |
| `radius60` | 0,25 | 0,25 | 0,60 |
| `radius75` | 0,25 | 0,25 | 0,75 |
| `conservative` | 0,40 | 0,40 | 0,70 |
| `lower_score` | 0,10 | 0,10 | 0,75 |
| `strict` | 0,50 | 0,50 | 0,60 |

Estos son experimentos candidatos, no umbrales elegidos tras consultar los resultados de la prueba R1/R2. El motor matemático calcula cuantiles, distancias y decisiones a través de la API pública `vmar_proto_calibrate_new` y `vmar_proto_decide`.

**Regla de factibilidad preinscrita:** cuando `vMAR.Prototypes` informa que no hay cuatro aciertos suficientes en calibración para una representación, la combinación se declara **no elegible**, se conserva su registro y no participa en la selección. Esta condición se decide sin consultar `dev` ni `test`. Cualquier otro fallo de ejecución o salida inválida bloquea todo el protocolo antes del test final; asimismo, se bloquea si alguna resolución queda sin candidata válida. No se rebaja `min_correct` como respuesta a los resultados.

## 4. Regla matemática de selección, sellado y contraste

Para cada resolución, en **solo desarrollo**:

- \(A = \text{correctas conocidas aceptadas con confianza}/N_{\mathrm{dev,known}}\).
- \(B = 1 - \text{novedad aceptada con confianza}/N_{\mathrm{dev,novelty}}\).
- Criterio de equilibrio preinscrito: \(H=2AB/(A+B)\), con \(H=0\) si ambos componentes son cero.

`B` mide **no aceptación confiada**, que incluye cautela y rechazo. No se confunde con la tasa estricta de rechazo, que se reporta de manera independiente. Esta elección evita declarar aceptable un reconocimiento que clasifica con excesiva confianza imágenes novedosas y desincentiva una política trivial de rechazo total al exigir también `A`.

Se escoge la política/representación de mayor `H` en desarrollo. En empates se privilegia mayor `B` y luego mayor `A`; si persiste el empate, se conserva la primera configuración preinscrita. **La selección completa se escribe en `selection.lock.json` antes de abrir cualquier imagen de prueba final.**

Solo después del sellado se ejecuta la prueba final de conocidas y de la segunda clase novedosa, sin utilizarla para nuevas elecciones. Una repetición tras revisar el resultado final se debe etiquetar **exploratoria**, y requerirá otra reserva independiente para una nueva confirmación.

## 5. Diagnóstico individual y trazabilidad

Las líneas `IMG-F4.2-R2 CASE` registran por muestra:

- `sample_id`, `origin_id`, clase verdadera y clase predicha.
- Estado de decisión `ACCEPT`, `CAUTIOUS_ACCEPT` o `REJECT` y razón del motor.
- Puntuación, margen, distancia y radio ganador.

Las líneas `IMG-F4.2-R2 CLASS` contienen aciertos y errores confiados, cautela y rechazo **por clase conocida**; la línea `REPORT` contiene cobertura, aceptaciones de novedad, cautela, rechazo, exactitud selectiva y esquemas. El orquestador conserva logs de cada política en `development/`, de las políticas elegidas en `final/`, tiempo de pared por ejecución, hash SHA-256 del manifiesto auditado y del ejecutable C23, selección sellada y reporte `.json`/`.md`.

El trazado de archivos y grupos se implementa en `vMAR.Image`; la geometría de prototipos, cuantiles y calibración pertenece exclusivamente a `vMAR.Prototypes`. La selección comparativa es un procedimiento determinista del protocolo experimental, no un nuevo motor de clasificación ni un algoritmo de aprendizaje externo.

## 6. Comandos de referencia en tu Mac

Primero ejecutar el kit adicional de preparación (acompaña a este paquete por separado), utilizando los originales Caltech-101 ya descargados para R1:

```sh
F42_ROOT="$HOME/Desktop/vMAR_Proyecto/IMG-F4.2"
R2_ROOT="$HOME/Desktop/vMAR_Proyecto/IMG-F4.2-R2"
CORPUS_ROOT="$F42_ROOT/datos/Caltech101"
CALTECH_IMAGES="$(find "$CORPUS_ROOT/01_originales" -type d -name '101_ObjectCategories' -print -quit)"
"$F42_ROOT/venv-corpus/bin/python3" "$F42_ROOT/herramientas_corpus_r2/prepare_caltech101_r2.py" --original "$CALTECH_IMAGES" --output "$CORPUS_ROOT/02_experimento_r2" --exclude-selection "$CORPUS_ROOT/02_experimento/selection.json" --attest-curated-labels
```

Se exige que `02_experimento_r2` sea una carpeta nueva; **no sobrescribe R1**. Luego:

```sh
export VMAR_PROTOTYPES_ROOT="$HOME/Desktop/vMAR.Prototypes"
export VMAR_R16_PROJECT_DIR="$HOME/Desktop/SYJ/Img1616.DSNeuralRNAS"
export VMAR_R32_PROJECT_DIR="$HOME/Desktop/SYJ/Img3232.DSNeuralRNAS"
export VMAR_R128_PROJECT_DIR="$HOME/Desktop/SYJ/Img128128.DSNeuralRNAS"
export VMAR_IMAGE_F42_R1_SELECTION="$CORPUS_ROOT/02_experimento/selection.json"
export VMAR_IMAGE_F42_R2_ANNOTATIONS="$CORPUS_ROOT/02_experimento_r2/annotations.csv"
export VMAR_IMAGE_F42_R2_PNG_ROOT="$CORPUS_ROOT/02_experimento_r2"
cd "$R2_ROOT/vMAR.Image"
sh scripts/validate_img_f4_2_r2_macos.sh
```

El script crea un directorio de evidencia **nuevo en cada ejecución** bajo `evidence-imgf42r2/`. Incluye las regresiones completas R↔C23 (si las fuentes R están configuradas), el verificador del no solapamiento R1/R2, la auditoría de seis particiones, la selección sellada y la evaluación final.

## 7. QA y condición de cierre

**QA local realizada:** compilación C23 estricta `-Wall -Wextra -Wpedantic -Werror`, pruebas IMG-F1 (9.463), IMG-F2 (197), IMG-F3 (33), IMG-F4 (51.292) sin regresiones; prueba R2 con 20 orígenes sintéticos, 60 PNG y seis particiones, tres resoluciones, tres representaciones y seis políticas. Puertas específicas: `novelty_dev` y `novelty` no comparten clase; la evaluación `dev` puede terminar aun si se inutiliza un PNG final, mientras `test` falla; la selección se escribe antes de ejecutar prueba; las fotos de R1 se excluyen mediante SHA-256 en el preparador R2. **La QA sintética no demuestra rendimiento con Caltech-101 real.**

R2 continúa **abierto** hasta recibir:

1. Evidencia de AppleClang/macOS con todas las CTests y regresiones R originales PASS.
2. Auditoría R1/R2 de los originales reales, seis particiones, y selección bloqueada sin interacciones con test antes del cierre de `selection.lock.json`.
3. Resultados de desarrollo y prueba final para las tres resoluciones, por representación, con las matrices por clase y registros de distancia/radio/margen.
4. Evaluación de estabilidad (repeticiones con otras semillas en conjuntos de fotos **nuevas**, no reuso del holdout), costo computacional y límites de validez.

El hito R1 conserva sus resultados originales y no se reescribe ni se revalida mediante nuevas decisiones de modelo.
