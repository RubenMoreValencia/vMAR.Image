#!/usr/bin/env python3
import argparse,pathlib,tempfile,hashlib,json,subprocess,shutil
from generate_img_f4_fixtures import create_png
from run_img_f4_2_r2_o3 import write_manifest
from run_img_f4_2_r2_o4 import execute
from vmar_image_explore import profile,weight_name
from archive_o4_models import archive
from vmar_image_catalog import build_catalog,Catalog,source_records,parse_fields
import math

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
        # Test catalog from both source formats and a standalone snapshot.
        standalone=previous/direct[0]['path'];cat=build_catalog(a.reader,root/'catalog',[previous,root/'new'],[standalone]);assert cat.verify()['entries']==73
        assert cat.verify(native_check=True)['native_files_reloaded']==cat.verify()['unique_files'] and cat.verify()['evidence_files']>0
        assert len(cat.index['sources'])==3 and len(cat.query(calibrated=False))>=12
        source=cat.index['sources'][0]['source_id'];entries=cat.query(source_id=source,side=32,fold='seed_101',calibrated=True)
        assert entries and cat.select(source_id=source,side=32)['eligible']>0
        receipt=root/'selection.json';selected=cat.save_selection(receipt,source_id=source,side=32,scope='profile');assert json.loads(receipt.read_text())['selection']==selected
        assert all(len(x['model_entries'])==2 for x in selected['best'])
        result=cat.select(source_id=source,side=32,scope='model',fold='seed_101',objectives=[['correct_coverage','max']]);assert result['best'] and all(r['fold']=='seed_101' for r in result['best'])
        assert not cat.select(source_id=source,side=32,scope='model',fold='missing')['best']
        assert not cat.select(source_id=cat.index['sources'][2]['source_id'],side=32)['best']
        query=root/'red_0_32.png';ids=[r['entry_id'] for r in entries];comp=cat.compare(ids,query);assert len(comp['models'])==len(ids)
        rgb=next(r for r in entries if r['profile']=='rgb');eid=rgb['entry_id'];text=cat.explain(eid,query);lines=text.splitlines();groups=[parse_fields(x) for x in lines if x.startswith('O5 FAMILY ')];classes=[parse_fields(x) for x in lines if x.startswith('O5 CLASS ')];assert len(groups)==15 and len(classes)==3
        for c in classes:
            g=[x for x in groups if x['class']==c['class']];assert math.isclose(sum(float(x['squared_distance']) for x in g),float(c['distance'])**2,abs_tol=1e-12);assert next(x for x in g if x['family']=='vertical')['squared_distance']=='0'
        assert len(cat.detail(eid).splitlines())==112*4
        restored=root/'export.vmar';cat.export(eid,restored);assert restored.read_bytes()==cat.retrieve(eid).read_bytes()
        try:build_catalog(a.reader,root/'catalog',[previous]);raise AssertionError('overwrite allowed')
        except ValueError:pass
        obj=cat.retrieve(eid);data=obj.read_bytes();obj.write_bytes(data+b'!')
        try:cat.retrieve(eid);raise AssertionError('corruption allowed')
        except ValueError:pass
        obj.write_bytes(data);assert cat.verify()['entries']==73
        ev=cat.root/'evidence'/source/'development_only.tsv';original=ev.read_bytes();ev.write_bytes(original+b'!')
        try:cat.verify();raise AssertionError('evidence corruption allowed')
        except ValueError:pass
        ev.write_bytes(original)
        # A forged source metric and snapshot receipt cannot silently enter a catalog.
        src=previous/'saved_models.json';old=src.read_text();bad=json.loads(old);bad[0]['sha256']='0'*64;src.write_text(json.dumps(bad))
        try:source_records(a.reader,previous);raise AssertionError('forged hash allowed')
        except ValueError:pass
        src.write_text(old)
        src=previous/'results.csv';old=src.read_text();import csv,io
        rr=list(csv.DictReader(io.StringIO(old)));rr[0]['correct_coverage']=str(1-float(rr[0]['correct_coverage'])) if float(rr[0]['correct_coverage'])!=.5 else '0';
        with src.open('w') as f:w=csv.DictWriter(f,fieldnames=list(rr[0]));w.writeheader();w.writerows(rr)
        try:source_records(a.reader,previous);raise AssertionError('forged metrics allowed')
        except ValueError:pass
        src.write_text(old)
        print('O5 C/D catalog PASS: 73 registrations, native inference, distance families, selection, exact export, corrupted source/object rejection')
        print(f'O5 C/D source fixture PASS: {r["snapshots"]} saved, {r["calibrated"]} calibrated, {r["model_only"]} model-only, {r["decisions"]} exact fresh-process decisions')
if __name__=='__main__':main()
