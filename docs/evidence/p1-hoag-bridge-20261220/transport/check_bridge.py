#!/usr/bin/env python3
"""Static audit only. Parse public files as data. Never import or launch a target."""
import ast
from hashlib import sha256
import json
from pathlib import Path
import re
import shlex
import sys

SOURCE = 'c84b347c01184a3dbbba8d80ca5927938fd53df8'
TREE = '4d8f8d3e77996feb57293fb7e82d51b2f4163dee'
REF = '9ebe719a70107be986e2eee91edf9c30c4ab38beaea1dabac0bc8c7b0b903a41'
PROBE = '1c6348d5547b4b0415cd146e0f88a628af53f9f1fa90b9b27fbf9a10a2589618'
REPORT = '9249d968e7989d17d8bf5bc2b5d1b6152326a84f489e345883fd0204c47915b0'
LAUNCH = 'f29d1b6878dcbeec283fad6b6f62541078f9262f00894f080164f924051beb5b'
VECTORS = {'G09': (773, 'bac97dca6cb8c794d19de614dfc645162689d93c29bb37a74ef52d188b313d93'),
           'S36': (1040, 'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814')}
FILES = (['source/' + name + '.c' for name in
          'machine x64_run x64_lift x64_mmu x64_pci_config x64_pic8259 virtio_mmio virtio_split virtio_block virtio_gpu virtio_input virtio_net'.split()]
         + ['tools/linux/' + name + '.c' for name in
            'replay replay_system replay_installed1280 replay_compressed_disk evdev_input'.split()]
         + ['tools/linux/replay_' + name + ext for name in ('disk', 'net', 'gpu', 'input') for ext in ('.h', '.c')]
         + ['tools/virgl/virtio_gpu_virgl.c', 'include/skrillex/virtio_mmio.h', 'include/skrillex/virtio_input.h'])
SOURCE_DIGEST = 'd58a341affe03de574109ac4c0428821c2b2660c3ddca0cf53e0174cf3f9553b'


def check(ok, label):
    if not ok:
        raise ValueError(label)


def digest(b):
    return sha256(b).hexdigest()


def source_digest(root):
    return digest(''.join(f'{digest((root/f).read_bytes())}  {f}\n' for f in sorted(FILES)).encode())


def launch_args(data):
    # Restricted to the pinned literal variable assignments and one set -- command.
    check(digest(data) == LAUNCH, 'launcher')
    text = data.decode('ascii').replace('\\\n', ' ')
    env = {}
    def expand(v):
        return re.sub(r'\$([A-Z][A-Z0-9_]*)', lambda m: env[m[1]], v)
    for k, v in re.findall(r'^([A-Z][A-Z0-9_]*)=(\S+)$', text.split('runner() {')[0], re.M):
        env[k] = expand(v)
    line, = re.findall(r'^    set -- (.+)$', text.split('runner() {')[1], re.M)
    return shlex.split(expand(line))


def stock_args(candidate, interval):
    def assignment(tree, key):
        node, = [n for n in tree.body if isinstance(n, ast.Assign) and
                 len(n.targets) == 1 and getattr(n.targets[0], 'id', None) == key]
        return node.value
    c, i = ast.parse(candidate), ast.parse(interval)
    env = {'interval.COMMAND': ast.literal_eval(assignment(i, 'COMMAND'))}
    def resolve(n):
        if isinstance(n, ast.Constant) and type(n.value) is str:
            return n.value
        if isinstance(n, ast.Name):
            return env[n.id]
        if isinstance(n, ast.Attribute) and ast.unparse(n) == 'interval.COMMAND':
            return env['interval.COMMAND']
        if isinstance(n, ast.BinOp) and isinstance(n.op, ast.Add):
            return resolve(n.left) + resolve(n.right)
        if isinstance(n, ast.Subscript) and isinstance(n.value, ast.Name) and n.value.id == 'INPUTS':
            return env['INPUTS'][resolve(n.slice)]
        if isinstance(n, ast.Call) and isinstance(n.func, ast.Name) and n.func.id == 'dict' and not n.args:
            return {k.arg: resolve(k.value) for k in n.keywords}
        raise ValueError('unsupported profile expression')
    for name in ['SYSTEM', 'HOST', 'FUTURE', 'EGL', 'LIBS', 'INPUTS']:
        env[name] = resolve(assignment(c, name))
    fn, = [n for n in c.body if isinstance(n, ast.FunctionDef) and n.name == 'profile']
    ret, = [n for n in fn.body if isinstance(n, ast.Return)]
    return [resolve(n) for n in ret.value.elts]


def endpoints(read):
    replay = read('tools/linux/replay.c')
    check('#define SKR_VIRTIO_MMIO_BYTES 0x200u' in read('include/skrillex/virtio_mmio.h') and
          'machine, base, SKR_VIRTIO_MMIO_BYTES,' in read('source/virtio_mmio.c'), 'mapped window')
    check('#define SKR_VIRTIO_INPUT_CONFIG_BYTES 136u' in read('include/skrillex/virtio_input.h') and
          'REG_CONFIG = 0x100' in read('source/virtio_mmio.c') and
          '.config_bytes = SKR_VIRTIO_INPUT_CONFIG_BYTES' in read('source/virtio_input.c'),
          'input registers')
    check('disk_arg, media_arg, net_arg, gpu_arg, input0_arg, input1_arg' in
          ' '.join(replay.split()), 'device order')
    check('devices + 1, custom' in replay, 'device command line')
    devices = {}
    for index, (key, irq, device, queues) in enumerate([
            ('DISK', 5, 2, 1), ('MEDIA', 6, 2, 1), ('NET', 7, 1, 2),
            ('GPU', 9, 16, 2), ('INPUT0', 10, 18, 2), ('INPUT1', 11, 18, 2)]):
        cls = 'disk' if key == 'MEDIA' else key.lower().rstrip('01')
        header = read('tools/linux/replay_' + cls + '.h')
        area = ('4K' if cls == 'input' else '512') + f'@0x{0xf0000000+4096*index:x}:{irq}'
        check(f'#define REPLAY_{key}_CMDLINE " virtio_mmio.device={area}"' in header, key)
        if cls != 'input':
            check(f'#define REPLAY_{key}_BASE UINT64_C(0x{0xf0000000+4096*index:x})' in header and
                  f'#define REPLAY_{key}_IRQ {irq}u' in header, key + ' routing')
        else:
            check('REPLAY_INPUT_BASE(index) (UINT64_C(0xf0004000) + (uint64_t)(index) * 4096u)' in header
                  and 'REPLAY_INPUT_IRQ(index) (10u + (unsigned)(index))' in header, key + ' routing')
        endpoint = read('source/virtio_' + ('mmio' if cls == 'disk' else cls) + '.c')
        check(f'.device_id = {device}, .queue_count = {queues}' in endpoint, key + ' endpoint')
        check('skr_x64_pic8259_set_irq(' in read('tools/linux/replay_' + cls + '.c'), key + ' IRQ')
        devices[key] = area
    return devices


def vector(name, args, devices):
    raw = b''.join(x.encode('ascii') + b'\0' for x in args)
    check((len(raw), digest(raw)) == VECTORS[name], name + ' argv')
    mmio = ['DISK', 'GPU'] + ['INPUT' + str(i) for i in range(args.count('--input-evdev'))]
    check('--installed1280' in args and '--gpu-virgl=gl' in args and '--net-user' not in args and
          any(x.startswith('--disk-zstd=') for x in args) and
          ('--disk-cow-limit-mib=128' in args) == (name == 'S36'), 'mode')
    return dict(argv_sha256=digest(raw), argv_bytes=len(raw), mmio_cmdline=[devices[k] for k in mmio])


def audit(s, e):
    ev = e / 'docs/evidence'
    base = ev / 'p1-g09-native17-physical-20261220'
    ref = json.loads((base/'g09-native17-physical-pins.json').read_bytes())
    report = (ev/'p1-stock-native17-candidate-20261220/report.json').read_bytes()
    check(digest(report) == REPORT, 'candidate report')
    stock = json.loads(report)
    package = stock['package']
    check(all((p['source'], p['tree']) == (SOURCE, TREE) for p in (ref, package)), 'source')
    check(ref['runtime']['sha256'] == package['reference_sha256'] == REF and
          package['binary_sha256'] == PROBE and REF != PROBE, 'runtime separation')
    check(not any(stock[x] for x in ['target_authorized', 'physical_execution', 'guest_3d']) and
          not stock['proposed_target']['issued'] and stock['cpu_controls'] == 2, 'candidate scope')
    check(source_digest(s) == SOURCE_DIGEST, 'Skrillex sources')
    devices = endpoints(lambda path: (s/path).read_text(encoding='utf-8'))
    g09 = vector('G09', launch_args((base/'launch_stock_gpu_g09.sh').read_bytes()), devices)
    s36 = vector('S36', stock_args((ev/'p1-stock-installed1280-candidate-20261220/candidate.py').read_bytes(),
                                 (ev/'p1-guest-3d-interval-20261220/check_submits.py').read_bytes()), devices)
    check(s36['argv_sha256'] == stock['proposed_target']['sha256'], 'S36 report')
    interval = ast.parse((ev/'p1-stock-plasma-interval-20261220/check_interval.py').read_bytes())
    packages, = [ast.literal_eval(n.value) for n in interval.body if isinstance(n, ast.Assign)
                 and len(n.targets) == 1 and getattr(n.targets[0], 'id', None) == 'PACKAGES']
    check(REF not in packages and packages.get(PROBE) == ('native17', REPORT, 0), 'interval binding')
    return dict(scope='static-public-source-and-profile-check', source=SOURCE,
                source_files=len(FILES), source_digest=SOURCE_DIGEST, mmio_register_window_bytes=512,
                g09_diagnostic=dict(g09, binary=REF), s36_proposed=dict(s36, binary=PROBE, issued=False))


if __name__ == '__main__':
    print(json.dumps(audit(*(Path(v) for v in sys.argv[1:])), indent=2))
