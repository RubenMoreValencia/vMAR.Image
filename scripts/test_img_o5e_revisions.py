#!/usr/bin/env python3
import argparse,pathlib,tempfile,hashlib,subprocess
from generate_img_f4_fixtures import create_png
from run_img_f4_2_r2_o3 import write_manifest
from run_img_f4_2_r2_o4 import execute
from vmar_image_explore import profile,weight_name
from vmar_image_catalog import build_catalog,sha
from vmar_image_revisions import run,RevisionLibrary

def main():
    p=argparse.ArgumentParser();p.add_argument('--binary',required=True,type=pathlib.Path);p.add_argument('--reader',required=True,type=pathlib.Path);p.add_argument('--checkpoint-reader',required=True,type=pathlib.Path);p.add_argument('--ml-library',type=pathlib.Path);p.add_argument('--intervention',action='store_true');p.add_argument('--policy-library',action='store_true');a=p.parse_args()
    with tempfile.TemporaryDirectory() as t:
        root=pathlib.Path(t);rows=[]
        for kind,label in [('red',10),('blue',20),('green',30),('yellow',90)]:
            for j in range(12 if label!=90 else 3):
                split=('train' if j<5 else 'cal' if j<8 else 'dev') if label!=90 else 'novelty_dev';origin=f'{kind}_{j}'
                for side in (16,32,128):
                    name=f'{origin}_{side}.png';data=create_png(side,kind,j,j%5);(root/name).write_bytes(data)
                    rows.append(dict(side=str(side),split=split,sample_id=f'{origin}_{side}',origin_id=origin,class_id=str(label),png_path=name,sha256=hashlib.sha256(data).hexdigest(),source_id=origin))
        active=root/'active.tsv';write_manifest(active,rows);old=root/'old';configs=[profile('rgb','natural_rgb',weights=weight_name([100,100,100,0,100]),min_correct=1,score_quantile=0.,margin_quantile=0.,radius_quantile=1.,lambda_=0.),profile('natural','natural',weights='legacy',min_correct=1,score_quantile=0.,margin_quantile=0.,radius_quantile=1.,lambda_=0.)]
        execute(a.binary,root,active,old,configs,(101,),budget=0,save_models=True)
        (old/'development_only.tsv').write_bytes(active.read_bytes());cat=build_catalog(a.reader,root/'base_catalog',[old]);sid=cat.sources()[0]['source_id']
        result=run(cat.root,a.reader,a.checkpoint_reader,root,root/'revisions',sid,('rgb','natural'),sides=(16,32,128),excluded=('synthetic_final',))
        assert result['revisions']==18 and result['native_recovered']==18 and result['exact_fresh_decisions']==162
        lib=RevisionLibrary(root/'revisions',a.reader,a.checkpoint_reader);cp=lib.retrieve('rgb',32,1);b=cp.read_bytes();h=sha(cp)
        for name,data in [('truncated',b[:-1]),('trailing',b+b'X'),('damaged',b[:30]+bytes([b[30]^1])+b[31:])]:
            bad=root/(name+'.vmei');bad.write_bytes(data);assert subprocess.run([str(a.checkpoint_reader),'inspect',str(bad)],capture_output=True).returncode!=0
        assert sha(cp)==h
        if a.ml_library:
            from vmar_image_observation import observe_revisions,NativeObserver
            obs=observe_revisions(root/'revisions',a.reader,a.checkpoint_reader,a.ml_library,root/'observation',cat.root)
            assert obs['states']==18 and obs['transitions']==12 and obs['state_cases']==162 and obs['paired_cases']==108
            assert obs['native_norm_calls']==264 # 18 state + 12*(4+3)+6*15+6*12
            try: observe_revisions(root/'revisions',a.reader,a.checkpoint_reader,a.ml_library,root/'observation',cat.root)
            except ValueError: pass
            else: raise AssertionError('Existing evidence overwritten')
            rec=lib.query(profile='rgb',side=32,revision=1)[0];e=root/'revisions'/next(k for k in rec['evidence_sha256'] if k.endswith('decisions.json'));old=e.read_bytes();e.write_bytes(old+b' ')
            try: observe_revisions(root/'revisions',a.reader,a.checkpoint_reader,a.ml_library,root/'damaged_output',cat.root)
            except ValueError: pass
            else: raise AssertionError('Tampered evidence accepted')
            finally: e.write_bytes(old)
            assert not (root/'damaged_output').exists()
            n=NativeObserver(a.ml_library);assert n.norm([3.,4.],channel='test')==5.
            for v in ([],[float('nan')],[float('inf')]):
                try:n.norm(v,channel='invalid')
                except ValueError:pass
                else:raise AssertionError('Invalid vector accepted')
            if a.intervention:
                from vmar_image_intervention import explore,geometric_feasible_interval,replay_policy,select_alternatives,diagnose_transition
                req=dict(targets=[['rgb',32,1]],budget=3,lambdas=[.1,.725,2.0],objectives=[['correct_coverage','max']],constraints={'false_accept':{'max':0}})
                kw=dict(root=root/'revisions',observation=root/'observation',parent_catalog=cat.root,reader=a.reader,checkpoint_reader=a.checkpoint_reader)
                res=explore(**kw,request=req,output=root/'native_intervention',png_root=root)
                assert res['proposals']==3 and res['proposal_cases']==27 and res['native_decisions']==36
                res2=explore(**kw,request=req,output=root/'offline_intervention')
                import json
                one=json.loads((root/'native_intervention/results.json').read_text());two=json.loads((root/'offline_intervention/results.json').read_text())
                assert res2['native_decisions']==0 and [x['metrics'] for x in one[0]['candidates']]==[x['metrics'] for x in two[0]['candidates']]
                assert one[0]['selection']==two[0]['selection']
                for invalid,out in [(dict(req,budget=2),root/'over_budget'),(dict(req,lambdas=[float('nan')]),root/'bad_lambda'),(dict(req,targets=[['absent',32,1]]),root/'bad_target'),(req,root/'native_intervention')]:
                    try:explore(**kw,request=invalid,output=out,png_root=root)
                    except ValueError:pass
                    else:raise AssertionError('Invalid request accepted')
                    if out.name!='native_intervention':assert not out.exists()
                assert sha(cp)==h
                case=dict(origin='g',split='dev',true=1,predicted=1,decision=1,reason=1,score=.9,margin=.8,distance=.5,radius=1.)
                bad=dict(case,origin='b',split='novelty_dev',true=90,distance=.75)
                f=geometric_feasible_interval([case,bad],.8);assert f['status']=='feasible' and f['suggested']==.625
                z=replay_policy([case,bad],dict(score_floor=.5,margin_floor=.2),True,.625);assert [x['decision'] for x in z]==[1,3]
                assert geometric_feasible_interval([case,dict(bad,distance=0.,radius=0.)],.8)['status']=='zero_radius_error'
                assert replay_policy([dict(case,distance=0.,radius=0.)],dict(score_floor=.5,margin_floor=.2),True,.01)[0]['decision']==1
                assert select_alternatives([dict(metrics={'correct_coverage':.5},lambda_=1.,**{'lambda':1.})],dict(constraints={'correct_coverage':{'min':.9}},objectives=[['correct_coverage','max']]))['best']==[]
                assert diagnose_transition({'delta_correct_coverage':.1,'delta_false_accept':.2},{'correct_coverage':1,'false_accept':-1})['classification']=='mixed'
                if a.policy_library:
                    from vmar_image_policy_library import build_policy_library,PolicyLibrary,compare_trajectories
                    chosen=[dict(id='alt'+str(i),target=['rgb',32,1],**{'lambda':l}) for i,l in enumerate(req['lambdas'])]
                    steps=[dict(target=['rgb',32,i],policy=None) for i in range(3)]
                    altsteps=[dict(x,policy='alt1' if i==1 else None) for i,x in enumerate(steps)]
                    compare=dict(id='paired',trajectories=[dict(id='original',steps=steps),dict(id='alternative',steps=altsteps)],objectives=[['mean.correct_coverage','max']],constraints={})
                    request=dict(budget=3,alternatives=chosen,comparisons=[compare])
                    args=dict(root=root/'revisions',observation=root/'observation',intervention=root/'native_intervention',parent_catalog=cat.root,reader=a.reader,checkpoint_reader=a.checkpoint_reader,request=request,png_root=root)
                    v=build_policy_library(**args,output=root/'policy_library');assert v['alternatives']==3 and v['fresh_png_cases']==27 and v['trajectories']==2
                    pl=PolicyLibrary(root/'policy_library',a.reader);assert pl.verify(lib)['native_reloaded']==3
                    assert compare_trajectories(lib,pl,compare)==json.loads((pl.root/'comparisons.json').read_text())[0]
                    assert pl.export('alt1',root/'export.vmar')==sha(pl.retrieve('alt1'))
                    # No output overwrite, no unevaluated policies, no implicit selection.
                    for invalid,out in [(dict(request,budget=2),root/'bad_budget'),(dict(request,alternatives=[dict(chosen[0],**{'lambda':.12345})]),root/'not_evaluated'),(request,pl.root)]:
                        try:build_policy_library(**dict(args,request=invalid),output=out)
                        except ValueError:pass
                        else:raise AssertionError('Invalid persistence accepted')
                        if out!=pl.root:assert not out.exists()
                    for bad in [dict(compare,trajectories=[dict(id='wrong',steps=[dict(target=['rgb',32,0],policy='alt1')])]),dict(compare,trajectories=[dict(id='gap',steps=[steps[0],steps[2]])])]:
                        try:compare_trajectories(lib,pl,bad)
                        except ValueError:pass
                        else:raise AssertionError('Invalid path accepted')
                    empty=compare_trajectories(lib,pl,dict(compare,constraints={'final.correct_coverage':{'min':1},'final.false_accept':{'min':1},'final.selective_accuracy':{'min':1}}));assert empty['best']==[]
                    variant=pl.retrieve('alt1');original=variant.read_bytes();variant.write_bytes(original+b'X')
                    try:pl.verify(lib)
                    except ValueError:pass
                    else:raise AssertionError('Tampered variant accepted')
                    finally:variant.write_bytes(original)
                    assert pl.verify(lib)['native_reloaded']==3 and sha(cp)==h
                    print('O5F56 synthetic PASS: 3 persisted policy variants, 27 fresh ordinary PNG decisions, explicit paired trajectories and negative gates')
                print('O5F34 synthetic PASS: 3 explicit proposals, 36 native PNG decisions, independent replay, budget/no-overwrite/unknown/zero-radius guards')
            print('O5F12 synthetic observer PASS: 18 states, 12 transitions, 264 native norms, 108 paired decisions, tamper/no-overwrite/nonfinite gates')
        print('O5E synthetic continuation PASS: 18 checkpoints, 162 exact decisions, 3 corruption gates, frozen preprocessor, lineage, native explanation')
if __name__=='__main__':main()
