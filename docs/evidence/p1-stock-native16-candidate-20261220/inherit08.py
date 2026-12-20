"""Import only named definitions from public, SHA-pinned candidate sources."""
import ast
import hashlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
EVIDENCE = HERE.parent
PRIOR = 'p1-stock-native15-candidate-20261220'
PHYSICAL = 'p1-g08-native16-physical-20261220'
if not (EVIDENCE/PRIOR).is_dir():
    EVIDENCE = HERE.parents[1]/'exoboot/docs/evidence'

SOURCES = {
    'candidate07.py': 'fbbc83c15438916221bf9e63d7674423343a064ed2d3334c12b648a32d970056',
    'cpu_control07.py': '174a5d6945ba71324c53d2b0472b65fe8a7346c11e4e3d9b574c3d555c56bf7f',
    'pins07.py': 'bb879b6559069e91b3d10d349a02c554ce48a409cfbcff752a667c1f35a7396f',
    'test_candidate07.py': 'f7ee0706537fcd6f599b3b61a80edc878c7b4e486c692f018879e1a2776bf74a',
    'make_launcher.py': '19523266c92b01126f08d43fb2867812224e0d0ce4eb0c0bea25203e3b3241e2',
}


def inherit(name, names, context, *, literals=None):
    """No entry point, historical import or file outside the allowlist is evaluated."""
    pin = SOURCES[name]
    path = EVIDENCE/(PHYSICAL if name == 'make_launcher.py' else PRIOR)/name
    if not path.is_file() or path.is_symlink() or path.stat().st_size > 65536:
        raise ValueError('missing checked source')
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != pin:
        raise ValueError('review changed public source before use')
    wanted = set(names.split())
    found, changed = {}, set()
    for node in ast.parse(data).body:
        if isinstance(node, ast.Assign) and len(node.targets)==1 and isinstance(node.targets[0],ast.Name):
            key = node.targets[0].id
        elif isinstance(node, ast.FunctionDef):
            key = node.name
        else:
            continue
        if key in wanted:
            if key in found or key in context:
                raise ValueError('ambiguous import')
            found[key] = node
            if literals:
                for word in ast.walk(node):
                    if isinstance(word, ast.Constant) and word.value in literals:
                        changed.add(word.value)
                        word.value = literals[word.value]
    if set(found) != wanted or changed != set(literals or {}):
        raise ValueError('incompatible definitions')
    tree = ast.Module(body=list(found.values()), type_ignores=[])
    exec(compile(tree, name, 'exec'), context)
