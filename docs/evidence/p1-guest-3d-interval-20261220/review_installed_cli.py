#!/usr/bin/env python3
"""Check the S35 argv adaptation against the pinned Skrillex CLI only, locally."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import check_submits as c
import test_installed as t

HERE = Path(__file__).resolve().parent
FLAGS = ('SKR_REPLAY_GPU_VIRGL SKR_REPLAY_HOST_OUTPUT SKR_REPLAY_INPUT_EVDEV SKR_REPLAY_NET_USER '
         'SKR_REPLAY_KERNEL_ZSTD SKR_X64_SYSTEM_CANONICAL_PAIR SKR_REPLAY_INSTALLED1280 '
         'SKR_DIAGNOSTIC_PROBE_AMD64_V1 SKR_DIAGNOSTIC_FIXED_CACHE SKR_DIAGNOSTIC_GPU_SUBMITS').split()
LAUNCH = '811043cfe91449e8c4eea65c2b2be1dcc3d86b822282222a033946882be19583'
SOURCE = '583dd05edcc57d7d305783a909101acdc1c196ce76474ea54cc0db47a2bd940c'
S35_ARGV = 'dad9eb0a24ff23821751570bf0c808560ff20364620b21c7cf7eea54bffcdc3b'


def compare_s35(exo):
    ev = exo / 'docs/evidence'
    launch = c.read(exo / 'tools/p1/launch_stock_compressed_s35.sh', 65536, LAUNCH)
    checkpoint = c.parse(c.read(ev / 'p1-native09-physical-s35-20261219/checkpoint.json', 1 << 20,
                          'e2dbb90e288d3299552248750807393d02ed7750b02d7379d9f584e74257c3d9'))
    seals = c.read(ev / 'p1-s35-systemd-first-pixel-pivot-20261219/final-inputs.sha256', 8192,
                   '7ebe93ef50000da89756fcd7be1fdf30312df0d7830d36686e15e5d88cb71218')
    head, sep, command = checkpoint['actual_runner_cmdline_display'].partition(' --cmdline=')
    words = head.split() + ['--cmdline='+command]
    c.need(sep and command == c.COMMAND == t.S35 and ("--cmdline='"+command+"'").encode() in launch,
           'S35 kernel command')
    c.need(len(words) == 31 and len(t.encode(words)) == 994 and c.sha(t.encode(words)) == S35_ARGV,
           'S35 display reconstruction')
    for key, path in (('kernel', t.KERNEL), ('initrd', t.INITRD), ('base', t.BASE)):
        digest = c.STOCK[key][1]
        c.need((digest+'  '+path).encode() in seals.splitlines() and digest.encode() in launch, 'source seal')
    new = t.args('extended')
    changed = [i for i in range(len(words)) if words[i] != new[i]]
    c.need(len(words) == len(new) and changed == [3, 4, 7, 13, 22] and
           (words[7], words[13]) == ('1536', '--profile16'), 'unexpected difference from S35')
    c.need([i for i, pair in enumerate(zip(new, t.args())) if pair[0] != pair[1]] == [8, 10, 11, 12],
           'graphics budget adaptation')
    # A previous original kernel record supplies the load fields, not the
    # installed layout, guest session, launch identity or new submit data.
    s31 = c.read(ev / 'p1-stock-compressed-s31-20261218/final-01/snapshot/sample-31/runner.log',
                 8 << 20, 'd7c33c156abbdead8f32d436e4faf8f097f99b30486a37c618580c3ffe482ba2')
    rows = s31.decode('ascii').splitlines()
    c.need(tuple(x for x in rows if x.startswith('native-kernel-zstd ')) ==
           c.INSTALLED_KERNEL[:3] + c.INSTALLED_KERNEL[4:], 'original kernel layout fields')
    disk = [x for x in rows if x.startswith('virtio-blk ')]
    projected = disk[1].replace('overlay-file-bytes=268382208 overlay-cap=268435456',
                                'overlay-file-bytes=134164480 overlay-cap=134217728')
    c.need((disk[0], projected) == c.INSTALLED_DISK and t.NET in rows, 'S31 overlay projection or network')


def cli_source(sk):
    linux = sk / 'tools/linux'
    src = c.read(linux/'replay.c', 1 << 20, SOURCE).decode()
    c.read(linux/'replay_budget.h', 65536, '12e4681138a2358d00289f6e7899b58634bfcbe5018700853db1a3fdb48cc56a')
    c.read(linux/'replay_compressed_disk.c', 1 << 20, 'e28534ed107f3f9a451fcb6ac390b902b26ddfda4046c3e294cd1fbf536eb5ae')
    c.read(linux/'replay_installed1280.c', 1 << 20, '015c1fd948664780e21e1266d9744f0acd2c1ab059d36fec74dda30af31d479d')
    layout = c.read(sk/'docs/evidence/p1-installed1280-20261220/verify_layout.py', 1 << 20,
                    'a70b7b835a938c55982f9793a2f7b41be17af04abd4a4b286af6c2db7273df23')
    for name in ('kernel', 'initrd'):
        c.need(c.STOCK[name][1].encode() in layout, 'layout source SHA')
    c.need(b'initrd=38792704 initrd-at=4df01000' in layout, 'reference layout')
    # Keep the header declarations, number(), original CLI, and pure command
    # concatenation. Omit every input read and all backend and guest operations.
    text = (src[:src.index('static int distinct_input(')] +
            src[src.index('static int number('):src.index('static void put64(')] +
            src[src.index('int main(int argc,'):src.index('    size_t kernel_size = 0, initrd_size = 0;')] +
            src[src.index('    char cmdline[PAGE];'):src.index('    const uint32_t command_max =')])
    c.need('read_input(' not in text and 'replay_execute(' not in text, 'not a parser-only fixture')
    return text + r'''
    if (!installed1280 || profile16 || !paired_boot || mib != 1280 || !native_kernel ||
        !rtc_host || !serial_input || !runtime_stats || !rng_seed_host || !code_fingerprint ||
        !disk_zstd || !writable || !cow_path || cow_limit != 128u * MIB || !net_user ||
        input_count != 2 || !custom || !output_options || strcmp(output_options,"720x1280:90") ||
        gpu_api != 1 || gpu_software_test || gpu_device || !progress_interval ||
        length < 0 || (size_t)length >= sizeof cmdline) return 7;
    printf("%d %d %d\n", argc, maximum_argc, length);
    return 0;
}
'''


def verify(exo, sk, scratch):
    compare_s35(exo)
    cli = cli_source(sk)
    records = []
    with tempfile.TemporaryDirectory(dir=scratch) as root:
        exe = Path(root).resolve()/'parser'
        cmd = ['cc', '-std=c11', '-x', 'c', '-I'+str(sk/'include'), '-I'+str(sk/'tools/linux'),
               *['-D'+flag for flag in FLAGS], '-o', str(exe), '-']
        subprocess.run(cmd, input=cli.encode(), check=True, env=dict(os.environ, TMPDIR=str(exe.parent)))

        def run(words):
            # The loader front end occupies indices 0 to 3. No loader, devices
            # or images are accessed by the command-line fragment.
            return subprocess.run([exe, *words[5:]], capture_output=True, timeout=5)

        for budget in ('extended', 'graphics'):
            for command in (t.S35, t.VT):
                words = t.args(budget, command)
                c.arguments(t.encode(words))
                result = run(words)
                c.need(result.returncode == 0 and result.stderr.splitlines() ==
                       t.header(budget).splitlines()[:2], 'parser and expected budget rows')
                argc, limit, length = map(int, result.stdout.split())
                c.need(argc == len(words)-4 == 27 and limit == 31, 'CLI argument limits')
                records.append(dict(budget=budget, optional_vt_modules=command == t.VT,
                                    argc=argc, maximum_argc=limit, assembled_command_bytes=length))
        raw = t.encode(t.args())
        bad = [
            (b'--installed1280\0', b''), (b'--installed1280', b'--installed1280\0--profile16'),
            (b'--installed1280', b'--installed1280\0--installed1280'),
            (b'1280\0', b'1536\0'), (b'1280\0', b'01280\0'), (t.INITRD.encode(), b'-'),
            (b'--disk-cow-limit-mib=128\0', b''), (b'--disk-zstd=', b'--disk-rw='),
            (b'--gpu-virgl=gl\0', b''), (b'--graphics-boot-budget', b'--graphics-boot-budget\0--extended-boot-budget'),
            (b'--max-calls=1650000', b'--max-calls=1650001'),
            (b'--input-evdev\0/dev/input/event6', b'--input-evdev\0/dev/input/event3'),
        ]
        for old, new in bad:
            c.need(old in raw, 'absent negative input')
            words = raw.replace(old, new, 1)[:-1].decode().split('\0')
            c.need(run(words).returncode == 2, 'expected original CLI refusal')
    return dict(parser_only=True, source_sha256=SOURCE, original_s35_argv_sha256=S35_ARGV,
                accepted=records, expected_cli_refusals=len(bad), guest_executed=False,
                input_files_opened_by_cli=False, physical_evidence=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exoboot', type=Path, default=HERE.parents[2])
    parser.add_argument('--skrillex', type=Path, default=HERE.parents[3]/'skrillex')
    parser.add_argument('--scratch', type=Path, default=None)
    args = parser.parse_args()
    print(json.dumps(verify(args.exoboot.resolve(), args.skrillex.resolve(), args.scratch),
                     indent=2, sort_keys=True))
