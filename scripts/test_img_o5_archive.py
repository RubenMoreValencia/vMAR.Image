#!/usr/bin/env python3
import argparse,pathlib,tempfile,hashlib,json,subprocess,shutil
from generate_img_f4_fixtures import create_png
from run_img_f4_2_r2_o3 import write_manifest
from run_img_f4_2_r2_o4 import execute
from vmar_image_explore import profile,weight_name
from archive_o4_models import archive

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--binary',type=pathlib.Path,required=True);ap.add_argument('--reader',type=pathlib.Path,required=True);a=ap.parse_args()
    with tempfile.TemporaryDirectory() as td:
        root=pathlib.Path(td);rows=[]
        for kind,label in [('red',10),('blue',20),('green',30),('yellow',90)]:
            for j in range(8 if label!=90 else 3):
                split=('train' if j<4 else 'cal' if j<6 else 'dev') if label!=90 else 'novelty_dev';origin=f'{kind}_{j}'
                for side in (16,32,128):
                    name=f'{origin}_{side}.png';data=create_png(side,kind,j,j%5);(root/name).write_bytes(data)
                    rows.append(dict(side=str(side),split=split,sample_id=f'{origin}_{side}',origin_id=origin,class_id=str(label),png_path=name,sha256=hashlib.sha256(data).hexdigest(),source_id=origin))
        active=root/'active.tsv';write_manifest(active,rows)
        configs=[profile('color','color',min_correct=1),profile('mixed','mixed',weights='custom_125_100_075',min_correct=1),profile('balanced','mixed',weights='balanced',min_correct=1),profile('rgb','natural_rgb',weights=weight_name([100,100,100,0,100]),min_correct=1),profile('n64','natural',weights=weight_name([100,100,100,100,0]),min_correct=1),profile('uncal','natural',min_correct=100)]
        previous=root/'old';execute(a.binary,root,active,previous,configs,(101,211),budget=0,save_models=True);shutil.copyfile(active,previous/'development_only.tsv')
        direct=json.loads((previous/'saved_models.json').read_text());assert len(direct)==36
        r=archive(a.binary,a.reader,previous,root,root/'new');assert r['snapshots']==36 and r['model_only']>=6 and r['calibrated']>0 and r['decisions']>0 and r['fresh_exact']==r['decisions'] and r['historical_exact']==r['decisions']
        for rec in direct:
            p=previous/rec['path'];q=root/'new'/rec['path'];assert p.is_file() and q.is_file()
        rr=next(x for x in r['records'] if x['calibrated']);p=root/'new'/rr['path'];data=p.read_bytes()
        copy=root/'copy.vmar';subprocess.run([str(a.reader),'copy',str(p),str(copy)],check=True);assert copy.read_bytes()==data
        assert subprocess.run([str(a.reader),'copy',str(p),str(copy)],capture_output=True).returncode!=0 and copy.read_bytes()==data
        for name,modified in [('trunc',data[:-1]),('extra',data+b'X'),('header',data[:40]+bytes([data[40]^1])+data[41:]),('native',data[:-20]+bytes([data[-20]^1])+data[-19:])]:
            bad=root/f'{name}.vmar';bad.write_bytes(modified);assert subprocess.run([str(a.reader),'inspect',str(bad)],capture_output=True).returncode!=0
        unc=next(x for x in r['records'] if not x['calibrated']);u=root/'new'/unc['path'];assert subprocess.run([str(a.reader),'decide',str(u),str(root/f'red_0_{unc["side"]}.png')],capture_output=True).returncode!=0
        # Independent process cannot infer without PNG; wrong resolution fails.
        wrong=32 if rr['side']==16 else 16
        assert subprocess.run([str(a.reader),'decide',str(p),str(root/f'red_0_{wrong}.png')],capture_output=True).returncode!=0
        print(f'O5 visual snapshot QA PASS: {r["snapshots"]} saved, {r["calibrated"]} calibrated, {r["model_only"]} model-only, {r["decisions"]} exact fresh-process decisions; four corruption gates and wrong-resolution/no-cal gates')
if __name__=='__main__':main()
