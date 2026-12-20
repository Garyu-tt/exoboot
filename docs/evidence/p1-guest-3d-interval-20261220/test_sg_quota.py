"""Synthetic SG v2 compatibility tests. No files or guest operations."""
import io
import json
import unittest
from unittest.mock import patch

import check_submits as c
import test_backing as b
import test_submits as t


def row(n, refused=0, cap=33554432, **kwargs):
    marker = f'reject-sg-limit={refused} sg-limit-bytes={cap} last-rejection='.encode()
    return b.row(n, version=2, **kwargs).replace(b'last-rejection=', marker)


def pair(left, right, **flags):
    m, log = t.bundle(t.startup()+t.sample(1)+left, t.sample(2)+right)
    return c.inspect(m, t.BIN, t.ARGV, log, **(flags or {'backing_v2':True}))


def full(n, plus=0, **changes):
    sg, sh = 33554432 + plus, 2097152 + plus//16
    data = dict(shadow_bytes=sh, sg_bytes=sg, total_bytes=sh+sg, peak_shadow_bytes=sh, peak_sg_bytes=sg,
                peak_total_bytes=sh+sg, peak_requested_bytes=sh+sg, max_control_bytes=262176,
                max_attach_bytes=16384, max_shadow_request=16384, max_sg_request=262144,
                attempts=130, completed=129)
    return row(n, **dict(data, **changes))


class Quota(unittest.TestCase):
    def test_exact_v2_only(self):
        self.assertEqual(pair(row(1), row(2)), pair(b.row(1), b.row(2), backing=True))
        self.assertEqual(pair(row(1), row(2)), pair(b'', b'', backing=False))
        for v in (b'', b.row(2), row(2, cap=63), row(2, cap=33554431), row(2, cap=33554433),
                  row(2, cap='033554432'), row(2, cap=1<<64), row(2, refused=1<<64),
                  row(2, calls=1999), row(2, overflow=1), row(2, resets=2), row(2)*2,
                  row(2).replace(b'version=2', b'version=1'), row(2, last_rejection='sg-limit'),
                  row(2, refused=1, attempts=3, last_rejection='sg-limit')):
            with self.assertRaises(ValueError):
                pair(row(1), v)
        for flags in [dict(backing=False), dict(backing=True), dict(backing=True, backing_v2=True),
                      dict(backing_v2=2)]:
            with self.assertRaises(ValueError):
                pair(row(1), row(2), **flags)
        with self.assertRaises(ValueError):
            pair(b.row(1), row(2))

    def test_peak_at_limit_and_refusal(self):
        pair(full(1), full(2))
        with self.assertRaisesRegex(ValueError, 'SG quota or peak'):
            pair(full(1, 16), full(2, 16))
        refusal = dict(refused=1, attempts=131, last_rejection='sg-limit')
        with self.assertRaises(c.SgLimitRefused):
            pair(full(1), full(2, max_attach_bytes=32768, **refusal))
        with self.assertRaises(c.SgLimitRefused):
            pair(full(1, **refusal), full(2, refused=1, attempts=132, reject_invalid=2))
        with self.assertRaisesRegex(ValueError, 'allocation peak'):
            pair(full(1), full(2, max_attach_bytes=32768, max_shadow_request=32768, **refusal))
        with self.assertRaisesRegex(ValueError, 'impossible SG'):
            pair(full(1, -262144), full(2, -262144, **refusal))
        with self.assertRaisesRegex(ValueError, 'last backing rejection'):
            pair(full(1), full(2, refused=1, attempts=131))
        with self.assertRaisesRegex(ValueError, 'counter rollback'):
            pair(full(1, **refusal), full(2, attempts=131, reject_invalid=2))

    def test_context_and_overflow(self):
        for builder, mode in [(b.row, dict(backing=True)), (row, dict(backing_v2=True))]:
            pair(builder(1), builder(2), **mode)
            with self.assertRaisesRegex(ValueError, 'submit exceeds control maximum'):
                pair(builder(1, max_control_bytes=95), builder(2), **mode)
            no_submit = t.startup()+t.sample(1, completed=0, nonempty=0, size=0)+builder(1, max_control_bytes=95)
            m, log = t.bundle(no_submit, t.sample(2)+builder(2))
            c.inspect(m, t.BIN, t.ARGV, log, **mode)
            for bad in (builder(2, overflow=1), builder(2, reject_invalid=c.U64, attempts=c.U64),
                        builder(2, attempts=1<<64), builder(2, peak_requested_bytes=1<<64)):
                with self.assertRaises(ValueError):
                    pair(builder(1), bad, **mode)

    def test_cli(self):
        flag = '--gpu-backing-v2'
        for flags, denied in [([flag], False), ([flag], True), ([flag]*2, False),
                              (['--gpu-backing-v1', flag], False), (['--gpu-backing-v'], False)]:
            right = full(2, refused=1, attempts=131, last_rejection='sg-limit') if denied else full(2)
            m, log = t.bundle(t.startup()+t.sample(1)+full(1), t.sample(2)+right)
            files = {'interval.json':json.dumps(m).encode(), 'runner.log':log, 'argv.nul':t.ARGV}
            argv = ['checker', '.', '--interval-sha256', c.sha(files['interval.json']), '--binary-sha256', t.BIN]
            out, err = io.StringIO(), io.StringIO()
            with patch.object(c, 'read', lambda path, *_: files[path.name]), patch.object(c.sys, 'argv', argv+flags), \
                 patch.object(c.sys, 'stdout', out), patch.object(c.sys, 'stderr', err):
                self.assertEqual(c.main(), int(denied or flags != [flag]))
            self.assertEqual(bool(out.getvalue()), not denied and flags == [flag])
            self.assertEqual('SG quota refusal recorded' in err.getvalue(), denied)
