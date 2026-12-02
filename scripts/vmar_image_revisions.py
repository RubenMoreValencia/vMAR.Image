#!/usr/bin/env python3
"""O5-E: immutable revision library and DEV continuity experiment. No refit.
Native CLI performs updates, recalibration and checkpoint serialization. Python
orchestrates explicit reviewed origins, validates evidence and independently
recomputes centroid/decision/geometry diagnostics. No final R2/R3 PNG read.
"""
import argparse,csv,hashlib,json,math,pathlib,subprocess,tempfile
from collections import defaultdict,Counter
from vmar_image_catalog import Catalog,build_catalog,contained,digest,inspect,native,parse_fields,require,sha,write_json
from run_img_f4_2_r2_o3 import read_active
from run_img_f4_2_r2_o import dev_manifest

PROTOCOL='vmar-image-revision-library-v1'
DEFAULT_PROFILES=('natural_rgb_ablate_3','natural_rgb_normalized_full')

def origin_number(origin):
    return int.from_bytes(hashlib.sha256(('vmar-origin-v1:'+origin).encode()).digest()[:8],'little')

def assign_roles(rows,explicit=None):
    by=defaultdict(list);roles={}
    for r in rows:
        oid=r['origin_id'];s=r['split']
        if s=='dev':by[r['class_id']].append(oid);roles[oid]=-2
        else:roles[oid]={'train':0,'cal':-1,'novelty_dev':-2}[s]
    if explicit is None:
        batches=[[],[]]
        for label,origins in sorted(by.items()):
            unique=sorted(set(origins));require(len(unique)>=3,'Need >=3 development origins per class')
            order=sorted(unique,key=lambda x:(hashlib.sha256(('O5E-review-v1:'+label+':'+x).encode()).digest(),x))
            for i in range(2):batches[i].append(order[i])
    else:batches=explicit
    require(isinstance(batches,list) and len(batches)==2 and all(isinstance(b,list) and b for b in batches),'Exactly two nonempty review batches required')
    allowed={o for v in by.values() for o in v};added=[x for b in batches for x in b]
    require(len(set(added))==len(added) and set(added)<=allowed,'Review origins must be unique known DEV origins')
    for i,b in enumerate(batches,1):
        for oid in b:roles[oid]=i
    require(all(any(roles[o]==-2 for o in set(v)) for v in by.values()),'Keep known evaluation per class')
    return roles,batches

def native_detail(reader,model,output=None):
    text=native(reader,'detail',model);features={};centroids=defaultdict(dict)
    if output is not None:output.write_text(text)
    for line in text.splitlines():
        x=parse_fields(line)
        if line.startswith('O5 FEATURE '):features[int(x['index'])]=tuple(float(x[k]) for k in ('min','max','weight'))
        elif line.startswith('O5 CENTROID '):centroids[int(x['class'])][int(x['index'])]=float(x['value'])
    return features,dict(centroids)

def parse_vectors(text):
    out={}
    for line in text.splitlines():
        if line.startswith('O5E VECTOR '):
            x=parse_fields(line);oid=int(x['id']);require(oid not in out,'Duplicate reference vector');out[oid]=(int(x['label']),x['split'],list(map(float,x['values'].split(','))))
    return out

def close(a,b):return math.isclose(a,b,rel_tol=1e-12,abs_tol=1e-12)

def oracle_centroids(vectors,centroids,prior=None,prior_vectors=None):
    # Independent refit mean from declared training vectors (no native training).
    by=defaultdict(list)
    for oid,(label,split,values) in vectors.items():
        if split=='train':by[label].append(values)
    require(set(by)==set(centroids),'Reference class mismatch')
    max_refit=0.;max_recurrence=0.;cells=0
    for k,rows in by.items():
        for j,v in centroids[k].items():
            ref=math.fsum(x[j] for x in rows)/len(rows);require(close(v,ref),'Centroid mean mismatch')
            max_refit=max(max_refit,abs(v-ref));cells+=1
            if prior is not None:
                before=[a[2] for a in prior_vectors.values() if a[0]==k and a[1]=='train']
                add=[a[2] for oid,a in vectors.items() if a[0]==k and a[1]=='train' and oid not in prior_vectors]
                ref2=(len(before)*prior[k][j]+math.fsum(x[j] for x in add))/(len(before)+len(add)) if add else prior[k][j]
                require(close(v,ref2),'Incremental recurrence mismatch');max_recurrence=max(max_recurrence,abs(v-ref2))
    return dict(centroid_cells=cells,max_abs_refit=max_refit,max_abs_recurrence=max_recurrence)

def decisions(reader,path,eval_rows,png_root):
    result=native(reader,'decide',path,*[png_root/r['png_path'] for r in eval_rows]);parsed=[parse_fields(s) for s in result.splitlines() if s.startswith('O5 DECISION ')]
    require(len(parsed)==len(eval_rows),'Evaluation membership mismatch');out=[]
    for i,(x,r) in enumerate(zip(parsed,eval_rows)):
        require(int(x['index'])==i,'Decision order mismatch');out.append(dict(origin=r['origin_id'],split=r['split'],true=int(r['class_id']),predicted=int(x['predicted']),decision=int(x['decision']),reason=int(x['reason']),**{k:float(x[k]) for k in ('score','margin','distance','radius')}))
    return out

def metrics(rows):
    k=[x for x in rows if x['split']=='dev'];n=[x for x in rows if x['split']=='novelty_dev'];c=sum(x['decision']==1 and x['true']==x['predicted'] for x in k);a=sum(x['decision']==1 for x in k);u=sum(x['decision']==1 for x in n)
    require(k and n,'Missing evaluation group')
    return dict(known_n=len(k),novelty_n=len(n),correct_coverage=c/len(k),wrong_known=(a-c)/len(k),false_accept=u/len(n),strict_rejection=sum(x['decision']==3 for x in n)/len(n),candidate_accuracy=sum(x['true']==x['predicted'] for x in k)/len(k),selective_accuracy=c/(a+u) if a+u else None,accepted_known=a,accepted_novelty=u)

def validate_explanation(text):
    dist={};families={};pairs={};pf={};error=0.
    for l in text.splitlines():
        x=parse_fields(l)
        if l.startswith('O5 CLASS '):dist[x['class']]=float(x['squared_distance'])
        elif l.startswith('O5 FAMILY '):families[(x['class'],x['family'])]=float(x['squared_distance'])
        elif l.startswith('O5 SEPARATION '):pairs[(x['first'],x['second'])]=float(x['squared_difference'])
        elif l.startswith('O5 SEPARATION_FAMILY '):pf[(x['first'],x['second'],x['family'])]=float(x['difference'])
    require(len(pairs)==len(dist)*(len(dist)-1)//2,'Missing class separations')
    for (a,b),v in pairs.items():
        ref=dist[b]-dist[a];require(close(v,ref),'Wrong separation');error=max(error,abs(v-ref));vals=[]
        for (aa,bb,g),x in pf.items():
            if (aa,bb)==(a,b):
                ref=families[(b,g)]-families[(a,g)];require(close(x,ref),'Wrong family separation');error=max(error,abs(x-ref));vals.append(x)
        if vals:require(close(math.fsum(vals),v),'Family separation does not close');error=max(error,abs(math.fsum(vals)-v))
    return dict(class_pairs=len(pairs),family_pairs=len(pf),max_abs=error)

class RevisionLibrary:
    """Read-only local lineage, SHA-verified checkpoint access. The static
    catalog remains compatible with C/D; incremental files live in this layer."""
    def __init__(self,root,reader,checkpoint_reader):
        self.root=pathlib.Path(root).resolve();self.reader=pathlib.Path(reader).resolve();self.checkpoint_reader=pathlib.Path(checkpoint_reader).resolve();self.index=json.loads((self.root/'lineage.json').read_text());require(self.index['protocol']==PROTOCOL,'Wrong revision protocol');require(self.index['content_sha256']==digest({k:v for k,v in self.index.items() if k!='content_sha256'}),'Lineage hash mismatch');self.catalog=Catalog(self.root/'catalog',self.reader)
    def query(self,**filters):
        require(set(filters)<={'profile','side','revision','checkpoint_sha256'},'Unknown lineage filter');return [dict(x) for x in self.index['revisions'] if all(x[k]==v for k,v in filters.items())]
    def retrieve(self,profile,side,revision):
        rows=self.query(profile=profile,side=side,revision=revision);require(len(rows)==1,'Missing or ambiguous revision');r=rows[0];p=contained(self.root,r['checkpoint']);require(sha(p)==r['checkpoint_sha256'],'Checkpoint SHA mismatch');return p
    def compare(self,profile,side,png,revisions=None):
        rows=sorted(self.query(profile=profile,side=side),key=lambda r:r['revision']);rows=[r for r in rows if revisions is None or r['revision'] in revisions]
        require(rows and (revisions is None or {r['revision'] for r in rows}==set(revisions)),'Missing requested revision')
        result=self.catalog.compare([r['entry_id'] for r in rows],png)
        for x,r in zip(result['models'],rows):x.update(revision=r['revision'],checkpoint_sha256=r['checkpoint_sha256'])
        return result
    def verify(self,parent_catalog=None,native_check=False):
        base=None
        if parent_catalog is not None:
            base=Catalog(parent_catalog,self.reader);require(base.index['content_sha256']==self.index['parent_catalog_sha256'],'Parent catalog mismatch')
        self.catalog.verify(native_check);require(sha(contained(self.root,'plan.json'))==self.index['plan_sha256'],'Plan hash mismatch');seen={};native_count=0
        for r in self.index['revisions']:
            key=(r['profile'],r['side'],r['revision']);require(key not in seen,'Duplicate revision');p=self.retrieve(*key)
            m=self.catalog.retrieve(r['entry_id']);require(sha(m)==r['snapshot_sha256'],'Projection SHA mismatch')
            require(self.catalog.entries[r['entry_id']]['provenance']==r['provenance'],'Projection provenance mismatch')
            for rel,h in r['evidence_sha256'].items():require(sha(contained(self.root,rel))==h,'Revision evidence SHA mismatch')
            if r['revision']==0:
                require(r['parent_kind']=='static' and r['parent_sha256']==r['base_sha256'],'Wrong base linkage')
                if base:require(sha(base.retrieve(r['base_entry_id']))==r['base_sha256'],'Base snapshot mismatch')
            else:
                q=seen.get((r['profile'],r['side'],r['revision']-1));require(q and r['parent_kind']=='checkpoint' and r['parent_sha256']==q['checkpoint_sha256'] and r['base_sha256']==q['base_sha256'] and r['base_entry_id']==q['base_entry_id'],'Broken lineage')
            if native_check:
                with tempfile.TemporaryDirectory() as t:
                    f=pathlib.Path(t)/'restored.vmar';text=native(self.checkpoint_reader,'export',p,f);require(sha(f)==r['snapshot_sha256'],'Native projection mismatch');require(text==r['receipt'],'Native ledger mismatch');native_count+=1
            seen[key]=r
        return dict(revisions=len(seen),native_recovered=native_count,base_catalog_verified=base is not None)

def run(catalog,reader,checkpoint_reader,png_root,out,source_id,profiles,fold='seed_101',sides=(16,32,128),excluded=(),review_batches=None):
    cat=Catalog(catalog,reader);cat.verify();root=pathlib.Path(png_root).resolve();out=pathlib.Path(out).resolve();out.mkdir(parents=True,exist_ok=False)
    source=next(s for s in cat.index['sources'] if s['source_id']==source_id);evroot=cat.root/'evidence'/source_id;part=contained(evroot,'partitions/'+fold+'.tsv');require(sha(part)==source['folds'][fold],'Partition identity mismatch');rows,groups,_,_=read_active(part)
    roles,batches=assign_roles(rows,review_batches);require(not(set(groups)&set(excluded)),'Final origin leaked into active partition')
    origins=set(groups)|set(excluded);idmap={o:origin_number(o) for o in origins};require(len(set(idmap.values()))==len(idmap) and all(idmap.values()),'Origin ID collision')
    for r in rows:
        p=contained(root,r['png_path']);require(sha(p)==r['sha256'],'Active PNG hash mismatch')
    plan=dict(protocol='O5-E-DEV-continuity-v1',source_id=source_id,fold=fold,partition_sha256=sha(part),parent_catalog_sha256=cat.index['content_sha256'],profiles=list(profiles),sides=list(sides),review_batches=batches,roles=roles,origin_ids=idmap,excluded_final_origins=sorted(excluded),warning='DEV annotations simulate reviewed arrivals; not new independent observations or R3. Fixed representation, scaler, weights, calibration partition and evaluation subset.')
    write_json(out/'plan.json',plan);plan_sha=sha(out/'plan.json');revisions=[];snapshots=[];summary=[];all_decisions=[]
    for side in sides:
        side_rows=[r for r in rows if int(r['side'])==side];eval_rows=[r for r in side_rows if roles[r['origin_id']]==-2];planfile=out/f'plan_{side}.tsv'
        with planfile.open('x') as f:
            for r in side_rows:
                path=str(root/r['png_path']);require('\t' not in path and '\n' not in path,'Unsupported path')
                f.write(f"{roles[r['origin_id']]}\t{idmap[r['origin_id']]}\t{r['class_id']}\t{path}\n")
            for oid in sorted(excluded):f.write(f'-2\t{idmap[oid]}\t0\t-\n')
        for profile in profiles:
            match=cat.query(source_id=source_id,profile=profile,fold=fold,side=side,calibrated=True);require(len(match)==1,'Base model absent or ambiguous');entry=match[0];base=cat.retrieve(entry['entry_id']);parent=base;parent_hash=sha(base);frozen,prev_centroids=native_detail(reader,base);prev_vectors=None;baseline=decisions(reader,base,eval_rows,root);base_m=metrics(baseline)
            branch=out/profile/str(side);branch.mkdir(parents=True)
            write_json(branch/'baseline.json',dict(metrics=base_m,decisions=baseline))
            for rev in range(3):
                folder=branch/f'revision_{rev}';folder.mkdir();cp=folder/'state.vmei';preview=folder/'before_restore.vmar';restored=folder/'model.vmar';prov=dict(stage='incremental_DEV',profile=profile,fold=fold,side=side,revision=rev,base_sha256=entry['sha256'],parent_sha256=parent_hash,parent_kind='static' if rev==0 else 'checkpoint',plan_sha256=plan_sha)
                log=native(checkpoint_reader,'step',parent,planfile,rev,cp,preview,json.dumps(prov,separators=(',',':')));(folder/'step.log').write_text(log)
                fresh=native(checkpoint_reader,'export',cp,restored);(folder/'restore.log').write_text(fresh);require(sha(preview)==sha(restored),'Fresh-process projection differs')
                before=decisions(reader,preview,eval_rows,root);after=decisions(reader,restored,eval_rows,root);require(before==after,'Fresh-process decisions differ')
                features,centroids=native_detail(reader,restored,folder/'detail.txt');require(features==frozen,'Frozen preprocessor changed');vectors=parse_vectors(log);audit=oracle_centroids(vectors,centroids,prev_centroids if rev else None,prev_vectors)
                if rev==0:
                    require(centroids==prev_centroids,'Bootstrap altered learned centroids')
                    require(all(x['predicted']==y['predicted'] and x['decision']==y['decision'] and x['reason']==y['reason'] and all(close(x[k],y[k]) for k in ('score','margin','distance','radius')) for x,y in zip(baseline,after)),'Bootstrap decisions differ from base')
                else:
                    require(all(vectors[k]==v for k,v in prev_vectors.items()),'Prior transformed references changed')
                ex=native(reader,'explain',restored,root/next(r['png_path'] for r in eval_rows if r['split']=='dev'));(folder/'explanation.txt').write_text(ex);geometry=validate_explanation(ex)
                drift={str(k):math.sqrt(math.fsum((centroids[k][j]-prev_centroids[k][j])**2 for j in centroids[k])) for k in centroids};measured=metrics(after);write_json(folder/'decisions.json',after);write_json(folder/'diagnostic.json',dict(metrics=measured,oracle=audit,geometry=geometry,centroid_drift=drift))
                evidence=[planfile,out/'plan.json',branch/'baseline.json',folder/'step.log',folder/'restore.log',folder/'explanation.txt',folder/'detail.txt',folder/'decisions.json',folder/'diagnostic.json']
                r=dict(profile=profile,side=side,revision=rev,base_entry_id=entry['entry_id'],base_sha256=entry['sha256'],parent_kind=prov['parent_kind'],parent_sha256=parent_hash,checkpoint=str(cp.relative_to(out)),checkpoint_sha256=sha(cp),snapshot_sha256=sha(restored),provenance=prov,receipt=fresh,evidence_sha256={str(p.relative_to(out)):sha(p) for p in evidence},metrics=measured,oracle=audit,geometry=geometry,centroid_drift=drift)
                revisions.append(r);snapshots.append(restored);summary.append(dict(profile=profile,side=side,revision=rev,**measured,**audit,**geometry,max_centroid_drift=max(drift.values())));all_decisions.extend(dict(profile=profile,side=side,revision=rev,**x) for x in after);parent=cp;parent_hash=sha(cp);prev_centroids=centroids;prev_vectors=vectors
                print(f'O5E {profile} side={side} revision={rev}: {len(after)} exact fresh decisions; CC={measured["correct_coverage"]:.6f}',flush=True)
            require(sha(base)==entry['sha256'],'Base model modified')
    newcat=build_catalog(reader,out/'catalog',standalone=snapshots)
    for r in revisions:
        matching=newcat.query(sha256=r['snapshot_sha256']);require(len(matching)==1,'Missing revision projection');r['entry_id']=matching[0]['entry_id']
    index=dict(protocol=PROTOCOL,parent_catalog_sha256=cat.index['content_sha256'],plan_sha256=plan_sha,revisions=revisions);index['content_sha256']=digest(index);write_json(out/'lineage.json',index)
    for name,data in [('summary.csv',summary),('decisions.csv',all_decisions)]:
        with (out/name).open('x',newline='') as f:w=csv.DictWriter(f,fieldnames=list(data[0]));w.writeheader();w.writerows(data)
    library=RevisionLibrary(out,reader,checkpoint_reader);result=library.verify(catalog,native_check=True);result.update(exact_fresh_decisions=len(all_decisions),max_abs_refit=max(r['oracle']['max_abs_refit'] for r in revisions),max_abs_recurrence=max(r['oracle']['max_abs_recurrence'] for r in revisions),final_origins_excluded=len(excluded));write_json(out/'verify.json',result);comparisons=[]
    for side in sides:
        query=next(r for r in rows if int(r['side'])==side and r['split']=='dev' and roles[r['origin_id']]==-2)
        for profile in profiles:comparisons.append(dict(profile=profile,origin=query['origin_id'],**library.compare(profile,side,root/query['png_path'])))
    write_json(out/'revision_comparisons.json',comparisons);print('O5E CONTINUITY PASS: '+json.dumps(result),flush=True);return result

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--catalog',required=True,type=pathlib.Path);p.add_argument('--reader',required=True,type=pathlib.Path);p.add_argument('--checkpoint-reader',required=True,type=pathlib.Path);p.add_argument('--png-root',required=True,type=pathlib.Path);p.add_argument('--r2-evidence',required=True,type=pathlib.Path);p.add_argument('--output',required=True,type=pathlib.Path);p.add_argument('--source-id');p.add_argument('--profile',action='append');p.add_argument('--fold',default='seed_101');p.add_argument('--side',action='append',type=int,choices=(16,32,128));p.add_argument('--review-plan',type=pathlib.Path);a=p.parse_args()
    cat=Catalog(a.catalog,a.reader);sid=a.source_id or next(s['source_id'] for s in cat.sources() if s['kind']=='archive' and s['entries']==255);source=next(s for s in cat.index['sources'] if s['source_id']==sid);lockpath=a.r2_evidence/'selection'/'selection.lock.json';manifest=a.r2_evidence/'audited.tsv';lock=json.loads(lockpath.read_text());require(lock['protocol']=='IMG-F4.2-R2-dev-sealed-selection-v1','Wrong R2 lock');require(sha(lockpath)=='df891f1d003daa9a13059173d691057e12b8cd73f03199e42b4f79440e19dece','Unexpected historical R2 lock')
    with tempfile.TemporaryDirectory() as t:
        active=pathlib.Path(t)/'active.tsv';_,n=dev_manifest(manifest,a.png_root.resolve(),active,lock);require(sha(active)==source['active_sha256'],'Catalog active set differs from R2 lock')
    excluded={r['origin_id'] for r in csv.DictReader(manifest.open(),delimiter='\t') if r['split'] in ('test','novelty')};require(len(excluded)==n==28,'Final exclusion mismatch')
    review=json.loads(a.review_plan.read_text()) if a.review_plan else None
    run(a.catalog,a.reader,a.checkpoint_reader,a.png_root,a.output,sid,a.profile or DEFAULT_PROFILES,a.fold,a.side or (16,32,128),excluded,review)
if __name__=='__main__':main()
