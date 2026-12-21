"""Sealed fixture sources, synthetic archives only. No acquisition and no CLI builds."""
from contextlib import redirect_stdout, redirect_stderr
from io import StringIO
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import check_wide_submits as w

HERE = Path(__file__).resolve().parent
EV = (w.ROOT if 'EXOBOOT_ROOT' in os.environ or (w.ROOT/w.PARSER).is_file()
      else HERE.parents[1]/'exoboot/docs/evidence').resolve()
g = w.source(EV/w.PARSER, w.PARSER_SHA)
with patch.dict(sys.modules, {'check_submits':g}):
    for name,pin in (
        ('test_submits','82cbb2bec51f30810cd051852403a0e702a1e720e483e75e38de0fdd01fda297'),
        ('test_backing','cd3d61ad62cce015190d73fcf243024d31701056effaf1a552dd0738b61cf130'),
        ('test_sg_quota','e387cbe3b67533faade8e7e414239883078e70adaf4b42eac33638ee8df35cc0'),
        ('test_installed','02db05e56ce9f961af916e7e1d91a017363b9076a094b68023992cfde09952eb')):
        sys.modules[name] = w.source((EV/w.PARSER).with_name(name+'.py'), pin)
    t, installed = sys.modules['test_submits'], sys.modules['test_installed']
pins = w.source(EV/'p1-hoag-display-20261221/virtual/review_cli.py',
                'c282a7ff27432883971ec0d061725c1d329b0f56ab1f319107e417b4b38aae86').PINS
old = installed.encode(w.source(EV/w.PLAN, w.PLAN_SHA).profile())
wide = old.replace(b'720x1280:90', b'720x1280:0:wide-y')
header = installed.header(net=False)
view = b'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop\n'
opened = g.OPEN.replace('rotation=90', 'rotation=0').encode()+b'\n'
new = header.replace(g.OPEN.encode()+b'\n', view+opened)
synthetic = g.sha(b'synthetic instrumented wide-y, not an executable')


class Wide(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        mock = patch.object(w, 'BINARY_SHA', synthetic)
        mock.start()
        self.addCleanup(mock.stop)

    def save(self, data=wide, start=new, binary=synthetic, mutate=None, **options):
        meta, _, raw, log = installed.bundle(data, start, binary=binary, **options)
        if mutate:
            mutate(meta)
        def save(name, b):
            (self.folder/name).write_bytes(b)
            return g.sha(b)
        save('argv.nul',raw)
        save('runner.log',log)
        return (self.folder, save('interval.json',json.dumps(meta).encode()), binary,
                save('receipt.json', json.dumps(t.PLASMA).encode()))

    def refuse(self, *args, **kwargs):
        case = self.save(*args, **kwargs)
        with self.assertRaises(ValueError):
            w.archive(*case, evidence=EV)

    def test_exact_selector(self):
        self.assertEqual(w.SELECTOR, '720x1280:0:wide-y')
        self.assertEqual((len(wide), g.sha(wide)), pins[w.SELECTOR])
        self.assertEqual((len(wide), g.sha(wide)), (1046, w.ARGV_SHA))
        self.assertEqual((len(old), g.sha(old)), pins['720x1280:90'])
        self.assertEqual([i for i,(a,b) in enumerate(zip(old.split(b'\0'),wide.split(b'\0'))) if a!=b],[24])

    def test_published_g10_open(self):
        source = EV/'p1-g10-native18-physical-20261221/G10-START-0019.md'
        raw = g.read(source,8192,'2865318f4ac04c0f463929d48394ee68fb377ea8367a0116a04ecf2c078434c0')
        self.assertEqual(raw.count(b'\n'+view+opened),1)
        self.assertEqual((w.VIEW+'\n'+w.OPEN+'\n').encode(),view+opened)

    def test_pins_are_external_to_the_archive(self):
        case = self.save()
        with patch.object(w,'BINARY_SHA',None), self.assertRaises(ValueError):
            w.archive(*case,evidence=EV)
        for binary in ('9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015',
                       '01d3a99667a0439c73ac3722804d84e54f66e6c0a20267021480b598e405513a',
                       '1c6348d5547b4b0415cd146e0f88a628af53f9f1fa90b9b27fbf9a10a2589618'):
            self.refuse(binary=binary)
            self.refuse(binary=binary, mutate=None, start=header, data=old)

    def test_old_independent_and_new_full_archive(self):
        before = g.archive(*self.save(old, header))
        case = self.save()
        with self.assertRaises(ValueError):
            g.archive(*case)
        out = w.archive(*case,evidence=EV)
        self.assertEqual(out['schema'],w.SCHEMA)
        self.assertEqual(out['output'],w.SELECTOR)
        for k in ('runtime_fixed_sha256','pair','inside_receipt_time_bounds','runner_clock_origin_bounds_ns'):
            self.assertEqual(out[k],before[k])
        self.assertEqual(out['inside_receipt_time_bounds']['delta']['nonempty'],2)
        for k in [*g.NO_CLAIMS,'panel_orientation_verified','package_provenance_verified_by_checker']:
            self.assertIs(out[k],False)
        self.assertNotIn('inside_receipt_time_bounds', w.archive(*case[:3],evidence=EV))
        self.assertEqual(g.archive(*self.save(old, header)),before)

    def test_no_capture_and_capture_pid(self):
        capture = g.CAPTURE.format(1234).encode()
        w.archive(*self.save(start=new.replace(capture+b'\n',b'')),evidence=EV)
        self.refuse(start=new.replace(capture,g.CAPTURE.format(1235).encode()))

    def test_mixed_argv_resealed(self):
        self.refuse(old, header)
        self.refuse(old, new)
        self.refuse(wide, header)
        for data in (wide[:-1],wide+b'--net-user\0',wide+b'--gpu-output=720x1280:0:wide-y\0',
                     wide.replace(b'event3',b'event4'),wide.replace(b'8000000\0',b'8000001\0'),
                     wide.replace(b'installed1280',b'profile16'),wide.replace(b'1280:0:wide-y',b'1280:0:wide'),
                     wide.replace(b'720x1280:0:wide-y',b'1280x720:0'),wide.replace(b's36-01',b's36-02')):
            self.assertNotEqual(data,wide)
            self.refuse(data)
        control = wide.replace(b'720x1280:0:wide-y',b'720x1280:0:wide')
        self.assertEqual((len(control),g.sha(control)), pins['720x1280:0:wide'])
        self.refuse(control,new.replace(b'flip_y=1',b'flip_y=0'))

    def test_resealed_view_and_open(self):
        for changed in (opened,view+view+opened,opened+view,view+b'native syncs=2 last_size=5\n'+opened,
                        view.replace(b'flip_y=1',b'flip_y=0')+opened,view.replace(b'-crop',b'')+opened,
                        view.replace(b'1280x720',b'720x1280')+opened,view+opened*2,
                        view+opened.replace(b'rotation=0',b'rotation=90'),
                        view+opened.replace(b'native=720x1280',b'native=1280x720'),
                        view+opened.replace(b'guest=1280x720',b'guest=720x1280')):
            self.refuse(start=new.replace(view+opened,changed))
        self.refuse(start=new+view)

    def test_host_records_and_stock_seals(self):
        for a,b in [(b'software-renderer=0',b'software-renderer=1'), (b'NVIDIA Tegra',b'other renderer'),
                    (b'overlay-cap=134217728',b'overlay-cap=0'),(b'irq=10',b'irq=11')]:
            self.assertIn(a,new)
            self.refuse(start=new.replace(a,b))
        for mutate in [lambda m:m.update(schema='p1-submit-interval-v1'),
                       lambda m:m['installed_inputs']['initrd'].update(bytes=1),
                       lambda m:m['right']['before'].update(state='EXITED'),
                       lambda m:m['left']['after']['identity'].update(host_pid=1235),
                       lambda m:m.update(runtime_fixed_sha256=g.sha(b'substituted')),
                       lambda m:m['left'].update(prefix_sha256=g.sha(b'substituted'))]:
            self.refuse(mutate=mutate)

    def test_rows(self):
        for mode in (1,2):
            self.refuse(mode=mode)
        for tail in (t.sample(2)[:-1], t.sample(2).split(b'gpu-submit-stats')[0],
                     t.sample(3),t.sample(2,resets=2),t.sample(2,nonempty=1,size=8),
                     t.sample(2).replace(b'overflow=0',b'overflow=1')):
            self.refuse(tail=tail)

    def test_cli_and_archive_integrity(self):
        folder, seal, binary, receipt = self.save()
        args = [str(folder),'--evidence',str(EV),'--interval-sha256',seal,'--binary-sha256',binary,
                '--plasma-receipt-sha256',receipt]
        with redirect_stdout(StringIO()) as stdout, redirect_stderr(StringIO()):
            self.assertEqual(w.main(args),0)
            self.assertEqual(json.loads(stdout.getvalue())['schema'],w.SCHEMA)
            self.assertEqual(w.main(args + ['--binary-sha256',binary]),1)
            for name in ('interval.json','argv.nul','runner.log','receipt.json'):
                self.save()
                path = folder/name
                path.write_bytes(path.read_bytes()+b'\n')
                self.assertEqual(w.main(args),1)
