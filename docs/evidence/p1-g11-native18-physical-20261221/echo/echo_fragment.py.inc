# Compatibility with exactly one authenticated setup echo in this G11 run.
# The seal binds the original serial bytes, including terminal line editing.
_SETUP_PREFIX_SHA = '1c58dc2912bd9c5a850cecb7ddb5dffb65317e973f72d8c52c8c9fac256be7f7'
_SETUP_TAIL = b'G11_XORG_""SEALED)'


def _setup_echo_tail(serial):
    """Return one zero-based wire row, or None for the ordinary parser."""
    if b'\n' + _SETUP_TAIL + b'\r\n' not in serial:
        return None
    prefix = serial[:67385]
    require(len(prefix) == 67385 and digest(prefix) == _SETUP_PREFIX_SHA,
            'G11 wrapped setup prefix')
    wire = prefix.split(b'\n')
    prompt = b'skrillex-stock-gpu# '
    query = b'\x1b[6n'
    require(len(wire) == 1133 and wire[1132] == prompt + query and
            wire[1131] == b'G11_XORG_SEALED\r' and wire[1130] == _SETUP_TAIL + b'\r',
            'G11 wrapped setup response')
    complete = (f'G02_GUEST_READINESS_COMPLETE nonce={NONCE} records={GUEST_ROOT} '
                'server_started=false frame_claimed=false original_root_writable=false')
    require(wire[1119].rstrip(b'\r') == complete.encode() and wire[1120].startswith(prompt),
            'G11 wrapped setup location')
    parts = wire[1120:1130]
    parts[0] = parts[0][len(prompt):].removeprefix(query)
    require(all(p.endswith(b'\r\r') and p[:-2] and b'\r' not in p[:-2] for p in parts),
            'G11 wrapped setup continuations')
    command = b''.join(p[:-2] for p in parts) + wire[1130][:-1] + b'\n'
    require(len(command) == 799 and digest(command) == binding.PAYLOADS['xsetup'],
            'G11 wrapped setup command')
    return 1130
