#!/usr/bin/env python3
"""O3 synthetic QA, including grouped splitting and actual native decisions."""
import argparse,pathlib,tempfile,hashlib,csv,json
from collections import Counter
from generate_img_f4_fixtures import create_png
from run_img_f4_2_r2_o3 import write_manifest,split_rows,read_active,execute,CONFIGS

def main():
    p=argparse.ArgumentParser();p.add_argument('--binary',type=pathlib.Path,required=True);a=p.parse_args()
    with tempfile.TemporaryDirectory(prefix='vmar-o3-qa-') as tmp:
        root=pathlib.Path(tmp);rows=[]
        for kind,label in [('red',10),('blue',20),('green',30),('yellow',90)]:
            for j in range(8 if label!=90 else 3):
                split=('train' if j<4 else 'cal' if j<6 else 'dev') if label!=90 else 'novelty_dev'
                origin=f'{kind}_{j}'
                for side in (16,32,128):
                    name=f'{origin}_{side}.png';data=create_png(side,kind,j,j%5);(root/name).write_bytes(data)
                    rows.append(dict(side=str(side),split=split,sample_id=f'{origin}_{side}',origin_id=origin,class_id=str(label),png_path=name,sha256=hashlib.sha256(data).hexdigest(),source_id=origin))
        active=root/'active.tsv';write_manifest(active,rows)
        for seed in (101,211):
            r=split_rows(active,seed);assert r==split_rows(active,seed)
            assert Counter((x['side'],x['class_id'],x['split']) for x in r)==Counter((x['side'],x['class_id'],x['split']) for x in rows)
            assert all(x['split']=='novelty_dev' for x in r if x['class_id']=='90')
        bad=[dict(x) for x in rows];bad[0]['split']='test'
        try:write_manifest(root/'bad.tsv',bad)
        except ValueError:pass
        else:raise AssertionError('Final partition accepted')
        bad=[dict(x) for x in rows];bad[0]['source_id']=rows[3]['source_id']
        try:write_manifest(root/'bad_source.tsv',bad)
        except ValueError:pass
        else:raise AssertionError('Linked sources accepted')
        out=root/'experiment';res,fail=execute(a.binary,root,active,out,(101,211))
        assert len(res)+len(fail)==3*len(CONFIGS)*3
        assert any(r['rep']=='natural_rgb' for r in res) and any(r['rep']=='natural' for r in res)
        assert len(list(csv.DictReader((out/'stability_summary.csv').open())))==len(CONFIGS)*3
        assert len(json.loads((out/'stability_plan.json').read_text())['folds'])==3
        assert (out/'paired_deltas.csv').is_file()
        print(f'O3 grouped stability QA PASS: native eligible={len(res)} ineligible={len(fail)}; no final PNG supplied')
if __name__=='__main__':main()
