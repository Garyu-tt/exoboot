#!/usr/bin/env python3
"""Serve an explicit immutable artifact allowlist only on the physical USB link."""
import argparse
import datetime
import fcntl
import hashlib
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import time


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def write_json(path, value):
    pending = path.with_suffix('.pending')
    pending.write_text(json.dumps(value, indent=2) + '\n')
    os.replace(pending, path)


def identity(stream):
    s = os.fstat(stream.fileno())
    return (s.st_dev, s.st_ino, s.st_size, s.st_mtime_ns, s.st_ctime_ns)


def run(plan_path):
    plan = json.loads(plan_path.read_text())
    folder = plan_path.parent
    iface = Path('/sys/class/net') / plan['interface']
    if (iface / 'address').read_text().strip() != plan['mac']:
        raise ValueError('USB network MAC differs')
    if (iface / 'device/driver').resolve().name != 'cdc_ncm':
        raise ValueError('USB host driver differs')
    if not any((p / 'serial').exists() and (p / 'serial').read_text().strip() == plan['serial']
               for p in (iface / 'device').resolve().parents):
        raise ValueError('USB physical serial differs')
    pinned = {}
    try:
        for name, item in plan['files'].items():
            if not re.fullmatch('[a-zA-Z0-9._-]+', name):
                raise ValueError('Unsafe artifact name')
            descriptor = os.open(item['path'], os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
            stream = os.fdopen(descriptor, 'rb')
            pinned[name] = (stream, identity(stream), item)
            if not stat.S_ISREG(os.fstat(descriptor).st_mode):
                raise ValueError('Artifact must be a regular file')
            fcntl.flock(descriptor, fcntl.LOCK_SH | fcntl.LOCK_NB)
            digest = hashlib.sha256()
            while chunk := stream.read(1024 * 1024):
                digest.update(chunk)
            if identity(stream) != pinned[name][1] or stream.tell() != item['bytes'] or digest.hexdigest() != item['sha256']:
                raise ValueError('Artifact identity/size/hash differs: ' + name)
            stream.seek(0)

        class Handler(BaseHTTPRequestHandler):
            def log_message(self, fmt, *args):
                with (folder / 'requests.log').open('a') as log:
                    log.write(now() + ' ' + self.address_string() + ' ' + (fmt % args) + '\n')

            def do_GET(self):
                prefix = '/' + plan['nonce'] + '/'
                name = self.path[len(prefix):] if self.path.startswith(prefix) else ''
                if self.client_address[0] != plan['peer'] or name not in pinned:
                    self.send_error(404)
                    return
                stream, before, item = pinned[name]
                if identity(stream) != before:
                    self.send_error(409)
                    return
                stream.seek(0)
                self.connection.settimeout(30)
                self.send_response(200)
                self.send_header('Content-Type', 'application/octet-stream')
                self.send_header('Content-Length', str(item['bytes']))
                self.send_header('Connection', 'close')
                self.end_headers()
                sent = 0
                started = time.monotonic()
                while chunk := stream.read(65536):
                    self.wfile.write(chunk)
                    sent += len(chunk)
                if identity(stream) != before or sent != item['bytes']:
                    raise ValueError('Artifact changed during transfer')
                with (folder / 'transfers.jsonl').open('a') as log:
                    log.write(json.dumps({'utc': now(), 'file': name, 'bytes': sent,
                        'expected_sha256': item['sha256'], 'elapsed_seconds': time.monotonic() - started,
                        'scope': 'sender bytes; receiver must independently verify SHA256'}) + '\n')

        with HTTPServer((plan['bind'], plan['port']), Handler) as server:
            server.timeout = 1
            write_json(folder / 'ready.json', {'utc': now(), 'pid': os.getpid(),
                'nonce': plan['nonce'], 'bind': server.server_address,
                'files': {n: {'bytes': v[2]['bytes'], 'sha256': v[2]['sha256']} for n, v in pinned.items()}})
            deadline = time.monotonic() + plan['ttl']
            while time.monotonic() < deadline and not (folder / 'stop').exists():
                server.handle_request()
    finally:
        for stream, _, _ in pinned.values():
            stream.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('start', 'run'))
    parser.add_argument('plan', type=Path)
    args = parser.parse_args()
    plan_path = args.plan.resolve()
    if args.action == 'start':
        folder = plan_path.parent
        if (folder / 'launch.json').exists():
            raise RuntimeError('Serving attempt already launched')
        with (folder / 'server.log').open('xb') as log:
            child = subprocess.Popen([sys.executable, '-B', str(Path(__file__).resolve()), 'run', str(plan_path)],
                                     stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                                     start_new_session=True, close_fds=True)
        receipt = {'utc': now(), 'pid': child.pid,
                   'source_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
        write_json(folder / 'launch.json', receipt)
        print(json.dumps(receipt))
    else:
        run(plan_path)
