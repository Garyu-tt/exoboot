#!/usr/bin/env python3
"""Compare original and virtual options using only the pinned Skrillex argument parser."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
EV = HERE.parents[1]
SK = Path(os.getenv('SKRILLEX_ROOT', EV.parents[2]/'skrillex')).resolve()
CLI = EV/'p1-guest-3d-interval-20261220'
BASE = EV/'p1-stock-installed1280-candidate-20261220'
PINS = {
    '720x1280:90': (1040, 'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814'),
    '720x1280:0:wide': (1044, '95344f261eb5c32b875e54d88706c6f268d64132a94fcc4ad58956b252cfc0f1'),
    '720x1280:0:wide-y': (1046, '5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f')
}


def need(result, name):
    if not result:
        raise ValueError(name)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def inspect():
    for path, digest in [
        (CLI/'review_installed_cli.py','80b2435868eaa0b13ae3c7e1d5f5bd7ed622fab4582e758424c191ff72c72159'),
        (CLI/'test_installed.py','02db05e56ce9f961af916e7e1d91a017363b9076a094b68023992cfde09952eb'),
        (CLI/'check_submits.py','7664bc65bda28a8fc617671c4d5099a693244365d1c130f81cf3f3f72525304e'),
        (BASE/'candidate.py','df692708cbc41ec2b08cc27ee2b58b304317ccdcd3450e8584b8c3c564d16844')]:
        need(not path.is_symlink() and sha(path.read_bytes())==digest, path.name)
    sys.path[:0] = [str(CLI), str(BASE)]
    import candidate
    import review_installed_cli as original
    baseline = candidate.profile()
    need(len(baseline)==30 and baseline[24]=='--gpu-output=720x1280:90', 'reference')
    fragment, key, checks = original.cli_source(SK).rpartition('    if (!installed1280 || profile16')
    need(sha(fragment.encode())=='4bd3e268092157fef5cf1cac9a3c255e03ffd4a40febabd9064c0a60054cc5b3',
         'unchanged parser')
    # Only the trailing test expectations change. Emit the assembled command
    # bytes and printer arguments to the parent for a byte-for-byte comparison.
    checks = key+checks
    for old, new in [
        ('!net_user ||', 'net_user ||'),
        ('strcmp(output_options,"720x1280:90")', '!*output_options'),
        (r'printf("%d %d %d\n", argc, maximum_argc, length);',
         r'printf("%d %d %d %s\n%s", argc, maximum_argc, length, output_options, cmdline);')]:
        need(checks.count(old)==1, 'fixture suffix')
        checks = checks.replace(old, new)
    sample = None
    with tempfile.TemporaryDirectory() as root:
        exe = Path(root)/'parser'
        for cc, emulate in [('gcc', []), ('clang', []),
                            ('aarch64-linux-gnu-gcc', ['qemu-aarch64', '-cpu', 'cortex-a57'])]:
            cmd = [cc, '-std=c11', '-x', 'c', '-I'+str(SK/'include'), '-I'+str(SK/'tools/linux'),
                   *['-D'+flag for flag in original.FLAGS], '-o', str(exe), '-']
            if emulate:
                cmd.insert(1, '-static')
            subprocess.run(cmd, input=(fragment+checks).encode(), check=True,
                           cwd=root, env=dict(os.environ, TMPDIR=root))

            def run(words):
                return subprocess.run([*emulate, exe, *words[5:]], capture_output=True,
                                      cwd=root, timeout=8)

            for text, pin in PINS.items():
                words = baseline[:]
                words[24] = '--gpu-output='+text
                data = original.t.encode(words)
                need((len(data), sha(data))==pin, 'argument seal')
                result = run(words)
                need(result.returncode==0 and
                     result.stderr.splitlines()==original.t.header().splitlines()[:2], 'budget')
                header, sep, command = result.stdout.partition(b'\n')
                need(sep and header==f'26 31 {len(command)} {text}'.encode(), 'mode and argc')
                need(command.endswith(b' '+original.t.VT.encode()) and
                     b'@0xf0002000:7' not in command, 'stock command and no network')
                if sample is None:
                    sample = command
                need(command==sample, 'guest command changed')
                bad = [
                    (b'--installed1280\0',b''), (b'--installed1280',b'--installed1280\0--profile16'),
                    (b'--installed1280',b'--installed1280\0--installed1280'),
                    (b'1280\0',b'1536\0'), (b'1280\0',b'01280\0'), (words[6].encode(),b'-'),
                    (b'--disk-cow-limit-mib=128\0',b''), (b'--disk-zstd=',b'--disk-rw='),
                    (b'--gpu-virgl=gl\0',b''), (b'--graphics-boot-budget',b'--graphics-boot-budget\0--extended-boot-budget'),
                    (b'--max-calls=1650000',b'--max-calls=1650001'),
                    (b'--input-evdev\0/dev/input/event6',b'--input-evdev\0/dev/input/event3'),
                    (words[24].encode(),words[24].encode()+b'\0--gpu-output=720x1280:90'),
                    (words[24].encode(),b'--gpu-output=')]
                for old, new in bad:
                    need(old in data, 'negative input')
                    args = data.replace(old,new,1)[:-1].decode().split('\0')
                    need(run(args).returncode==2, 'CLI refusal '+str(old[:20]))
            print(cc, 'profiles=3 argc=26 limit=31 rejected='+str(len(bad)*len(PINS)),
                  'assembled_bytes='+str(len(sample)), 'sha256='+sha(sample), flush=True)


if __name__ == '__main__':
    inspect()
