#!/usr/bin/env python3
"""One bounded hosted reference diagnostic; never physical Switch acceptance."""
import hashlib
import json
import os
from pathlib import Path
import resource
import subprocess
import time

BASE = Path('/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492')
OUT = BASE / 'p0-reference-e4d1e19-95a313b70492/variant-84663f7'
RUN = OUT / 'run-01'
SOURCE = OUT / 'source'
KERNEL = BASE / 'p0-tiny-linux-6.12.117/build-1/arch/x86/boot/bzImage'
INITRD = BASE / 'p0-shell-input-0614b9b/shell-input/initramfs-shell.cpio.gz'
EXECUTABLE = SOURCE / 'build/ld16-reference'
CMDLINE = ('console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr '
           'maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def limits():
    resource.setrlimit(resource.RLIMIT_AS, (4 * 1024**3, 4 * 1024**3))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    os.nice(10)


def main():
    assert sha(KERNEL) == '5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7'
    assert sha(INITRD) == 'f70507a9ce1f00baac2b7b4c6b087221154edade07dabd3509e5e231515b355c'
    assert sha(EXECUTABLE) == '95022e83eae37dc3738c6962b10af448c45896d08188d0c2b8104a61f1bc48ea'
    assert subprocess.check_output(['git', '-C', str(SOURCE), 'rev-parse', 'HEAD'], text=True).strip() == '84663f7f7035756de939ad434261ad41e9c4d1b2'
    mem = dict(line.split(':', 1) for line in Path('/proc/meminfo').read_text().splitlines())
    available = int(mem['MemAvailable'].split()[0]) * 1024
    assert available >= 8 * 1024**3, available
    cgroup = {}
    for group in ('system.slice/mirbi-infra.service', 'system.slice'):
        root = Path('/sys/fs/cgroup') / group
        maximum = (root / 'memory.max').read_text().strip()
        current = int((root / 'memory.current').read_text())
        assert maximum == 'max' or int(maximum) - current >= 6 * 1024**3
        cgroup[group] = {'memory_max': maximum, 'memory_current': current}
    RUN.mkdir()
    os.mkfifo(RUN / 'input', 0o600)
    keeper = os.open(RUN / 'input', os.O_RDWR | os.O_NONBLOCK)
    read_fd = os.open(RUN / 'input', os.O_RDONLY)
    command = ['/usr/bin/timeout', '-s', 'TERM', '-k', '5', '600',
               str(EXECUTABLE), str(KERNEL), str(INITRD), '1536', '3200000000',
               'reference', '--profile16', '--max-calls=440000',
               '--progress=4000000', '--serial-stdin', '--cmdline=' + CMDLINE]
    record = {'purpose': 'Auxiliary hosted x86_64 reference diagnostic',
              'physical_execution': False, 'guest_input_commands_sent': [],
              'source_commit': '84663f7f7035756de939ad434261ad41e9c4d1b2',
              'source_tree': '36fea7728180f42bd7913725c7e890fb2a60b83c',
              'binary_sha256': sha(EXECUTABLE), 'command': command,
              'mem_available_bytes_before': available, 'cgroup_before': cgroup,
              'rlimit_as_bytes': 4 * 1024**3, 'nice_increment': 10,
              'start_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
              'start_host_uptime': Path('/proc/uptime').read_text().strip()}
    start = time.monotonic()
    with (RUN / 'serial.log').open('xb') as serial, (RUN / 'runner.log').open('xb') as diagnostics:
        child = subprocess.Popen(command, stdin=read_fd, stdout=serial,
                                 stderr=diagnostics, close_fds=True,
                                 preexec_fn=limits)
        os.close(read_fd)
        record['timeout_pid'] = child.pid
        record['timeout_proc_starttime'] = Path(f'/proc/{child.pid}/stat').read_text().split()[21]
        with (RUN / 'started.json').open('x') as out:
            json.dump(record, out, indent=2)
            out.write('\n')
        status = child.wait()
    os.close(keeper)
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    record.update({'exit_code': status, 'elapsed_seconds': round(time.monotonic() - start, 6),
                   'end_host_uptime': Path('/proc/uptime').read_text().strip(),
                   'child_user_seconds': usage.ru_utime,
                   'child_system_seconds': usage.ru_stime,
                   'child_max_rss_kib': usage.ru_maxrss,
                   'guest_init_acceptance_claim': False,
                   'qualification': 'Existing reference engine on hosted x86_64, not Switch native execution. GNU timeout may report 124 at its wall limit; that is not physical raw 143. No guest commands are supplied.'})
    record['artifacts'] = {name: {'bytes': (RUN / name).stat().st_size,
                                 'sha256': sha(RUN / name)}
                           for name in ('serial.log', 'runner.log')}
    with (RUN / 'result.json').open('x') as out:
        json.dump(record, out, indent=2)
        out.write('\n')
    print(json.dumps(record, indent=2), flush=True)


if __name__ == '__main__':
    main()
