# Independent base-R oracle for NEW contracts (not original DSNeuralRNAS R).
# Run with Rscript <script> <C fixture CSV>.
args <- commandArgs(trailingOnly = TRUE)
if (length(args) != 1L) stop("Supply C fixture CSV")
x <- read.csv(args[1]); stopifnot(nrow(x) == 2016L, !anyDuplicated(x[,1:3]))
extract_reference <- function(s, pattern) {
  pixel <- function(r,c,ch) {
    switch(as.character(pattern), "0"=1+0*r, "1"=c/(s-1), "2"=r/(s-1),
      "3"=(r+c)%%2, "4"=((13*r+7*c+51*ch+3*r*c)%%256)/255, "5"=(ch+1)/4+0*r)
  }
  img <- array(0, c(s,s,3)); for (ch in 0:2) img[,,ch+1] <- outer(0:(s-1),0:(s-1),function(r,c) pixel(r,c,ch))
  y <- apply(img,c(1,2),mean); b <- s/4; natural <- rgb <- numeric(0)
  for (br in 0:3) for (bc in 0:3) {
    rr <- (br*b+1):((br+1)*b); cc <- (bc*b+1):((bc+1)*b)
    z <- y[rr,cc]; mu <- mean(z)
    natural <- c(natural,mu,sqrt(mean((z-mu)^2)),mean(abs(z[,2:b]-z[,1:(b-1)])),mean(abs(z[2:b,]-z[1:(b-1),])))
    rgb <- c(rgb,apply(img[rr,cc,,drop=FALSE],3,mean))
  }
  c(natural,rgb)
}
err <- numeric(0)
for (s in c(16,32,128)) for (t in 0:5) {
  r <- x[x$side==s & x$pattern==t,]; stopifnot(nrow(r)==112L, identical(sort(as.integer(r$index)),1:112))
  err <- c(err, abs(r$value - extract_reference(s,t)[r$index]))
}
stopifnot(length(err)==2016L, all(is.finite(err)), max(err)<=2e-12)
cat(sprintf("IMG-F4.2-R2-O.3 independent NEW R-C23 oracle PASS: comparisons=%d max_abs=%.3g\n",length(err),max(err)))
