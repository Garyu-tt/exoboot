"""Synthetic G12 metadata and one-shot guards for the dedicated virtual presenter."""
import json
import unittest

import collect_g12_capture as capture
import test_collect_g12_capture as sample
import test_g12_controls as host


VIEW = b'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop\n'
WRONG = [(VIEW, b''), (VIEW, VIEW+VIEW), (VIEW, VIEW+b'gap\n'),
         (b'flip_y=1', b'flip_y=0'), (b'native=720x1280', b'native=1280x720'),
         (b'rotation=0', b'rotation=90'), (b'guest=1280x720', b'guest=720x1280')]
BAD_META = [dict(schema='p1-composed-resource-capture-v1'), dict(view=[720,1280]),
            dict(view=[1280.0,720]), dict(flip_y=0), dict(flip_y=True), dict(rotation=90),
            dict(rotation=0.0), dict(native_width=1280), dict(native_height=720),
            dict(crop=[0,0,1279,720]), dict(crop=[0,0,1280,719])]


class Virtual(sample.Synthetic):
    def validate(self, runner=sample.RUNNER, **fields):
        raw = json.dumps(dict(sample.META,**fields), separators=(',',':')).encode()
        return capture.validate_g12(**dict(sample.fixture(), meta_raw=raw, runner=runner))

    def test_exact_view_and_legacy_refusal(self):
        value = self.validate()
        self.assertEqual(value['presenter']['view'].encode()+b'\n',VIEW)
        self.assertEqual(value['frame']['schema'],'p1-hoag-virtual-capture-v1')
        for old,new in WRONG:
            self.assertIn(old,sample.RUNNER)
            with self.subTest(field=old),self.assertRaises(ValueError):
                self.validate(sample.RUNNER.replace(old,new))
        for fields in BAD_META:
            with self.subTest(fields=fields),self.assertRaises(ValueError):
                self.validate(**fields)
        previous = dict(sample.META, schema='p1-composed-resource-capture-v1', rotation=90)
        del previous['flip_y'],previous['view']
        previous_runner = sample.RUNNER.replace(VIEW,b'').replace(b'rotation=0',b'rotation=90')
        with self.assertRaises(ValueError):
            capture.validate_g12(**dict(sample.fixture(), runner=previous_runner,
                                        meta_raw=json.dumps(previous).encode()))

    def test_nonzero_origin_and_independent_source_flags(self):
        rows = sample.RUNNER.replace(b'size=1280x720',b'size=1399x811')
        for flags in (0,1):
            runner = rows.replace(b'flags=1',b'flags='+str(flags).encode(),1)
            proof = self.validate(runner,crop=[57,38,1280,720])
            self.assertTrue(proof['presenter']['import'].endswith('flags='+str(flags)))
            self.assertEqual(proof['frame']['flip_y'],1)
            for x,y in [(120,38),(57,92),(-1,0),(0,False)]:
                with self.assertRaises(ValueError):
                    self.validate(runner,crop=[x,y,1280,720])
        with self.assertRaises(ValueError):
            self.validate(rows.replace(b'flags=1',b'flags=2'))

    def test_variant_or_overflow_rejected(self):
        # Even two individually plausible variants cannot be spliced.
        response = sample.RUNNER.replace(b'flip_y=1', b'flip_y=0')
        for fields in (dict(flip_y=0),dict(flip_y=1)):
            with self.assertRaises(ValueError):
                self.validate(response,**fields)
        with self.assertRaises(ValueError):
            self.validate(sample.RUNNER.replace(b'flags=1',b'flags=4294967296',1))


class Guard(unittest.TestCase):
    def setUp(self):
        self.target = host.Offline()
        self.addCleanup(self.target.doCleanups)
        self.target.setUp()

    def test_request_refuses_wrong_or_missing_view(self):
        t = self.target
        path = t.s/'runner.log'
        initial = path.read_bytes()
        for old,new in WRONG:
            self.assertIn(old, initial)
            path.write_bytes(initial.replace(old,new))
            t.request_refusal()

    def test_export_refuses_wrong_startup(self):
        t = self.target
        t.completed()
        path = t.s/'runner.log'
        for old,new in WRONG:
            path.write_bytes(sample.RUNNER.replace(old,new))
            t.export_refusal()

    def test_export_refuses_foreign_headers(self):
        t = self.target
        t.completed()
        path = t.c/'frame.json'
        # This shell guard checks the publication prefix only. The Python
        # validator also checks the crop, import, counters and timestamps.
        for change in BAD_META[:-2]:
            path.write_bytes(json.dumps(dict(sample.META,**change),separators=(',',':')).encode())
            t.export_refusal()
