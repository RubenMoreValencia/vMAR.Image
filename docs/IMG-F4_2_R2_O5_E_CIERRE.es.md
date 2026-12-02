# Cierre O.5-E — continuidad incremental persistente

Fecha: 2026-12-02. Cierre aprobado por el investigador. Baseline: vMAR.Image 0.4.9 / vMAR.Prototypes 0.3.5.

Fuentes del cierre: `run-mX0CCx.zip`, SHA-256 `e09e9ffb44d552a107d204cf110e0abbccb6dfec76797fe2b059be02dd0273e9`; catálogo padre `run-T9xgad.zip`, SHA-256 `011cb2181bb03c24804e456383bb98dc7d71f528dd0e41e7955da5165d635d97`; registro macOS del 2 de diciembre.

## Resultados aceptados

- Seis trayectorias, dos eventos revisados por trayectoria, 18 checkpoints incrementales; 36→39→42 observaciones aprendidas por trayectoria.
- 396 decisiones exactas en proceso nuevo según registro macOS; 18 checkpoints recuperados y exportados con igualdad SHA-256 en Linux durante la auditoría.
- Oráculo R-C23: 6048 celdas de centroides, error máximo 3.3306690738754696e-16; 4032 recurrencias, error cero. Contraste Python: 4.440892098500626e-16 y cero.
- Espacio visual, MinMax y pesos fijos; 18 referencias de calibración y 22 casos de evaluación por revisión. 28 orígenes finales R2 excluidos.
- Revisión 1 del perfil sin gradiente vertical: cobertura agregada 44.44→47.22%, rechazo 50→60%, exactitud selectiva 100%, falsas aceptaciones cero. Revisión 2: una falsa aceptación en 128; requiere diagnóstico y no deshace el aprendizaje matemático.
- Linaje y API de separación discriminativa aceptados en el escenario lineal estudiado.

No se declara validada la generalización R3 ni la incorporación de clases desconocidas, normalización cambiante o trayectorias ramificadas. El ZIP no contiene PNG originales; la lectura de checkpoints en Linux no equivale a repetir allí la inferencia de imágenes. El contraste de lambda=0.725 es contrafactual, no intervención nativa realizada.

O.5-F.1/F.2 reutiliza exclusivamente estos estados confirmados y sus recibos de evaluación. No vuelve a ajustar ni modifica sus archivos.
