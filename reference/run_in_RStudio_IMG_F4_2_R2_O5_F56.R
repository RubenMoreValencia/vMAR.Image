# Base R independent aggregation of explicit trajectory cases, no training.
args <- commandArgs(trailingOnly=TRUE)
stopifnot(length(args)==1)
read <- function(n) read.csv(file.path(args[1],n),stringsAsFactors=FALSE,check.names=FALSE,na.strings=c('','NA'))
x <- read('trajectory_cases.csv'); s <- read('trajectory_states.csv'); a <- read('trajectory_summary.csv')
cols <- c('candidate_accuracy','correct_coverage','strict_rejection','false_accept','wrong_known','selective_accuracy')
stopifnot(!anyDuplicated(x[c('group','trajectory','revision','origin')]),!anyDuplicated(s[c('group','trajectory','revision')]),!anyDuplicated(a[c('group','trajectory','aggregate','metric')]))
maxerr <- 0
same <- function(got,want) {
  stopifnot(identical(is.na(got),is.na(want)))
  if (!is.na(got)) {
    stopifnot(is.finite(got),is.finite(want),abs(got-want)<=1e-12)
    maxerr <<- max(maxerr,abs(got-want))
  }
}
for (i in seq_len(nrow(s))) {
  z <- x[x$group==s$group[i] & x$trajectory==s$trajectory[i] & x$revision==s$revision[i],,drop=FALSE]
  k <- z$split=='dev'; n <- z$split=='novelty_dev'; ac <- z$decision==1; good <- z$true==z$predicted
  stopifnot(any(k),any(n),all(k|n),all(z$decision %in% 1:3))
  vals <- c(sum(k&good)/sum(k),sum(k&good&ac)/sum(k),sum(n&z$decision==3)/sum(n),sum(n&ac)/sum(n),sum(k&ac&!good)/sum(k),if(sum(ac)) sum(k&good&ac)/sum(ac) else NA_real_)
  for(j in seq_along(cols)) same(vals[j],s[[cols[j]]][i])
}
for(i in seq_len(nrow(a))) {
  z <- s[s$group==a$group[i]&s$trajectory==a$trajectory[i],,drop=FALSE];z <- z[order(z$revision),,drop=FALSE]
  v <- z[[a$metric[i]]]; stopifnot(length(v)>0)
  got <- if(a$aggregate[i]=='final') tail(v,1) else if(anyNA(v)) NA_real_ else switch(a$aggregate[i],mean=mean(v),min=min(v),max=max(v))
  same(got,a$value[i])
}
cat(sprintf('O5F56 independent R trajectory oracle PASS: cases=%d states=%d summaries=%d max_abs=%.17g\n',nrow(x),nrow(s),nrow(a),maxerr))
