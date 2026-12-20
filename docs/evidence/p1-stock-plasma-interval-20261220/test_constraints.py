"""Independent synthetic cross-checks for the S36 join. No real archives."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
# Supports a sibling public bundle and the isolated review layout.
if not (HERE/'check_interval.py').is_file():
    sys.path.insert(0,str(HERE.parents[1]/'display/s36-interval'))
import check_interval as c
import test_interval as examples


class Boundaries(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        # Borrow only the public synthetic generator. Never call its setUp,
        # which creates a temporary folder alongside the source under test.
        self.fixture = examples.Joint()
        self.fixture.folder = self.folder

    def bundle(self, **kw):
        base = self.fixture.bundle(**kw)
        self.assertEqual(base['runner_clock_origin_bounds_ns'],[97100000000,99200000000])
        self.seals = self.fixture.seals.copy()
        self.meta = json.loads((self.folder/'interval.json').read_bytes())
        log = (self.folder/'runner.log').read_bytes()
        self.lines = []
        end = 0
        for line in log.splitlines(True):
            self.lines.append((end,line))
            end += len(line)
        self.progress = [pos for pos,line in self.lines if line.startswith(b'progress ')]
        self.progress.append(end)
        self.runtime = [pos for pos,line in self.lines if line.startswith(b'runtime-stats ')]
        self.assertEqual(len(self.runtime),5)
        self.assertEqual(self.progress[1], self.meta['left']['prefix_bytes'])

    def both(self, *, left_after=None, right_before=None):
        p, gpu = examples.p, examples.g
        if left_after is not None:
            self.meta['left']['after']['runner_bytes'] = left_after
        if right_before is not None:
            self.meta['right']['before']['runner_bytes'] = right_before
        data = p.stdout(self.meta)
        (self.folder/'interval.json').write_bytes(data)
        self.seals['interval_sha256'] = p.digest(data)
        a = self.seals
        prefix = p.verify(self.folder,a['link_sha256'],a['receipt_sha256'])
        report = gpu.archive(self.folder,a['interval_sha256'],a['binary_sha256'],a['receipt_sha256'],
                             backing=a['backing']==1,backing_v2=a['backing']==2)
        # Reject only the joint inconsistency. Both input parsers must accept,
        # and both output files must be exact current CLI bytes.
        self.assertTrue(prefix['compatible'])
        self.assertEqual(report['inside_receipt_time_bounds']['delta']['nonempty'],2)
        (self.folder/'prefix.json').write_bytes(p.stdout(prefix))
        (self.folder/'submits.json').write_bytes(p.stdout(report))

    def refused(self, **kw):
        self.both(**kw)
        with self.assertRaises(ValueError):
            c._interval(**self.seals)

    def test_right_visible_at_left_after(self):
        self.bundle()
        self.refused(left_after=self.progress[5])

    def test_no_growth_until_right_before(self):
        self.bundle()
        self.refused(right_before=self.progress[1])

    def test_individually_consistent_but_disjoint(self):
        self.bundle()
        # The second clock is known by 100.2. The fifth is not read by 104.1.
        self.refused(left_after=self.runtime[2],right_before=self.runtime[3])

    def test_conflict_requires_serial_and_runner(self):
        self.bundle(boot=98500000000)
        self.assertTrue(c._interval(**self.seals)['compatible'])
        # The fifth callback must begin after 104.1, so origin >= 99.1.
        self.refused(right_before=self.runtime[3])

    def test_first_runtime_byte_has_an_existing_timestamp(self):
        self.bundle()
        # A partial fourth runtime row is visible at 100.2. The existing
        # lower bound makes its timestamp at least 101.1.
        self.refused(left_after=self.runtime[3]+1)

    def test_exact_before_suffix_and_backing(self):
        for mode in (0,1,2):
            with self.subTest(mode=mode):
                self.bundle(mode=mode)
                self.refused(right_before=self.runtime[2])

    def test_before_incomplete_callback(self):
        for mode in (0,1,2):
            with self.subTest(mode=mode):
                self.bundle(mode=mode)
                # The last newline of the third group's GPU or backing line
                # has not been written yet. Clock 4 still lies in the future.
                self.refused(right_before=self.progress[3]-1)

    def test_progress_must_finish_before_clock(self):
        self.bundle()
        # The fourth progress line is missing its LF. Clock 4 must follow.
        self.refused(right_before=self.runtime[3]-1)

    def test_second_progress_not_yet_visible(self):
        self.bundle()
        # At 100.1 even progress 2 has not appeared, hence clock 2 >= 100.1.
        # At 100.2 the first byte of runtime 3 means clock 3 <= 100.2.
        # Their measured separation is 1 s.
        self.refused(left_after=self.runtime[2]+1)

    def test_possible_growth_in_a_partial_callback(self):
        for mode in (0,1,2):
            for change in ('after','before'):
                with self.subTest(mode=mode,change=change):
                    self.bundle(mode=mode)
                    if change == 'after':
                        # The third progress line can precede its clock read.
                        self.both(left_after=self.runtime[2])
                    else:
                        self.both(right_before=self.runtime[3])
                    self.assertTrue(c._interval(**self.seals)['compatible'])

    def test_interval_mismatch_and_changed_report_bytes(self):
        self.bundle()
        self.both()
        result = c._interval(**self.seals)
        pair = result['device_submits_before_reply']
        self.assertEqual((pair['first_group'],pair['last_group']),(3,4))
        for filename in ('prefix.json','submits.json'):
            path = self.folder/filename
            data = path.read_bytes()
            # Same JSON object, different bytes.
            path.write_bytes(json.dumps(json.loads(data),sort_keys=True).encode())
            with self.assertRaises(ValueError):
                c._interval(**self.seals)
            path.write_bytes(data)
        for filename in ('serial.log','runner.log','argv.nul'):
            path = self.folder/filename
            data = path.read_bytes()
            path.write_bytes(b'!'+data[1:])
            with self.assertRaises(ValueError):
                c._interval(**self.seals)
            path.write_bytes(data)


if __name__ == '__main__':
    unittest.main()
