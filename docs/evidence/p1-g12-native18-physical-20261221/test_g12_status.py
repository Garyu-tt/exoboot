"""Synthetic cross-checks of the sender, capture awk, and collector. No host actions."""
import json
from pathlib import Path
import subprocess
import unittest
from unittest.mock import patch

import collect_g12_capture as capture
import g12_binding as binding
import g12_templates as templates
import make_g12 as guest
import make_g12_sender as sender
import test_collect_g12_capture as sample
import test_g12_sender as phase

HERE = Path(__file__).resolve().parent
BEGIN, READY, END = phase.INPUT[-3:]
PENDING = [BEGIN, 'X.Org X Server 1.21.1.11', END]
FINAL = [BEGIN, '0', READY, END]


class Status(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        for path, digest in [(phase.BB, '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b'),
                             (phase.LD, 'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647')]:
            binding.require(binding.sha(Path(path).read_bytes()) == digest, 'guest tool changed')
        cls.sender = phase.Sender()
        header = templates.template('capture_guards.sh.in')
        marker = " -v d=/run/p1-g02-original-xorg-01 '\n"
        binding.require(header.count(marker) == 1, 'capture awk')
        cls.awk, end, _ = header.split(marker)[1].partition("' \"$S/serial.log\"")
        binding.require(end, 'capture awk tail')
        before, _, after = sample.SERIAL.partition(b'G02_STATUS_BEGIN\r\n')
        _, sep, rest = after.partition(b'/p1/diag-g02/readiness.sh: OK\r\n')
        binding.require(before and sep and rest, 'synthetic status fixture')
        cls.before, cls.after = before, sep + rest

    def capture_checks(self, raw, expected):
        # Only the read-only awk expression is evaluated, with no shell or file input.
        r = subprocess.run([phase.LD, phase.BB, 'awk', '-v', 'n='+binding.NONCE,
                            '-v', 'lf=1', '-v', 'd='+guest.D, self.awk],
                           input=raw, capture_output=True, timeout=5)
        self.assertEqual((r.returncode, r.stdout, r.stderr), (int(not expected), b'', b''))
        with patch.object(capture, 'HELP_STDERR', sample.HELP_SHA):
            if expected:
                self.assertEqual(capture.guest_evidence(raw)['xdpyinfo_status'], 0)
            else:
                with self.assertRaises(ValueError):
                    capture.guest_evidence(raw)

    def verify(self, rows, ready=False, poll=False):
        prefix = phase.INPUT[:13]+rows
        self.assertEqual(self.sender.allowed('clients', prefix), ready)
        self.assertEqual(self.sender.allowed('status', prefix), poll)
        raw = self.before + b''.join(s.encode('ascii')+b'\r\n' for s in rows) + self.after
        self.capture_checks(raw, ready)

    def test_setup_wire_boundaries(self):
        actual = guest.build(phase.CPIO)['xsetup.txt'].removesuffix('\n')
        self.assertEqual(len(actual),798)
        parts = [actual[:60]]+[actual[i:i+80] for i in range(60,len(actual),80)]
        self.assertEqual(parts[-1], 'G""12_XORG_SEALED)')
        self.assertEqual(phase.INPUT[11],'G12_XORG_SEALED')
        pre = phase.INPUT[:11] + ['skrillex-stock-gpu# '+parts[0],*parts[1:]]
        self.assertFalse(self.sender.allowed('xorg-start',pre))
        self.assertTrue(self.sender.allowed('xorg-start',pre+phase.INPUT[11:12]))
        self.assertFalse(self.sender.allowed('xorg-start',pre+phase.INPUT[11:12]*2))
        real = b'G12_XORG_SEALED'
        wire = b'skrillex-stock-gpu# '+b'\r\r\n'.join(v.encode() for v in parts)+b'\r\n'
        self.assertEqual(sample.SERIAL.count(real),1)
        self.capture_checks(sample.SERIAL.replace(real,wire+real), True)
        self.capture_checks(sample.SERIAL.replace(real,wire), False)
        self.capture_checks(sample.SERIAL.replace(real,wire+real+b'\r\n'+real), False)

    def test_wait_for_third_and_later(self):
        for polls in (0, 1, 2, 3, 8):
            with self.subTest(pending=polls):
                self.verify(PENDING*polls, poll=True)
                self.verify(PENDING*polls+FINAL, ready=True)

    def test_bad_status_after_two_pending(self):
        for x in ([BEGIN], [END], [READY, END], [BEGIN, READY],
                  [BEGIN, BEGIN, END], [BEGIN, READY, READY, END],
                  [BEGIN, READY.replace(binding.NONCE, binding.PREVIOUS_NONCE), END],
                  [BEGIN, READY+' trailing', END], FINAL+PENDING, FINAL+FINAL,
                  FINAL+[BEGIN], FINAL+['G02_XORG_EXIT'], ['G08_XORG_SEALED']+FINAL, ['G09_XORG_SEALED']+FINAL,
                  ['/run/g08/readiness.sh: OK']+FINAL, ['/run/g09/xorg.sh: OK']+FINAL):
            with self.subTest(rows=x):
                self.verify(PENDING*2+x)

    def test_quoted_marker_cannot_grant_ready(self):
        self.verify(PENDING*3+[BEGIN, 'skrillex-stock-gpu# echo '+READY, END], poll=True)

    def test_terminal_status_before_client_seals(self):
        # Preserve the set and order of all marker types, but move the final
        # status terminator into the second manifest. Both checks must reject.
        first, rest = self.after.split(b'\r\n', 1)
        raw = self.before + b'G02_STATUS_BEGIN\r\n' + READY.encode() + b'\r\n'
        self.capture_checks(raw + first + b'\r\nG02_STATUS_END\r\n' + rest, False)

    def test_source_pins_and_unbound_template(self):
        path = HERE/'binding.template.json'
        self.assertEqual(json.loads(path.read_bytes(), object_pairs_hook=binding.pairs),
                         dict.fromkeys(binding.IDENTITY+binding.SERVER+binding.HASHES))
        with self.assertRaises(ValueError):
            binding.load(path)
        self.assertEqual(binding.sha((HERE/'g12_phase.awk').read_bytes()),sender.AWK)
        self.assertEqual(binding.sha(sender.G03.read_bytes()),sender.OLD)
        raw = (HERE/'payloads.json').read_bytes()
        self.assertEqual(binding.sha(raw),'47c53e2bce37ab2d1ebd28acadae468ec953d154d8cabe008abef47de47865df')
        result = json.loads(raw, object_pairs_hook=binding.pairs)
        outputs = guest.build(phase.CPIO)
        self.assertEqual({name: dict(bytes=len(data.encode('ascii')),sha256=guest.digest(data))
                          for name,data in outputs.items()},result)
        for k,h in binding.PAYLOADS.items():
            self.assertEqual(result[k+'.txt']['sha256'],h)
        self.assertEqual(result['status.txt'],dict(bytes=binding.STATUS[0],sha256=binding.STATUS[1]))

    def test_terminal_and_ownership(self):
        old = templates.EVIDENCE/'p1-g09-native17-physical-20261220'/'g09-closure.json'
        raw = old.read_bytes()
        self.assertEqual(binding.sha(raw),'37d9f179c1bb887e1cc61c00b986ca185fef836c0eafd815e64e1af0eebaaae3')
        closed = json.loads(raw,object_pairs_hook=binding.pairs)
        self.assertEqual(closed['terminal_snapshot_sha256'],binding.G09_TERMINAL_SHA)
        self.assertEqual(closed['end_utc'],'2026-12-20T23:26:16Z')
        self.assertEqual(closed['raw_status'],3)
        raw = (templates.EVIDENCE/'p1-g10-native18-physical-20261221'/'g10-closure.json').read_bytes()
        self.assertEqual(binding.sha(raw),'dd4356291410fbfe40e85fe70690b7fae478cf67e5d32f99331e4d57efeba628')
        previous = json.loads(raw,object_pairs_hook=binding.pairs)
        self.assertEqual(previous['terminal_snapshot_sha256'],binding.G10_TERMINAL_SHA)
        self.assertEqual(previous['end_utc'],'2026-12-21T06:10:37Z')
        self.assertEqual(previous['raw_status'],3)
        raw = (templates.EVIDENCE/'p1-g11-native18-physical-20261221'/'g11-terminal.json').read_bytes()
        self.assertEqual(binding.sha(raw),'47a313c45b2ce77e9512d8c4874687c6637590fd9d25e4a6d0b6964a6199ddbb')
        last = json.loads(raw,object_pairs_hook=binding.pairs)
        self.assertEqual(last['terminal_snapshot_sha256'],binding.G11_TERMINAL_SHA)
        self.assertEqual(last['end_utc'],'2026-12-21T12:39:14Z')
        self.assertEqual(last['runner']['capture_outcome'],'request_without_resource')
        self.assertEqual(last['raw_status'],3)
        ok = dict(sample.PINS,runner_starttime=28777577,server_starttime=28777578,
                  start_utc='2026-12-21T12:39:15Z')
        binding.checked(ok)
        for k,t in [('runner_starttime',24785661),('runner_starttime',28777576),
                    ('server_starttime',28777576),('start_utc','2026-12-21T12:39:14Z'),
                    ('http_port',26416),('http_port',26417),('http_port',26418), ('http_port',26419)]:
            with self.assertRaises(ValueError):
                binding.checked(dict(ok,**{k:t}))


if __name__ == '__main__':
    unittest.main()
