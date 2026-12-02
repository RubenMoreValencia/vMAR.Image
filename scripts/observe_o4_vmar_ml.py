#!/usr/bin/env python3
"""Optional native vMAR.ML observer of explicit parent-child objective differences.
No synthetic gradient, loss, accepted update, learning time or meta-control.
"""
import argparse,csv,ctypes as ct,json,math,pathlib

def observe(library,rows,keys):
    lib=ct.CDLL(str(pathlib.Path(library).resolve()))
    norm=lib.vmar_ml_norm2;norm.argtypes=[ct.POINTER(ct.c_double),ct.c_size_t,ct.POINTER(ct.c_double)];norm.restype=ct.c_int
    out=[]
    for r in rows:
        v=[float(r['delta_'+k]) for k in keys]
        if not all(math.isfinite(x) for x in v):raise ValueError('Invalid objective difference')
        x=(ct.c_double*len(v))(*v);y=ct.c_double()
        if norm(x,len(v),ct.byref(y)):raise RuntimeError('vMAR.ML norm2 failed')
        if not math.isclose(y.value,math.hypot(*v),abs_tol=1e-12):raise RuntimeError('Independent norm mismatch')
        out.append(dict(config=r['config'],parent=r['parent'],side=r['side'],axis=r['axis'],objective_displacement=y.value,**{k:r['delta_'+k] for k in keys}))
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--library',required=True);p.add_argument('--evidence',type=pathlib.Path,required=True);a=p.parse_args()
    plan=json.loads((a.evidence/'plan.json').read_text());keys=list(plan['objectives']);rows=list(csv.DictReader((a.evidence/'sensitivity.csv').open()))
    out=observe(a.library,rows,keys)
    (a.evidence/'ml_observations.json').write_text(json.dumps(dict(contract='vmar_ml_norm2: objective difference, not theta displacement or learning loss',objectives=keys,rows=out),indent=2)+'\n')
    print(f'O4 vMAR.ML observational norm PASS: {len(out)} parent-child-resolution rows')
if __name__=='__main__':main()
