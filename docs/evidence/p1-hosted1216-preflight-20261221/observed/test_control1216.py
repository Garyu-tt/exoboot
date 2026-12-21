"""Synthetic records only. Deliberately abbreviated fixture rows never pass the public pin."""
from pathlib import Path
import os
import tempfile
import unittest
from unittest.mock import patch

import check_control1216 as check

FIXTURE1280 = '6656191df3aeaa5110126e0a1dff7b274c57b84622a55a46578ccb00da9289b0'
LITERAL = (b'hosted-layout=installed1216 installer-capable=0 ram-mib=1216 mapped=1275068416 '
           b'e820-ram=1274675200 kernel=15128968 initrd=38792704 initrd-at=49f01000')


def sample(delay=0):
    rows = ['fixture', LITERAL.decode()]
    for i, n in enumerate((1, 2, 3, 4, 4)):
        final = int(i == 4)
        p = f'retired={65536*n} calls={8*n}'
        if not final:
            rows.append(f'progress {p} rip=0000000000112233')
        rows.append(f'runtime-stats final={final} mode=native elapsed-ns={delay+i+1} clock-valid=1 '
                    f'{p} rip=0000000000112233 results={8*n} native-blocks=22 cache-hits=8 '
                    'counter-overflow=0 status=6 accounting-fault=0')
        rows.append(f'fixed-cache-stats version=2 final={final} {p} lookups=22 overflow=0')
    rows.extend(['stop=guest instruction budget exhausted rip=0000000000112233 retired=262144 '
                 'opcode=0 memory=0000000000000000 port=0000 calls=32 rcx=0000000000000000',
                 'virtio-blk read=0 written=0 guest-flushes=0'])
    return ('\n'.join(rows)+'\n').encode()


class Fixture(unittest.TestCase):
    def setUp(self):
        stub = patch.object(check, 'NORMAL1280', FIXTURE1280)
        stub.start()
        self.addCleanup(stub.stop)

    def test_strict_projection(self):
        clean = check.normalized(sample())
        self.assertIn(LITERAL+b'\n', clean)
        self.assertEqual(clean.count(b' elapsed-ns=0 '), 5)
        self.assertEqual(clean, check.normalized(sample(100)))

    def test_timing(self):
        for value in (b'0', b'02', b'+2', b'1', b'3', b'4', b'', b'18446744073709551616'):
            with self.subTest(value=value), self.assertRaises(ValueError):
                check.normalized(sample().replace(b'elapsed-ns=2 ', b'elapsed-ns='+value+b' '))
        with self.assertRaises(ValueError):
            check.normalized(sample((1 << 64)-5))

    def test_wrong_layout_or_changed_record(self):
        changes = [(LITERAL, check.LAYOUT1280), (LITERAL, LITERAL+b'\n'+LITERAL),
                   (LITERAL, b''), (b'installed1216', b'profile16'), (b'ram-mib=1216', b'ram-mib=1280'),
                   (b'49f01000', b'4df01000'), (b'1275068416', b'1342177280'),
                   (b'1274675200', b'1341784064'), (b'kernel=15128968', b'kernel=1'),
                   (b'initrd=38792704', b'initrd=1'), (b'calls=32', b'calls=31'),
                   (b'retired=262144', b'retired=262143'), (b'final=1', b'final=0'),
                   (b'cache-hits=8', b'cache-hits=7'), (b'lookups=22', b'lookups=23'),
                   (b'0000000000112233', b'0000000000112234'), (b'clock-valid=1', b'clock-valid=0'),
                   (b'accounting-fault=0', b'accounting-fault=1'), (b'written=0', b'written=1'),
                   (b'fixture', b'fixture\nnet-user ...'), (b'fixture', b'fixture\ngpu-submit-stats ...')]
        for old, new in changes:
            self.assertIn(old, sample())
            with self.subTest(field=old), self.assertRaises(ValueError):
                check.normalized(sample().replace(old, new, 1))
        for data in (b'', sample()[:-1], sample()+b'\n', b'X'*32768+b'\n'):
            with self.assertRaises(ValueError):
                check.normalized(data)

    def test_directory_checks_and_pair(self):
        small = {'initrd.expanded': (14, 'e75d369253f8fbba76f7c0546fd31bc16d14b927e68888892cb1366187aa2237'),
                 'new-stock.cow': (11, '24d2194600782ef65a361bfc7a92be63192a6970f950f27250882150df566423')}
        with tempfile.TemporaryDirectory() as name, patch.dict(check.FILES, small):
            left, right = Path(name)/'left', Path(name)/'right'
            for delay, path in enumerate((left, right)):
                path.mkdir()
                (path/'runner.log').write_bytes(sample(delay))
                (path/'guest.log').write_bytes(b'')
                (path/'status.txt').write_bytes(b'3\n')
                (path/'initrd.expanded').write_bytes(b'fixture initrd')
                (path/'new-stock.cow').write_bytes(b'fixture cow')
            self.assertEqual(len(check.review(left)['outputs']), 1)
            self.assertEqual(len(check.review(left, right)['outputs']), 2)
            for key, wrong in [('initrd.expanded', b'fixture initrD'), ('new-stock.cow', b'fixture coW'),
                               ('guest.log', b'x'), ('status.txt', b'0\n'), ('runner.log', sample())]:
                file = right/key
                original = file.read_bytes()
                file.write_bytes(wrong)
                with self.subTest(file=key), self.assertRaises(ValueError):
                    check.review(left, right)
                file.write_bytes(original)
            with self.assertRaises(ValueError):
                check.review(left, left)
            (right/'new-stock.cow').unlink()
            os.link(left/'new-stock.cow', right/'new-stock.cow')
            with self.assertRaises(ValueError):
                check.review(left, right)


class Production(unittest.TestCase):
    def test_fixture_refused(self):
        self.assertEqual(check.NORMAL1280, '9fd2e0d6596b853bc5f94afd928e257dabfe034ec1b66aba9424886d21ebc14e')
        with self.assertRaisesRegex(ValueError, 'projection mismatch'):
            check.normalized(sample())


if __name__ == '__main__':
    unittest.main()
