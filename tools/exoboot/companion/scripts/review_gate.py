#!/usr/bin/env python3
"""Record/check the R20 content digest; never invokes a compiler."""
import argparse
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GATE = ROOT / 'review' / 'R20.json'
ROOT_FILES = {'CMakeLists.txt', 'DEPENDENCIES.lock.json'}
TREES = ('include', 'src', 'shared', 'resources', 'cmake', 'scripts', 'tests', 'tools', 'third_party/puff', 'third_party/exoboot_runtime', 'third_party/exoboot_ui')

def digest():
    files = [ROOT / n for n in ROOT_FILES if (ROOT / n).is_file()]
    for name in TREES:
        files.extend(p for p in (ROOT / name).rglob('*')
                     if p.is_file() and '__pycache__' not in p.parts and p.suffix != '.pyc')
    sha = hashlib.sha256()
    # Path ordering differs by host (Windows folds case). Order the exact
    # case-sensitive relative POSIX names that are included in the digest.
    for p in sorted(set(files), key=lambda p: p.relative_to(ROOT).as_posix()):
        sha.update(p.relative_to(ROOT).as_posix().encode() + b'\0')
        sha.update(hashlib.sha256(p.read_bytes()).digest())
    return sha.hexdigest()

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--digest', action='store_true')
    parser.add_argument('--record', metavar='REVIEW_REPORT')
    args = parser.parse_args()
    value = digest()
    if args.record:
        report = ROOT / args.record
        if not report.is_file() or len(report.read_text()) < 200:
            raise SystemExit('A substantive completed review report is required')
        GATE.parent.mkdir(exist_ok=True)
        GATE.write_text(json.dumps({'stage': 'R20', 'approved_for_preview_build': True,
            'source_sha256': value, 'report': args.record,
            'qualification': 'Offline native preview; hardware and full firmware feature acceptance are separate gates'}, indent=2) + '\n')
        print('Recorded R20 source digest', value)
    elif args.check:
        if not GATE.is_file():
            raise SystemExit('R20 has not been reviewed. Compilation is prohibited.')
        gate = json.loads(GATE.read_text())
        if gate.get('approved_for_preview_build') is not True or gate.get('source_sha256') != value:
            raise SystemExit('Source changed after R20 review. Review the change before compilation.')
        print('R20 content digest verified:', value)
    else:
        print(value)

if __name__ == '__main__':
    main()
