"""Synthetic fifth-row checks. All test inputs remain in memory."""
import io
import json
import unittest
from unittest.mock import patch

import check_submits as c
import test_submits as t


# Exact common AMD64/AArch64 synthetic formatter output. final=1 is not LIVE.
FORMATTER = (
    'gpu-backing-stats version=1 final=1 retired=456 calls=7 shadow-bytes=64 sg-bytes=16 total-bytes=80 '
    'peak-shadow-bytes=64 peak-sg-bytes=16 peak-total-bytes=80 peak-requested-bytes=80 max-control-bytes=96 '
    'max-attach-bytes=64 max-shadow-request=64 max-sg-request=16 attempts=2 completed=1 resets=1 '
    'reject-invalid=1 reject-command-limit=0 reject-request-oom=0 reject-entry-limit=0 reject-resource-limit=0 '
    'reject-total-limit=0 reject-sg-oom=0 reject-shadow-oom=0 reject-backend=0 reject-finish=0 reject-quarantine=0 '
    'last-rejection=invalid quarantined=0 backend-error=0 overflow=0')


def row(n, **changes):
    values = dict(x.split('=') for x in FORMATTER.split()[1:])
    values.update(final=0, retired=n*8000000, calls=n*1000)
    for k, v in changes.items():
        key = k.replace('_', '-')
        if key not in values:
            raise KeyError(key)
        values[key] = v
    return ('gpu-backing-stats ' + ' '.join(f'{k}={v}' for k, v in values.items()) + '\n').encode()


def group(n, **changes):
    return t.sample(n) + row(n, **changes)


LEFT = t.startup() + group(1)
TAIL = b''.join(group(i) for i in range(2, 6))


def verify(left=LEFT, tail=TAIL, *, backing=True, receipt=None):
    m, log = t.bundle(left, tail)
    return c.inspect(m, t.BIN, t.ARGV, log, receipt, backing=backing)


class Backing(unittest.TestCase):
    def bad(self, **kw):
        with self.assertRaises(ValueError):
            verify(**kw)

    def test_exact_formatter_and_unchanged_schemas(self):
        self.assertEqual(list(c.fields(FORMATTER, 'gpu-backing-stats', c.BACKING)), c.BACKING)
        self.bad(tail=t.sample(2) + (FORMATTER+'\n').encode())
        for probe in (None, t.PLASMA):
            four = verify(t.LEFT, t.TAIL, backing=False, receipt=probe)
            five = verify(receipt=probe)
            self.assertEqual(json.dumps(four, sort_keys=True), json.dumps(five, sort_keys=True))
            self.assertEqual(five['pair']['delta']['completed'], 8)
            self.assertNotIn('backing', json.dumps(five))
        self.bad(backing=False)
        self.bad(backing='yes')
        self.bad(left=t.LEFT, tail=t.TAIL)

    def test_cli_explicit_only(self):
        m, log = t.bundle(LEFT, TAIL)
        files = {'interval.json':json.dumps(m).encode(), 'runner.log':log, 'argv.nul':t.ARGV}
        opts = ['check_submits', '.', '--interval-sha256', c.sha(files['interval.json']),
                '--binary-sha256', t.BIN]
        def read(path, size, digest):
            d = files[path.name]
            self.assertLessEqual(len(d), size)
            self.assertEqual(c.sha(d), digest)
            return d
        flag = '--gpu-backing-v1'
        for extra, code in [([], 1), ([flag], 0), ([flag, flag], 1), (['--gpu-b'], 1)]:
            out, err = io.StringIO(), io.StringIO()
            with patch.object(c, 'read', read), patch.object(c.sys, 'argv', opts + extra), \
                 patch.object(c.sys, 'stdout', out), patch.object(c.sys, 'stderr', err):
                self.assertEqual(c.main(), code)
            self.assertEqual(bool(err.getvalue()), bool(code))
            self.assertEqual(bool(out.getvalue()), not code)

    def test_missing_extra_split_corrupt(self):
        self.bad(left=t.LEFT)
        self.bad(tail=TAIL.replace(row(3), b''))
        self.bad(tail=group(2)+row(2))
        self.bad(tail=group(2)[:-1])
        self.bad(tail=row(2)+t.sample(2))
        self.bad(tail=t.sample(2)+b'native syncs=20000 last_size=5\n'+row(2))
        self.bad(left=t.LEFT, tail=row(1)+TAIL)
        self.bad(left=LEFT[:-1], tail=b'\n'+TAIL)
        for before, after in [(b'sg-bytes=16 ', b''), (b'overflow=0', b'overflow=0 overflow=0'),
                              (b'attempts=2 completed=1', b'completed=1 attempts=2'),
                              (b'last-rejection=invalid', b'last-rejection=0'), (b'total-bytes=80', b'total-bytes=080'),
                              (b'shadow-bytes=64', b'shadow-bytes=-1'), (b'overflow=0', b'overflow=0\r')]:
            self.bad(tail=t.sample(2)+row(2).replace(before, after, 1))

    def test_reject_bad_join_counts_and_overflow(self):
        for k, v in [('final',1), ('calls',2001), ('retired',16000001), ('version',2), ('resets',2),
                     ('overflow',1), ('overflow',2), ('attempts',c.U64+1), ('max_control_bytes',c.U64),
                     ('completed',2), ('reject_invalid',0), ('reject_invalid',2), ('last_rejection','none'),
                     ('last_rejection','entry-limit'), ('quarantined',1), ('backend_error',2)]:
            with self.subTest(field=k):
                self.bad(tail=group(2, **{k:v}))
        for reason in ('backend', 'finish', 'quarantine'):
            self.bad(tail=group(2, attempts=3, last_rejection=reason, **{'reject_'+reason:1}))
        self.bad(tail=group(2, attempts=3, reject_request_oom=1))
        self.bad(tail=group(2, attempts=c.U64, reject_invalid=c.U64))
        self.bad(tail=group(2, overflow=1)+group(3))
        self.bad(left=t.startup()+group(1, overflow=1))

    def test_impossible_gauges_peaks_and_history(self):
        for change in [
            dict(total_bytes=81), dict(shadow_bytes=0, total_bytes=16), dict(sg_bytes=0, total_bytes=64),
            dict(shadow_bytes=63, total_bytes=79), dict(peak_shadow_bytes=63),
            dict(peak_total_bytes=79), dict(peak_total_bytes=81, peak_requested_bytes=81),
            dict(peak_requested_bytes=79), dict(peak_requested_bytes=81), dict(max_shadow_request=65),
            dict(max_sg_request=17), dict(max_attach_bytes=63), dict(max_control_bytes=95),
            dict(max_sg_request=16*16385, max_control_bytes=1000000), dict(max_shadow_request=(64<<20)+1),
            dict(peak_shadow_bytes=(256<<20)+1), dict(max_attach_bytes=5*(1<<32)),
            dict(peak_sg_bytes=17), dict(peak_sg_bytes=32), dict(max_attach_bytes=65),
        ]:
            with self.subTest(change=change):
                self.bad(tail=group(2, **change))
        self.bad(tail=group(2, attempts=3, completed=2)+group(3))
        self.bad(tail=group(2, max_control_bytes=97)+group(3))
        self.bad(tail=group(2, attempts=3, reject_command_limit=1, last_rejection='command-limit'))
        self.bad(tail=group(2, attempts=3, reject_total_limit=1, last_rejection='total-limit'))
        self.bad(tail=group(2, attempts=3, reject_resource_limit=1, last_rejection='resource-limit'))
        self.bad(tail=t.sample(2, size=80)+row(2))
        self.bad(tail=t.sample(2, resets=2)+row(2, resets=2))
        self.bad(left=t.startup()+group(1, max_control_bytes=95))

    def test_release_pre_interval_reset_and_noncoincident_peaks(self):
        released = dict(shadow_bytes=0, sg_bytes=0, total_bytes=0)
        verify(tail=group(2, **released))
        # A previous shadow of 64 with one entry was detached. Its successor
        # retained 32 with four entries. Their separate peaks were not concurrent.
        later = dict(shadow_bytes=32, sg_bytes=64, total_bytes=96, peak_sg_bytes=64, peak_total_bytes=96,
                     peak_requested_bytes=96, max_sg_request=64, attempts=3, completed=2)
        verify(tail=group(2, **released)+group(3, **later))
        pre = LEFT + t.sample(2, resets=2) + row(2, resets=2, **released)
        verify(left=pre, tail=t.sample(3, resets=2)+row(3, resets=2, **released))
        self.bad(left=LEFT+t.sample(2, resets=2)+row(2, resets=2),
                 tail=t.sample(3, resets=2)+row(3, resets=2))

    def test_no_attach_and_pending_allocation_failures(self):
        empty = dict(shadow_bytes=0, sg_bytes=0, total_bytes=0, peak_shadow_bytes=0, peak_sg_bytes=0,
                     peak_total_bytes=0, peak_requested_bytes=0, max_attach_bytes=0, max_shadow_request=0,
                     max_sg_request=0, attempts=0, completed=0, reject_invalid=0, last_rejection='none')
        verify(left=t.startup()+group(1, **empty), tail=group(2, **empty))
        sg = dict(empty, attempts=1, max_attach_bytes=64, max_sg_request=16, peak_requested_bytes=16,
                  reject_sg_oom=1, last_rejection='sg-oom')
        sh = dict(sg, attempts=2, peak_sg_bytes=16, peak_total_bytes=16, peak_requested_bytes=80,
                  max_shadow_request=64, reject_shadow_oom=1, last_rejection='shadow-oom')
        verify(left=t.startup()+group(1, **sg), tail=group(2, **sh))
        self.bad(left=t.startup()+group(1, **sg),
                 tail=group(2, **dict(sh, peak_requested_bytes=100)))
        # Declared length can exceed the quota and UINT32_MAX.
        quota = dict(attempts=3, max_attach_bytes=(1<<32)+7, reject_resource_limit=1,
                     last_rejection='resource-limit', peak_sg_bytes=48, peak_total_bytes=112,
                     peak_requested_bytes=112, max_sg_request=32)
        verify(tail=group(2, **quota))
        verify(tail=group(2, **dict(quota, attempts=4, max_control_bytes=(1<<20)+4,
                                   reject_command_limit=1, last_rejection='command-limit')))

    def test_guard_does_not_replace_submission_or_identity_validation(self):
        self.bad(tail=t.sample(2, completed=3, nonempty=1, size=8)+row(2))
        self.bad(tail=group(3))
        self.bad(tail=group(2).replace(b'overflow=0\n', b'overflow=1\n', 1))
        self.bad(tail=group(2).replace(b'resets=1 overflow=0', b'resets=1 overflow=1'))
        self.bad(left=LEFT.replace(b'software-renderer=0', b'software-renderer=1'))
        self.bad(receipt=dict(t.PLASMA, host_pid=4567))
        for change in ('owner', 'hash'):
            m, log = t.bundle(LEFT, TAIL)
            if change == 'owner':
                m['left']['before']['identity']['runner_ino'] += 1
            else:
                m['runtime_fixed_sha256'] = c.sha(b'wrong')
            with self.assertRaises(ValueError):
                c.inspect(m, t.BIN, t.ARGV, log, backing=True)


if __name__ == '__main__':
    unittest.main()
