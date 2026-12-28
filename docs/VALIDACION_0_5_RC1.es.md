# Validación del candidato 0.5.0-rc.1

En Linux con GCC 14 y CMake se compilaron e instalaron los motores fijados.
El ensayo integrado ejecutó 32/32 pruebas Image con ML y ADTR habilitados.
Prototypes pasó 12/12 y ML 11/11. ADTR pasó 22 pruebas. Dos pruebas F10 de
consumidor ADTR se excluyeron porque sus archivos de evidencia externos
no están incluidos. La prueba propia del adaptador ADTR sí pasó.

Se comprobó el consumidor C instalado, la carga Python, el oráculo Python de
1000 casos y la construcción local del wheel puro del adaptador. El wheel
requiere una biblioteca nativa compatible y no se publica aquí.

## Aceptación funcional macOS

Según la salida de consola compartida por el propietario, AppleClang 17
compiló el candidato y CTest de Image completó 33/33 pruebas. El tiempo
informado fue 66,72 segundos. img_boundary_r_oracle se registró y pasó
como prueba 33. RStudio informó 1000 comparaciones C/R correctas.
También se informó PASS de los consumidores C instalados y de frontera.

Esta evidencia es un resumen de la ejecución local comunicada. No se adjuntan
a este archivo los registros completos de compilación. No se infieren aquí
los conteos de pruebas de dependencias en macOS. Las exclusiones de ADTR
descritas arriba corresponden al ensayo Linux.

La aceptación es funcional. La generalización científica con fotografías
reales independientes sigue pendiente. B09 permanece experimental.
El campo release_tag se deja sin asignar hasta verificar una etiqueta Git
real. El nombre del commit por sí solo no confirma una etiqueta.

