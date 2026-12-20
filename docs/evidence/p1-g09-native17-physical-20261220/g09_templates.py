"""Only read SHA-pinned earlier sources. Never read or reuse prior deliveries."""
from pathlib import Path
import ast
import hashlib

HERE = Path(__file__).resolve().parent
EVIDENCE = HERE.parent
if not (EVIDENCE / 'p1-g04-native12-physical-20261220').is_dir():
    # Standalone offline tests beside a separate checkout.
    EVIDENCE = next(p / 'exoboot/docs/evidence' for p in (HERE.parent, HERE.parent.parent, HERE.parents[2])
                    if (p / 'exoboot/docs/evidence/p1-g04-native12-physical-20261220').is_dir())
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


def pure_helpers(name, names, context):
    """Select explicit pure definitions only, with no prior module imports or main."""
    source = ast.parse(prior(name), filename=name)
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
    text = prior(name).replace('G04', 'G09').replace('g04', 'g09')
    if 'G04' in text or 'g04' in text or '07bb8ffa632a4356a37262f90aea9920' in text:
        raise ValueError('foreign run in template')
    if name == 'capture_guards.sh.in':
        old = 'G0[234]_[A-Z0-9_]*REFUSED|G03_|'
        if text.count(old) != 1:
            raise ValueError('guest rejection guard')
        text = text.replace(old, r'G0[23456789]_[A-Z0-9_]*REFUSED|G0[345678]_|\/run\/g0[345678]\/|')
    return text
