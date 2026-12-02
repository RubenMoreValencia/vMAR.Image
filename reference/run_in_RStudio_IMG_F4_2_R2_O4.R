# Independent R oracle for normalized natural feature multipliers.
args <- commandArgs(trailingOnly = TRUE)
stopifnot(length(args) == 1L)
x <- read.csv(args[1L])
stopifnot(nrow(x) == 176L, !anyDuplicated(x[c('rep','index')]))
errors <- numeric(0)
for (r in c(11L,12L)) {
  a <- x[x$rep == r, ]
  d <- if (r == 11L) 64L else 112L
  stopifnot(identical(as.integer(a$index), seq_len(d)-1L))
  m <- as.numeric(unlist(a[1L,c('mean','deviation','horizontal','vertical','rgb')]))
  sizes <- c(16,16,16,16,48)
  f <- m * sqrt(d / (sizes * sum(m*m)))
  expected <- c(rep(f[1:4],16L),if (r==12L) rep(f[5],48L) else numeric(0))
  stopifnot(abs(sum(expected^2)-d)<1e-10)
  errors <- c(errors, abs(a$factor-expected))
}
stopifnot(max(errors)<1e-12)
cat(sprintf('IMG-F4.2-R2-O.4 independent R weight oracle PASS: comparisons=%d max_abs=%.3g\n',length(errors),max(errors)))
