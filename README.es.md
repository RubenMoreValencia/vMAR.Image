# vMAR.Image

> **0.5.0-rc.1 · Candidato integrado**. API C de frontera, ADTR opcional,
> adaptador Python y oráculo R. Consulte la [guía de integración](docs/INTEGRACION_FRONTERA_0_5.es.md).
> Ejecute `REQUIRE_R=1 CC=clang sh scripts/validate_boundary_release.sh` desde la raíz.

**Base 0.4.12 — cierre histórico O.5.**  
Autor: Dr. Rubén Alexander More Valencia · Origen científico: DSNeuralRNAS (Dinámica de Sistemas, Regresores Neuronales y Arquitecturas Simples).

[English](README.md) · [Inventario público de API](docs/IMG-F4_2_R2_O5_API.es.md) · [Acta de cierre](docs/O5_RELEASE_CLOSURE.md) · [Licencia MIT](LICENSE)

Biblioteca visual C23 que integra representación multirresolución, aprendizaje calibrado, reconocimiento, tratamiento de novedades, interpretación, persistencia y continuidad incremental revisada. Utiliza los motores matemáticos propios de vMAR; no los duplica. Admite imágenes RGB de 16×16, 32×32 y 128×128, representaciones históricas específicas por resolución, Natural64 y RGB112, normalización MinMax ajustada únicamente con entrenamiento y ponderaciones configurables.

| Biblioteca | Versión validada | Responsabilidad |
|---|---|---|
| vMAR.Image | 0.4.12 | Representación visual, decisión, interpretación y gestión funcional |
| [vMAR.Prototypes](https://github.com/RubenMoreValencia/vMAR.Prototypes) | 0.3.5 | Ajuste, puntuación, calibración, persistencia y aprendizaje incremental; obligatoria |
| [vMAR.ML](https://github.com/RubenMoreValencia/vMAR.ML) | 0.1.0 | Observación nativa de revisiones confirmadas mediante normas; opcional para el núcleo, necesaria para los ejemplos observacionales |

Zlib transporta PNG; Python 3.10+ coordina solicitudes con su biblioteca estándar; R actúa como oráculo independiente. Ninguno sustituye el aprendizaje nativo. vMAR.MLP es un motor independiente, no requerido aquí.

## Instalación reproducible

Requisitos: macOS o Linux, compilador compatible con C23 (AppleClang 17 y Clang 17 probados), CMake >= 3.21, Python >= 3.10, cabeceras de desarrollo zlib. Desde la raíz del proyecto:

```sh
CC=clang sh scripts/validate_release.sh
```

Se crea `build-release/`, se verifican las dependencias exactas declaradas en `dependencies/lock.json`, se compilan e instalan los tres motores y se ejecutan las pruebas y ejemplos externos. No requiere el corpus original ni descarga imágenes. Para otra ejecución, utilizar un destino nuevo: `CC=clang sh scripts/validate_release.sh build-release-2`.

Los ZIP de dependencias contienen los proyectos originales independientes y sus licencias, sin cambios respecto al candidato validado. Véase [compatibilidad del ecosistema](docs/ECOSYSTEM_COMPATIBILITY.md). Su inclusión permite publicar Image sin depender de que los repositorios de los motores estén sincronizados. También puede utilizar dependencias instaladas por separado; las versiones de la tabla son las contrastadas.

## Recuperar y utilizar conocimiento

```sh
STAGE="$PWD/build-release/stage"
"$STAGE/bin/vmar_image_snapshot" inspect modelo.vmar
"$STAGE/bin/vmar_image_snapshot" decide modelo.vmar imagen.png
"$STAGE/bin/vmar_image_snapshot" explain modelo.vmar imagen.png
"$STAGE/bin/vmar_image_checkpoint" inspect estado.vmei
```

La imagen debe cumplir la resolución almacenada y el contrato PNG. `.vmar` contiene el modelo estático (VMARIM01 + VMARPT01); `.vmei` conserva el estado incremental (VMARIE01). Un snapshot sin calibración admite interpretación candidata, no decisión calibrada. `save-lambda` persiste una modalidad de utilización alternativa sin generar una revisión de aprendizaje.

## Ejemplos consumidores

- `examples/public/recognize_and_observe.c`: recuperación, transformación, explicación y contraste de las distancias con la norma nativa de ML, mediante las bibliotecas instaladas.
- `examples/public/use_policy_library.py`: consulta, verificación, recuperación y exportación explícita de políticas, e inferencia opcional.
- `examples/public/demo_synthetic.py`: experiencia completa y finita, con datos sintéticos generados, continuidad revisada, observación, dos propuestas explícitas, persistencia de una alternativa y comparación de trayectorias.
- `examples/consumer_persistence.c` y `examples/consumer/`: ejemplo de contratos públicos C23 y consumo externo mediante CMake.

Véase la [guía de consumidores](examples/public/README.md). El ejemplo sintético se ejecuta automáticamente con la instalación reproducible. No se presenta como estudio de exactitud sobre imágenes reales.

## Evidencia y alcance

O.5 está validado funcionalmente en el escenario de desarrollo: 540 registros del catálogo, 510 objetos binarios únicos, 18 checkpoints reales, 282 cálculos nativos de ML, tres políticas alternativas persistidas y 66 decisiones frescas sobre PNG reales. El oráculo final R contrastó 264 registros, 12 estados y 96 agregados, con error máximo 1,11e-16. Los registros incluyen repeticiones; no son muestras independientes. R3 permanece reservado. No se afirma superioridad general ni aptitud clínica.

El aprendizaje, la calibración, las políticas y la procedencia se mantienen diferenciados. El consumidor define los datos, objetivos, restricciones y presupuesto finito; la biblioteca no promueve modelos automáticamente ni explora indefinidamente. Un nuevo experimento no obliga a modificar el núcleo.
