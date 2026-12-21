#!/usr/bin/env python3
"""Compare archived G11 host controls as bytes. Never execute or emit shell files."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

BEFORE = {
    "request_g11_capture_once.sh": "7ad1e204e0f80c85fa2127a7c6f4d47ceb5611ad3c97848705311dc1729b3367",
    "export_g11_capture_once.sh": "6c758914f04812a36b04984baf22feb77e25d66a0001b132ebb4bb31f5ad3d4f",
    "g11-send-once.sh": "205d0517cce6ac7c4bd11fd771d846b3e6654f0653582b4c4c1c933b98c7a5cb"
}
AFTER = {
    "request_g11_capture_once.sh": "df30afbc9bc406d65298c09bb6199417f32e394dbe5ddfc935b6465b870d5efe",
    "export_g11_capture_once.sh": "8ba27cce268636dffa7a112a4f18437b49faa850f2b740b4456a34c951359e94",
    "g11-send-once.sh": "e30f4d17b77f9736666331d4bc80a66c62cac7b52246c56949c7a924c619c6fc"
}
PREFIX = '1c58dc2912bd9c5a850cecb7ddb5dffb65317e973f72d8c52c8c9fac256be7f7'
GUARD = ('[ "$("$B" head -c 67385 "$S/serial.log" | "$B" sha256sum | "$B" cut -c1-64)" = '
         + PREFIX + ' ]')


def require(ok):
    if not ok:
        raise ValueError('control mismatch')


def checked(path, seal):
    require(path.is_file() and not path.is_symlink() and 0 < path.stat().st_size <= 16384)
    body = path.read_bytes()
    require(sha256(body).hexdigest() == seal)
    return body.decode('ascii')


def once(text, old, new):
    require(text.count(old) == 1)
    return text.replace(old, new)


def compare(before, after):
    require(not before.is_symlink() and not after.is_symlink()
            and before.resolve() != after.resolve())
    for name in BEFORE:
        old = checked(before/name, BEFORE[name])
        new = checked(after/name, AFTER[name])
        if name == 'g11-send-once.sh':
            old = once(old, 'F=$D/guest-controls-01', 'F=$D/guest-controls-02')
            anchor = 'fresh || fail fresh_prompt'
            old = once(old, anchor, anchor + '\n' + GUARD + ' || fail setup_echo_prefix')
            row, state = r'{ sub(/\r+$/, "") }', '11'
        else:
            old = once(old, '    tailbyte=', '    ' + GUARD + ' || return 1\n    tailbyte=')
            row, state = r'    {sub(/\r+$/,"")}', '7'
        rule = ('NR==1131 { if(state!=' + state
                + r' || $0!="G11_XORG_\"\"SEALED)\r")bad=1; next }')
        require(new == once(old, row, rule + '\n' + row))
    return dict(checked=len(BEFORE), setup_prefix_sha256=PREFIX, executed=False)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    p.add_argument('before', type=Path)
    p.add_argument('after', type=Path)
    try:
        result = compare(**vars(p.parse_args()))
    except (OSError, ValueError):
        p.exit(2, 'Refused control pair\n')
    print(json.dumps(result, sort_keys=True))
