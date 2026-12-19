#!/usr/bin/env python3
"""Offline G03 RAM dispatcher builder. No I/O to the guest or host queue."""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import shlex

CPIO = '4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3'
TAIL = '105fe552d555063027dd82063873a109d88ccf93fbe95f678d50fbd2e4747937'
ORIGINAL = 'a629e30b43e5956a70063c0ea9f8b7c9ae8ddbf281f1ec9aad47b6703f2c7916'
MANIFEST = '0f6f6e4db26428f891710776af1510793ac56a3333dbe4e4f4c8fb7a5b965ecb'
N = '07bb8ffa632a4356a37262f90aea9920'
O = '/p1/diag-g02'
D = '/run/p1-g02-original-xorg-01'
T = D + '/dispatch-01'
MMIO = '/sys/devices/virtio-mmio-cmdline/virtio-mmio.1'
FAST = Path(__file__).with_name('guard.sed').read_bytes().decode('ascii').removesuffix('\n')
REFUSED = 'result=refused\nreason=card_device\n'
SUCCESS = (f'result=complete\nnonce={N}\nxorg_help_status=0\nserver_started=false\n'
           'frame_claimed=false\noriginal_root_writable=false\n')
GUARD = (
    'gpu=$mmio/virtio1; [ "$card:$mmio" = /dev/dri/card0:' + MMIO + ' ] && '
    '[ "$("$B" readlink -f /sys/bus/virtio/devices/virtio1)" = "$gpu" ] && '
    '"$B" grep -Fxq "gpu=$gpu" "$D/devices.txt" || fail card_transport')
HEADER = ('(set -euC;umask 077;B=/bin/busybox;D=' + D + ';O=' + O + ';S=$D/dispatch-01;T=$S;'
          'p(){ [ -d $1 ];[ "$($B stat -c %u:%a $1):$($B readlink -f $1)" = 0:700:$1 ];};'
          'p $D;')


def digest(data):
    return hashlib.sha256(data.encode() if isinstance(data, str) else data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def original_files(image):
    if len(image) == 9015808:
        require(digest(image) == CPIO, 'initramfs digest')
        image = image[-30208:]
    require(len(image) == 30208 and digest(image) == TAIL, 'diagnostic CPIO digest')
    result = {}
    i = 0
    while True:
        require(image[i:i+6] == b'070701', 'newc header')
        length = int(image[i+54:i+62], 16)
        n = int(image[i+94:i+102], 16)
        name = '/' + image[i+110:i+109+n].decode('ascii')
        if name == '/TRAILER!!!':
            break
        offset = (i + 110 + n + 3) & ~3
        result[name] = image[offset:offset+length].decode('ascii')
        i = (offset + length + 3) & ~3
    require(digest(result[O+'/xorg.sh']) == ORIGINAL, 'original xorg.sh digest')
    require(digest(result[O+'/SHA256SUMS']) == MANIFEST, 'original manifest digest')
    return result


def revise(source, sums):
    # Independent byte reference and a compact sed recipe for the guest.
    lines = source.splitlines(keepends=True)
    require(len(lines) == 250, 'unexpected script length')
    for n in (10, 11, 35, 37):
        lines[n-1] = lines[n-1].replace(O + '/xorg.sh', T + '/xorg.sh').replace(
            O + '/SHA256SUMS', T + '/SHA256SUMS')
    for n in (60, 61, 78, 79):
        lines[n-1] = lines[n-1].replace('.txt', '.resume.txt')
    lines[81] = lines[81].replace('gpu=', 'mmio=').rstrip('\n') + '; ' + GUARD + '\n'
    script = ''.join(lines)
    old = f'{ORIGINAL}  {O}/xorg.sh'
    new = f'{digest(script)}  {T}/xorg.sh'
    require(sums.count(old) == 1, 'original manifest layout')
    return script, sums.replace(old, new)


def check(pairs):
    # Pin the ordered SHA list, including its length. Missing input shortens
    # the list and changes the seal even if the last pipeline command works.
    combined = digest(''.join(h + '\n' for h, f in pairs))
    return ('h=$($B sha256sum ' + ' '.join(f for h, f in pairs) +
            '|$B cut -c1-64|$B sha256sum);[ "$h" = "' + combined + '  -" ];')


def fast_guard(script):
    lines = script.splitlines(keepends=True)
    lines[134] = 'N="\n";L=$($B --list)||L=;' + lines[134]
    lines[135] = ('case $N$L$N in *$N$applet$N*)continue;;esac; fail "missing_applet_$applet"\n')
    lines[143] = ('c=;IFS= read -r -d "" c 2>/dev/null <"$process/comm"||[ "$c" ]||continue;'
                  'comm=${c%"${c##*[!$N]}"}\n')
    result = ''.join(lines)
    require(digest(result) == '2c3dd19a1ca360d004c1da4d04af185887a66942fc529de617e40acbbdf718d7',
            'guarded dispatch seal')
    return result


def payloads(intermediate, script, sums):
    sh = digest(script)
    sm = digest(sums)
    recipe = (
        rf'10,37s@{O}/(xorg[.]sh|SHA256SUMS)@{T}/\1@;'
        '60,79s@(result|devices)[.]txt@\\1.resume.txt@;'
        '82s@gpu=@mmio=@;82s@$@; ' + GUARD.replace('&', r'\&') + '@')
    # Every command is a separate, non-interactive subshell body entered at
    # a freshly verified prompt. Keep it a standalone line for set -e.
    command = shlex.quote(recipe).replace(T, "'\"$S\"'")
    prepare = (HEADER + '$B mkdir -m700 $T;p $T;$B sed -E ' + command +
               " $O/xorg.sh >$T/t;" +
               check([(ORIGINAL, '$O/xorg.sh'), (digest(intermediate), '$T/t')]) +
               "$B chmod 400 $T/t;" +
               "printf 'G03_XORG_%s\\n' PREPARED)\n")
    seal = (HEADER + 'p $T;[ -f $T/t ];[ ! -L $T/t ];X=$T/xorg.sh;M=$T/SHA256SUMS;'
            '$B sed ' + shlex.quote(FAST) + ' $T/t >$X;h=$($B sha256sum $X);' +
            '$B sed "2s@.*@${h%% *}  $S/xorg.sh@" $O/SHA256SUMS >$M;' +
            check([(MANIFEST, '$O/SHA256SUMS'), (digest(intermediate), '$T/t'), (sh, '$X'), (sm, '$M')]) +
            '$B sh -n $X;$B chmod 400 $X $M;'
            "printf 'G03_XORG_%s\\n' SEALED)\n")
    invoke = (HEADER + 'p $T;for f in $T/xorg.sh $T/SHA256SUMS;do [ -f $f ];[ ! -L $f ];'
              '[ "$($B stat -c %u:%a:%h $f)" = 0:400:1 ];done;' +
              check([(MANIFEST, '$O/SHA256SUMS'),
              (sm, '$T/SHA256SUMS'), (sh, '$T/xorg.sh'), (digest(REFUSED), '$D/result.txt'),
              (digest(SUCCESS), '$D/result.resume.txt')]) +
              '$B sha256sum -c $O/SHA256SUMS;$B sha256sum -c $T/SHA256SUMS;'
              '$B sh $T/xorg.sh ')
    out = {'xprep': prepare, 'xseal': seal, 'xorg-start': invoke + f'start {N})\n',
           'clients': invoke + f'clients {N})\n'}
    for phase, raw in out.items():
        require(len(raw.encode('ascii')) <= 800, f'{phase} exceeds 800 bytes ({len(raw)})')
        require(raw.count('\n') == 1 and raw.endswith('\n') and raw[:-1].isprintable(),
                'payload framing')
    return out


def build(image):
    originals = original_files(image)
    src, manifest = originals[O+'/xorg.sh'], originals[O+'/SHA256SUMS']
    intermediate, mid_sums = revise(src, manifest)
    script = fast_guard(intermediate)
    sums = mid_sums.replace(digest(intermediate), digest(script))
    files = {'xorg.sh': script, 'SHA256SUMS': sums,
             'source.diff': ''.join(difflib.unified_diff(src.splitlines(True),
                 script.splitlines(True), O+'/xorg.sh', T+'/xorg.sh'))}
    for phase, raw in payloads(intermediate, script, sums).items():
        files[phase+'.txt'] = raw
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
