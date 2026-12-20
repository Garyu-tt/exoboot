#!/usr/bin/env python3
"""Bind a single-use host sender to a separately verified physical G04 identity.
Offline only. The output has no scheduling, device discovery or automatic input.
"""
import argparse
import datetime as dt
from pathlib import Path
import re
import shlex

from make_g04 import build, digest, require

HERE = Path(__file__).resolve().parent
G03 = HERE.parent / 'p1-g03-native11-physical-20261219' / 'g03-send-once.sh'
OLD = '90537e28e8acc5ac4f7202fd65f6b928e3ba6937559efd673c67562ce0113635'
RUNTIME = '998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5'
LAUNCHER = 'e9c923aff22470fb5d56cfe8c6c7c1e2f7d246be1732660c5eda9b265ceb0463'
AWK = '98278bbe95476d9a709d4a956039410686cca6759283276a92e404d71bd517b7'
ARGV = 'a5f7e9604edf7da0337f592525be16b18132fe9eadecd13bb1beb95331a4241e'


def render(image, pid, parent, tick, utc, runtime, launcher, argv):
    require(type(pid) is int and type(parent) is int and 1 < pid < 2**31
            and 1 < parent < 2**31 and pid != parent, 'process identity')
    require(type(tick) is int and 16894479 < tick < 2**63, 'runner start tick')
    start = dt.datetime.strptime(utc, '%Y-%m-%dT%H:%M:%SZ')
    require(start.strftime('%Y-%m-%dT%H:%M:%SZ') == utc and
            start > dt.datetime(2026, 12, 20, 0, 35, 12), 'start after G03')
    require(len({runtime, launcher, argv, RUNTIME, LAUNCHER}) == 5, 'stale source')
    require(argv == ARGV, 'wrong Native12 arguments')
    for pin in (runtime, launcher, argv):
        require(re.fullmatch('[a-f0-9]{64}', pin) and len(set(pin)) > 1, 'input pin')

    payload = build(image)
    source = G03.read_bytes()
    require(digest(source) == OLD, 'G03 guard')
    script = source.decode('ascii')
    matcher = (HERE / 'g04_phase.awk').read_bytes()
    require(digest(matcher) == AWK, 'phase guard')
    matcher = matcher.decode('ascii')
    status = next(line for line in script.splitlines() if line.startswith('    payload="Q='))
    cases = ['"$B" awk -v phase="$phase" -v nonce="$NONCE" ' +
             shlex.quote(matcher) + ' "$S/serial.log" || fail guest_sequence',
             'case "$phase" in']
    for name in ('readiness', 'xsetup', 'xorg-start', 'status', 'clients'):
        line = status if name == 'status' else '    payload=' + shlex.quote(
            payload[name + '.txt'].removesuffix('\n'))
        cases += [name + ')', line, '    ;;']
    cases += ['*) fail phase;;', 'esac', '']
    script = script[:script.index('ack() {')] + '\n'.join(cases) + script[script.index('A=$S/$phase-delivery-once'):]
    script = script.replace('G03 host sender; immutable G02 guest payload/nonce/markers',
                            'G04 host sender; RAM diagnostics, G02 guest nonce and markers')
    for old, new in [('G03_INPUT', 'G04_INPUT'), ('g03-01', 'g04-01'), ('sample-g03', 'sample-g04'),
                     ('P=24731\n', f'P={pid}\nPARENT={parent}\n'), ('START=16894479', f'START={tick}'),
                     ('2026-12-19T21:35:29Z', utc), ('native11-physical', 'native12-physical'),
                     (RUNTIME, runtime), (LAUNCHER, launcher), ('-le 1024', '-le 800')]:
        require(old in script, 'missing template field')
        script = script.replace(old, new)
    parent_guard = '''    [ "$("$B" cat "$S/supervisor-pid")" = "$PARENT" ] &&
    [ "$("$B" sed 's/.*) //' "/proc/$P/stat" | "$B" awk '{print $2}')" = "$PARENT" ] &&
    [ "$(sha "$S/argv.nul")" = @ARGV@ ] &&
'''.replace('@ARGV@', argv)
    loc = script.index('    [ "$("$B" readlink "/proc/$P/exe")')
    script = script[:loc] + parent_guard + script[loc:]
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
