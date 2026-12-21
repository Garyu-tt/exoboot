#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check the additive diff and exercise only its newly written clock helper."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import summarize as s

HERE = Path(__file__).resolve().parent
ORIGINAL = '97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef'
MODIFIED = '3ad4483ac3babbd71c2396d80fcc1c4023d8b61616c5fd5dd47ac0b02114c486'
PATCH = 'f9b238e824fb232095d56da7feff488b5c2a13f7cf4781a2e10fa052c9309b30'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def check(source, cc):
    raw = source.read_bytes()
    diff = (HERE/'presenter-timing.patch').read_bytes()
    s.need(sha(raw)==ORIGINAL and sha(diff)==PATCH,'source or patch changed')
    lines = diff.decode('ascii').splitlines(keepends=True)
    s.need(lines[:2] == ['--- a/tools/p1/native-virgl-presenter.c\n',
                         '+++ b/tools/p1/native-virgl-presenter.c\n'],'target')
    # Reconstruct the exact insertion-only change in memory. No writes in the repository.
    original = raw.decode().splitlines(keepends=True)
    added, result = [], []
    cursor = 0
    for line in lines[2:]:
        # Unified diffs with --suppress-blank-empty omit the context marker here.
        if line == '\n':
            line = ' \n'
        if line.startswith('@@'):
            begin = int(re.match(r'@@ -([0-9]+),',line)[1])-1
            s.need(cursor<=begin,'hunk order')
            result.extend(original[cursor:begin])
            cursor = begin
        elif line.startswith('+'):
            result.append(line[1:])
            added.append(line[1:])
        else:
            s.need(line.startswith(' ') and line[1:]==original[cursor],'non-additive change')
            result.append(original[cursor])
            cursor += 1
    patched = ''.join(result+original[cursor:])
    s.need(sha(patched.encode())==MODIFIED,'patched identity')
    additions = ''.join(added)
    helper = additions[additions.index('typedef struct PresentTimes'):additions.index(
                       '\n#endif',additions.index('typedef struct PresentTimes'))]
    s.need('glReadPixels' not in additions and 'egl' not in additions and
           'nanosleep' not in additions and 'clock_gettime(CLOCK_MONOTONIC' in helper,'scope')
    with tempfile.TemporaryDirectory(dir=HERE) as tmp:
        out = Path(tmp)
        (out/'own_helper.inc').write_text(helper+'\n')
        env = dict(PATH='/usr/bin:/bin',LC_ALL='C',TMPDIR=tmp)
        subprocess.run([cc,'-std=c11','-O2','-Wall','-Wextra','-Wpedantic','-Werror',
                        '-I.',HERE/'clock_test.c','-o','timer'],cwd=out,env=env,check=True,timeout=20)
        data = subprocess.run(['./timer'],cwd=out,env=env,check=True,timeout=5,
                              stdout=subprocess.PIPE).stdout
    rows = data.splitlines(keepends=True)
    s.need(len(rows)==13 and max(map(len,rows))==357,'timer row count or bound')
    for problem,raw in enumerate(rows):
        s.need(raw.startswith(b'present-timing ') and raw.endswith(b'\n'),'timing prefix')
        r = s.fields(raw[:-1].decode(),s.TIMING)
        s.need(r['clock']==int(problem in (0,12)) and r['version']==1 and r['cause']==problem%5
               and r['kind']==s.KINDS[problem%5],'timer fields')
        if not r['clock']:
            s.need(all(r[x]==0 for x in s.TIME.split()),'failed clock values')
    return dict(original=ORIGINAL, patched=MODIFIED, patch=PATCH, observed_max_line_bytes=max(map(len,rows)),
                synthetic_clock_cases=len(rows), presenter_executed=False)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source',type=Path)
    cli.add_argument('--cc',default='cc')
    args = cli.parse_args()
    print(json.dumps(check(args.source,args.cc),sort_keys=True,indent=2))
