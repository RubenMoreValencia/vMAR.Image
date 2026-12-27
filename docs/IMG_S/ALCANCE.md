# Alcance y validación S01–S09

## Contratos nuevos

- `stream.h` y `stream.c` implementan vistas RGB8/BGR8, resize bilineal,
  letterbox, lote multirresolución con lado común y EMA dependiente de tiempo.
  Los tamaños de salida siguen siendo 16, 32 y 128. El lote informa filas
  completadas ante error. El descriptor conserva su identificador histórico.
- `adapters/mlp` recibe arquitectura, activaciones y parámetros congelados.
  Delega la predicción a MLP. No entrena ni selecciona pesos automáticamente.
  El consumidor debe persistir y versionar los parámetros y evaluar el esquema.
- `adapters/adtr` registra observaciones con identidad y predecesor explícitos.
  Las normas proceden de ML. La exportación crea un archivo nuevo.
  No interpreta automáticamente una etiqueta de drift ni promueve modelos.
- `python/vmar_image_stream.py` incluye un monitor descriptivo de dos ventanas
  que solicita revisión al superar un umbral. No constituye una prueba estadística
  de drift ni promueve revisiones automáticamente.
- `python/vmar_image_stream.py` es un consumidor ctypes. Copia los bytes
  recibidos y valida acciones con las reglas del consumidor.
- `tests/stream/test_ecosystem.c` prueba contratos nativos con datos sintéticos,
  incluyendo ajuste IdentSys con validación separada, Kalman y control escalar.
  Los modelos y covarianzas del ejemplo son explícitos.

## Límites

Los adaptadores no reemplazan la calibración de Image ni autorizan acciones del
juego. La asociación de objetos, estimación de estado y recompensa real dependen
de datos del entorno. No se ha ejecutado el servidor Kaggle. No se ha validado
una mejora de precisión o rendimiento frente al sistema original.

Los modelos de contacto, cinemática articulada y dinámica multicuerpo, así como
MLP.RL, RODyn y ModelFSTC, conservan carácter opcional y requieren integración
específica. La prueba física incluida es una planta escalar simulada.

## Pruebas

Consultar `scripts/validar.py` y los registros de la ejecución local.
Las pruebas originales Image se conservan. Las nuevas pruebas C cubren entradas
inválidas, temporización, proyección, observación y consumidores de proveedores.
La prueba R está en `reference/stream/test_resize.R` y requiere Rscript.
Los resultados de Linux no acreditan aceptación macOS. La publicación y
versionado remoto corresponden al propietario.
