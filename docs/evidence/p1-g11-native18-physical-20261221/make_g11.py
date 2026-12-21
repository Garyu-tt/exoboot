#!/usr/bin/env python3
"""Offline G11 guest RAM diagnostics from the sealed, unmodified G02 initramfs.

No transport, sender, control loop or guest I/O. Each guest input is a single
independent command for the existing fresh-prompt and one-shot host guards.
"""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import shlex

from g11_templates import pure_helpers

# Only stateless parsing and byte-seal helpers are shared. Never call an old
# build(), revised(), payloads() or main(), or load a previous command.
def _helpers():
    names = ('original_files', 'fast', 'digest', 'require', 'seals', 'GUARD', 'PRIVATE',
             'TOPOLOGY', 'CARD', 'HEADER', 'CPIO', 'TAIL', 'MANIFEST', 'O', 'D', 'BUS', 'DRIVERS')
    return pure_helpers('make_g04.py', names, dict(hashlib=hashlib))


(original_files, fast, digest, require, seals, GUARD, PRIVATE, TOPOLOGY, CARD, HEADER,
 CPIO, TAIL, MANIFEST, O, D, BUS, DRIVERS) = _helpers()
N = 'ebb0ce533bea77b85395bcf73884d3da'
T = '/run/g11'
SUCCESS = (f'result=complete\nnonce={N}\nxorg_help_status=0\nserver_started=false\n'
           'frame_claimed=false\noriginal_root_writable=false\n')


# Keep all hardware and process checks. Only compact their shell notation.
CARD = CARD.replace(' && ', '&&').replace(' || fail card_transport', '||fail dc')
X_GUARD = GUARD.replace('2>/dev/null', r'2>\&-')


def revised(original):
    read = original[O+'/readiness.sh'].splitlines(True)
    xorg = original[O+'/xorg.sh'].splitlines(True)
    require((len(read), len(xorg)) == (203, 250), 'source layout')
    fast(read, 31, 110)
    fast(xorg, 135, 144)
    xorg[143] = xorg[143].replace('2>/dev/null', '2>&-')
    for i in (165,177):
        require(xorg[i].count('-retro') == 1, 'Xorg options')
        xorg[i] = xorg[i].replace('-retro', '-retro -s 0 -dpms')
    require(xorg[240].count('-timeout 120 ') == 1, 'xmessage timer')
    xorg[240] = xorg[240].replace('-timeout 120 ', '-timeout 900 ')
    for n in (60, 65):
        read[n-1] = read[n-1].replace('readlink "', 'readlink -f "')
    for n in (61, 66):
        read[n-1] = read[n-1].replace('*/virtio_', DRIVERS + '/virtio_')
    read[92] = read[92].replace(')" =', ')/virtio1" =').rstrip('\n') + ';' + TOPOLOGY + '\n'
    for n in (2, 10, 11, 35, 37):
        for name in ('readiness.sh', 'xorg.sh', 'SHA256SUMS'):
            xorg[n-1] = xorg[n-1].replace(O+'/'+name, T+'/'+name)
    xorg[81] = xorg[81].replace(') ||', ')/virtio1 ||').rstrip('\n') + ';' + CARD + '\n'
    mapped = {T+'/readiness.sh': ''.join(read), T+'/xorg.sh': ''.join(xorg),
              O+'/marker.sh': original[O+'/marker.sh']}
    manifest = ''.join(digest(data)+'  '+path+'\n' for path, data in mapped.items())
    return ''.join(read), ''.join(xorg), manifest


def status_command():
    return (r'Q=/run/p1-g02-original-xorg-01/root/run/g02-x11-01; echo G02_STATUS_BEGIN; '
            r'/bin/busybox cat "$Q/display.txt" "$Q/Xorg.exit" 2>/dev/null; '
            r'/bin/busybox tail -n 30 "$Q/Xorg.log" "$Q/Xorg.stderr" 2>/dev/null; '
            r'if [ -s "$Q/display.txt" ] && [ ! -e "$Q/Xorg.exit" ] && '
            r'[ -r "/proc/$(/bin/busybox cat "$Q/Xorg.pid")/stat" ]; then '
            "printf 'G02_STATUS_%s nonce=%s\\n' READY " + N + "; fi; echo G02_STATUS_END\n")


def payloads(original, read, xorg, manifest):
    read_recipe = (
        GUARD.replace('135s', '31s').replace('136s', '32s').replace('144s', '110s') +
        r';60,66s@readlink "@readlink -f "@;60,66s@\*/vi@/sys/bus/virtio/drivers/vi@'
        ';93s@)" =@)/virtio1" =@;93s@$@;' + TOPOLOGY + '@')
    setup_recipe = (X_GUARD + r';s@/p1/diag-g02/\([rxS]\)@/run/g11/\1@g;'
                    '82s@)@)/virtio1@;82s@$@;' + CARD.replace('&', r'\&') + '@'
                    ';166,$s/-retro/& -s 0 -dpms/;241s/12/90/')
    # Fresh directory, no clobber, independent seal on original and derived
    # bytes. The RAM readiness script owns D and creates result.txt once.
    readiness = (HEADER + f'O={O};T={T};[ -d /run ];[ ! -L /run ];'
                 '$B mkdir -m700 $T;F=$T/readiness.sh;$B sed ' + shlex.quote(read_recipe) +
                 ' $O/readiness.sh >$F;' + seals([(digest(original[O+'/readiness.sh']),
                                                  '$O/readiness.sh'), (digest(read), '$F')]) +
                 f'$B sh -n $F;$B chmod 400 $F;$B sh $F {N})\n')
    setup = (HEADER + f'T={T};X=$T/xorg.sh;' + PRIVATE +
             '$B sed ' + shlex.quote(setup_recipe) + f' {O}/xorg.sh >$X;'
             '[ "$($B sha256sum <$X)" = "' + digest(xorg) + '  -" ];'
             "$B chmod 400 $X;echo G11_XORG_\"\"SEALED)\n")
    # Start publishes the independently pinned manifest exactly once. Clients
    # must verify the same manifest, never regenerate it. Original diagnostics
    # and RAM diagnostics have separate child source seals.
    publish = ('[ ! -e $M ];[ ! -L $M ];$B sha256sum $R $X $O/marker.sh >$M;'
               '$B chmod 400 $M;')
    invoke = (HEADER + f'O={O};T={T};D={D};R=$T/readiness.sh;X=$T/xorg.sh;M=$T/SHA256SUMS;'
              + PRIVATE + '[ -d $T ];'
              'check(){ [ -f $1 ];[ ! -L $1 ];[ "$($B stat -c %u:%a:%h $1)" = 0:400:1 ];};'
              'check $R;check $X;@PUBLISH@check $M;' +
              seals([(MANIFEST, '$O/SHA256SUMS'), (digest(manifest), '$M'),
                     (digest(SUCCESS), '$D/result.txt')]) +
              '$B sha256sum -c $O/SHA256SUMS;$B sha256sum -c $M;$B sh -n $X;$B sh $X ')
    out = {'readiness': readiness, 'xsetup': setup, 'status': status_command(),
           'xorg-start': invoke.replace('@PUBLISH@', publish) + f'start {N})\n',
           'clients': invoke.replace('@PUBLISH@', '') + f'clients {N})\n'}
    for phase, raw in out.items():
        require(len(raw.encode('ascii')) <= 800, f'{phase} too long ({len(raw)})')
        require(raw.count('\n') == 1 and raw.endswith('\n') and raw[:-1].isprintable(),
                'payload framing')
    return out


def build(image):
    original = original_files(image)
    read, xorg, manifest = revised(original)
    files = {'readiness.sh': read, 'xorg.sh': xorg, 'SHA256SUMS': manifest}
    files['source.diff'] = ''.join(
        ''.join(difflib.unified_diff(original[O+'/'+name].splitlines(True), data.splitlines(True),
                                     O+'/'+name, T+'/'+name)) for name, data in files.items())
    for name, body in payloads(original, read, xorg, manifest).items():
        files[name+'.txt'] = body
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cpio', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    files = build(args.cpio.read_bytes())
    args.output.mkdir(mode=0o700, exist_ok=False)
    report = {}
    for name, data in files.items():
        with (args.output/name).open('xb') as f:
            f.write(data.encode('ascii'))
        report[name] = {'bytes': len(data), 'sha256': digest(data)}
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
