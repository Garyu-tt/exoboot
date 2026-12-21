#!/usr/bin/env python3
"""Verify historical arithmetic offline. No live inputs, admission or launch."""
import argparse
import hashlib
import json
from pathlib import Path
import re


KIB, MIB, PAGE = 1024, 1048576, 4096
KERNEL, INITRD, ELF, BASE = 15128968, 38792704, 66692624, 682305938
G06 = 'docs/evidence/p1-g06-native14-physical-20261220/'
S35 = 'tools/p1/launch_stock_compressed_s35.sh'
OLD_GATE = 'tools/p1/native-memory-admission.awk'
POLICY_MIB = dict(guest=1280, backend=8, host=128, capture=8, evidence=16,
                  mapping_margin=16, new_cow=128, startup=280, steady=24,
                  gpu_shadows=256, transfer=32)


def require(ok):
    if not ok:
        raise ValueError('inconsistent input or policy')


def pages_kib(n):
    require(type(n) is int and n >= 0)
    return ((n + PAGE - 1) // PAGE) * 4


def ordinary_kib(memfree, cmafree, swap):
    require(all(type(n) is int and n >= 0 for n in (memfree, cmafree, swap)))
    require(cmafree <= memfree and swap == 0)
    return memfree - cmafree


def margins(free_kib, *additional_bytes):
    """New file extents only. Full COW and transfer budget are already reserved."""
    require(type(free_kib) is int and free_kib >= 0)
    p = POLICY_MIB
    fixed = sum(p[k] for k in ('guest', 'backend', 'host', 'capture', 'evidence',
                               'mapping_margin', 'new_cow'))
    post = (fixed + max(p['startup'], p['steady'] + p['gpu_shadows'])) * 1024
    pre = post + p['transfer'] * 1024
    additional = sum(map(pages_kib, additional_bytes))
    return dict(prestage_required_kib=pre + additional, poststage_required_kib=post + additional,
                prestage_margin_kib=free_kib - pre - additional,
                poststage_margin_kib=free_kib - post - additional)


def compare_saved(phase, memfree, cmafree, swap, *, base_blocks, transfer_files=()):
    """Scalar KiB inputs only. The caller must independently verify RAM identities."""
    require(phase in ('prestage', 'poststage'))
    require(type(base_blocks) is int and base_blocks * 512 == pages_kib(BASE)*KIB)
    require(type(transfer_files) in (tuple, list))
    require((phase == 'prestage') == bool(transfer_files))
    if transfer_files:
        require(all(type(n) is int and n > 0 for n in transfer_files))
        require(sum(map(pages_kib, transfer_files)) + 4096 <= POLICY_MIB['transfer']*1024)
    free = ordinary_kib(memfree, cmafree, swap)
    require(memfree <= 4*1024*1024 and all(n % 4 == 0 for n in (memfree, cmafree)))
    delta = margins(free)[phase+'_margin_kib']
    return dict(general_free_kib=free, margin_kib=delta, capacity_only=delta >= 0,
                launch_authorized=False)


def cow_geometry():
    chunks = (3 * 1024 * MIB) // 65536
    snapshot = pages_kib(64 + 4 * chunks) * KIB
    offset = pages_kib(192 + 2 * snapshot) * KIB
    cap = POLICY_MIB['new_cow'] * MIB
    slots = (cap - offset) // 65536
    return dict(base_page_bytes=pages_kib(BASE) * KIB, chunks=chunks, cow_cap=cap,
                map_wire=snapshot, data_offset=offset, slots=slots,
                cow_file_bytes=offset + slots * 65536,
                header_and_first_snapshot_pages=pages_kib(192 + snapshot) * KIB)


def checked(root, path, digest):
    raw = (root / path).read_bytes()
    if hashlib.sha256(raw).hexdigest() != digest:
        raise ValueError('review changed evidence ' + path)
    return raw.decode('utf-8')


def history(root):
    d = root / 'docs/evidence'
    # Published summaries only. No raw capture, log, observation or private input.
    route = json.loads(checked(d, 'p1-stock-plasma-route-20261220/audit.json',
        '18f74d4e7546079493e66fd3c99c05a9e8b3c80e1205e1300c814c5a38320b58'))
    old = json.loads(checked(d, 'p1-stock-plasma-memory-20261220/comparison.json',
        '11aeb0d5201fd528ac14e070c9102b431ecefb44acbaaf494d8f54c29f475163'))
    seals = checked(d, 'p1-s35-systemd-first-pixel-pivot-20261219/final-inputs.sha256',
        '7ebe93ef50000da89756fcd7be1fdf30312df0d7830d36686e15e5d88cb71218')
    s35 = checked(root, S35, '811043cfe91449e8c4eea65c2b2be1dcc3d86b822282222a033946882be19583')
    gate = checked(root, OLD_GATE, 'c297e59ab24a1f58d439f27837ccaf947a7b6828dd6d698185d22d4d2dd1a449')
    g06 = checked(root, G06+'launch_stock_gpu_g06.sh',
        '51e85ac407e3d12e1731f211b71b961b9683b9e5f2fa1328277a5dc714f32cb9')
    start = checked(root, G06+'G06-START-0450.md',
        '4c964ca23af956c0c97126a88db6cf8696ebecaa927550f73ea1c5eddc7cd47f')
    driver = checked(root, G06+'G06-DRIVER-0542.md',
        '62a3b70eda0387de10e92ca01b67a03b170843981bdda78469b97b067823e238')
    require('unsupported_profile16_guest_mib' in gate and 'required=1736*1024' in g06)
    for label, digest, path in (('KERNEL', 'fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be',
                                 'p1-a6a743/s30/vmlinuz-6.8.0-151-generic'),
                                ('INITRD', route['initrd']['expanded_sha256'], 'p1-stock-amd64v1-s32-01/initrd.img'),
                                ('BASE', route['compressed_base_recorded_sha256'], 'p1-proshka-s31-01/base/ubuntu-desktop.skrz')):
        require(f'{digest}  /run/p0/{path}' in seals.splitlines() and f'{label}_SHA={digest}' in s35)
        if label != 'INITRD':
            require(digest in g06)
    require(route['initrd']['expanded_bytes'] == INITRD and 'sealed "$I" 9015808' in g06)
    require('19:37783:1332632:1' in s35 and 1332632 * 512 == pages_kib(BASE) * KIB)
    require(all(old['disk'][k] == v for k, v in cow_geometry().items()))
    require(route['cow_archive_bytes'] == cow_geometry()['cow_file_bytes'])
    require(old['startup']['input_copy_bytes'] == KERNEL + INITRD + ELF)
    require(280*MIB == (24+128)*MIB + KERNEL + INITRD + ELF + old['startup']['retained_margin'])

    h = route['s35_admission']
    require(h['guest_bytes'] == 1536*MIB and h['cow_full_cap_including_metadata_bytes'] == 128*MIB)
    readings = {'S35_final': (1536+128+8+128+8+280)*1024 + h['remaining_unreserved_bytes']//KIB}
    plan = checked(d, 'p1-stock-gpu-g01-20261219/FIRST-PIXEL-PLAN.md',
        '7a984bb7a6b22428b3b1b21135491582a87cec034755b1df1f0f328151f337d0')
    require('1968MiB' in plan and '156127232 bytes' in plan)
    readings['S35_end_before_G01'] = 1968*1024 + 156127232//KIB
    for label, path, phrase, sha in (
        ('G02_final', 'p1-g02-original-xorg-20261219/HANDOFF.md', 'Final general memory 2051088 KiB',
         '7c66e40ddb375e52a51093e775edefd562e2f0368a7a17cf4f5a64be69f29605'),
        ('G03_final', 'p1-g03-native11-physical-20261219/HANDOFF.md', 'general_free_KiB 2045792',
         '1b38f8ae06ae7f72685f4e4b3ca6ad9a663fa04c2105c04f58b9cc2cab02eabc'),
        ('G04_final', 'p1-g04-native12-physical-20261220/G04-START-0108.md', 'and 2033096 KiB',
         '199f7966d6980c7477e519d0261a5a6fa88abc42f4afdf20722421cdb1b4df90'),
        ('G04_after_exit', 'p1-g04-native12-physical-20261220/G04-CLOSED-0345.md', '2027988 KiB',
         'c5bb6e95c8cb05723b2c1b96366ecc6796dd11464d54d642aa7fc18ec1932149'),
        ('G05_refused', 'p1-g05-native13-physical-20261220/G05-ADMISSION.md', 'saved final admission | 2,023,256',
         '9672866f7ec84508101939bcb57cde7f7a1f06cd831adbc063d0c2e42b6fc014')):
        require(phrase in checked(d, path, sha))
        readings[label] = int(re.search(r'[0-9]{7}', phrase.replace(',', ''))[0])
    require('| Final | 2,022,556 | 1,777,664 | 244,892 |' in start)
    readings['G06_final'] = 2022556
    require('54,512-byte guest log' in driver and '1,245,391-byte runner log' in driver)
    require('Sender, 10,747 bytes' in start and 'Capture request, 9,368 bytes' in start
            and 'Restricted export, 7,890 bytes' in start)
    return readings, old


def report(root):
    readings, old = history(root)
    free = readings['G06_final']
    post = margins(free)['poststage_required_kib']
    require(post == 1777664 + 128*1024)
    require(post == old['unchanged_gate_with_new_cow']['required_kib'] - (1536-1280-16)*1024)
    portions = [54512, 1245391, 10747, 9368, 7890]
    graphics = old['graphics']
    return dict(scope='historical sensitivity only', launch_authorized=False,
                physical_bound_proved=False, post_G06_free_kib=None,
                historical_general_free_kib=readings,
                net_decline_since_S35_final_kib=readings['S35_final']-free,
                credit_old_artifacts_or_cache_or_cma_kib=0, policy_mib=POLICY_MIB,
                cow_geometry=cow_geometry(), G06_selected_page_rounded_kib=sum(map(pages_kib, portions)),
                scenarios=dict(historical_before_G06_execution=margins(free),
                    selected_G06_files_only=margins(free, *portions),
                    assumed_G06_24MiB=margins(free, 24*MIB),
                    assumed_G06_24MiB_plus_initrd_copy=margins(free, 24*MIB, INITRD),
                    assumed_G06_24MiB_plus_both_boot_copies=margins(free, 24*MIB, INITRD, KERNEL),
                    additional_compressed_base=margins(free, BASE),
                    additional_full_sg_and_command=margins(free, graphics['default_entry_arrays_payload'],
                                                           graphics['command_page_span'])))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exoboot', type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(report(args.exoboot), indent=2))
    except (ValueError, KeyError, OSError) as exc:
        parser.error(str(exc))
