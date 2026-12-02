# Independent base-R oracle for observed revisions, not an optimization trace.
args <- commandArgs(trailingOnly=TRUE)
stopifnot(length(args)==1L)
root <- args[1L]
read <- function(name) read.csv(file.path(root,paste0(name,'.csv')), stringsAsFactors=FALSE, na.strings=c('','NA'), check.names=FALSE)
near <- function(x,y,tol=1e-12) stopifnot(length(x)==length(y), all(is.na(x)==is.na(y)), all(abs(x[!is.na(x)]-y[!is.na(y)])<=tol*pmax(1,abs(y[!is.na(y)]))))
# scaled sum of squares, independent of native hypot accumulation
norm2 <- function(x) {stopifnot(length(x)>0L,all(is.finite(x))); s<-max(abs(x)); if(s==0) 0 else s*sqrt(sum((x/s)^2))}
n <- read('norm_inputs')
ref <- vapply(seq_len(nrow(n)),function(i){v<-as.numeric(strsplit(substring(n$values[i],2L,nchar(n$values[i])-1L),',',fixed=TRUE)[[1L]]); stopifnot(length(v)==n$dimension[i]);norm2(v)},numeric(1L))
near(n$native_norm,ref)
t <- read('transitions'); cls <- read('class_telemetry'); f <- read('family_telemetry'); c <- read('state_cases'); p <- read('paired_cases'); sep <- read('separation')
keys <- c('profile','side','revision')
key <- function(d) do.call(paste,c(d[keys],sep='|'))
stopifnot(!anyDuplicated(key(t)))
near(c$score-c$score_floor,c$score_slack);near(c$margin-c$margin_floor,c$margin_slack)
near(ifelse(c$lambda_>0,c$lambda_*c$radius-c$distance,NA_real_),c$geometric_slack)
near(ifelse(c$radius>0,c$distance/c$radius,NA_real_),c$distance_ratio)
near(p$boundary_change+p$distance_change_contribution,p$delta_geometric_slack)
for(i in seq_len(nrow(t))) {
  k <- key(t)[i]; a<-cls[key(cls)==k,]; b<-f[key(f)==k,]; pairs<-p[key(p)==k,]; stopifnot(nrow(a)>0L,nrow(b)>0L,nrow(pairs)>0L)
  near(norm2(a$centroid_displacement),t$centroid_displacement[i]);near(norm2(a$new_radius-a$old_radius),t$radius_displacement[i]); near(a$new_radius-a$old_radius,a$delta_radius)
  for(j in seq_len(nrow(a))) {z<-b[b$class_id==a$class_id[j],];near(norm2(z$displacement),a$centroid_displacement[j]); if(a$centroid_displacement[j]>0) near(sum(z$squared_fraction),1) else stopifnot(all(is.na(z$squared_fraction)))}
  stopifnot(sum(pairs$old_decision!=pairs$new_decision)==t$decision_changes[i],sum(pairs$old_predicted!=pairs$new_predicted)==t$candidate_changes[i])
  for(ch in c('score','margin','distance','radius','score_slack','margin_slack','geometric_slack','distance_ratio')) near(pairs[[paste0('new_',ch)]]-pairs[[paste0('old_',ch)]],pairs[[paste0('delta_',ch)]])
  stopifnot(sum((pairs$old_geometric_slack>=0)!=(pairs$new_geometric_slack>=0),na.rm=TRUE)==t$geometric_crossings[i])
  old<-c[c$profile==t$profile[i]&c$side==t$side[i]&c$revision==t$parent_revision[i],]; new<-c[key(c)==k,]; stopifnot(setequal(old$origin,new$origin),nrow(old)==nrow(pairs))
  eval <- function(d) {a<-d[d$split=='dev',];b<-d[d$split=='novelty_dev',]; good<-sum(a$decision==1&a$true==a$predicted); acc<-sum(a$decision==1)+sum(b$decision==1); c(candidate_accuracy=mean(a$true==a$predicted),correct_coverage=good/nrow(a),strict_rejection=mean(b$decision==3),false_accept=mean(b$decision==1),wrong_known=mean(a$decision==1&a$true!=a$predicted),selective_accuracy=if(acc>0) good/acc else NA_real_)}
  dy<-eval(new)-eval(old);near(unname(dy),as.numeric(unlist(t[i,paste0('delta_',names(dy))])));near(norm2(dy[!is.na(dy)]),t$outcome_displacement[i]);stopifnot(sum(!is.na(dy))==t$outcome_dimensions[i])
}
near(sep$new_separation-sep$old_separation,sep$delta_separation)
cols <- intersect(paste0('delta_',c('intensity','variability','horizontal','vertical','rgb')),names(sep))
near(rowSums(sep[cols],na.rm=TRUE),sep$delta_separation)
cat(sprintf('O5F12 independent R oracle PASS: norms=%d transitions=%d classes=%d families=%d paired=%d separations=%d max_abs_norm=%.17g\n',nrow(n),nrow(t),nrow(cls),nrow(f),nrow(p),nrow(sep),max(abs(ref-n$native_norm))))
