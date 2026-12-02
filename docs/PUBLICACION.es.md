# Publicación de vMAR.Image 0.4.12

La prioridad es publicar Image como repositorio independiente. El 2 de diciembre de 2026 se comprobó que el `main` remoto de Prototypes declaraba 0.3.2 y no exponía `checkpoint.h`, aunque el candidato Image requiere 0.3.5. El `main` de ML declara 0.1.0; la revisión posterior de árboles Git completos confirmó identidad de fuentes nativas, cabeceras, Python, pruebas y bancos científicos con la copia validada. Las diferencias de configuración editorial/IDE no requieren una nueva versión matemática. En la distribución independiente de ML se corrigió además la carga Python de bibliotecas compartidas Linux versionadas (Python 0.1.0.dev2); el motor C23 continúa en 0.1.0. Image utiliza directamente la biblioteca nativa y conserva sus ZIP fijados. Por ello se fijan copias completas de las fuentes independientes en `dependencies/` y se verifica su SHA-256. No se cambia el núcleo ni se publica un motor distinto bajo el nombre Image. Las carpetas independientes de Prototypes 0.3.5 y ML 0.1.0 están preparadas para sincronización por separado. Véase `ECOSYSTEM_COMPATIBILITY.md`.

## Antes de publicar

1. Descomprimir en un directorio nuevo y ejecutar `CC=clang sh scripts/validate_release.sh`.
2. Confirmar 12/12 Prototypes, 11/11 ML, 23/23 Image y los mensajes `Image + Prototypes + ML consumer PASS`, `PUBLIC SYNTHETIC CONSUMERS PASS` y `VMAR IMAGE 0.4.12 RELEASE PASS`.
3. Confirmar que `git status` no incluye build-release, fotografías ni objetos experimentales. Los ZIP de `dependencies/` sí deben versionarse: contienen fuentes MIT, no binarios compilados.
4. Crear el repositorio público de destino mediante GitHub CLI (requiere `gh auth login` si aún no está autenticado). La consulta al repositorio propuesto `RubenMoreValencia/vMAR.Image` devolvió 404; no se ha creado ni publicado desde ChatGPT. Si el repositorio ya existe o no hay permisos, detenerse y revisar su historia; no forzar un push.

## Comandos (desde la raíz de la nueva carpeta vMAR.Image)

```sh
gh auth status
git init -b main
git add --all
git status --short
git commit -m "Release vMAR.Image 0.4.12 - O.5 functional closure"
gh repo create RubenMoreValencia/vMAR.Image --public --source . --remote origin --push
```

Cuando la publicación inicial haya concluido correctamente, revisar GitHub Actions (macOS/Linux). Después crear la etiqueta y release:

```sh
git tag -a v0.4.12 -m "vMAR.Image 0.4.12 - O.5 functional closure"
git push origin v0.4.12
gh release create v0.4.12 --verify-tag --title "vMAR.Image 0.4.12" --notes-file RELEASE_NOTES.md
```

No utilizar `--force`. Para subir el ZIP de fuentes como activo del release, desde la raíz del proyecto: `gh release upload v0.4.12 /ruta/al/vMAR.Image_0.4.12_Publicacion.zip`. El código del repositorio, la etiqueta y la release deben corresponder a la misma versión.
