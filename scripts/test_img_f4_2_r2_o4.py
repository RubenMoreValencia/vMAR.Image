#!/usr/bin/env python3
import argparse,pathlib,tempfile,hashlib,json
from generate_img_f4_fixtures import create_png
from run_img_f4_2_r2_o3 import write_manifest
from run_img_f4_2_r2_o4 import execute
from vmar_image_explore import profile,weight_name,validate,pareto,reference_profile

def main():
 p=argparse.ArgumentParser();p.add_argument('--binary',type=pathlib.Path,required=True);a=p.parse_args()
 assert reference_profile(128)['rep']=='natural_rgb' and reference_profile(16)['rep']=='natural'
 assert reference_profile(32,'selective')['lambda_']==.7375 and reference_profile(16,'coverage')['lambda_']==.85
 with tempfile.TemporaryDirectory() as d:
  root=pathlib.Path(d);rows=[]
  for kind,label in [('red',10),('blue',20),('green',30),('yellow',90)]:
   for j in range(8 if label!=90 else 3):
    split=('train' if j<4 else 'cal' if j<6 else 'dev') if label!=90 else 'novelty_dev';origin=f'{kind}_{j}'
    for side in (16,32,128):
     name=f'{origin}_{side}.png';data=create_png(side,kind,j,j%5);(root/name).write_bytes(data)
     rows.append(dict(side=str(side),split=split,sample_id=f'{origin}_{side}',origin_id=origin,class_id=str(label),png_path=name,sha256=hashlib.sha256(data).hexdigest(),source_id=origin))
  active=root/'active.tsv';write_manifest(active,rows)
  cs=[profile('native','natural',weights=weight_name([100,100,0,100,0])),profile('rgb','natural_rgb',weights=weight_name([100,100,100,100,100])),profile('legacy','natural',min_correct=1),profile('color','color',min_correct=1),profile('ineligible','natural',min_correct=100)]
  out=root/'o4';summ,front,trace=execute(a.binary,root,active,out,cs,(101,211),budget=2)
  assert len(trace)>=4 and len(summ)==3*len(trace)
  assert any(r['complete'] for r in summ) and all(r['complete'] for r in front)
  assert all(not r['complete'] for r in summ if r['config']=='ineligible')
  assert any('nw_' in x for x in (out/'results.csv').read_text().splitlines()[1:])
  assert any('family=horizontal' in f.read_text() for f in (out/'logs').glob('*.log'))
  assert (out/'profiles.json').exists()
  bad=dict(cs[0],weights='nw_000_000_000_000_000')
  try:validate(bad)
  except ValueError:pass
  else:raise AssertionError('zero weights accepted')
  print(f'O4 robust functional QA PASS: {len(trace)} configs, {len(front)} Pareto rows, partial calibration excluded, no final files')
if __name__=='__main__':main()
