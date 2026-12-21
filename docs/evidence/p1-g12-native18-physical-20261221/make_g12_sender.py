#!/usr/bin/env python3
"""Bind a single-use host sender to a separately verified physical G12 identity.
Offline only. The output has no scheduling, device discovery or automatic input.
"""
import argparse
from pathlib import Path
import shlex

from make_g12 import N, build, digest, require
import g12_binding as binding
from g12_templates import EVIDENCE

HERE = Path(__file__).resolve().parent
G03 = EVIDENCE / 'p1-g03-native11-physical-20261219' / 'g03-send-once.sh'
OLD = '90537e28e8acc5ac4f7202fd65f6b928e3ba6937559efd673c67562ce0113635'
RUNTIME = '998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5'
LAUNCHER = 'e9c923aff22470fb5d56cfe8c6c7c1e2f7d246be1732660c5eda9b265ceb0463'
AWK = '7f046c65b2c8f6b9962f77269f780615f1478a448c1673c807a5efb8207f6a35'


def render(image, pid, parent, tick, utc, runtime, launcher, argv):
    binding.check_owner(pid, tick, utc, runtime, launcher, argv)
    require(type(parent) is int and 1 < parent < 4194304 and pid != parent and
            parent not in binding.STALE_PIDS, 'supervisor')
    require(N == binding.NONCE and N not in binding.STALE_NONCES, 'wrong run nonce')
    payload = build(image)
    require({k: digest(payload[k+'.txt']) for k in binding.PAYLOADS} == binding.PAYLOADS,
            'payload seals')
    require((len(payload['status.txt']), digest(payload['status.txt'])) == binding.STATUS,
            'status payload seal')
    source = G03.read_bytes()
    require(digest(source) == OLD, 'G03 guard')
    script = source.decode('ascii')
    matcher = (HERE / 'g12_phase.awk').read_bytes()
    require(digest(matcher) == AWK, 'phase guard')
    matcher = matcher.decode('ascii')
    cases = ['"$B" awk -v phase="$phase" -v nonce="$NONCE" ' +
             shlex.quote(matcher) + ' "$S/serial.log" || fail guest_sequence',
             'case "$phase" in']
    for name in ('readiness', 'xsetup', 'xorg-start', 'status', 'clients'):
        line = '    payload=' + shlex.quote(
            payload[name + '.txt'].removesuffix('\n'))
        cases += [name + ')', line, '    ;;']
    cases += ['*) fail phase;;', 'esac', '']
    script = script[:script.index('ack() {')] + '\n'.join(cases) + script[script.index('A=$S/$phase-delivery-once'):]
    script = script.replace('G03 host sender; immutable G02 guest payload/nonce/markers',
                            'G12 host sender; RAM diagnostics, fresh guest nonce and G02 markers')
    for old, new in [(binding.SOURCE_NONCE, N), ('G03_INPUT', 'G12_INPUT'), ('g03-01', 'g12-01'), ('sample-g03', 'sample-g12'),
                     ('P=24731\n', f'P={pid}\nPARENT={parent}\n'), ('START=16894479', f'START={tick}'),
                     ('2026-12-19T21:35:29Z', utc), ('native11-physical', 'native18-physical'),
                     (RUNTIME, runtime), (LAUNCHER, launcher), ('-le 1024', '-le 800')]:
        require(old in script, 'missing template field')
        script = script.replace(old, new)
    parent_guard = '''    [ "$("$B" cat "$S/supervisor-pid")" = "$PARENT" ] &&
    [ "$("$B" sed 's/.*) //' "/proc/$P/stat" | "$B" awk '{print $2}')" = "$PARENT" ] &&
    [ "$(sha "$S/argv.nul")" = @ARGV@ ] &&
'''.replace('@ARGV@', argv)
    loc = script.index('    [ "$("$B" readlink "/proc/$P/exe")')
    script = script[:loc] + parent_guard + script[loc:]
    require(all(stale not in script for stale in (*binding.STALE_NONCES, 'sample-g11', '/run/g11/', 'sample-g10', '/run/g10/', 'sample-g09', 'native17-physical', '/run/g09/', 'sample-g08', 'native16-physical', '/run/g08/',
                'sample-g07', 'native15-physical', '/run/g07/',
                'sample-g06', 'native14-physical', '/run/g06/', 'sample-g04', 'sample-g05', 'native13-physical',
                '01a2919ac856721f83df2f18f8c90e9c',
                'sample-g03', 'native11-physical', 'native12-physical')), 'foreign sender')
    require(all(item in script for item in ('F=$D/guest-controls-01', 'S=$D/sample-g12',
                'NONCE='+N, binding.RUNTIME, binding.SAMPLE.rsplit('/', 1)[0], runtime, launcher, argv)),
            'sender identity')
    return script.encode('ascii')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('cpio', type=Path)
    p.add_argument('output', type=Path)
    for name in ('pid', 'parent', 'tick'):
        p.add_argument('--' + name, type=int, required=True)
    for name in ('utc', 'runtime', 'launcher', 'argv'):
        p.add_argument('--' + name, required=True)
    a = p.parse_args()
    data = render(a.cpio.read_bytes(), a.pid, a.parent, a.tick, a.utc,
                  a.runtime, a.launcher, a.argv)
    with a.output.open('xb') as f:
        f.write(data)
    print(len(data), digest(data))


if __name__ == '__main__':
    main()
