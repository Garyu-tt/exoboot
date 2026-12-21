"""Only read SHA-pinned earlier sources. Never read or reuse prior deliveries."""
from pathlib import Path
import ast
import hashlib

HERE = Path(__file__).resolve().parent
import os
EVIDENCE = (Path(os.environ['EXOBOOT_ROOT']).resolve() / 'docs/evidence'
            if 'EXOBOOT_ROOT' in os.environ else HERE.parent)
PINS = {
    'launch_stock_gpu_g04.sh': 'ac424a745d3c9350aa7cdfc0ecddc7bfdcb963176ecb781e15d3e113a7752ba2',
    'test_g04_sender.py': '140d4cf8b3202cfc48038c91f7b94e2582e98307aed4c8cbb771e032058ed83f',
    'collect_g04_capture.py': '6b97ca7fbe34ed4ec4e64a766ed87eb0328d267e0f65aa7eef1a0542279a9563',
    'make_g04.py': '65806f451fbbdadb13fdd8ef2121681313b290672938050ce71163e52b9fbb01',
    'capture_guards.sh.in': '444dc743b687d94f73168047a1e814275fc55b08e4a245f8b9142e5e11367ee4',
    'request_g04_capture_once.sh.in': 'cfbe7f9117c5728b3d261c55c17423c0d5e78be452541f8e08e010dd79d68539',
    'export_g04_capture_once.sh.in': '109131dfda1df20697d012d368ddce288d33c21975e952786dbeaced531d0ce0',
    'test_g04.py': '91b93322d81a014155cf00701b7ae82c95f2f2faf15f1b6b708abd6296047791',
    'test_collect_g04_capture.py': '5edffbeb567310b7f99d3661e7e9b701fb332b1a53a74f98e39a702ac2d5b6df',
    'test_g04_controls.py': 'f5fa2dd166c7a10c94b1bd1487a04ca1e4f26e96fcbf65925ae84cb92ce153d1',
}


def prior(name):
    path = EVIDENCE / 'p1-g04-native12-physical-20261220' / name
    raw = path.read_bytes()
    if path.is_symlink() or hashlib.sha256(raw).hexdigest() != PINS[name]:
        raise ValueError('prior source seal '+name)
    return raw.decode('ascii')


FRAME_EDITS = [("'schema': 'p1-composed-resource-capture-v1'",
  "'schema': 'p1-hoag-virtual-capture-v1', 'view': [1280, 720], 'flip_y': 1"),
 ("'rotation': 90", "'rotation': 0"),
 ("    require(m.get('cause')",
  "    require(all(type(v) is int for v in m['view']), 'virtual view types')\n"
  "    require(m.get('cause')"),
 ("m['crop'][2] > 0 and m['crop'][3] > 0", "m['crop'][2:] == [1280, 720]"),
 ('rotation=90 ', 'rotation=0 '),
 ('flags <= U32', 'flags in (0, 1)'),
 ('    require(rows.index(OPEN) <',
  "    view = 'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 "
  "filter=linear-full-nearest-crop'\n"
  "    require([r for r in rows if r.startswith('native-presenter view')] == "
  '[view] and\n'
  "            rows.index(view)+1 == rows.index(OPEN), 'virtual presenter "
  "mode')\n"
  '    require(rows.index(OPEN) <'),
 ("proof = {'open': OPEN,", "proof = {'view': view, 'open': OPEN,"),
 ("            require((baseline == 0 or 'baseline' in proof) and 'pre_request_resource' in proof,\n                    'no post-baseline resource before request')", "            require(baseline > 0 and 'baseline' in proof and producer == baseline,\n                    'request was not accepted on the certified baseline')"),
 ("            if not armed and producer > baseline and kind == 'resource':\n                proof['pre_request_resource'] = row\n            # Native12 captures only the first scanout/flush after the request.", "            require(armed or producer <= baseline, 'late request')\n            # G12 captures the first resource presentation after the baseline.")]
SHELL_EDITS = {'capture_guards.sh.in': [('G0[234]_[A-Z0-9_]*REFUSED|G03_|',
                           '(G0[23456789]|G10|G11|G12)_[A-Z0-9_]*REFUSED|(G0[3456789]|G10|G11)_|\\/run\\/(g0[3456789]|g10|g11)\\/|')],
 'export_g04_capture_once.sh.in': [('^{"schema":"p1-composed-resource-capture-v1","kind":"resource",',
                                    '^{"schema":"p1-hoag-virtual-capture-v1","view":\\[1280,720\\],"flip_y":1,"kind":"resource","cause":"[a-z]*","native_width":720,"native_height":1280,"rotation":0,'),
                                   ('    /^native-presenter capture=/ {',
                                    '    /^native-presenter view/ {\n'
                                    '        if (++views!=1 || '
                                    '$0!="native-presenter '
                                    'view=hoag-virtual-v1 virtual=1280x720 '
                                    'flip_y=1 '
                                    'filter=linear-full-nearest-crop") bad=1\n'
                                    '        view_nr=NR\n'
                                    '    }\n'
                                    '    /^native-presenter open / {\n'
                                    '        if (++opens!=1 || views!=1 || '
                                    'NR!=view_nr+1 || $0!="native-presenter '
                                    'open native=720x1280 guest=1280x720 '
                                    'rotation=0 vendor=NVIDIA Corporation '
                                    'renderer=NVIDIA Tegra X1 (rev B) '
                                    '(nvgpu)/integrated cpu_upload=0 '
                                    'readback=0") bad=1\n'
                                    '    }\n'
                                    '    /^native-presenter capture=/ {\n'
                                    '        if (opens!=1) bad=1'),
                                   ('END{exit(bad || n!=3',
                                    'END{exit(bad || opens!=1 || views!=1 || '
                                    'n!=3')],
 'request_g04_capture_once.sh.in': [
     ('if(p[2]+0==base+0)seen++', 'if(p[2]+0>base+0)bad=1\n        if(p[2]+0==base+0)seen++'),
     ('if(seen && p[2]+0>base+0 && $8==', 'if(p[2]+0==base+0 && $8=='),
     ('    /^native-presenter capture=/ {',
                                     '    /^native-presenter view/ {\n'
                                     '        if (++views!=1 || '
                                     '$0!="native-presenter '
                                     'view=hoag-virtual-v1 virtual=1280x720 '
                                     'flip_y=1 '
                                     'filter=linear-full-nearest-crop") bad=1\n'
                                     '        view_nr=NR\n'
                                     '    }\n'
                                     '    /^native-presenter open / {\n'
                                     '        if (++opens!=1 || views!=1 || '
                                     'NR!=view_nr+1 || $0!="native-presenter '
                                     'open native=720x1280 guest=1280x720 '
                                     'rotation=0 vendor=NVIDIA Corporation '
                                     'renderer=NVIDIA Tegra X1 (rev B) '
                                     '(nvgpu)/integrated cpu_upload=0 '
                                     'readback=0") bad=1\n'
                                     '    }\n'
                                     '    /^native-presenter capture=/ {\n'
                                     '        if (opens!=1) bad=1'),
                                    ('END{exit(bad || configured!=1',
                                     'END{exit(bad || opens!=1 || views!=1 || '
                                     'configured!=1')]}

def adapt(raw, edits):
    for old, new in edits:
        if raw.count(old) != 1:
            raise ValueError('virtual source anchor')
        raw = raw.replace(old, new)
    return raw


def pure_helpers(name, names, context):
    """Select explicit pure definitions only, with no prior module imports or main."""
    text = prior(name)
    if name == 'collect_g04_capture.py':
        text = adapt(text, FRAME_EDITS)
    source = ast.parse(text, filename=name)
    selected = []
    for node in source.body:
        if isinstance(node, ast.FunctionDef):
            key = node.name
        elif isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            key = node.targets[0].id
        else:
            continue
        if key in names:
            selected.append(node)
    tree = ast.Module(body=selected, type_ignores=[])
    namespace = dict(context)
    exec(compile(tree, name, 'exec'), namespace)
    if set(namespace) != set(names) | set(context) | {'__builtins__'}:
        raise ValueError('unexpected helper globals')
    return tuple(namespace[k] for k in names)


def template(name):
    # Only the three fixed fragments may enter a generated shell file.
    if name not in {'capture_guards.sh.in', 'request_g04_capture_once.sh.in',
                    'export_g04_capture_once.sh.in'}:
        raise ValueError('unknown shell template')
    text = prior(name).replace('G04', 'G12').replace('g04', 'g12')
    if 'G04' in text or 'g04' in text or '07bb8ffa632a4356a37262f90aea9920' in text:
        raise ValueError('foreign run in template')
    return adapt(text, SHELL_EDITS[name])
