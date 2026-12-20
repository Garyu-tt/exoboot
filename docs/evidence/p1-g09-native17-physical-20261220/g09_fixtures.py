"""Historical regression tests with isolated G09 fixtures, never historical runs."""
from string import Template
import shlex

import g09_binding as binding
from g09_templates import prior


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
    raw = raw.replace(b'p1-native12-physical', b'p1-native17-physical')
    raw = raw.replace(b'1536', b'1280').replace(b'--profile16', b'--installed1280')
    binding.require(len(raw) == 773 and binding.sha(raw) == binding.ARGV, 'G09 argv fixture')
    return raw


def adapt(name):
    if name not in {'test_g04.py', 'test_g04_sender.py', 'test_collect_g04_capture.py',
                    'test_g04_controls.py'}:
        raise ValueError('unknown test')
    test = prior(name).replace('g04', 'g09').replace('G04', 'G09')
    test = test.replace('26412', '26417').replace('native12_sha256', 'native17_sha256')
    test = test.replace('2026-12-20T01:00:00Z', '2100-01-01T00:00:00Z')
    test = test.replace('profile=16 ram-mib=1536 kernel=15128968 initrd=9015808', 'hosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 e820-ram=1341784064 kernel=15128968 initrd=9015808 initrd-at=4fb66000')
    if name == 'test_g04.py':
        test = test.replace("'clients.txt'}", "'clients.txt', 'status.txt'}")
    if name == 'test_g04_sender.py':
        test = test.replace('123, 122, 20000000,', '123, 122, 23450103,')
        test = test.replace('s.ARGV]', 's.binding.ARGV]')
        test = test.replace('from verify_g09_xorg import ECHOES',
                            'ECHOES = {"status": s.binding.STATUS}')
    if name == 'test_collect_g04_capture.py':
        test = test.replace("b.sha(b'test-argv')", 'b.ARGV')
        test = test.replace("('http_port', 26403)", "('http_port', 26403), ('http_port', 26412), ('http_port', 26413), ('http_port', 26414), ('http_port', 26415), ('http_port', 26416)")
        test = test.replace("b'G03_XORG_SEALED\\n'):", "b'G03_XORG_SEALED\\n', "
                            "b'G04_XORG_SEALED\\n', b'/run/g04/readiness.sh: OK\\n'):")
    if name == 'test_g04_controls.py':
        test = test.replace("b'test-argv'", "argv_fixture()")
        test = test.replace("SERIAL+b'G03_CARD_RESUME\\n',",
                            "SERIAL+b'G03_CARD_RESUME\\n', SERIAL+b'G04_XORG_SEALED\\n', SERIAL+b'G06_XORG_SEALED\\n',")
        # DrvFS without Linux metadata gives every directory mode 777. Only in
        # the simulated local tests compare against the host fixture's mode.
        test = test.replace("f' = {uid}:700 '", "f' = {uid}:{self.d.stat().st_mode & 0o777:o} '")
        test = 'from g09_fixtures import argv as argv_fixture\n' + test
    return compile(test, 'offline-g09-' + name, 'exec')
