"""Choose the new host orientation once, leaving existing observations intact."""
from hashlib import sha256
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = 'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814'
SELECTED = 'bed99817b57ff69f6c0f9a1b9aa503a522b2f37bd3dcc59dca11da3f7d0dae28'


def config():
    p = json.loads((HERE / 'display.json').read_bytes())
    old, delta = p['previous_clockwise'], p['relative_clockwise']
    angle = (old + delta) % 360
    if (p['schema'], old, delta, angle) != ('hoag-native-output-v1', 90, 270, 0):
        raise ValueError('unexpected starting orientation or relative angle')
    w, h = p['native_width'], p['native_height']
    if (w, h) != (1280, 720) or (p['guest_width'], p['guest_height']) != (w, h):
        raise ValueError('unexpected dimensions')
    if p['rotation_clockwise'] != angle or p['option'] != f'--gpu-output={w}x{h}:{angle}':
        raise ValueError('orientation mismatch')
    return p


def wire(argv):
    return b''.join(field.encode('ascii') + b'\0' for field in argv)


def select(argv):
    """Return a new list for the pinned S36 proposal without running it."""
    p = config()
    old = wire(argv)
    if len(old) != 1040 or sha256(old).hexdigest() != BASE:
        raise ValueError('unexpected starting arguments')
    result = list(argv)
    index, = [i for i, arg in enumerate(result) if arg.startswith('--gpu-output=')]
    if result[index] != '--gpu-output=720x1280:90':
        raise ValueError('initial angle')
    result[index] = p['option']
    new = wire(result)
    if (len(new), sha256(new).hexdigest()) != (1039, SELECTED):
        raise ValueError('new argument vector')
    if (p['stock_argv_bytes'], p['stock_argv_sha256']) != (1039, SELECTED):
        raise ValueError('profile identity')
    return result
