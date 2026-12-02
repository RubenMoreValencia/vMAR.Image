# IMG-F1 independent visual oracle: run in RStudio with the original R package.
# No modification of the Img3232 source is needed.
pkg_dir <- Sys.getenv("VMAR_R32_PROJECT_DIR", unset = "")
if (!nzchar(pkg_dir)) {
  stop("Set VMAR_R32_PROJECT_DIR to the unpacked Img3232.DSNeuralRNAS directory")
}
source_file <- file.path(pkg_dir, "R", "05_representaciones_img3232.R")
if (!file.exists(source_file)) stop("R representation source not found: ", source_file)
ref <- new.env(parent = globalenv())
source(source_file, local = ref, encoding = "UTF-8")

make_case <- function(name) {
  a <- array(0, dim = c(32L, 32L, 3L))
  if (name == "white") a[] <- 1
  if (name == "red") a[, , 1L] <- 1
  if (name == "corner") {
    a[] <- 1
    a[1L, 1L, ] <- 0
  }
  if (name == "gradient") {
    for (x in seq_len(32L)) for (y in seq_len(32L)) {
      a[y, x, 1L] <- (y - 1) / 31
      a[y, x, 2L] <- (x - 1) / 31
      a[y, x, 3L] <- (x + y - 2) / 62
    }
  }
  if (name == "checker") {
    for (x in seq_len(32L)) for (y in seq_len(32L)) {
      a[y, x, ] <- as.numeric(((x - 1L) + (y - 1L)) %% 2L == 0L)
    }
  }
  a
}

case_names <- c("black", "white", "red", "corner", "gradient", "checker")
X <- t(vapply(case_names, function(name) as.numeric(make_case(name)),
              numeric(3072L)))
dataset <- list(X = X)
out_dir <- Sys.getenv("VMAR_IMAGE_R_ORACLE_DIR", unset = "img_f1_r_oracle")
dir.create(out_dir, recursive = TRUE, showWarnings = FALSE)
writeLines(case_names, file.path(out_dir, "cases.txt"), useBytes = TRUE)

representations <- c("pixeles", "color_resumen", "espacial_resumen",
                     "pixeles_color_resumen", "mixta")
options(digits = 17)
for (representation in representations) {
  result <- as.matrix(ref$extraer_representacion_img3232(dataset, representation))
  if (nrow(result) != length(case_names) || any(!is.finite(result)))
    stop("Unexpected R output: ", representation)
  output_file <- file.path(out_dir, paste0(representation, ".csv"))
  write.table(result, output_file, sep = ",", row.names = FALSE,
              col.names = FALSE, quote = FALSE, na = "NaN")
  cat("IMG-F1 R reference: ", representation, " rows=", nrow(result),
      " features=", ncol(result), " -> ", output_file, "\n", sep = "")
}
cat("IMG-F1 R oracle export PASS: cases=", length(case_names), "\n", sep = "")
