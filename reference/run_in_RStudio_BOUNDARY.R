# Run from package root after building the shared core library.
args <- commandArgs(trailingOnly = TRUE)
lib <- Sys.getenv("VMAR_IMAGE_BOUNDARY_LIBRARY")
if (!nzchar(lib) && length(args)) lib <- args[[1]]
if(!nzchar(lib) || !file.exists(lib)) stop("Provide path to shared library")
dyn.load(lib)

decide_c <- function(ids,d,score,candidate,calibrated,radius,p,cautious) {
  a <- .C("vmar_image_boundary_r_decide",as.integer(length(ids)),as.integer(ids),as.double(d),
          as.double(score),as.integer(candidate),as.integer(calibrated),as.double(radius),
          as.double(p),as.integer(cautious),result=integer(6),q=double(1),status=integer(1))
  if(a$status!=0L) stop("C status ",a$status)
  c(a$result,a$q)
}
oracle <- function(ids,d,candidate,calibrated,radius,p,cautious) {
  ord <- order(d,ids); first <- ord[1]; second <- if(length(d)>1) ord[2] else NA_integer_
  action <- 2; state <- 4; accepted <- 0; cautious_out <- 0; hasq <- 0; q <- 0
  if(calibrated) {
    if(candidate!=ids[first]) state <- 5
    else if(radius==0 && d[first]>0) {action<-3;state<-3}
    else {
      q <- if(radius==0) 0 else d[first]/radius; hasq <- 1
      if(q>p[2]) {action<-3;state<-3}
      else if(is.na(second) || d[second]==0 || d[second]==d[first] ||
              d[second]-d[first]<p[3] || d[first]/d[second]>p[4]) state <- 2
      else if(q<=p[1] || cautious) {
        action<-1;state<-1;accepted<-candidate;cautious_out<-as.integer(q>p[1])
      } else state<-4
    }
  }
  c(action,state,candidate,accepted,cautious_out,hasq,q)
}
set.seed(20261227)
for(i in seq_len(1000)) {
  k<-sample(1:6,1); ids<-sample(1:20,k); d<-runif(k,0,4)
  if(i%%11==0) d[]<-0
  candidate<-ids[sample.int(length(ids),1)]; calibrated<-sample(0:1,1); radius<-sample(c(0,.5,1,2),1)
  p<-c(.8,1.8,.05,.85); cautious<-sample(0:1,1)
  a<-decide_c(ids,d,rep(.5,k),candidate,calibrated,radius,p,cautious)
  b<-oracle(ids,d,candidate,calibrated,radius,p,cautious)
  stopifnot(isTRUE(all.equal(a,b,tolerance=1e-12)))
}
cat("B09: 1000 C/R boundary comparisons PASS\n")

dyn.unload(lib)
