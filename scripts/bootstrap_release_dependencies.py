#!/usr/bin/env python3
"""Verify and extract exact release source dependencies to a new directory."""
import hashlib,json,pathlib,sys,zipfile
root=pathlib.Path(__file__).resolve().parents[1]/'dependencies'
if len(sys.argv)!=2:raise SystemExit('Usage: bootstrap_release_dependencies.py NEW_DIR')
out=pathlib.Path(sys.argv[1]).resolve(); lock=json.loads((root/'lock.json').read_text())
if out.exists():raise SystemExit('Dependency destination already exists')
def require(ok,msg):
    if not ok:raise SystemExit(msg)
for name,r in lock.items():
    p=root/r['archive'];require(hashlib.sha256(p.read_bytes()).hexdigest()==r['sha256'],'Dependency SHA mismatch')
    with zipfile.ZipFile(p) as z:
        require(len(z.namelist())==r['files'] and z.testzip() is None,'Dependency ZIP mismatch')
        for member in z.namelist():
            path=pathlib.PurePosixPath(member);require(bool(path.parts) and path.parts[0]==name and '..' not in path.parts and not path.is_absolute(),'Invalid dependency path')
out.mkdir(parents=True)
for r in lock.values():
    with zipfile.ZipFile(root/r['archive']) as z:z.extractall(out)
print('Pinned dependencies verified:',out)
