#!/usr/bin/env python3
"""Check the pinned shared visual files; --write replaces only the listed files.

The application builds from checked-in files and has no Python/SVG dependency.
Use --source with the reviewed public Exoboot design checkout when refreshing.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[1]
FILES={
    'design/exoboot-ui-r02/generated/vectors.h':'third_party/exoboot_ui/generated/vectors.h',
    'design/exoboot-ui-r02/generated/vectors.manifest.json':'third_party/exoboot_ui/generated/vectors.manifest.json',
    'design/exoboot-ui-r02/generated/presentation.h':'third_party/exoboot_ui/generated/presentation.h',
    'design/exoboot-ui-r02/generated/tokens.h':'third_party/exoboot_ui/generated/tokens.h',
    'design/exoboot-ui-r02/windows/vector_d2d.hpp':'third_party/exoboot_ui/windows/vector_d2d.hpp',
    'design/exoboot-vector-r01/LICENSES.md':'third_party/exoboot_ui/LICENSES.md',
    'design/exoboot-vector-r01/companion.ico':'resources/companion.ico',
}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,required=True)
    parser.add_argument('--write',action='store_true')
    args=parser.parse_args()
    rows=[]
    for source,destination in FILES.items():
        data=(args.source/source).read_bytes();target=ROOT/destination
        if args.write:target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
        elif not target.is_file() or target.read_bytes()!=data:raise ValueError('shared visual file differs: '+destination)
        rows.append({'source':source,'destination':destination,'sha256':hashlib.sha256(data).hexdigest()})
    manifest={'schema':1,'canonical_repository':'https://github.com/Garyu-tt/exoboot','r01_commit':'cf9ff9b9ada756b3314d289116637a037e3af9f6',
              'note':'R02 source artifacts are pinned by exact file hashes; no uncommitted artifact is claimed as a Git commit.','files':rows}
    data=(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n').encode()
    path=ROOT/'third_party/exoboot_ui/SOURCE_MANIFEST.json'
    if args.write:path.write_bytes(data)
    elif not path.is_file() or path.read_bytes()!=data:raise ValueError('source manifest differs')
    print(json.dumps({'mode':'write' if args.write else 'check','files':len(rows)}))

if __name__=='__main__':
    try:main()
    except (OSError,ValueError) as error:print(str(error),file=sys.stderr);sys.exit(1)
