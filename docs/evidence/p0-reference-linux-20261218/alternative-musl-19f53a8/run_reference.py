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
OUT = BASE / 'p0-reference-e4d1e19-95a313b70492/alternative-musl-19f53a8'
RUN = OUT / 'run-01'
SOURCE = BASE / 'p0-reference-e4d1e19-95a313b70492/variant-19f53a8/source'
KERNEL = BASE / 'p0-tiny-linux-6.12.117/build-1/arch/x86/boot/bzImage'
INITRD = BASE / 'p0-musl-shell-95a313b70492/initramfs/initramfs-shell.cpio.gz'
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
    assert sha(INITRD) == '76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08'
    assert sha(EXECUTABLE) == '4b611f3706ddb9a9771aca85f238e5be6b45fdc6c6e4d56c1ffe2a000eb8bb97'
    assert subprocess.check_output(['git', '-C', str(SOURCE), 'rev-parse', 'HEAD'], text=True).strip() == '19f53a8d2926f6ae1d70a9bd503b45d6a2170ce8'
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
    record = {'purpose': 'Alternative musl-initramfs hosted x86_64 reference diagnostic',
              'physical_execution': False, 'guest_input_commands_sent': [],
              'source_commit': '19f53a8d2926f6ae1d70a9bd503b45d6a2170ce8',
              'source_tree': '3503f5a647ef346e73b9ddd15f6d0115e3b50fb0',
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
                   'qualification': 'Alternative musl initramfs on hosted x86_64 reference engine; not Switch execution and not a same-input regression comparison to the primary glibc guest. GNU timeout may report 124 at its wall limit; that is not physical raw 143. No guest commands are supplied.'})
    record['artifacts'] = {name: {'bytes': (RUN / name).stat().st_size,
                                 'sha256': sha(RUN / name)}
                           for name in ('serial.log', 'runner.log')}
    with (RUN / 'result.json').open('x') as out:
        json.dump(record, out, indent=2)
        out.write('\n')
    print(json.dumps(record, indent=2), flush=True)


if __name__ == '__main__':
    main()
