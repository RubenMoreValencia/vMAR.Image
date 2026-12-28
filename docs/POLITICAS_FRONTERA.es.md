# Políticas funcionales de vMAR.Image

Referencia histórica de diseño B02–B09. En 0.5.0-rc.1 la API C usa el prefijo
`vmar_image_boundary_`. Consulte INTEGRACION_FRONTERA_0_5.es.md para los
contratos integrados y la guía Python.

## 1. Identidad y alcance

La referencia nativa examinada corresponde a vMAR.Image
`8321d4f88e1a77959ce49d54443e63109999b293` y vMAR.Prototypes
`06f2e88a576b69546a3e4df447a64c791229a439`. El módulo de frontera
B02–B09 se encuentra en el laboratorio experimental entregado para revisión.
Sus contratos se incorporan como API candidata de Image en esta actualización.

## 2. Política nativa de Image

`vmar_image_policy` reúne temperatura, cuantiles de puntuación, margen y
radio, lambda, mínimo de aciertos de calibración y permiso de cautela.
`vmar_image_policy_preset` entrega perfiles editables. Son puntos de partida.

| Preset | T | q puntuación | q margen | q radio | lambda | mínimo | cautela |
|---|---:|---:|---:|---:|---:|---:|---|
| r2_base | 1 | .25 | .25 | .90 | 0 | 4 | sí |
| o2_0073 | .5 | .25 | .25 | .90 | .7375 | 4 | sí |
| o2_0058 | .5 | .25 | .25 | .90 | .775 | 4 | sí |
| o2_0041 | .5 | .25 | .25 | .95 | .85 | 4 | sí |

`vmar_image_reference_profile` asigna intención y representación de partida.
reference usa o2_0058 y natural64 salvo lado 128, donde usa natural RGB112.
selective usa o2_0073 y mixed salvo lado 128, donde usa mixed multiescala.
coverage usa o2_0041 y natural64 para lados admitidos 16, 32 y 128.
La representación y los pesos pertenecen al contrato de características.
Los perfiles no garantizan mayor cobertura o selectividad en cualquier dominio.

La distancia es euclídea en el espacio transformado. El candidato es el
centroide más cercano. La puntuación normalizada se obtiene mediante softmax
de la distancia negativa con temperatura T. Es una afinidad normalizada,
sin garantía de probabilidad calibrada de acierto o novedad.

La calibración nativa obtiene el radio por clase con el cuantil de distancias
de entrenamiento a su propio centroide. El piso de puntuación y el de margen
se estiman con las predicciones correctas de la partición de calibración.
Los cuantiles implementados son de tipo 7. La separación de orígenes debe
verificarse también a nivel de sujeto o grupo por el consumidor.

`vmar_image_policy_decide` delega en Prototypes. Con lambda cero usa la
decisión base. Con lambda positivo aplica además una puerta geométrica a la
aceptación confiada cuando la distancia ganadora supera lambda por el radio.
La regla de confianza exige puntuación y margen sobre sus pisos. Si no se
cumple, puede haber aceptación cautelosa por proximidad al radio, según el
permiso de cautela. Una aceptación cautelosa no equivale a aceptación confiada.

Cambiar T requiere ajustar y calibrar de nuevo el modelo asociado. Cambiar
los cuantiles requiere recalibración. Cambiar lambda modifica la puerta
geométrica. La función de decisión no reajusta el modelo. Mantener asociados
modelo, transformación, esquema, calibración y configuración.

## 3. Política experimental de frontera

`ib_evidence_build` recibe identificadores, distancias y puntuaciones del
motor. Ordena por distancia y usa identificador para desempatar. Conserva
candidato y vecino más cercano. Para dos vecinos define separación
d2 − d1 y razón d1 / d2 cuando d2 > 0. El empate exacto queda señalado.
El radio R pertenece a la clase más cercana. La distancia normalizada es
q = d1 / R. Con R = 0 y d1 = 0 se usa q = 0. Con R = 0 y d1 > 0 se
rechaza por distancia. Los valores inválidos producen error de API.

La política `ib_policy` tiene radios normalizados de aceptación y rechazo,
separación mínima, razón máxima y permiso de cautela. El orden importa.

1. Sin calibración se difiere con estado de evidencia insuficiente.
2. Si el candidato difiere del vecino más cercano se difiere por conflicto.
3. Si q supera el radio de rechazo se rechaza por distancia.
4. Si falta segundo vecino o razón, existe empate, la separación es menor
   que el mínimo o la razón supera el máximo, se difiere por ambigüedad.
5. Si q es menor o igual al radio de aceptación se acepta.
6. En la franja restante se acepta con marca cautelosa si está habilitada.
   En otro caso se difiere por evidencia insuficiente.

El estado SUPPORTED representa soporte conforme a esta regla. La marca
cautelosa distingue la aceptación en la franja intermedia. DEFER conserva
el candidato y deja la clase aceptada vacía. REJECT tampoco confirma una
clase nueva. El contrato permite revisión posterior con evidencia adicional.

| Perfil experimental | aceptación | rechazo | separación | razón máxima | cautela |
|---|---:|---:|---:|---:|---|
| B09 opción 0 | .8 | 1.5 | .01 | .90 | no |
| B09 opción 1 | 1 | 2 | .01 | .90 | no |
| B09 congelada, opción 2 | 1.5 | 3 | .01 | .95 | sí |

Estos parámetros son distintos de lambda y de los presets nativos.
`ib_select` maximiza aciertos conocidos aceptados bajo límites de FAR
desconocida y cobertura conocida correcta. Desempata por menos desconocidas
aceptadas y luego por orden de entrada. Si no hay opción factible devuelve
IB_NO_CANDIDATE. Seleccionar solo en desarrollo y congelar antes de prueba.

## 4. Políticas complementarias

| Función | Alcance |
|---|---|
| ib_temporal_step | Exige una racha causal de aceptaciones del mismo candidato. Difiere hasta alcanzar la longitud requerida. Reinicia ante una brecha mayor al máximo y rechaza tiempos no crecientes. Registra revisión y reinicio. |
| ib_visual_stream_observe | Delega la señal de cambio visual a Image. Una variación de características no prueba un cambio semántico de clase. |
| ib_risk_action | Minimiza pérdida esperada entre aceptar, diferir y rechazar con tres probabilidades externas de candidato correcto, otra clase conocida y desconocido. No estima esas probabilidades. |
| ib_adtr_append | Registra acción, estado, candidato y referencia de modelo, política y esquema en ADTR. Conservar los artefactos completos y sus hashes por separado. |
| ib_reviewed_update | Delega la actualización revisada a Prototypes con exclusión de grupos y vínculo de revisión. Requiere revisión declarada y universo histórico completo. No crea clases nuevas. |

Para riesgo, la matriz de pérdidas tiene filas en orden aceptar, diferir,
rechazar y columnas candidato correcto, otra clase conocida, desconocido.
La decisión minimiza la suma de probabilidades por pérdidas. En empate se
prefiere diferir y luego rechazar. Las afinidades softmax de centroides no
son las probabilidades de estos tres resultados.

## 5. Evidencia E1

En 900 imágenes sintéticas nuevas, el centroide obligatorio obtuvo 63,78%
de exactitud selectiva total y aceptó 300/300 desconocidas. La política
nativa estricta de E1 obtuvo 82,66% y aceptó 81/300. B09 obtuvo 73,25% y
aceptó 191/300. La cobertura conocida correcta fue 95,67%, 64,33% y 89%
respectivamente. La comparación nativa estricta de E1 usó
`vmar_proto_decide`, aceptó solo ACCEPT y difirió cautela. No aplicó la
puerta lambda de `vmar_image_policy_decide`. Por ello E1 no demuestra el
rendimiento de o2_0058 con su puerta geométrica activa.

Ninguna de las 12 políticas nuevas cumplió FAR <= 10% y cobertura conocida
correcta >= 60% en desarrollo. Los resultados dependen del generador.
Mantener B09 experimental, evaluar la puerta nativa explícitamente y reservar
nuevas imágenes reales por origen para la siguiente evaluación.

## 6. Referencia Python

El adaptador entregado llama `ib_evidence_build` e `ib_decide` por ctypes.
Expone Policy, B09_FROZEN, Action, State y Decision. No incluye extracción,
entrenamiento, calibración ni persistencia de Image. La ruta futura es una
extensión que reutilice la ABI C publicada y objetos con ciclo de vida
explícito para modelo y calibración. Validar tamaño de estructuras, esquema,
identidad y códigos de error. No convertir este adaptador experimental en
una promesa de compatibilidad binaria. Antes de distribuir un wheel, probar
macOS y Linux, arquitecturas, carga de bibliotecas, paridad C/Python,
entradas inválidas y trazabilidad de versiones. Mantener las decisiones
nativas como fuente única de la aritmética.
