#!/usr/bin/env python3
"""Offline G04 guest RAM diagnostics from the sealed, unmodified G02 initramfs.

No transport, sender, control loop or guest I/O. Each guest input is a single
independent command for the existing fresh-prompt and one-shot host guards.
"""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import shlex

CPIO = '4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3'
TAIL = '105fe552d555063027dd82063873a109d88ccf93fbe95f678d50fbd2e4747937'
MANIFEST = '0f6f6e4db26428f891710776af1510793ac56a3333dbe4e4f4c8fb7a5b965ecb'
N = '07bb8ffa632a4356a37262f90aea9920'
O = '/p1/diag-g02'
D = '/run/p1-g02-original-xorg-01'
T = '/run/g04'
BUS = '/sys/devices/virtio-mmio-cmdline/virtio-mmio'
DRIVERS = '/sys/bus/virtio/drivers'
SUCCESS = (f'result=complete\nnonce={N}\nxorg_help_status=0\nserver_started=false\n'
           'frame_claimed=false\noriginal_root_writable=false\n')
GUARD = r'135s/^/N="\n";L=$($B --list)||L=;/;136s@^.*||@case $N$L$N in *$N$applet$N*)continue;;esac;@;144s@.*@c=;IFS= read -r -d "" c 2>/dev/null <"$process/comm"||[ "$c" ]||continue;comm=${c%"${c##*[!$N]}"}@'
TOPOLOGY = ('p=' + BUS + ';[ "$name:$gpu:$block" = card0:$p.1/virtio1:$p.0/virtio0 ]'
            '||fail topology')
CARD = ('[ "$card:$gpu" = /dev/dri/card0:' + BUS + '.1/virtio1 ] && '
        '[ "$($B readlink -f /sys/bus/virtio/devices/virtio1)" = "$gpu" ] && '
        '$B grep -Fxq "gpu=$gpu" "$D/devices.txt" || fail card_transport')
HEADER = '(set -euC;umask 077;B=/bin/busybox;'
PRIVATE = '[ "$($B stat -c %u:%a $T):$($B readlink -f $T)" = 0:700:$T ];'


def digest(data):
    return hashlib.sha256(data.encode('ascii') if isinstance(data, str) else data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def original_files(image):
    require(len(image) == 9015808 and digest(image) == CPIO, 'G02 initramfs digest')
    tail = image[-30208:]
    require(digest(tail) == TAIL, 'diagnostic CPIO digest')
    result = {}
    i = 0
    while True:
        require(tail[i:i+6] == b'070701', 'newc header')
        length = int(tail[i+54:i+62], 16)
        n = int(tail[i+94:i+102], 16)
        name = '/' + tail[i+110:i+109+n].decode('ascii')
        if name == '/TRAILER!!!':
            break
        offset = (i + 110 + n + 3) & ~3
        result[name] = tail[offset:offset+length].decode('ascii')
        i = (offset + length + 3) & ~3
    sums = result[O+'/SHA256SUMS']
    require(digest(sums) == MANIFEST, 'original manifest')
    for line in sums.splitlines():
        sha, path = line.split('  ')
        require(digest(result[path]) == sha, 'original script '+path)
    return result


def fast(lines, first, comm):
    # Independent byte reference for the tested G03 guard.sed replacements.
    lines[first-1] = 'N="\n";L=$($B --list)||L=;' + lines[first-1]
    lines[first] = 'case $N$L$N in *$N$applet$N*)continue;;esac; fail "missing_applet_$applet"\n'
    lines[comm-1] = ('c=;IFS= read -r -d "" c 2>/dev/null <"$process/comm"||[ "$c" ]||continue;'
                     'comm=${c%"${c##*[!$N]}"}\n')


def revised(original):
    read = original[O+'/readiness.sh'].splitlines(True)
    xorg = original[O+'/xorg.sh'].splitlines(True)
    require((len(read), len(xorg)) == (203, 250), 'source layout')
    fast(read, 31, 110)
    fast(xorg, 135, 144)
    for n in (60, 65):
        read[n-1] = read[n-1].replace('readlink "', 'readlink -f "')
    for n in (61, 66):
        read[n-1] = read[n-1].replace('*/virtio_', DRIVERS + '/virtio_')
    read[92] = read[92].replace(')" =', ')/virtio1" =').rstrip('\n') + ';' + TOPOLOGY + '\n'
    for n in (10, 11, 35, 37):
        for name in ('readiness.sh', 'xorg.sh', 'SHA256SUMS'):
            xorg[n-1] = xorg[n-1].replace(O+'/'+name, T+'/'+name)
    xorg[81] = xorg[81].replace(') ||', ')/virtio1 ||').rstrip('\n') + ';' + CARD + '\n'
    mapped = {T+'/readiness.sh': ''.join(read), T+'/xorg.sh': ''.join(xorg),
              O+'/marker.sh': original[O+'/marker.sh']}
    manifest = ''.join(digest(data)+'  '+path+'\n' for path, data in mapped.items())
    return ''.join(read), ''.join(xorg), manifest


def seals(pairs):
    # Include the ordered list length. A missing file invalidates the digest.
    expected = digest(''.join(sha+'\n' for sha, path in pairs))
    return ('[ "$($B sha256sum ' + ' '.join(path for sha, path in pairs) +
            '|$B cut -c1-64|$B sha256sum)" = "' + expected + '  -" ];')


def payloads(original, read, xorg, manifest):
    read_recipe = (
        GUARD.replace('135s', '31s').replace('136s', '32s').replace('144s', '110s') +
        r';60,66s@readlink "@readlink -f "@;60,66s@\*/vi@/sys/bus/virtio/drivers/vi@'
        ';93s@)" =@)/virtio1" =@;93s@$@;' + TOPOLOGY + '@')
    setup_recipe = (GUARD + r';10,37s@/p1/diag-g02/\([rxS]\)@/run/g04/\1@g;'
                    '82s@)@)/virtio1@;82s@$@;' + CARD.replace('&', r'\&') + '@')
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
             "$B chmod 400 $X;printf 'G04_XORG_%s\\n' SEALED)\n")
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
    out = {'readiness': readiness, 'xsetup': setup,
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
