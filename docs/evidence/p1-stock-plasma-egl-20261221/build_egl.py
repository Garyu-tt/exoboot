#!/usr/bin/env python3
"""Derive the bounded EGL probe offline. Never run guest diagnostics here."""
import argparse
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASE = 'p1-plasma-session-20261220/guest_probe.py'
SHA = '5d90f431bdc6854774a2016e2b3755bd6369a08f858055e4ea4bc8e4aeb34c6c'


def replace(body, old, new):
    if body.count(old) != 1:
        raise ValueError('probe template changed')
    return body.replace(old, new)


def build():
    source = ROOT / BASE
    raw = source.read_bytes()
    if source.is_symlink() or len(raw) != 10683 or hashlib.sha256(raw).hexdigest() != SHA:
        raise ValueError('guest diagnostic template changed')
    body = raw.decode('ascii')
    body = replace(body, 'One read-only p1-plasma-probe-v1 capture inside the stock guest.',
                   'One S36 EGL probe with a p1-plasma-probe-v1 receipt.')
    body = replace(body, '    def call(self, *args, user=False):',
                   '''        return info.st_dev, info.st_ino

    def call(self, *args, user=False, client=False):''')
    body = replace(body, '        uid = 1000 if user else 0',
                   '''        extra = ()
        if client:
            need(user and args == ('/usr/bin/eglinfo', '-B', '-p', 'wayland'))
            import grp
            import pwd
            account = pwd.getpwuid(1000)
            need((account.pw_name, account.pw_gid) == ('p1', 1000))
            existing = set(os.getgrouplist(account.pw_name, account.pw_gid))
            graphics = {grp.getgrnam(name).gr_gid for name in ('render', 'video')}
            need(len(graphics) == 2 and min(graphics) > 0)
            extra = tuple(sorted(existing & graphics))
            env.update(XDG_SESSION_TYPE='wayland', WAYLAND_DISPLAY='wayland-0')
            # Project only the exact, bounded env passed to this child.
            projection = env_filter((k+'='+v).encode('ascii') for k,v in env.items())
        uid = 1000 if user else 0''')
    body = replace(body, 'extra_groups=()', 'extra_groups=extra')
    body = replace(body, '                return bytes(out)',
                   '''                if client:
                    return projection, bytes(out)
                return bytes(out)''')
    body = replace(body, "        g.socket('wayland-0')",
                   """        display = g.socket('wayland-0')
        need(type(display) is tuple and len(display) == 2 and
             all(type(n) is int and n > 0 for n in display))""")
    body = replace(body, "        tag = 'RECHECK'",
                   r"""        tag = 'EGLENV'
        need(g.socket('wayland-0') == display)
        tag = 'EGLINFO'
        env, info = g.call('/usr/bin/eglinfo', '-B', '-p', 'wayland', user=True, client=True)
        need(0 < len(info) <= 65536 and info.endswith(b'\n') and
             not any(b in info for b in (b'\0', b'\r', b'\x1b', b'P1-PLASMA-', nonce)))
        need([line for line in info.splitlines() if re.search(rb'\bplatform\b', line, re.I)]
             == [b'Wayland platform:'])
        data['EGLENV'] = env
        data['EGLINFO'] = info
        tag = 'RECHECK'
        need(g.socket('wayland-0') == display)""")
    result = body.encode('ascii')
    compile(result, 'guest_probe_egl.py', 'exec')
    return result


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    args.add_argument('--output', type=Path)
    path = args.parse_args().output
    result = build()
    if path:
        with path.open('xb') as f:
            f.write(result)
    print(len(result), hashlib.sha256(result).hexdigest())
