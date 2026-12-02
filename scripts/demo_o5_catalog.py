#!/usr/bin/env python3
"""Consumer of the public catalog API: select, retrieve, export, compare, explain.
Uses previously evaluated DEV query only; no real fitting.
"""
import argparse,json,os,pathlib
from vmar_image_catalog import Catalog,write_json,require

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--reader',required=True);p.add_argument('--catalog',required=True);p.add_argument('--output',required=True,type=pathlib.Path);p.add_argument('--skip-png',action='store_true');a=p.parse_args()
    c=Catalog(a.catalog,a.reader);out=a.output;out.mkdir(parents=True,exist_ok=False)
    sources=c.sources();write_json(out/'sources.json',sources)
    source=next(s for s in sources if s['kind']=='archive' and s['entries']==255);sid=source['source_id']
    criteria=dict(source_id=sid,side=32,scope='profile',constraints={'false_max':{'max':0},'wrong_max':{'max':0}},objectives=[['correct_mean','max'],['correct_min','max'],['reject_mean','max']]);write_json(out/'criteria_profile.json',criteria)
    result=c.save_selection(out/'selection_profile.json',**criteria);require(result['best'],'No profile satisfies demonstration constraints')
    # Explicit partition for model selection. Do not infer a unique fitted model from profile averages.
    model_criteria=dict(source_id=sid,side=32,scope='model',fold='seed_101',constraints={'false_accept':{'max':0},'wrong_known':{'max':0}},objectives=[['correct_coverage','max'],['strict_rejection','max']]);write_json(out/'criteria_model.json',model_criteria)
    result2=c.save_selection(out/'selection_model.json',**model_criteria)
    # Export an explicitly designated candidate (not an automatic promotion).
    rows=c.query(source_id=sid,profile='natural_rgb_ablate_3',fold='seed_101',side=32);require(len(rows)==1,'Missing designated model');selected=rows[0];h=c.export(selected['entry_id'],out/'designated_model.vmar');write_json(out/'export_receipt.json',dict(entry_id=selected['entry_id'],sha256=h,designation='explicit reference; not production promotion'))
    ids=[]
    for profile in ('o2_0058_natural','natural_rgb_normalized_full','natural_rgb_ablate_3','natural_rgb_vertical_150'):
        rr=c.query(source_id=sid,profile=profile,fold='seed_101',side=32);require(len(rr)==1,'Missing comparison profile');ids.append(rr[0]['entry_id'])
    (out/'model_detail.txt').write_text(c.detail(selected['entry_id']))
    if not a.skip_png:
        png=pathlib.Path(os.environ['VMAR_IMAGE_F42_R2_PNG_ROOT'])/'png/32/caltech101_805ec23edb29bbba84dc.png'
        write_json(out/'comparison.json',c.compare(ids,png))
        for eid in ids:(out/f'explanation_{c.entries[eid]["profile"]}.txt').write_text(c.explain(eid,png))
    print('O5 C/D demo PASS: profile candidates='+str(result['eligible'])+' model candidates='+str(result2['eligible'])+' explicit export SHA256='+h+'; PNG comparison '+('skipped' if a.skip_png else 'complete'))
if __name__=='__main__':main()
