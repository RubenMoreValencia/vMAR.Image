# Independent end-to-end R oracle on REAL Img3232.DSNeuralRNAS PNG images.
# C23 does not call R; R validates transport/representation/minmax separately.
pkg_dir <- Sys.getenv("VMAR_R32_PROJECT_DIR", unset = "")
if (!nzchar(pkg_dir)) stop("Set VMAR_R32_PROJECT_DIR to Img3232.DSNeuralRNAS")
if (!requireNamespace("png", quietly = TRUE)) stop("Install the R png package")
ref <- new.env(parent = globalenv())
for (name in c("02_validacion_img3232.R", "03_io_png_img3232.R",
               "04_dataset_img3232.R", "05_representaciones_img3232.R")) {
  path <- file.path(pkg_dir, "R", name)
  if (!file.exists(path)) stop("Missing original R source: ", path)
  source(path, local = ref, encoding = "UTF-8")
}

cases <- c("yin_yang.png", "triskel_celta.png", "cruz_hermes.png",
           "luna_alquimica.png", "fuego_alquimico.png", "espiral_vida.png")
paths <- file.path(pkg_dir, "simbolos_antiguos_32x32", cases)
if (!all(file.exists(paths))) stop("Missing original R images: ", paste(paths[!file.exists(paths)], collapse = ", "))
imgs <- lapply(paths, ref$leer_png_img3232)
X <- t(vapply(imgs, as.numeric, numeric(3072L)))

out_dir <- Sys.getenv("VMAR_IMAGE_R_ORACLE_DIR", unset = "img_f2_r_oracle")
dir.create(out_dir, recursive = TRUE, showWarnings = FALSE)
writeLines(paths, file.path(out_dir, "png_paths.txt"), useBytes = TRUE)
options(digits = 17)

write_numeric <- function(data, filename) {
  write.table(as.matrix(data), file = file.path(out_dir, filename), sep = ",",
              row.names = FALSE, col.names = FALSE, quote = FALSE, na = "NaN")
}

for (rep in c("pixeles", "color_resumen", "espacial_resumen",
              "pixeles_color_resumen", "mixta")) {
  features <- as.matrix(ref$extraer_representacion_img3232(list(X = X), rep))
  if (nrow(features) != 6L || any(!is.finite(features))) stop("Invalid R features: ", rep)
  train <- ref$normalizar_minmax_img3232(list(X = features[1:3, , drop = FALSE]))
  external <- ref$aplicar_normalizacion_minmax_img3232(
    list(X = features[4:6, , drop = FALSE]), train$normalizacion)
  write_numeric(features, paste0(rep, "_features.csv"))
  write_numeric(train$normalizacion$min, paste0(rep, "_min.csv"))
  write_numeric(train$normalizacion$max, paste0(rep, "_max.csv"))
  write_numeric(external$X, paste0(rep, "_external_minmax.csv"))
  cat("IMG-F2 R original PNG oracle: ", rep, " n=6 dim=", ncol(features),
      " train=3 external=3\n", sep = "")
}
cat("IMG-F2 R oracle export PASS: real PNG=6, representations=5\n")
