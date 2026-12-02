# Original Img3232 R visual operations + independent R PT-F2 frozen-policy oracle.
# This is NOT the historical R08 decision policy (which can calibrate on test);
# it validates C23 Prototypes calibration on the same train/cal/test geometry.
pkg_dir <- Sys.getenv("VMAR_R32_PROJECT_DIR", "")
fixture_dir <- Sys.getenv("VMAR_IMAGE_F3_FIXTURE_DIR", "")
out_dir <- Sys.getenv("VMAR_IMAGE_R_ORACLE_DIR", "img_f3_r_oracle")
if (!nzchar(pkg_dir) || !nzchar(fixture_dir))
  stop("Set VMAR_R32_PROJECT_DIR and VMAR_IMAGE_F3_FIXTURE_DIR")
if (!requireNamespace("png", quietly = TRUE)) stop("Install the R package 'png'")
ref <- new.env(parent = globalenv())
for (name in c("02_validacion_img3232.R", "03_io_png_img3232.R",
               "04_dataset_img3232.R", "05_representaciones_img3232.R")) {
  src <- file.path(pkg_dir, "R", name)
  if (!file.exists(src)) stop("Missing original R source: ", src)
  source(src, local = ref, encoding = "UTF-8")
}

manifest <- utils::read.csv(file.path(fixture_dir, "manifest.csv"),
                             stringsAsFactors = FALSE, check.names = FALSE)
stopifnot(nrow(manifest) == 10L,
          identical(as.integer(table(factor(manifest$split,
                                            c("train", "cal", "test")))),
                    c(4L, 4L, 2L)))
if (anyDuplicated(manifest$sample_id)) stop("Duplicate sample IDs")
for (origin in unique(manifest$origin_id))
  if (length(unique(manifest$split[manifest$origin_id == origin])) > 1)
    stop("Origin-group leakage")

extract_rgb <- function(paths) {
  imgs <- lapply(paths, ref$leer_png_img3232)
  pixels <- t(vapply(imgs, as.numeric, numeric(3072L)))
  as.matrix(ref$extraer_representacion_img3232(list(X = pixels), "color_resumen"))
}
paths <- file.path(fixture_dir, manifest$png_path)
features <- extract_rgb(paths)
train <- which(manifest$split == "train")
cal <- which(manifest$split == "cal")
test <- which(manifest$split == "test")

normalization <- ref$normalizar_minmax_img3232(list(X = features[train, , drop = FALSE]))$normalizacion
apply_scale <- function(x) {
  ref$aplicar_normalizacion_minmax_img3232(list(X = as.matrix(x)), normalization)$X
}
scaled <- apply_scale(features)
train_x <- scaled[train, , drop = FALSE]
cal_x <- scaled[cal, , drop = FALSE]
test_x <- scaled[test, , drop = FALSE]
train_y <- as.integer(manifest$class_id[train])
cal_y <- as.integer(manifest$class_id[cal])
catalog <- unique(train_y)
stopifnot(identical(catalog, c(10L, 20L)), ncol(scaled) == 22L)

centroids_of <- function(x, y) {
  do.call(rbind, lapply(catalog, function(label) colMeans(x[y == label, , drop = FALSE])))
}
predict_one <- function(x, mu) {
  distances <- sqrt(rowSums((mu - matrix(x, nrow(mu), ncol(mu), byrow = TRUE))^2))
  scores <- -distances
  weights <- exp(scores - max(scores))
  probabilities <- weights / sum(weights)
  winner <- which.min(distances)
  runner <- max(probabilities[-winner])
  list(winner = winner, predicted = catalog[winner], q = probabilities[winner],
       margin = probabilities[winner] - runner, distance = distances[winner],
       distances = distances)
}
quantile7 <- function(x, p) as.numeric(stats::quantile(x, probs = p, type = 7, names = FALSE))
calibrate <- function(mu, train_rows, train_labels) {
  radii <- numeric(length(catalog))
  for (j in seq_along(catalog)) {
    own <- train_rows[train_labels == catalog[j], , drop = FALSE]
    radii[j] <- quantile7(vapply(seq_len(nrow(own)), function(i) {
      predict_one(own[i, ], mu)$distances[j]
    }, numeric(1)), 0.90)
  }
  predictions <- lapply(seq_len(nrow(cal_x)), function(i) predict_one(cal_x[i, ], mu))
  correct <- which(vapply(predictions, function(p) p$predicted, integer(1)) == cal_y)
  if (length(correct) < 4) stop("F3 R oracle requires four correct calibration rows")
  score_floor <- quantile7(vapply(predictions[correct], function(p) p$q, numeric(1)), .25)
  margin_floor <- quantile7(vapply(predictions[correct], function(p) p$margin, numeric(1)), .25)
  list(radii = radii, score_floor = score_floor, margin_floor = margin_floor,
       correct = length(correct))
}
decide <- function(x, mu, policy, name, phase) {
  p <- predict_one(x, mu)
  score_ok <- p$q >= policy$score_floor && p$margin >= policy$margin_floor
  cautious <- !score_ok && p$distance <= policy$radii[p$winner]
  kind <- if (score_ok) 1L else if (cautious) 2L else 3L
  data.frame(phase = phase, sample = name, kind = kind, reason = kind,
             predicted = p$predicted, score = p$q, margin = p$margin,
             distance = p$distance, radius = policy$radii[p$winner],
             stringsAsFactors = FALSE)
}

mu0 <- centroids_of(train_x, train_y)
policy0 <- calibrate(mu0, train_x, train_y)
novel_names <- c("novel_mid_a", "novel_mid_b")
novel_x <- apply_scale(extract_rgb(file.path(fixture_dir, paste0(novel_names, ".png"))))
base <- do.call(rbind, c(
  lapply(seq_along(test), function(i)
    decide(test_x[i, ], mu0, policy0, manifest$sample_id[test[i]], "base")),
  lapply(seq_along(novel_names), function(i)
    decide(novel_x[i, ], mu0, policy0, novel_names[i], "base"))
))

review_names <- c("review_dark", "review_bright")
review_x <- apply_scale(extract_rgb(file.path(fixture_dir, paste0(review_names, ".png"))))
train1 <- rbind(train_x, review_x)
labels1 <- c(train_y, 10L, 20L)
mu1 <- centroids_of(train1, labels1)
policy1 <- calibrate(mu1, train1, labels1)
revision1 <- decide(test_x[1, ], mu1, policy1, "test_dark", "revision1")

dir.create(out_dir, recursive = TRUE, showWarnings = FALSE)
options(digits = 17)
utils::write.csv(rbind(base, revision1), file.path(out_dir, "decisions_r.csv"),
                 row.names = FALSE)
utils::write.csv(data.frame(phase = c("base", "revision1"),
                            score_floor = c(policy0$score_floor, policy1$score_floor),
                            margin_floor = c(policy0$margin_floor, policy1$margin_floor),
                            correct_cal = c(policy0$correct, policy1$correct)),
                 file.path(out_dir, "calibration_r.csv"), row.names = FALSE)
cat("IMG-F3 independent R oracle export PASS: visual_source=Img3232.DSNeuralRNAS decisions=5 phases=2\n")
print(rbind(base, revision1))
