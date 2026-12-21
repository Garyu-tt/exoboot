#!/usr/bin/python3 -ISB
"""One read-only p1-plasma-probe-v1 capture inside the stock guest."""
import json
import os
import re
import selectors
import stat
import subprocess
import sys
import time


class Failure(Exception):
    def __init__(self, code=65):
        self.code = code


def need(condition):
    if not condition:
        raise Failure()


class Guest:
    """The only I/O boundary. No D-Bus library, PAM, shell or terminal changes."""
    def __init__(self):
        self.deadline = time.monotonic() + 180

    def read(self, path, limit=1048576):
        with open('/proc/' + path, 'rb') as f:
            data = f.read(limit + 1)
            need(0 < len(data) <= limit and not f.read(1))
            return data

    def socket(self, name):
        info = os.lstat('/run/user/1000/' + name)
        need(stat.S_ISSOCK(info.st_mode) and info.st_uid == 1000)

    def call(self, *args, user=False):
        # Only the stdout of the named diagnostic is read, privately and with a cap.
        end = min(self.deadline, time.monotonic() + 20)
        env = dict(LC_ALL='C', PATH='/usr/bin:/bin', SYSTEMD_COLORS='0')
        if user:
            env.update(HOME='/home/p1', XDG_RUNTIME_DIR='/run/user/1000',
                       DBUS_SESSION_BUS_ADDRESS='unix:path=/run/user/1000/bus')
        uid = 1000 if user else 0
        if time.monotonic() >= end:
            raise Failure(124)
        with subprocess.Popen(args, user=uid, group=uid, extra_groups=(), cwd='/', env=env,
                              stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL) as child, selectors.DefaultSelector() as sel:
            try:
                sel.register(child.stdout, selectors.EVENT_READ)
                out = bytearray()
                while True:
                    remaining = end - time.monotonic()
                    if remaining <= 0 or not sel.select(remaining):
                        raise Failure(124)
                    chunk = os.read(child.stdout.fileno(), 65536)
                    if not chunk:
                        break
                    out.extend(chunk)
                    need(len(out) <= 1048576)
                status = child.wait(timeout=max(0, end - time.monotonic()))
                if status:
                    raise Failure(status if status > 0 else 128 - status)
                return bytes(out)
            except subprocess.TimeoutExpired:
                raise Failure(124) from None
            finally:
                if child.poll() is None:
                    child.kill()  # Only the timed-out or rejected diagnostic child.


def only(data, pattern):
    need(re.fullmatch(pattern, data))
    return data


def boot(g):
    return only(g.read('sys/kernel/random/boot_id'), rb'[a-f0-9]{8}(?:-[a-f0-9]{4}){3}-[a-f0-9]{12}\n')


def session(g, sid):
    expected = dict(Id=sid, User='1000', Name='p1', Seat='seat0', Class='user',
                    Type='wayland', State='active', Active='yes', Remote='no')
    data = g.call('/usr/bin/loginctl', '--no-pager', 'show-session', sid,
                  '--property=' + ','.join([*expected, 'Leader']))
    rows = data.decode('ascii').splitlines()
    props = dict(line.split('=', 1) for line in rows)
    need(re.fullmatch('[1-9][0-9]{0,8}', props.pop('Leader')))
    need(props == expected and len(rows) == len(expected)+1 and data.endswith(b'\n'))
    return data


def processes(data):
    found = {}
    rows = []
    for line in data.splitlines():
        m = re.fullmatch(rb' *([1-9][0-9]{0,8}) +(kwin_wayland|plasmashell|konsole|dolphin) *', line)
        if m:
            found.setdefault(m[2], []).append(int(m[1]))
            rows.append(line)
    return b'\n'.join(rows)+b'\n', found


def env_filter(items, pid=None, kwin=False):
    safe = {b'XDG_RUNTIME_DIR': b'/run/user/1000', b'XDG_SESSION_TYPE': b'wayland',
            b'WAYLAND_DISPLAY': b'wayland-0'}
    names = set()
    out = [b'1000' if pid is None else b'1000 %d' % pid]
    for item in items:
        key, sep, val = item.partition(b'=')
        need(sep and key not in names and re.fullmatch(rb'[A-Za-z_][A-Za-z_0-9]{0,127}', key))
        names.add(key)
        if key in safe:
            need(val == safe[key])
            out.append(item)
        else:
            out.append(key)
    need({b'PATH', b'XDG_RUNTIME_DIR'} <= names and (kwin or safe.keys() <= names))
    return b'\n'.join(out) + b'\n'


def support(data):
    # Keep original lines in original order. Never forward a complete KWin dump.
    rows = data.split(b'\n')
    need(rows[0] == b'KWin Support Information:' and rows[-1] == b'')
    llvmpipe = rb'llvmpipe \(LLVM [0-9.]+, (?:64|128|256|512) bits\)'
    backend = rb'(?:NVIDIA )?Tegra X1(?: \(rev B\))?(?: \(nvgpu\))?(?:/integrated)?|softpipe|' + llvmpipe
    fields = {
        b'KWin Support Information:': rb'',
        b'KWin version: ': rb'[0-9.]{3,30}',
        b'Operation Mode: ': rb'Xwayland|Wayland',
        b'Compositing is active': rb'',
        b'Compositing Type: ': rb'OpenGL',
        b'OpenGL vendor string: ': rb'Mesa(?:/X\.org)?|Red Hat(?:, Inc\.)?|VMware, Inc\.|NVIDIA Corporation',
        b'OpenGL renderer string: ': rb'(?:Mesa )?(?:virgl(?: \((?:'+backend+rb')\))?|'+backend+rb')',
        b'OpenGL platform interface: ': rb'EGL',
        b'Mesa version: ': rb'[0-9.]{3,30}',
    }
    need(rows.count(b'Output backend') == 1)
    start = rows.index(b'Output backend')
    need(rows[start:start+4] == [b'Output backend', b'==============', b'Name: DRM', b'Active: true'])
    keep = set(range(start, start+4))
    for label, pattern in fields.items():
        indexes = [i for i, row in enumerate(rows) if row.startswith(label)]
        need(len(indexes) == 1)
        only(rows[indexes[0]][len(label):], pattern)
        keep.add(indexes[0])
    return b''.join(rows[i]+b'\n' for i in sorted(keep))


BUS = 'org.freedesktop.DBus'


def bus(g, user, method, name):
    return g.call('/usr/bin/busctl', '--user' if user else '--system', '--auto-start=no',
                  '--no-pager', 'call', BUS, '/org/freedesktop/DBus', BUS, method, 's', name,
                  user=user)


def owner(g, service, comm, user=True):
    name = only(bus(g, user, 'GetNameOwner', service), rb's ":1\.[0-9]{1,12}"\n')[3:-2].decode()
    reply = only(bus(g, user, 'GetConnectionUnixProcessID', name), rb'u [1-9][0-9]{0,8}\n')
    pid = int(reply[2:])
    uid = 1000 if user else 0
    need(bus(g, user, 'GetConnectionUnixUser', name) == b'u %d\n' % uid)
    status = g.read('%d/status' % pid)
    need(re.findall(rb'(?m)^Uid:\s+([0-9]+)\s+([0-9]+)', status) == [(b'%d'%uid, b'%d'%uid)])
    fields = g.read('%d/stat' % pid).split()
    need(fields[:2] == [b'%d'%pid, b'('+comm+b')'] and fields[2] not in (b'Z', b'X'))
    need(fields[21].isdigit() and int(fields[21]) > 0)
    return name, pid, fields[21], reply


def manager_env(g, unique):
    raw = g.call('/usr/bin/busctl', '--user', '--auto-start=no', '--json=short',
                 'get-property', unique, '/org/freedesktop/systemd1',
                 'org.freedesktop.systemd1.Manager', 'Environment', user=True)
    prop = json.loads(raw)
    need(prop['type'] == 'as' and isinstance(prop['data'], list))
    return env_filter(item.encode() for item in prop['data'])


def proc_env(g, pid, kwin):
    raw = g.read('%d/environ' % pid)
    need(raw.endswith(b'\0'))
    return env_filter(raw[:-1].split(b'\0'), pid, kwin)


def collect(g, sid, nonce):
    need(re.fullmatch(r'c?[1-9][0-9]{0,8}', sid) and re.fullmatch(rb'[a-f0-9]{32}', nonce))
    tag = 'BOOT'
    try:
        data = {'BOOT': boot(g)}
        tag = 'PID1'
        data[tag] = only(g.read('1/comm'), b'systemd\n')
        tag = 'SDDM'
        data[tag] = only(g.call('/usr/bin/systemctl', 'is-active', 'sddm.service'), b'active\n')
        tag = 'LOGIN1'
        login = owner(g, 'org.freedesktop.login1', b'systemd-logind', False)
        tag = 'LOGIND'
        data[tag] = session(g, sid)
        data['LOGIN1'] = login[3]
        tag = 'MANAGER'
        g.socket('bus')
        manager = owner(g, 'org.freedesktop.systemd1', b'systemd')
        tag = 'TARGET'
        data[tag] = only(g.call('/usr/bin/systemctl', '--user', 'is-active',
                                'plasma-workspace-wayland.target', user=True), b'active\n')
        tag = 'SOCKET'
        g.socket('wayland-0')
        data[tag] = b''
        tag = 'PS'
        data[tag], procs = processes(g.call('/usr/bin/ps', '-u', '1000', '-o', 'pid=,comm='))
        tag = 'KWINBUS'
        kwin = owner(g, 'org.kde.KWin', b'kwin_wayland')
        need(procs.get(b'kwin_wayland') == [kwin[1]])
        data[tag] = kwin[3]
        tag = 'SHELLBUS'
        shell = owner(g, 'org.kde.plasmashell', b'plasmashell')
        need(procs.get(b'plasmashell') == [shell[1]])
        data[tag] = shell[3]
        tag = 'MANAGER'
        data[tag] = manager_env(g, manager[0])
        tag = 'KWINENV'
        data[tag] = proc_env(g, kwin[1], True)
        tag = 'SHELLENV'
        data[tag] = proc_env(g, shell[1], False)
        tag = 'SUPPORT'
        data[tag] = support(g.call('/usr/lib/qt5/bin/qdbus', kwin[0], '/KWin',
                                   'supportInformation', user=True))
        tag = 'RECHECK'
        need(owner(g, 'org.freedesktop.login1', b'systemd-logind', False) == login)
        need(owner(g, 'org.freedesktop.systemd1', b'systemd') == manager)
        need(owner(g, 'org.kde.KWin', b'kwin_wayland') == kwin)
        need(owner(g, 'org.kde.plasmashell', b'plasmashell') == shell)
        need(session(g, sid) == data['LOGIND'])
        data[tag] = boot(g)
        need(data[tag] == data['BOOT'])
        need(all(nonce not in val and b'P1-PLASMA-' not in val for val in data.values()))
    except Failure as exc:
        return exc.code, b'\nP1-PLASMA-%s:%s:%d\n' % (tag.encode(), nonce, exc.code)
    except (OSError, KeyError, TypeError, IndexError, ValueError, AttributeError, RecursionError):
        return 65, b'\nP1-PLASMA-%s:%s:65\n' % (tag.encode(), nonce)
    out = b''.join(val+b'P1-PLASMA-%s:%s:0\n' % (k.encode(), nonce) for k, val in data.items())
    return 0, b'\nP1-PLASMA-BEGIN:'+nonce+b'\n'+out+b'P1-PLASMA-END:'+nonce+b'\n'


if __name__ == '__main__':
    try:
        if (len(sys.argv) != 4 or sys.argv[1] != '--guest' or os.geteuid() != 0
                or not sys.flags.isolated or not sys.flags.no_site or not sys.dont_write_bytecode):
            raise Failure()
        rc, wire = collect(Guest(), sys.argv[2], sys.argv[3].encode('ascii'))
        sys.stdout.buffer.write(wire)
    except Exception:
        raise SystemExit(65) from None
    raise SystemExit(rc)
