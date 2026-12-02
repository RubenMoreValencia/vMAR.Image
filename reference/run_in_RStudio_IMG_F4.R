# Independent original-R IMG-F4 reference for 16x16 and 128x128 RGB PNG.
# No C23/Prototypes library is loaded here. The historical R implementations
# own the feature definitions; each image is consumed from the SAME PNG corpus.

root16 <- Sys.getenv("VMAR_R16_PROJECT_DIR", "")
root128 <- Sys.getenv("VMAR_R128_PROJECT_DIR", "")
fixtures <- Sys.getenv("VMAR_IMAGE_F4_FIXTURE_DIR", "")
output <- Sys.getenv("VMAR_IMAGE_R_ORACLE_DIR", "img_f4_r_oracle")
if (!nzchar(root16) || !nzchar(root128) || !nzchar(fixtures))
  stop("Define VMAR_R16_PROJECT_DIR, VMAR_R128_PROJECT_DIR, VMAR_IMAGE_F4_FIXTURE_DIR")
if (!requireNamespace("png", quietly = TRUE))
  stop("El oraculo original R requiere el paquete 'png'")

ref16 <- new.env(parent = globalenv())
ref128 <- new.env(parent = globalenv())
file16 <- file.path(root16, "R", "02_dataset_representaciones.R")
file128 <- file.path(root128, "R", "04_representaciones_img128128.R")
if (!file.exists(file16) || !file.exists(file128))
  stop("Faltan los archivos de representacion originales R para Img1616/Img128128")
source(file16, local = ref16, encoding = "UTF-8")
source(file128, local = ref128, encoding = "UTF-8")

manifest <- utils::read.csv(file.path(fixtures, "manifest.csv"),
                            stringsAsFactors = FALSE, check.names = FALSE)
stopifnot(nrow(manifest) == 20L, all(manifest$side %in% c(16L, 128L)),
          !anyDuplicated(manifest$sample_id))
representations <- list(
  `16` = c("pixeles", "color_resumen", "espacial_resumen",
           "pixeles_color_resumen", "mixta"),
  `128` = c("pixeles", "color_resumen", "espacial_resumen",
            "bloques_4x4", "bloques_8x8", "downsample_32",
            "downsample32_color", "mixta_multiescala")
)
dimensions <- list(
  `16` = c(768L, 33L, 12L, 801L, 813L),
  `128` = c(49152L, 22L, 10L, 48L, 192L, 3072L, 3094L, 272L)
)
dir.create(output, showWarnings = FALSE, recursive = TRUE)
options(digits = 17, scipen = 20)

for (side in c(16L, 128L)) {
  records <- manifest[manifest$side == side, , drop = FALSE]
  stopifnot(nrow(records) == 10L,
            sum(records$split == "train") == 4L,
            sum(records$split == "cal") == 4L,
            sum(records$split == "test") == 2L)
  originals <- lapply(file.path(fixtures, records$png_path), png::readPNG)
  for (img in originals)
    if (!identical(as.integer(dim(img)), c(side, side, 3L)))
      stop("Dimensiones incorrectas en el PNG original R")
  reps <- representations[[as.character(side)]]
  dims <- dimensions[[as.character(side)]]
  for (i in seq_along(reps)) {
    rep_name <- reps[i]
    values <- lapply(originals, function(img) {
      if (side == 16L)
        as.numeric(ref16$extraer_representacion_img1616(img, rep_name))
      else {
        x <- list(X = matrix(as.numeric(img), nrow = 1L))
        as.numeric(ref128$extraer_representacion_img128128(x, rep_name))
      }
    })
    if (any(vapply(values, length, integer(1)) != dims[i]))
      stop("Dimension original R no coincide en: ", side, "/", rep_name)
    matrix_r <- do.call(rbind, values)
    if (any(!is.finite(matrix_r)))
      stop("El corpus F4 produjo atributos R no finitos: ", side, "/", rep_name)
    filename <- file.path(output, paste0("img", side, "_", rep_name, ".csv"))
    utils::write.table(matrix_r, filename, sep = ",", quote = FALSE,
                       row.names = FALSE, col.names = FALSE, na = "NA")
    cat(sprintf("IMG-F4 original R oracle: side=%d rep=%s rows=%d dim=%d\n",
                side, rep_name, nrow(matrix_r), ncol(matrix_r)))
  }
}
cat("IMG-F4 independent original R oracle export PASS: sides=16,128 representations=13\n")
