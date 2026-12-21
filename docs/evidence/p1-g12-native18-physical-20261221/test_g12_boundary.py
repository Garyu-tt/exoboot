"""G12 tests in sealed BusyBox fixtures. Neither the device nor live PIDs are used."""
from pathlib import Path
import os
import unittest

import make_g12 as guest
import test_g12_controls as controls


class Arm(unittest.TestCase):
    def setUp(self):
        self.target=controls.Offline()
        self.addCleanup(self.target.doCleanups)
        self.target.setUp()
        self.path=self.target.s/'runner.log'
        self.base=self.path.read_bytes()
        self.latest=next(line for line in self.base.splitlines()
                         if line.startswith(b'native-presenter frame=3 producer=4 '))
        self.update=self.latest.replace(b'frame=3 producer=4 consumer=4',b'frame=4 producer=5 consumer=5')
        self.update=self.update.replace(b'resource_frames=2',b'resource_frames=3')
        self.assertIn(b'producer=5 consumer=5',self.update)

    def test_intervening_producer_blocks_reservation(self):
        self.path.write_bytes(self.base+self.update+b'\n')
        self.target.request_refusal()

    def test_boundary_itself_must_be_a_resource(self):
        for kind,cause in ((b'cursor',b'cursor'),(b'clear',b'disable')):
            new=self.latest.replace(b'kind=resource cause=flush',b'kind='+kind+b' cause='+cause)
            self.assertNotEqual(self.latest,new)
            self.path.write_bytes(self.base.replace(self.latest,new))
            self.target.request_refusal()

    def test_intervening_swap_after_reservation_blocks_signal(self):
        t=self.target
        mutation="""printf '%s\\n' '"""+self.update.decode('ascii')+"""' >> "$S/runner.log" """
        t.invoke('request',replace=mutation)
        self.assertTrue(t.a.is_dir())
        self.assertFalse(t.signals.exists())
        self.assertFalse((t.a/'signal-status.txt').exists())
        self.path.write_bytes(self.base)
        t.invoke('request')
        self.assertFalse(t.signals.exists())


class Plan(unittest.TestCase):
    def test_server_options_match_record_and_program(self):
        data=Path(os.environ['G12_CPIO']).read_bytes()
        original=guest.original_files(data)[guest.O+'/xorg.sh'].splitlines()
        files=guest.build(data)
        rows=files['xorg.sh'].replace('N="\n"','N="LF"').splitlines()
        self.assertEqual(len(original),len(rows))
        self.assertEqual(original[64], rows[64])
        self.assertEqual(sum('-s 0 -dpms' in line for line in rows),2)
        for i in [165,177]:
            self.assertEqual(rows[i],original[i].replace('-retro','-retro -s 0 -dpms'))
        self.assertEqual(rows[239],original[239])
        self.assertEqual(rows[240],original[240].replace('-timeout 120 ', '-timeout 900 '))
        self.assertEqual(rows[241:],original[241:])
        self.assertNotIn('G12_XORG_SEALED',files['xsetup.txt'])
        for cut in range(len(files["xsetup.txt"])):
            self.assertFalse(files["xsetup.txt"][cut:].startswith("G12_XORG_"))
        self.assertIn('echo G""12_XORG_SEALED)',files['xsetup.txt'])
        for key,text in files.items():
            if key.endswith('.txt'):
                self.assertLessEqual(len(text.encode('ascii')),800)
