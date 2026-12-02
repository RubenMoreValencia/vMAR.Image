#!/usr/bin/env python3
"""O5-C/D: immutable local catalog, independent of fitting. Python orchestration;
all snapshot loading and inference use the native installed vmar_image_snapshot.
Evidence is local/declarative, not an authenticated scientific attestation.
"""
import argparse,copy,csv,hashlib,json,math,os,pathlib,re,shutil,subprocess,tempfile
from collections import Counter
from archive_o4_models import cases
from run_img_f4_2_r2_o import sha,SIDES
from run_img_f4_2_r2_o3 import read_active,split_rows
from run_img_f4_2_r2_selection import parse_fields
from vmar_image_explore import validate,summarize

VERSION='vmar-image-catalog-v1'
METRICS=('correct_coverage','strict_rejection','false_accept','wrong_known','known_candidate_accuracy','selective_accuracy','coverage','novelty_cautious')
ROBUST=('correct_mean','correct_min','reject_mean','false_max','wrong_max','candidate_mean','correct_sd','selective_mean')
POLICY=('temperature','score_quantile','margin_quantile','radius_quantile','lambda','min_correct','allow_cautious')
REP={2:'color',3:'spatial',5:'mixed',10:'mixed',11:'natural',12:'natural_rgb'}

def require(ok,msg):
    if not ok:raise ValueError(msg)

def read_json(p):return json.loads(p.read_text())
def canonical(x):return json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode()
def digest(x):return hashlib.sha256(canonical(x)).hexdigest()
def write_json(p,x):p.write_text(json.dumps(x,indent=2,allow_nan=False)+'\n')
def contained(root,rel):
    p=(root/rel).resolve();require(p.is_relative_to(root.resolve()) and p.is_file(),'Missing or external file: '+str(rel));return p

def native(reader,*args):
    return subprocess.run([str(pathlib.Path(reader).resolve()),*map(str,args)],check=True,capture_output=True,text=True).stdout

def inspect(reader,path):
    lines=native(reader,'inspect',path).splitlines();a=parse_fields(lines[0]);b=dict(t.split('=',1) for t in lines[1].split());p=lines[2].removeprefix('provenance=')
    try:prov=json.loads(p)
    except ValueError:prov=p
    counts=[parse_fields(l) for l in lines[3:] if re.fullmatch(r'class=\d+ count=\d+',l)]
    class_counts={x['class']:int(x['count']) for x in counts};require(len(class_counts)==int(a['classes']) and sum(class_counts.values())==int(a['train']),'Native catalog mismatch')
    return dict(class_counts=class_counts,class_ids=[int(x['class']) for x in counts],side=int(a['side']),representation=int(a['rep']),dim=int(a['dim']),schema=a['schema'],weights=a['weights'],native_identity=a['native_identity'],calibrated=bool(int(a['calibrated'])),train=int(a['train']),classes=int(a['classes']),policy={k:float(b[k]) for k in POLICY},provenance=prov,inspection='\n'.join(lines)+'\n')

def checked_metrics(log,side,partition,declared,info):
    allcases=cases(log);rr={r['sample_id']:r for r in partition if int(r['side'])==side and r['split'] in ('dev','novelty_dev')};cc={k[1]:v for k,v in allcases.items() if k[0]==side}
    require(set(rr)==set(cc),'Case membership mismatch')
    known=[];novel=[]
    for k,x in cc.items():
        r=rr[k];require(x['origin']==r['origin_id'] and x['true']==r['class_id'] and x['phase']=='dev' and x['split']==('known' if r['split']=='dev' else 'novelty'),'Case metadata mismatch')
        require(x['decision'] in ('1','2','3') and all(math.isfinite(float(x[f])) for f in ('score','margin','distance','radius')),'Invalid decision')
        (known if x['split']=='known' else novel).append(x)
    n,m=len(known),len(novel);require(n>0 and m>0,'Empty evaluation split')
    c=sum(x['decision']=='1' and x['predicted']==x['true'] for x in known);a=sum(x['decision']=='1' for x in known);u=sum(x['decision']=='1' for x in novel)
    vals=dict(correct_coverage=c/n,strict_rejection=sum(x['decision']=='3' for x in novel)/m,false_accept=u/m,wrong_known=(a-c)/n,known_candidate_accuracy=sum(x['predicted']==x['true'] for x in known)/n,selective_accuracy=c/(a+u) if a+u else 0.,coverage=a/n,novelty_cautious=sum(x['decision']=='2' for x in novel)/m)
    for k,v in vals.items():require(math.isclose(float(declared[k]),v,rel_tol=0,abs_tol=1e-12),'Metric mismatch: '+k)
    for k,v in dict(known_n=n,novelty_n=m,confident_total=a+u,selective_defined=int(a+u>0)).items():require(int(declared[k])==v,'Count mismatch: '+k)
    require(declared['schema']==info['schema'] and int(declared['dim'])==info['dim'],'Result schema/dim mismatch')
    return dict(vals,known_n=n,novelty_n=m,confident_total=a+u,selective_defined=int(a+u>0))

def source_records(reader,root):
    """Check complete O4 direct or O5 archive evidence; no PNGs/fit required."""
    root=pathlib.Path(root).resolve();arch=(root/'archive_plan.json').is_file()
    planpath=root/('archive_plan.json' if arch else 'plan.json');plan=read_json(planpath)
    require(plan['protocol']==('IMG-F4.2-R2-O.5-static-snapshot-archive-v1' if arch else 'IMG-F4.2-R2-O.4-robust-dev-only-v1'),'Unsupported source protocol')
    receiptpath=root/('snapshot_receipts.json' if arch else 'saved_models.json');raw=read_json(receiptpath);records=raw['records'] if arch else raw
    profilespath=root/('reference_profiles.json' if arch else 'profiles.json');profiles=[validate(x) for x in read_json(profilespath)];byid={c['id']:c for c in profiles};require(len(byid)==len(profiles),'Duplicate profile')
    sides=plan['sides'] if arch else list(SIDES);folds=plan['folds'];require(set(sides)<=set(SIDES) and len(set(sides))==len(sides) and sides and folds,'Invalid axes')
    active=root/'development_only.tsv';read_active(active)
    if not arch:require(sha(active)==plan['active_sha256'] and plan['save_models'] is True,'Active or persistence mismatch')
    parts={}
    for fold,h in folds.items():
        require(re.fullmatch(r'seed_\d+',fold) is not None,'Invalid fold');path=contained(root,f'partitions/{fold}.tsv');rows,*_=read_active(path);require(sha(path)==h and rows==split_rows(active,int(fold[5:])),'Partition mismatch');parts[fold]=rows
    resultpath=root/('reference_results.csv' if arch else 'results.csv')
    rows=list(csv.DictReader(resultpath.open())) if resultpath.exists() else [];ix={(x['config'],x['fold'],int(x['side'])):x for x in rows};require(len(ix)==len(rows),'Duplicate results')
    expected={(p,f,s) for p in byid for f in folds for s in sides};seen=set();out=[];source_id=digest(dict(plan=sha(planpath),receipts=sha(receiptpath),profiles=sha(profilespath),results=sha(resultpath) if resultpath.exists() else None,active=sha(active)))
    require(set(ix)<=expected,'Extra result')
    if arch:require(set(plan['profiles'])==set(byid),'Archive profile accounting mismatch')
    else:require({t['config']['id']:validate(t['config']) for t in read_json(root/'trace.json')}==byid,'Profile trace mismatch')
    if arch:require(raw['snapshots']==len(records) and raw['calibrated']==sum(bool(x['calibrated']) for x in records),'Receipt totals mismatch')
    else:
        failures=read_json(root/'ineligible.json');fk={(x['config'],x['fold'],int(x['side'])) for x in failures};require(len(fk)==len(failures) and not (fk&set(ix)) and fk|set(ix)==expected,'Eligibility accounting mismatch')
    for r in records:
        p,f,s=r['profile'],r['fold'],int(r['side']);key=p,f,s
        require(key in expected and key not in seen,'Duplicate/unknown snapshot');seen.add(key)
        require(r['path']==f'models/{p}/{f}/side_{s}.vmar' and r['manifest_sha256']==folds[f],'Receipt path/partition mismatch');path=contained(root,r['path']);h=sha(path);require(h==r['sha256'],'Snapshot SHA mismatch')
        info=inspect(reader,path);c=byid[p];prov=info['provenance'];cal=bool(r['calibrated']);require(type(r['calibrated']) is bool and cal==info['calibrated'] and cal==(key in ix),'Calibration mismatch')
        require(info['side']==s and REP.get(info['representation'])==c['rep'] and info['weights']==c['weights'] and all(info['policy'][k]==float(c['lambda_' if k=='lambda' else k]) for k in POLICY),'Snapshot configuration mismatch')
        require(isinstance(prov,dict) and all(prov.get(k)==v for k,v in dict(profile=p,fold=f,manifest_sha256=folds[f],stage='reconstructed_DEV' if arch else 'exploratory_DEV').items()),'Provenance mismatch')
        log=contained(root,f'logs/{f}_{p}.log');train=[x for x in parts[f] if int(x['side'])==s and x['split']=='train'];require(info['train']==len(train) and info['class_counts']==dict(Counter(x['class_id'] for x in train)),'Training metadata mismatch')
        if arch:require(r['native_identity']==info['native_identity'] and r['schema']==info['schema'] and prov.get('source_plan_sha256')==plan['source_plan_sha256'] and prov.get('source_log_sha256')==r['source_log_sha256'],'Archive identity mismatch')
        if cal:
            d=ix[key];require(d['rep']==c['rep'] and d['weights']==c['weights'] and all(float(d[k])==float(c['lambda_' if k=='lambda' else k]) for k in POLICY),'Declared profile mismatch');metrics=checked_metrics(log,s,parts[f],d,info)
            if arch:require(r['replayed']==metrics['known_n']+metrics['novelty_n'] and r['fresh_exact']==r['replayed'] and r['fresh_max_abs']==0,'Archive fresh replay mismatch')
        else:
            require(not any(k[0]==s for k in cases(log)),'Unexpected uncalibrated decisions');metrics=None
        out.append((dict(source_id=source_id,profile=p,fold=f,sha256=h,manifest_sha256=folds[f],log_sha256=sha(log),metrics=metrics,**info),path))
    require(seen==expected,'Incomplete snapshot grid')
    if arch:
        for k in ('decisions','fresh_exact','historical_exact'):require(raw[k]==sum(r['replayed' if k=='decisions' else k] for r in records),'Archive total mismatch: '+k)
    # Recompute robust metrics per source; never pool different runs.
    rr=[dict(config=r['profile'],fold=r['fold'],side=r['side'],**r['metrics']) for r,_ in out if r['metrics'] is not None]
    summary=summarize(rr,profiles,list(folds),sides=sides)
    for z in summary:z['source_id']=source_id
    metadata=dict(source_id=source_id,kind='archive' if arch else 'direct',plan=plan,plan_sha256=sha(planpath),receipt_sha256=sha(receiptpath),profiles=profiles,active_sha256=sha(active),folds=folds,source_label=str(root),evaluation_scope='DEV only; metrics reconstructed from local logs, not independent confirmation')
    return metadata,out,summary

class Catalog:
    """Read-only generation. SHA checks at retrieval; no implicit promotion or fit."""
    def __init__(self,root,reader):
        self.root=pathlib.Path(root).resolve();self.reader=pathlib.Path(reader).resolve();self.index=read_json(self.root/'catalog.json');require(self.index['protocol']==VERSION,'Unsupported catalog');self.entries={r['entry_id']:r for r in self.index['models']};require(len(self.entries)==len(self.index['models']),'Duplicate entry')
        require(self.index['content_sha256']==digest({k:v for k,v in self.index.items() if k!='content_sha256'}),'Catalog content hash mismatch')
    def query(self,**filters):
        require(set(filters)<={'source_id','profile','fold','side','calibrated','sha256','native_identity'},'Unknown query filter');return [copy.deepcopy(r) for r in self.entries.values() if all(r[k]==v for k,v in filters.items())]
    def retrieve(self,entry_id):
        r=self.entries[entry_id];p=contained(self.root,'objects/'+r['sha256']+'.vmar');require(sha(p)==r['sha256'],'Stored snapshot SHA mismatch');return p
    def verify(self,native_check=False):
        checked=set()
        for r in self.entries.values():
            p=self.retrieve(r['entry_id'])
            if native_check and r['sha256'] not in checked:
                info=inspect(self.reader,p)
                require(all(info[k]==r[k] for k in ('side','representation','dim','schema','weights','native_identity','calibrated','train','class_ids','class_counts','policy','provenance')),'Native metadata mismatch')
                checked.add(r['sha256'])
        count=0
        for source in self.index['sources']:
            for rel,h in source.get('evidence_sha256',{}).items():
                p=contained(self.root/'evidence'/source['source_id'],rel);require(sha(p)==h,'Evidence SHA mismatch');count+=1
        return dict(entries=len(self.entries),unique_files=len({r['sha256'] for r in self.entries.values()}),sources=len(self.index['sources']),native_files_reloaded=len(checked),evidence_files=count)
    def sources(self):
        return [{k:s[k] for k in ('source_id','kind','source_label','evaluation_scope')} | {'entries':len(self.query(source_id=s['source_id']))} for s in self.index['sources']]
    def save_selection(self,dest,**criteria):
        result=self.select(**criteria)
        record=dict(protocol='vmar-image-selection-v1',catalog_sha256=self.index['content_sha256'],criteria=criteria,selection=result)
        with pathlib.Path(dest).open('x') as f:json.dump(record,f,indent=2,allow_nan=False);f.write('\n')
        return result
    def select(self,*,source_id,side,scope='profile',constraints=None,objectives=None,fold=None):
        """Lexicographic ranked candidates, all ties retained; profile != fitted model."""
        require(side in SIDES and source_id in {s['source_id'] for s in self.index['sources']},'Select explicit source/resolution');require(scope in ('profile','model'),'Invalid selection scope');require(scope!='profile' or fold is None,'Profile selection spans all source folds');require(scope!='model' or isinstance(fold,str),'Model selection requires explicit fold')
        allowed=set(ROBUST if scope=='profile' else METRICS);objectives=objectives if objectives is not None else [[('correct_mean' if scope=='profile' else 'correct_coverage'),'max']];constraints={} if constraints is None else constraints
        require(isinstance(objectives,list) and objectives and all(isinstance(o,(list,tuple)) and len(o)==2 and o[0] in allowed and o[1] in ('min','max') for o in objectives) and len({o[0] for o in objectives})==len(objectives),'Invalid objectives')
        require(isinstance(constraints,dict) and all(k in allowed and isinstance(v,dict) and v and set(v)<={'min','max'} and all(type(x) in (int,float) and math.isfinite(x) and 0<=x<=1 for x in v.values()) and v.get('min',0)<=v.get('max',1) for k,v in constraints.items()),'Invalid constraints')
        if scope=='profile':candidates=[dict(r) for r in self.index['profiles'] if r['source_id']==source_id and r['side']==side and r['complete']]
        else:
            candidates=[]
            for r in self.query(source_id=source_id,side=side,fold=fold,calibrated=True):
                if r['metrics'] is not None:
                    z=dict(r,**r['metrics']);z['selective_accuracy']=z['selective_accuracy'] if z['selective_defined'] else None;candidates.append(z)
        keys=set(constraints)|{k for k,d in objectives}
        candidates=[r for r in candidates if all(r.get(k) is not None for k in keys) and ('selective_mean' not in keys or r.get('selective_defined_folds')==r.get('attempted')) and all(v.get('min',0)-1e-12<=r[k]<=v.get('max',1)+1e-12 for k,v in constraints.items())]
        def rank(r):return tuple(round(r[k],12)*(1 if d=='max' else -1) for k,d in objectives)
        candidates.sort(key=rank,reverse=True);best=[r for r in candidates if rank(r)==rank(candidates[0])] if candidates else []
        if scope=='profile':
            for r in candidates:r['model_entries']=[m['entry_id'] for m in self.query(source_id=source_id,profile=r['config'],side=side)]
        return dict(scope=scope,source_id=source_id,side=side,fold=fold,objectives=[list(o) for o in objectives],constraints=constraints,eligible=len(candidates),best=best,ranked=candidates,warning='Optimum only among evaluated candidates in declared DEV source; profile metrics are not a single model.')
    def compare(self,ids,png):
        require(ids and len(set(ids))==len(ids),'Empty/duplicate comparison');entries=[self.entries[i] for i in ids];require(all(r['calibrated'] for r in entries) and len({r['side'] for r in entries})==1 and len({tuple(r['class_ids']) for r in entries})==1,'Comparison requires calibrated models at same resolution and ordered class catalog')
        png=pathlib.Path(png).resolve();h=sha(png);out=[]
        for r in entries:
            p=self.retrieve(r['entry_id']);text=native(self.reader,'decide',p,png);a=parse_fields(text.strip());d={k:int(a[k]) for k in ('predicted','decision','reason')};d.update({k:float(a[k]) for k in ('score','margin','distance','radius')});d['distance_ratio']=d['distance']/d['radius'] if d['radius'] else None;d.update(entry_id=r['entry_id'],profile=r['profile'],fold=r['fold'],schema=r['schema'],manifest_sha256=r.get('manifest_sha256'),class_ids=r['class_ids']);out.append(d)
        require(sha(png)==h,'Query changed during comparison');return dict(png_sha256=h,side=entries[0]['side'],models=out,warning='Descriptive; scores and distances across different feature spaces are not directly comparable.')
    def detail(self,entry_id):
        return native(self.reader,'detail',self.retrieve(entry_id))
    def explain(self,entry_id,png):
        p=self.retrieve(entry_id);return native(self.reader,'explain',p,png)
    def export(self,entry_id,dest):
        p=self.retrieve(entry_id);dest=pathlib.Path(dest);native(self.reader,'copy',p,dest);require(sha(dest)==sha(p),'Export hash mismatch');return sha(dest)

def build_catalog(reader,output,sources=(),standalone=()):
    """Copy verified snapshots into a new immutable generation; deduplicate only SHA256-identical bytes."""
    output=pathlib.Path(output).resolve();require(not output.exists(),'Catalog already exists');output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent,prefix='.catalog-') as tmp:
        root=pathlib.Path(tmp)/'generation';root.mkdir();(root/'objects').mkdir();(root/'evidence').mkdir();models=[];meta=[];summ=[];seen=set()
        def add(r,p):
            r['entry_id']=digest({k:r[k] for k in ('source_id','profile','fold','side','sha256')});dest=root/'objects'/f'{r["sha256"]}.vmar'
            if not dest.exists():shutil.copyfile(p,dest)
            require(sha(dest)==r['sha256'],'Copy integrity mismatch');models.append(r)
        for source in sources:
            m,rr,ss=source_records(reader,source);require(m['source_id'] not in seen,'Duplicate source');seen.add(m['source_id']);meta.append(m);summ.extend(ss)
            for r,p in rr:add(r,p)
            src=pathlib.Path(source).resolve();dest=root/'evidence'/m['source_id'];dest.mkdir()
            # Retain the source documents and logs needed to independently rebuild evidence.
            names=['archive_plan.json','snapshot_receipts.json','reference_profiles.json','reference_results.csv'] if m['kind']=='archive' else ['plan.json','saved_models.json','profiles.json','results.csv','ineligible.json','trace.json','robust_summary.csv','pareto.csv']
            names+=['development_only.tsv']+[f'partitions/{f}.tsv' for f in m['folds']]+sorted({f'logs/{r["fold"]}_{r["profile"]}.log' for r,_ in rr})
            hashes={}
            for rel in names:
                if not (src/rel).exists() and rel=='reference_results.csv':continue
                p=contained(src,rel);q=dest/rel;q.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,q);hashes[rel]=sha(p);require(sha(q)==hashes[rel],'Evidence copy mismatch')
            for r,_ in rr:require(hashes[f'logs/{r["fold"]}_{r["profile"]}.log']==r['log_sha256'],'Source log changed')
            require(hashes['development_only.tsv']==m['active_sha256'] and all(hashes[f'partitions/{f}.tsv']==h for f,h in m['folds'].items()),'Source manifest changed')
            m['evidence_sha256']=hashes
        for path in standalone:
            p=pathlib.Path(path).resolve();h=sha(p);info=inspect(reader,p);sid=digest({'standalone':h});require(sid not in seen,'Duplicate standalone');seen.add(sid);meta.append(dict(source_id=sid,kind='standalone',source_label=str(p),evaluation_scope='No verified metrics'));add(dict(source_id=sid,profile=p.stem,fold='unattested',sha256=h,metrics=None,**info),p)
        require(models,'Empty catalog');index=dict(protocol=VERSION,sources=meta,models=models,profiles=summ);index['content_sha256']=digest(index);write_json(root/'catalog.json',index)
        # Publish directory without overwriting an existing generation; single writer contract.
        require(not output.exists(),'Catalog already exists');os.rename(root,output)
    return Catalog(output,reader)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--reader',required=True,type=pathlib.Path);sub=p.add_subparsers(dest='cmd',required=True)
    b=sub.add_parser('build');b.add_argument('--output',required=True);b.add_argument('--source',action='append',default=[]);b.add_argument('--snapshot',action='append',default=[])
    for name in ('verify','sources','query','select','compare','explain','detail','export'):
        q=sub.add_parser(name);q.add_argument('--catalog',required=True)
        if name=='verify':q.add_argument('--native',action='store_true')
        if name=='query':q.add_argument('--filters',default='{}')
        if name=='select':q.add_argument('--criteria',required=True,type=pathlib.Path);q.add_argument('--receipt')
        if name=='compare':q.add_argument('--entry',action='append',required=True);q.add_argument('--png',required=True)
        if name=='explain':q.add_argument('--entry',required=True);q.add_argument('--png',required=True)
        if name=='detail':q.add_argument('--entry',required=True)
        if name=='export':q.add_argument('--entry',required=True);q.add_argument('--output',required=True)
    a=p.parse_args()
    if a.cmd=='build':out=build_catalog(a.reader,a.output,a.source,a.snapshot).verify()
    else:
        c=Catalog(a.catalog,a.reader)
        if a.cmd=='verify':out=c.verify(a.native)
        elif a.cmd=='sources':out=c.sources()
        elif a.cmd=='query':out=c.query(**json.loads(a.filters))
        elif a.cmd=='select':out=c.save_selection(a.receipt,**read_json(a.criteria)) if a.receipt else c.select(**read_json(a.criteria))
        elif a.cmd=='compare':out=c.compare(a.entry,a.png)
        elif a.cmd=='detail':print(c.detail(a.entry),end='');return
        elif a.cmd=='explain':print(c.explain(a.entry,a.png),end='');return
        else:out={'sha256':c.export(a.entry,a.output)}
    print(json.dumps(out,indent=2,allow_nan=False))
if __name__=='__main__':main()
