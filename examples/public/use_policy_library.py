#!/usr/bin/env python3
"""Read-only catalog consumer; optionally export one explicit policy and infer."""
import argparse,json,pathlib,subprocess,sys
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--stage',required=True,type=pathlib.Path)
p.add_argument('--library',required=True,type=pathlib.Path)
p.add_argument('--id');p.add_argument('--export',type=pathlib.Path);p.add_argument('--png',type=pathlib.Path)
a=p.parse_args();stage=a.stage.resolve();sys.path.insert(0,str(stage/'share/vmar_image/explore'))
from vmar_image_policy_library import PolicyLibrary
reader=stage/'bin/vmar_image_snapshot';lib=PolicyLibrary(a.library,reader)
print(json.dumps(lib.verify(),indent=2));print(json.dumps(lib.query(),indent=2))
if a.export or a.png:
    if not a.id:p.error('--id required for export or inference')
if a.id:
    model=lib.retrieve(a.id)
    if a.export:print('export sha256:',lib.export(a.id,a.export))
    if a.png:subprocess.run([str(reader),'decide',str(model),str(a.png)],check=True)
