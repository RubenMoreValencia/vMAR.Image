# Validación del candidato 0.5.0-rc.1

En Linux con GCC 14 y CMake se compilaron e instalaron los motores fijados.
El ensayo integrado ejecutó 32/32 pruebas Image con ML y ADTR habilitados.
Prototypes pasó 12/12 y ML 11/11. ADTR pasó 22 pruebas. Dos pruebas F10 de
consumidor ADTR se excluyeron porque sus archivos de evidencia externos
no están incluidos. La prueba propia del adaptador ADTR sí pasó.

Se comprobó el consumidor C instalado, la carga Python, el oráculo Python de
1000 casos y la construcción local del wheel puro del adaptador. El wheel
requiere una biblioteca nativa compatible y no se publica aquí.

Rscript y macOS no estuvieron disponibles para esta ejecución. Ejecutar
scripts/validate_boundary_release.sh con REQUIRE_R=1 en el equipo local.
El oráculo R compara 1000 casos con C. No se ha certificado la generalización
con fotografías reales. No existe etiqueta Git asignada al candidato.
