# Independent base-R audit of saved transformed references and native centroids.
# Usage: Rscript ... /path/to/continuity
args <- commandArgs(trailingOnly=TRUE)
stopifnot(length(args)==1L)
root <- args[1]
s <- read.csv(file.path(root,"summary.csv"), stringsAsFactors=FALSE)
stopifnot(nrow(s)>0, !anyDuplicated(s[c("profile","side","revision")]))
parse_vectors <- function(path) {
    lines <- grep("^O5E VECTOR ",readLines(path,warn=FALSE),value=TRUE)
    stopifnot(length(lines)>0)
    ids <- sub("^O5E VECTOR id=([^ ]+) .*","\\1",lines)
    labels <- sub("^.* label=([^ ]+) .*","\\1",lines)
    split <- sub("^.* split=([^ ]+) .*","\\1",lines)
    values <- lapply(strsplit(sub("^.* values=","",lines),",",fixed=TRUE),as.numeric)
    stopifnot(!anyDuplicated(ids), length(unique(lengths(values)))==1L)
    x <- do.call(rbind,values); stopifnot(all(is.finite(x)))
    list(ids=ids,labels=labels,split=split,x=x)
}
parse_centroids <- function(path) {
    lines <- grep("^O5 CENTROID ",readLines(path,warn=FALSE),value=TRUE)
    cl <- sub("^.* class=([^ ]+) .*","\\1",lines)
    j <- as.integer(sub("^.* index=([^ ]+) .*","\\1",lines))
    v <- as.numeric(sub("^.* value=","",lines)); stopifnot(all(is.finite(v)))
    out <- split(seq_along(v),cl)
    lapply(out,function(ix) {stopifnot(identical(sort(j[ix]),seq.int(0L,length(ix)-1L)));v[ix[order(j[ix])]]})
}
check <- function(x,y) {stopifnot(length(x)==length(y),all(abs(x-y)<=1e-12+1e-12*abs(y)));max(abs(x-y))}
refit_n <- recur_n <- 0L; max_refit <- max_recur <- 0
for (i in seq_len(nrow(s))) {
    r <- s[i,]; f <- file.path(root,r$profile,as.character(r$side),paste0("revision_",r$revision))
    a <- parse_vectors(file.path(f,"step.log")); c <- parse_centroids(file.path(f,"detail.txt"))
    for (k in names(c)) {
        sel <- a$labels==k & a$split=="train"; stopifnot(any(sel))
        ref <- colMeans(a$x[sel,,drop=FALSE]);max_refit <- max(max_refit,check(c[[k]],ref));refit_n <- refit_n+length(ref)
    }
    if(r$revision>0L) {
        fp <- file.path(root,r$profile,as.character(r$side),paste0("revision_",r$revision-1L))
        b <- parse_vectors(file.path(fp,"step.log")); p <- parse_centroids(file.path(fp,"detail.txt"))
        ix <- match(b$ids,a$ids);stopifnot(!anyNA(ix),identical(a$x[ix,,drop=FALSE],b$x),identical(a$labels[ix],b$labels),identical(a$split[ix],b$split))
        for(k in names(c)) {
            n <- sum(b$labels==k & b$split=="train"); z <- a$labels==k & a$split=="train" & !(a$ids %in% b$ids);m <- sum(z)
            ref <- if(m) (n*p[[k]]+colSums(a$x[z,,drop=FALSE]))/(n+m) else p[[k]]
            max_recur <- max(max_recur,check(c[[k]],ref));recur_n <- recur_n+length(ref)
        }
    }
}
cat(sprintf("O5E independent R-C23 centroid oracle PASS: refit=%d recurrence=%d max_abs_refit=%.17g max_abs_recurrence=%.17g\n",refit_n,recur_n,max_refit,max_recur))
