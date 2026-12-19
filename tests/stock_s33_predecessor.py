#!/usr/bin/env python3
"""Exercise only S33's new predecessor predicate with isolated fixture records.

No launcher mode is executed. /proc is replaced by a temporary fixture root;
the inherited root ownership/mount checks are outside this test's scope.
"""
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'tools/p1/launch_stock_compressed_s33.sh').read_text()
function = re.search(r'^previous_sample_complete\(\) \{\n.*?^\}', source,
                     re.MULTILINE | re.DOTALL).group()
assert function.count('"/proc/$PREVIOUS_RUNNER"') == 1
function = function.replace('"/proc/$PREVIOUS_RUNNER"', '"$PROC/$PREVIOUS_RUNNER"')
value = re.search(r'^value\(\).*$', source, re.MULTILINE).group()
pins = {name: re.search('^' + name + '=(.*)$', source, re.MULTILINE).group(1)
        for name in ('BOOT', 'PREVIOUS_END', 'PREVIOUS_RUNNER')}
records = {'host-boot-id': pins['BOOT'], 'raw-status': '143',
           'end.utc': pins['PREVIOUS_END'], 'runner-pid': pins['PREVIOUS_RUNNER']}
shell = '\n'.join([
    'B=/usr/bin/env',
    # Ownership and mount admission are inherited from S32 and not mocked as
    # a physical success. This control isolates the new record predicate.
    'private_dir() { [ -d "$1" ] && [ ! -L "$1" ]; }',
    value, function, 'previous_sample_complete',
])
cases = [
    ('exact-owner-stop', None, None, 0),
    ('wrong-status', 'raw-status', '0', 1),
    ('missing-status', 'raw-status', None, 1),
    ('wrong-end-time', 'end.utc', '2026-12-18T20:53:19Z', 1),
    ('wrong-runner', 'runner-pid', '18198', 1),
    ('wrong-boot', 'host-boot-id', 'another-boot', 1),
    ('runner-still-present', None, None, 1),
    ('linked-status', None, None, 1),
    ('linked-sample', None, None, 1),
    ('missing-sample', None, None, 1),
]
results = []
with tempfile.TemporaryDirectory(prefix='s33-predecessor-') as name:
    base = Path(name)
    for label, field, content, expected in cases:
        case = base / label; case.mkdir()
        previous = case / 'sample-32'; previous.mkdir(mode=0o700)
        proc = case / 'proc'; proc.mkdir()
        for key, text in records.items():
            (previous / key).write_text(text + '\n')
        if field:
            path = previous / field
            if content is None:
                path.unlink()
            else:
                path.write_text(content + '\n')
        if label == 'runner-still-present':
            (proc / pins['PREVIOUS_RUNNER']).mkdir()
        elif label == 'linked-status':
            (previous / 'raw-status').unlink()
            target = case / 'status'; target.write_text('143\n')
            (previous / 'raw-status').symlink_to(target)
        elif label == 'linked-sample':
            target = case / 'moved'; previous.rename(target)
            previous.symlink_to(target, target_is_directory=True)
        elif label == 'missing-sample':
            previous.rename(case / 'moved')
        result = subprocess.run(['sh', '-c', shell], capture_output=True, timeout=5,
                                env=dict(os.environ, **pins, PREVIOUS=str(previous), PROC=str(proc)))
        if result.returncode != expected:
            raise RuntimeError(label + ': unexpected exit ' + str(result.returncode))
        results.append({'case': label, 'exit_code': result.returncode, 'passed': True})
print(json.dumps({'cases': len(results), 'passed': len(results), 'records': results,
                  'scope': 'Isolated predecessor-record predicate; no host ownership/mount admission',
                  'launcher_executed': False, 'physical_execution': False}, indent=2))
