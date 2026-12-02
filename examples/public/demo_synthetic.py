#!/usr/bin/env python3
"""Finite, synthetic educational workflow; not a recognition benchmark."""
import argparse,hashlib,json,pathlib,subprocess,sys,struct,zlib
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',required=True,type=pathlib.Path);p.add_argument('--ml-library',required=True,type=pathlib.Path);a=p.parse_args();b=a.build.resolve();root=b/'demo-synthetic';root.mkdir()
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[2]/'scripts'))
from generate_img_f2_fixtures import chunk
from run_img_f4_2_r2_o3 import write_manifest
from run_img_f4_2_r2_o4 import execute
from vmar_image_explore import profile,weight_name
from vmar_image_catalog import build_catalog
from vmar_image_revisions import run,RevisionLibrary
from vmar_image_observation import observe_revisions
from vmar_image_intervention import explore
from vmar_image_policy_library import build_policy_library,PolicyLibrary,compare_trajectories
# Controlled color families; labels are defined by the generator, not inferred.
def create_png(side,kind,variant):
    palette={'red':(210,45,55),'blue':(45,60,215),'green':(45,210,60),'yellow':(210,210,45)}
    raw=bytearray()
    for y in range(side):
        raw.append(0)
        for x in range(side):
            noise=(x*17+y*11+variant*7)%13-6
            raw.extend(max(0,min(255,base+noise+variant-6)) for base in palette[kind])
    ihdr=struct.pack('>IIBBBBB',side,side,8,2,0,0,0)
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',ihdr)+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b'')
rows=[]
for kind,label in [('red',10),('blue',20),('green',30),('yellow',90)]:
    for j in range(12 if label!=90 else 3):
        split=('train' if j<5 else 'cal' if j<8 else 'dev') if label!=90 else 'novelty_dev';origin=f'{kind}_{j}'
        for side in (16,32,128):
            name=f'{origin}_{side}.png';data=create_png(side,kind,j);(root/name).write_bytes(data)
            rows.append(dict(side=str(side),split=split,sample_id=f'{origin}_{side}',origin_id=origin,class_id=str(label),png_path=name,sha256=hashlib.sha256(data).hexdigest(),source_id=origin))
reader=b/'stage/bin/vmar_image_snapshot';checkpoint=b/'stage/bin/vmar_image_checkpoint';binary=b/'stage/bin/img_f4_2_r2_o_experiment'
active=root/'active.tsv';write_manifest(active,rows);initial=root/'initial'
cfg=profile('rgb','natural_rgb',weights=weight_name([0,0,0,0,100]),min_correct=1,score_quantile=0.,margin_quantile=0.,radius_quantile=1.,lambda_=0.)
execute(binary,root,active,initial,[cfg],(101,),budget=0,save_models=True)
(initial/'development_only.tsv').write_bytes(active.read_bytes());cat=build_catalog(reader,root/'catalog',[initial]);source=cat.sources()[0]['source_id']
continuity=root/'continuity';run(cat.root,reader,checkpoint,root,continuity,source,('rgb',),sides=(32,),excluded=('synthetic_final',))
obs=root/'observation';observe_revisions(continuity,reader,checkpoint,a.ml_library,obs,cat.root)
req=dict(targets=[['rgb',32,1]],budget=2,lambdas=[.725,1.0],objectives=[['correct_coverage','max']],constraints={'false_accept':{'max':0}})
intervention=root/'intervention';explore(root=continuity,observation=obs,parent_catalog=cat.root,reader=reader,checkpoint_reader=checkpoint,request=req,output=intervention,png_root=root)
steps=[dict(target=['rgb',32,i],policy=None) for i in range(3)]
comparison=dict(id='demo',trajectories=[dict(id='original',steps=steps),dict(id='alternative',steps=[dict(x,policy='demo_policy' if i==1 else None) for i,x in enumerate(steps)])],objectives=[['mean.correct_coverage','max']],constraints={})
request=dict(budget=1,alternatives=[dict(id='demo_policy',target=['rgb',32,1],**{'lambda':.725})],comparisons=[comparison])
output=root/'policy_library';build_policy_library(root=continuity,observation=obs,intervention=intervention,parent_catalog=cat.root,reader=reader,checkpoint_reader=checkpoint,request=request,output=output,png_root=root)
lib=RevisionLibrary(continuity,reader,checkpoint);pl=PolicyLibrary(output,reader);print(json.dumps(pl.verify(lib),indent=2));print(json.dumps(compare_trajectories(lib,pl,comparison),indent=2))
png=root/'red_11_32.png';model=pl.retrieve('demo_policy')
subprocess.run([str(b/'public/recognize_and_observe'),str(model),str(png)],check=True)
subprocess.run([sys.executable,str(pathlib.Path(__file__).with_name('use_policy_library.py')),'--stage',str(b/'stage'),'--library',str(output),'--id','demo_policy','--export',str(root/'export.vmar'),'--png',str(png)],check=True)
print('PUBLIC SYNTHETIC CONSUMERS PASS:',root)
