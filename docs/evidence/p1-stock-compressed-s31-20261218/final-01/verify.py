#!/usr/bin/env python3
"""Read-only validation of the final physical S31 export. Never executes receipts."""
import csv
import gzip
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import tarfile

BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
COMMIT = 'f393c2468a791dbaf3c8d740eebcc2539623e246'
TREE = 'a3a37993b2203f63f440b75341591e6fed73adf5'
ARCHIVE_SHA = '7ca30673f3d60e1773d30c61cc84b40814c7fd41c238520ab25f54e083e047c7'
UART_SHA = 'ae4dae743e3eb4931537b40850532d5158edf2e5b24a87f4f5ef44a882b8bc20'
COW_SHA = 'e0ff972dfd638fd0085bfb92a4f8dc8230a3a8a3643cab2f3aa49e5206361a71'
COW_BYTES = 268382208
COW_GZ_SHA = '904156cf7481ec5cb3fab0413ba732468a3228305459355c9c33c846bbb5fe9d'
INPUTS = {
    '/run/p0/p1-proshka-s31-01/runtime/bin/linux_direct16': '1c4a1519a73cda93bf999d1f8debde4b51918b46579f44e81492257423a1a3f9',
    '/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1': 'de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b',
    '/run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic': 'fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be',
    '/run/p0/p1-proshka-s31-01/initrd.img': '6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863',
    '/run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz': '91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f',
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_json(path):
    return json.loads(path.read_bytes())


def relative(name):
    path = PurePosixPath(name)
    require(not path.is_absolute() and '..' not in path.parts and str(path) == name,
            'unsafe or noncanonical archive path: ' + name)
    return name


def seal_file(path, record):
    require(path.is_file() and not path.is_symlink(), 'missing regular file: ' + str(path))
    data = path.read_bytes()
    require(len(data) == record['bytes'] and sha(data) == record['sha256'],
            'size/hash mismatch: ' + str(path))


def checksums(text):
    result = {}
    for line in text.splitlines():
        digest, name = line.split('  ', 1)
        require(re.fullmatch('[0-9a-f]{64}', digest) is not None, 'invalid SHA256')
        require(name not in result, 'duplicate checksum path')
        result[name] = digest
    return result


def process_stat(path):
    text = path.read_text().strip()
    return int(text.split(' ', 1)[0]), int(text.rsplit(') ', 1)[1].split()[19])


def verify_manifest(root):
    manifest = read_json(root / 'manifest.json')
    paths = [p for p in root.rglob('*') if '__pycache__' not in p.parts]
    require(all(not p.is_symlink() and (p.is_file() or p.is_dir()) for p in paths),
            'materialized symlink or special file in final evidence')
    files = {p.relative_to(root).as_posix() for p in paths
             if p.is_file() and p != root / 'manifest.json'}
    require(files == set(manifest['artifacts']), 'final artifact inventory mismatch')
    for name, record in manifest['artifacts'].items():
        seal_file(root / relative(name), record)
    return len(files)


def inspect_overlay(root, final_prefix):
    overlay = root / 'overlay-01'
    receiver = read_json(overlay / 'receiver/received.json')
    require(receiver['result'] == 'EXACT_OVERLAY_EXPORTED'
            and receiver['original_device_overlay_preserved'] is True, 'overlay receiver incomplete')
    require(receiver['compressed_bytes'] == 260729 and receiver['compressed_sha256'] == COW_GZ_SHA
            and receiver['logical_bytes'] == COW_BYTES and receiver['logical_sha256'] == COW_SHA,
            'overlay receiver identity')
    seal_file(overlay / 'receiver/root.cow.gz', {'bytes': 260729, 'sha256': COW_GZ_SHA})
    seal_file(overlay / 'overlay-evidence.tgz', {
        'bytes': 26809, 'sha256': 'ad0d698b439dff01bd872d68d955d74490c38116d63332f62dcfd937b43255c5'})
    exporter = read_json(overlay / 'artifact-hashes.json')
    names = {row['path'] for row in exporter['files']}
    require(len(names) == len(exporter['files']) == 7, 'overlay exporter inventory')
    for row in exporter['files']:
        seal_file(overlay / relative(row['path']), row)
    archive_paths = set()
    with tarfile.open(overlay / 'overlay-evidence.tgz', 'r:gz') as archive:
        for member in archive:
            name = relative(member.name)
            require(name not in archive_paths and member.isfile(), 'overlay archive member type/duplicate')
            archive_paths.add(name)
            require(archive.extractfile(member).read() == (overlay / name).read_bytes(),
                    'overlay archive bytes: ' + name)
    require(archive_paths == names | {'artifact-hashes.json'}, 'overlay archive inventory')
    receipts = sorted((overlay / 'serial11/commands').glob('*.sent.json'))
    require(len(receipts) == 2, 'overlay receipt count')
    for number, path in zip([45, 46], receipts):
        receipt = read_json(path)
        require(int(path.name[:4]) == number and receipt['outcome'] == 'sent-once', 'overlay send-once receipt')
        seal_file(path.with_name(path.name.replace('.sent.json', '.txt')), receipt)
    serial = (overlay / 'serial11/received-prefix-94715.bin').read_bytes()
    require(len(serial) == 94715 and serial.startswith(final_prefix), 'overlay serial continuity')
    appended_lines = serial[len(final_prefix):].decode('utf-8', errors='replace').splitlines()
    for marker in ['S31_COW_ARCHIVE_0045 raw=0',
                   '/run/p0/p1-proshka-s31-01/cow/tmpfs/root.cow: OK',
                   COW_GZ_SHA + '  /run/p0/p1-proshka-s31-01/final-export-01/root.cow.gz', '260729']:
        require(appended_lines.count(marker) == 1, 'overlay device export marker')
    command = (overlay / 'serial11/commands/0045-s31-final-cow-archive.txt').read_text()
    for guard in [BOOT, '[ ! -e /proc/14550 ]', '[ ! -e $H/root.cow.gz ]',
                  '$B sha256sum -c $D/final-observation-01/cow.sha256', '$B gzip -c $C >$H/root.cow.gz']:
        require(guard in command, 'overlay identity/preservation guard')
    digest = hashlib.sha256()
    total = 0
    with gzip.open(overlay / 'receiver/root.cow.gz', 'rb') as stream:
        while True:
            chunk = stream.read(1024 * 1024)
            if not chunk:
                break
            total += len(chunk)
            require(total <= COW_BYTES, 'overlay exceeds recorded logical size')
            digest.update(chunk)
    require(total == COW_BYTES and digest.hexdigest() == COW_SHA, 'decoded overlay identity')
    return {'cow_contents_exported': True, 'cow_compressed_bytes': 260729,
            'cow_compressed_sha256': COW_GZ_SHA, 'cow_decoded_sha256': digest.hexdigest(),
            'cow_decoded_bytes': total, 'overlay_transport_members': 8,
            'overlay_exporter_file_seals': 7, 'overlay_sent_once_receipts': 2,
            'overlay_receipt_numbers': [45, 46], 'overlay_serial_prefix_bytes': 94715,
            'original_device_overlay_preserved': True}


def inspect(root):
    snapshot = root / 'snapshot'
    sample = snapshot / 'sample-31'
    panic = snapshot / 'panic-observation-01'
    final = snapshot / 'final-observation-01'
    raw = root / 'raw'
    receiver = read_json(raw / 'receiver/received.json')
    require(receiver['result'] == 'EXACT_ARCHIVE_EXPORTED', 'receiver incomplete')
    require(receiver['bytes'] == 866786 and receiver['sha256'] == ARCHIVE_SHA, 'archive pin mismatch')
    seal_file(raw / 'receiver/snapshot.tgz', receiver)
    inventory_rows = read_json(root / 'archive-members.json')
    inventory = {row['path']: row for row in inventory_rows}
    require(len(inventory) == len(inventory_rows) == 66,
            'expected 66 unique nondirectory payload members')
    counts = {'regular': 0, 'fifo': 0, 'directory': 0}
    seen = set()
    directories = set()
    with tarfile.open(raw / 'receiver/snapshot.tgz', 'r:gz') as archive:
        for member in archive:
            name = relative(member.name)
            require(name not in seen, 'duplicate snapshot member: ' + name)
            seen.add(name)
            if member.isdir():
                counts['directory'] += 1
                directories.add(name)
                continue
            require(name in inventory, 'unrecorded snapshot payload')
            row = inventory[name]
            if member.isfifo():
                counts['fifo'] += 1
                require(name == 'sample-31/input' and row.get('type') == 'fifo'
                        and row.get('materialized') is False, 'unexpected special member')
                require(not (snapshot / name).exists(), 'FIFO must not be materialized')
            else:
                require(member.isfile(), 'unexpected archive link/device')
                counts['regular'] += 1
                seal_file(snapshot / name, row)
                data = archive.extractfile(member).read()
                require(member.size == row['bytes'] and sha(data) == row['sha256'],
                        'archive/materialized disagreement: ' + name)
    require(counts == {'regular': 65, 'fifo': 1, 'directory': 5}, 'snapshot member counts')
    require(directories == {'sample-31', 'sample-31/final-admission',
                            'sample-31/supervisor-once', 'panic-observation-01',
                            'final-observation-01'}, 'snapshot directory inventory')
    require(set(inventory) <= seen, 'missing archive payload')
    require({p.relative_to(snapshot).as_posix() for p in snapshot.rglob('*') if p.is_file()}
            == {name for name, row in inventory.items() if row.get('type') != 'fifo'},
            'materialized snapshot inventory differs from archive')
    files = checksums((final / 'files.sha256').read_text())
    require(len(files) == 57, 'expected 57 device file seals')
    for name, digest in files.items():
        require(sha((snapshot / relative(name)).read_bytes()) == digest, 'device checksum: ' + name)
    exporter = read_json(raw / 'artifact-hashes.json')
    require(len(exporter['files']) == 39, 'expected 39 transport exporter seals')
    for row in exporter['files']:
        seal_file(raw / relative(row['path']), row)
    transport_paths = set()
    with tarfile.open(raw / 'transport-evidence.tgz', 'r:gz') as archive:
        for member in archive:
            name = relative(member.name)
            require(name not in transport_paths and member.isfile(), 'transport member type/duplicate')
            transport_paths.add(name)
            require(archive.extractfile(member).read() == (raw / name).read_bytes(),
                    'transport archive bytes: ' + name)
    require(len(transport_paths) == 40
            and transport_paths == {row['path'] for row in exporter['files']} | {'artifact-hashes.json'},
            'expected exact 40 transport files')
    status = read_json(raw / 'serial11/status.snapshot.json')
    require(status['serial_number'] == 'NXV-2889FE3E-2FFA0E'
            and status['port'] == '/dev/ttyACM0', 'serial owner identity')
    sent = status['commands_sent']
    require(len(sent) == 44 and len(set(sent)) == 44, 'serial command duplicates/count')
    require([int(name[:4]) for name in sent] == list(range(1, 45)), 'serial command sequence')
    commands = raw / 'serial11/commands'
    receipts = sorted(commands.glob('*.sent.json'))
    require(len(receipts) == 18, 'expected commands 27..44')
    for number, receipt_path in zip(range(27, 45), receipts):
        require(int(receipt_path.name[:4]) == number, 'receipt numbering')
        command = receipt_path.name.replace('.sent.json', '.txt')
        receipt = read_json(receipt_path)
        require(receipt['outcome'] == 'sent-once' and sent.count(command) == 1, 'send-once receipt')
        seal_file(commands / command, receipt)
    serial = (raw / 'serial11/received-prefix-93304.bin').read_bytes()
    require(len(serial) == status['received_bytes'] == 93304, 'serial prefix size')
    start = root.parent / 'start-01'
    earlier = (start / 'raw/serial11/received-prefix-38172.bin').read_bytes()
    require(len(earlier) == 38172 and serial.startswith(earlier), 'earlier serial prefix changed')
    serial_text = serial.decode('utf-8', errors='replace')
    marker = 'OWNED_S31_SIGTERM_SENT pid=14550 starttime=6181371'
    require(serial_text.splitlines().count(marker) == 1, 'missing/duplicate actual TERM marker')
    require("cat: can't open '/proc/14550/task/14550/children': No such file or directory" in serial_text,
            'failed first stop not preserved')
    for line in ['PID 14550 absent', 'PID 14097 absent', 'S31_FINAL_SEAL_0042 raw=0',
                 'S31_FINAL_ARCHIVE_0043 raw=0']:
        require(line in serial_text.splitlines(), 'missing actual device result: ' + line)
    stop = (commands / '0039-s31-owned-panic-stop02.txt').read_text()
    for guard in [BOOT, '6181371', 'cmp -s /proc/14550/cmdline $S/runner.cmdline',
                  "Attempted to kill init! exitcode=0x00007f00", '[ ! -e $O/stop-request.utc ]',
                  'kill -TERM 14550']:
        require(guard in stop, 'stop identity/panic guard missing')
    for directory in [sample, panic, final]:
        require((directory / 'host-boot-id').read_text().strip() == BOOT, 'boot ID mismatch')
    for name in ['runner-start.stat']:
        require(process_stat(sample / name) == (14550, 6181371), 'start identity mismatch')
    for name in ['runner.stat', 'pre-signal.stat']:
        require(process_stat(panic / name) == (14550, 6181371), 'pre-stop identity mismatch')
    require((sample / 'runner.cmdline').read_bytes() == (sample / 'argv.nul').read_bytes()
            == (panic / 'runner.cmdline').read_bytes(), 'cmdline identity mismatch')
    process_ids = {int(line.split()[0]) for line in (final / 'ps').read_text().splitlines()
                   if line.split() and line.split()[0].isdigit()}
    require(not (process_ids & {14550, 14097, 14557}), 'owned run process remains in final snapshot')
    completion = read_json(sample / 'completion.json')
    require(int((sample / 'raw-status').read_text()) == completion['runner_raw_status'] == 143,
            'host exit status mismatch')
    require(not completion['guest_acceptance_claimed'] and not completion['kde_claimed'], 'false acceptance')
    require((sample / 'start.utc').read_text().strip() == '2026-12-18T15:49:57Z'
            and (sample / 'end.utc').read_text().strip() == '2026-12-18T17:27:07Z', 'device times')
    require((panic / 'stop-request.utc').read_text().strip() == 'Fri Dec 18 17:27:07 UTC 2026', 'stop time')
    require(checksums((sample / 'final-inputs.sha256').read_text()) == INPUTS, 'final input identities')
    runtime = read_json(sample / 'runtime-manifest.json')
    require(runtime['skrillex_commit'] == COMMIT and runtime['skrillex_tree'] == TREE, 'runtime source pin')
    binary = [entry for entry in runtime['files'] if entry['path'] == 'bin/linux_direct16']
    require(len(binary) == 1 and binary[0]['sha256'] == next(iter(INPUTS.values())), 'native binary pin')
    for name in ['runtime-manifest.json', 'launcher.sh', 'argv.nul', 'start.utc', 'host-boot-id']:
        require((sample / name).read_bytes() == (start / 'snapshot' / name).read_bytes(),
                'start/final frozen record differs: ' + name)
    for name in ['runner.log', 'serial.log', 'memory-samples.tsv']:
        require((sample / name).read_bytes().startswith((start / 'snapshot' / (name + '.prefix')).read_bytes()),
                'start run prefix differs: ' + name)
        require((sample / name).read_bytes().startswith((panic / name).read_bytes()),
                'panic prefix differs: ' + name)
    uart_bytes = (sample / 'serial.log').read_bytes()
    require(len(uart_bytes) == 28108 and sha(uart_bytes) == UART_SHA, 'final UART identity')
    uart = uart_bytes.decode()
    markers = ['[  298.837773] Run /init as init process',
               '/lib/x86_64-linux-gnu/libc.so.6: CPU ISA level is lower than required',
               '[  298.982005] Kernel panic - not syncing: Attempted to kill init! exitcode=0x00007f00']
    positions = [uart.index(text) for text in markers]
    require(positions == sorted(positions), 'guest fatal sequence')
    require(uart.count('Checked W+X mappings: passed, no W+X pages found.') == 2, 'W+X completions')
    runner = (sample / 'runner.log').read_text()
    progress = re.findall(r'^progress retired=(\d+) calls=(\d+) rip=([0-9a-f]+)$', runner, re.M)
    require(progress and progress[-1] == ('3228682856', '396954', 'ffffffff821efcc3'), 'last periodic record')
    require(not re.search(r'^runtime-stats final=1\b', runner, re.M), 'unexpected final runtime stats')
    flags = re.findall(r'(?:accounting-fault|counter-overflow)=(\d+)', runner)
    require(flags and all(value == '0' for value in flags), 'accounting/overflow flag')
    frames = re.findall(r'^native-presenter frame=.*$', runner, re.M)
    require(frames == ['native-presenter frame=1 producer=1 consumer=1 resource=0 cursor=0 readback=0'],
            'unexpected presenter record')
    memories = list(csv.DictReader((sample / 'memory-samples.tsv').read_text().splitlines(), delimiter='\t'))
    require(len(memories) == 195, 'memory sample count')
    require(all(row['pid'] == '14550' and row['starttime'] == '6181371' for row in memories), 'memory PID identity')
    require({int(row['CmaFree_KiB']) for row in memories} == {515072}, 'CMA samples')
    max_hwm = max(int(row['VmHWM_KiB']) for row in memories)
    require(max_hwm == 221536, 'sampled HWM')
    require((final / 'cow.stat').read_text().split() ==
            ['20', '42424', '268382208', '400', '600', '1'], 'COW stat snapshot')
    require(checksums((final / 'cow.sha256').read_text()) == {
        '/run/p0/p1-proshka-s31-01/cow/tmpfs/root.cow':
        'e0ff972dfd638fd0085bfb92a4f8dc8230a3a8a3643cab2f3aa49e5206361a71'}, 'COW digest snapshot')
    result = {
        'schema': 'p1-stock-compressed-s31-final-v1',
        'physical_source_commit': COMMIT, 'physical_source_tree': TREE, 'host_boot_id': BOOT,
        'runner_pid': 14550, 'runner_starttime': 6181371, 'supervisor_pid': 14097,
        'device_start_utc': '2026-12-18T15:49:57Z', 'device_stop_and_end_utc': '2026-12-18T17:27:07Z',
        'windows_stop_receipt_utc': read_json(commands / '0039-s31-owned-panic-stop02.sent.json')['utc'],
        'clock_domains_combined': False, 'host_runner_raw_status': 143,
        'host_termination': 'identity-checked external SIGTERM after preserved guest panic',
        'guest_outcome': 'original /init -> stock glibc ISA rejection -> PID1 exit127 -> kernel panic',
        'kde_accepted': False, 'guest_rendering_accepted': False, 'guest_acceleration_accepted': False,
        'last_periodic_retired': 3228682856, 'last_periodic_calls': 396954,
        'exact_panic_retirement_known': False, 'runtime_final_stats_present': False,
        'wx_checks_passed': 2, 'presenter_records': 1, 'presenter_resource_frames': 0,
        'presenter_record_scope': 'resource0 clear/cleanup, not a guest-rendering witness',
        'memory_samples': 195, 'sampled_max_VmHWM_KiB': max_hwm,
        'sampled_max_VmRSS_KiB': max(int(row['VmRSS_KiB']) for row in memories),
        'sampled_min_MemFree_KiB': min(int(row['MemFree_KiB']) for row in memories),
        'all_sampled_CmaFree_KiB': 515072, 'snapshot_tar_entries': 71,
        'snapshot_payload_members': 66, 'snapshot_regular_files': 65,
        'snapshot_fifo_preserved_in_archive_only': True, 'device_file_seals': 57,
        'transport_exporter_file_seals': 39, 'transport_archive_members': 40,
        'sent_once_receipts': 18, 'receipt_numbers': [27, 44],
        'serial_capture_prefix_bytes': 93304, 'preserved_start_prefix_bytes': 38172,
        'device_archive_sha256': ARCHIVE_SHA, 'uart_sha256': UART_SHA,
        'runtime_binary_sha256': next(iter(INPUTS.values())),
        'cow_logical_bytes': 268382208, 'cow_allocated_512_byte_blocks': 400,
        'cow_final_sha256': COW_SHA,
    }
    result.update(inspect_overlay(root, serial))
    return result


def main():
    root = Path(__file__).resolve().parent
    count = verify_manifest(root)
    actual = inspect(root)
    require(actual == read_json(root / 'summary.json'), 'summary does not match preserved evidence')
    print(f"Physical S31 final evidence: PASS ({count} sealed artifacts; 57 device checksums; "
          "65 files + 1 archived FIFO + 5 directories; 18 sent-once receipts; "
          "195 memory samples; exact decoded COW and 2 additional receipts; "
          "guest ISA panic and external host TERM kept separate)")


if __name__ == '__main__':
    main()
