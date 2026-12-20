"""Synthetic cross-checks of the sender, capture awk, and collector. No host actions."""
import json
from pathlib import Path
import subprocess
import unittest
from unittest.mock import patch

import collect_g08_capture as capture
import g08_binding as binding
import g08_templates as templates
import make_g08 as guest
import make_g08_sender as sender
import test_collect_g08_capture as sample
import test_g08_sender as phase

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
                  FINAL+[BEGIN], FINAL+['G02_XORG_EXIT'], ['G07_XORG_SEALED']+FINAL,
                  ['/run/g07/readiness.sh: OK']+FINAL):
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
        self.assertEqual(binding.sha((HERE/'g08_phase.awk').read_bytes()),sender.AWK)
        self.assertEqual(binding.sha(sender.G03.read_bytes()),sender.OLD)
        raw = (HERE/'payloads.json').read_bytes()
        self.assertEqual(binding.sha(raw),'d6f243676e5ac7ddf8fca59153ecf0be770dd61f53910dfb501d903c4b760e67')
        result = json.loads(raw, object_pairs_hook=binding.pairs)
        outputs = guest.build(phase.CPIO)
        self.assertEqual({name: dict(bytes=len(data.encode('ascii')),sha256=guest.digest(data))
                          for name,data in outputs.items()},result)
        for k,h in binding.PAYLOADS.items():
            self.assertEqual(result[k+'.txt']['sha256'],h)
        self.assertEqual(result['status.txt'],dict(bytes=binding.STATUS[0],sha256=binding.STATUS[1]))

    def test_terminal_and_ownership(self):
        old = templates.EVIDENCE/'p1-g07-native15-physical-20261220'/'g07-closure.json'
        raw = old.read_bytes()
        self.assertEqual(binding.sha(raw),'ecff35511e9c6026943732ce9778bb57c1efbddccf2d12a6b8ab693cf509e3df')
        closed = json.loads(raw,object_pairs_hook=binding.pairs)
        self.assertEqual(closed['terminal_snapshot_sha256'],binding.G07_TERMINAL_SHA)
        self.assertEqual(closed['end_utc'],'2026-12-20T13:51:36Z')
        self.assertEqual(closed['raw_status'],3)
        ok = dict(sample.PINS,runner_starttime=21737812,server_starttime=21737813,
                  start_utc='2026-12-20T13:51:37Z')
        binding.checked(ok)
        for k,t in [('runner_starttime',21733743),('runner_starttime',21737811),
                    ('server_starttime',21737811),('start_utc',closed['end_utc']),
                    ('http_port',26415)]:
            with self.assertRaises(ValueError):
                binding.checked(dict(ok,**{k:t}))


if __name__ == '__main__':
    unittest.main()
