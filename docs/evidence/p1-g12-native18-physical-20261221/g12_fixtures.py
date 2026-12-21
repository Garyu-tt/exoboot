"""Historical regression tests with isolated G12 fixtures, never historical runs."""
from string import Template
import shlex

import g12_binding as binding
from g12_templates import prior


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
    binding.require(len(raw) == 779 and binding.sha(raw) == binding.ARGV, 'G12 argv fixture')
    return raw


def adapt_collector_test(test):
    """Apply once to the test_collect_g04_capture.py branch after its G12 renaming."""
    req = 'native-presenter capture=requested after_frame=3\n'
    imp = 'native-presenter import resource=1 texture=6 size=64x64 format=2 flags=1\n'
    for old, new in [
        (r"baseline_raw=b'3\n'", r"baseline_raw=b'4\n'"),
        ("self.assertIn('producer=3 ', result['presenter']['baseline'])",
         "self.assertIn('producer=4 ', result['presenter']['baseline'])"),
        ("self.assertIn('producer=4 ', result['presenter']['pre_request_resource'])",
         "self.assertNotIn('pre_request_resource', result['presenter'])"),
        (r"b'2\n', b'4\n', b'7\n'", r"b'2\n', b'3\n', b'7\n'"),
        (req + imp, imp + req),
    ]:
        binding.require(test.count(old) == 1, 'baseline fixture anchor')
        test = test.replace(old, new)
    return test


def adapt(name):
    if name not in {'test_g04.py', 'test_g04_sender.py', 'test_collect_g04_capture.py',
                    'test_g04_controls.py'}:
        raise ValueError('unknown test')
    test = prior(name).replace('g04', 'g12').replace('G04', 'G12')
    test = test.replace('26412', '26420').replace('native12_sha256', 'native18_sha256')
    test = test.replace('2026-12-20T01:00:00Z', '2100-01-01T00:00:00Z')
    test = test.replace('profile=16 ram-mib=1536 kernel=15128968 initrd=9015808', 'hosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 e820-ram=1341784064 kernel=15128968 initrd=9015808 initrd-at=4fb66000')
    test = test.replace('23450111','30450111').replace('23450999','30450999').replace('23450112','30450112')
    if name == 'test_g04.py':
        old = '[10, 11, 35, 37, 82, 135, 136, 144]'
        binding.require(test.count(old) == 1 and test.count("'card_transport'") == 4, 'diagnostic assertions')
        test = test.replace(old, '[2, 10, 11, 35, 37, 82, 135, 136, 144, 166, 178, 241]')
        test = test.replace("'card_transport'", "'dc'")
        test = test.replace("'clients.txt'}", "'clients.txt', 'status.txt'}")
    if name == 'test_g04_sender.py':
        test = test.replace('123, 122, 20000000,', '123, 122, 30450103,')
        test = test.replace('s.ARGV]', 's.binding.ARGV]')
        test = test.replace('from verify_g12_xorg import ECHOES',
                            'ECHOES = {"status": s.binding.STATUS}')
    if name == 'test_collect_g04_capture.py':
        line = '        m = c.validate_frame(meta, ppm, runner, 0)'
        if test.count(line) != 1:
            raise ValueError('archived frame test anchor')
        test = test.replace(line, '''        from g12_fixtures import archived_frame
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
        test = test.replace("('http_port', 26403)", "('http_port', 26403), ('http_port', 26412), ('http_port', 26413), ('http_port', 26414), ('http_port', 26415), ('http_port', 26416), ('http_port', 26417), ('http_port', 26418), ('http_port', 26419)")
        test = test.replace("b'G03_XORG_SEALED\\n'):", "b'G03_XORG_SEALED\\n', "
                            "b'G04_XORG_SEALED\\n', b'/run/g04/readiness.sh: OK\\n'):")
        test = adapt_collector_test(test)
        key = r"'preclient-producer.txt': b'3\n'"
        binding.require(test.count(key) == 1, 'collection baseline')
        test = test.replace(key, key.replace('3', '4'))
    if name == 'test_g04_controls.py':
        for old, new in [("base='3'", "base='4'"), ("'03', '2', '4'", "'04', '2', '3'"),
                         (r"read_bytes(), b'3\n'", r"read_bytes(), b'4\n'")]:
            binding.require(test.count(old) == 1, 'control test anchor')
            test = test.replace(old, new)
        intent = r"preclient-producer.txt').write_bytes(b'3\n')"
        repeat = 'data.splitlines()[-1]'
        binding.require(test.count(intent) == test.count(repeat) == 1, 'request fixture')
        test = test.replace(intent, intent.replace('3', '4'))
        test = test.replace(repeat, "next(x for x in data.splitlines() if x.startswith(b'native-presenter frame=3 '))")
        # Run host guards under the separately pinned AMD64 applets as well.
        test = test.replace("self.busy = '/usr/bin/env'", "self.busy = os.environ['G12_TEST_SHIM']")
        test = test.replace("b'test-argv'", "argv_fixture()")
        test = test.replace("SERIAL+b'G03_CARD_RESUME\\n',",
                            "SERIAL+b'G03_CARD_RESUME\\n', SERIAL+b'G04_XORG_SEALED\\n', SERIAL+b'G06_XORG_SEALED\\n',")
        # DrvFS without Linux metadata gives every directory mode 777. Only in
        # the simulated local tests compare against the host fixture's mode.
        test = test.replace("f' = {uid}:700 '", "f' = {uid}:{self.d.stat().st_mode & 0o777:o} '")
        test = 'from g12_fixtures import argv as argv_fixture\n' + test
    return compile(test, 'offline-g12-' + name, 'exec')


def archived_frame(meta, ppm, runner):
    """Run the pinned original-format parser only for the historical G01 test."""
    import ast
    import collect_g12_capture as c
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
