# Independent policy replay, no packages or training. Boundary ties are reported,
# native C long double may differ from R binary64 exactly at a boundary.
args <- commandArgs(trailingOnly=TRUE)
stopifnot(length(args)==1)
x <- read.csv(file.path(args[1], 'policy_cases.csv'), check.names=FALSE)
if (nrow(x)>0) {
  stopifnot(all(is.finite(x$lambda_)), all(x$lambda_>=0), all(x$radius>=0), all(x$distance>=0))
  confident <- x$score>=x$score_floor & x$margin>=x$margin_floor
  veto <- confident & x$lambda_>0 & x$distance>x$lambda_*x$radius
  caution <- !confident & x$allow_cautious==1 & x$distance<=x$radius
  kind <- ifelse(confident, ifelse(veto,3L,1L),ifelse(caution,2L,3L))
  reason <- ifelse(confident,ifelse(veto,5L,1L),ifelse(caution,2L,3L))
  mismatch <- kind!=x$decision | reason!=x$reason
  near <- x$lambda_>0 & abs(x$distance-x$lambda_*x$radius)<=8*.Machine$double.eps*pmax(1,x$distance,x$lambda_*x$radius)
  if (any(mismatch)) stop(sprintf('R replay mismatch: %d cases (%d near geometric boundary); inspect native rounding before acceptance',sum(mismatch),sum(mismatch&near)))
  stopifnot(all(!veto | kind==3L))
}
cat(sprintf('O5F34 independent R replay PASS: proposal_cases=%d\n',nrow(x)))
