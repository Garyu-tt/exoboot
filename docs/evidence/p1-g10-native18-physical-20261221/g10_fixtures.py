"""Historical regression tests with isolated G10 fixtures, never historical runs."""
from string import Template
import shlex

import g10_binding as binding
from g10_templates import prior


def argv():
    # Parse the fixed argument list as data. Never invoke a launcher.
    text = prior('launch_stock_gpu_g04.sh')
    env = {}
    for pair in text[text.index('B=/p0'):text.index('die()')].splitlines():
        key, value = pair.split('=', 1)
        env[key] = Template(value).substitute(env)
    fragment = text.split('    set -- ', 1)[1].split('    printf', 1)[0].replace('\\\n', '')
    raw = b''.join(Template(token).substitute(env).encode('ascii') + b'\0' for token in shlex.split(fragment))
    binding.require(binding.sha(raw) == 'a5f7e9604edf7da0337f592525be16b18132fe9eadecd13bb1beb95331a4241e', 'G04 argv fixture')
    raw = raw.replace(b'p1-native12-physical', b'p1-native18-physical')
    raw = raw.replace(b'1536', b'1280').replace(b'--profile16', b'--installed1280')
    raw = raw.replace(b'--gpu-output=720x1280:90', b'--gpu-output=720x1280:0:wide-y')
    binding.require(len(raw) == 779 and binding.sha(raw) == binding.ARGV, 'G10 argv fixture')
    return raw


def adapt(name):
    if name not in {'test_g04.py', 'test_g04_sender.py', 'test_collect_g04_capture.py',
                    'test_g04_controls.py'}:
        raise ValueError('unknown test')
    test = prior(name).replace('g04', 'g10').replace('G04', 'G10')
    test = test.replace('26412', '26418').replace('native12_sha256', 'native18_sha256')
    test = test.replace('2026-12-20T01:00:00Z', '2100-01-01T00:00:00Z')
    test = test.replace('profile=16 ram-mib=1536 kernel=15128968 initrd=9015808', 'hosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 e820-ram=1341784064 kernel=15128968 initrd=9015808 initrd-at=4fb66000')
    test = test.replace('23450111','25450111').replace('23450999','25450999').replace('23450112','25450112')
    if name == 'test_g04.py':
        test = test.replace("'clients.txt'}", "'clients.txt', 'status.txt'}")
    if name == 'test_g04_sender.py':
        test = test.replace('123, 122, 20000000,', '123, 122, 25450103,')
        test = test.replace('s.ARGV]', 's.binding.ARGV]')
        test = test.replace('from verify_g10_xorg import ECHOES',
                            'ECHOES = {"status": s.binding.STATUS}')
    if name == 'test_collect_g04_capture.py':
        line = '        m = c.validate_frame(meta, ppm, runner, 0)'
        if test.count(line) != 1:
            raise ValueError('archived frame test anchor')
        test = test.replace(line, '''        from g10_fixtures import archived_frame
        m = archived_frame(meta, ppm, runner)
        with self.assertRaisesRegex(ValueError, 'metadata schema'):
            c.validate_frame(meta, ppm, runner, 0)''')
        test = test.replace("schema='p1-composed-resource-capture-v1'",
                            "schema='p1-hoag-virtual-capture-v1', view=[1280,720], flip_y=1")
        test = test.replace('rotation=90','rotation=0')
        test = test.replace('native-presenter open native=',
                            'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 '
                            'filter=linear-full-nearest-crop\nnative-presenter open native=')
        test = test.replace("b.sha(b'test-argv')", 'b.ARGV')
        test = test.replace("('http_port', 26403)", "('http_port', 26403), ('http_port', 26412), ('http_port', 26413), ('http_port', 26414), ('http_port', 26415), ('http_port', 26416), ('http_port', 26417)")
        test = test.replace("b'G03_XORG_SEALED\\n'):", "b'G03_XORG_SEALED\\n', "
                            "b'G04_XORG_SEALED\\n', b'/run/g04/readiness.sh: OK\\n'):")
    if name == 'test_g04_controls.py':
        # Run host guards under the separately pinned AMD64 applets as well.
        test = test.replace("self.busy = '/usr/bin/env'", "self.busy = os.environ['G10_TEST_SHIM']")
        test = test.replace("b'test-argv'", "argv_fixture()")
        test = test.replace("SERIAL+b'G03_CARD_RESUME\\n',",
                            "SERIAL+b'G03_CARD_RESUME\\n', SERIAL+b'G04_XORG_SEALED\\n', SERIAL+b'G06_XORG_SEALED\\n',")
        # DrvFS without Linux metadata gives every directory mode 777. Only in
        # the simulated local tests compare against the host fixture's mode.
        test = test.replace("f' = {uid}:700 '", "f' = {uid}:{self.d.stat().st_mode & 0o777:o} '")
        test = 'from g10_fixtures import argv as argv_fixture\n' + test
    return compile(test, 'offline-g10-' + name, 'exec')


def archived_frame(meta, ppm, runner):
    """Run the pinned original-format parser only for the historical G01 test."""
    import ast
    import collect_g10_capture as c
    names = {'validate_frame', 'validate_presenter', 'CONFIG', 'IMPORT', 'FRAME', 'OPEN', 'KINDS'}
    source = ast.parse(prior('collect_g04_capture.py'))
    nodes = []
    for node in source.body:
        if isinstance(node, ast.FunctionDef) and node.name in names:
            nodes.append(node)
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(
                node.targets[0], ast.Name) and node.targets[0].id in names:
            nodes.append(node)
    context = {k: getattr(c, k) for k in ('HEADER','PIXELS','U32','require','pairs',
                                          'uint','lines','re','json')}
    expected = names | set(context) | {'__builtins__'}
    exec(compile(ast.Module(body=nodes, type_ignores=[]), 'historical-frame-only', 'exec'), context)
    if set(context) != expected or len(nodes) != len(names):
        raise ValueError('unexpected historical parser')
    return context['validate_frame'](meta, ppm, runner, 0)
