"""Synthetic-only Native17 tests and read-only public metadata. No launch or compilation."""
import copy
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import candidate09 as c
import cpu_control09 as cpu
import pins09 as p
from inherit09 import EVIDENCE, PRIOR, inherit

inherit('test_candidate07.py', 'simulated commands manifests', globals())


def encoded(record):
    return json.dumps(record, sort_keys=True).encode('ascii')


class Contract(unittest.TestCase):
    def setUp(self):
        deny = patch('subprocess.Popen', side_effect=AssertionError('unexpected process launch'))
        deny.start()
        self.addCleanup(deny.stop)
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.physical = p.parse(p.seal(EVIDENCE/c.G09,c.PHYSICAL))
        self.legacy = c.legacy(EVIDENCE)

    def test_exact_six_receipts(self):
        c.validate_physical(self.physical)
        controls = self.physical['controls']
        self.assertEqual(len(controls),6)
        self.assertEqual(controls[4]['name'],'x64_movlhps_regression')
        self.assertEqual(controls[4]['stdout']['bytes'],75)
        self.assertEqual(c.CONTROLS[-1], 'rotate_byte_controls')
        self.assertEqual(controls[-1]['name'], 'x64_rotate_byte_regression')
        self.assertEqual(controls[-1]['run'], 'rotate-byte-01')
        self.assertEqual(controls[-1]['stdout']['bytes'], 69)
        self.assertEqual(controls[-1]['binary']['bytes'], 1129304)
        self.assertEqual(controls[-1]['binary']['sha256'],
                         '4f8d2b3ce58a42600f2548f27701ca0f197164b16fd07fb8f656e8adb1bf78ea')
        for i in range(6):
            for field,value in [('status',False), ('status',1), ('run','other'), ('name','other'),
                                ('extra', True), ('binary', controls[(i+1) % 6]['binary']),
                                ('binary', dict(bytes=True, sha256=p.sha(b'x'))),
                                ('binary', dict(bytes=1024, sha256='0'*64)),
                                ('stderr',dict(bytes=1,sha256=p.sha(b'x'))),
                                ('stdout',dict(bytes=0,sha256=p.sha(b'')))]:
                bad=copy.deepcopy(self.physical)
                bad['controls'][i][field]=value
                with self.subTest(case=i,key=field),self.assertRaises(ValueError):
                    c.validate_physical(bad)
            with self.assertRaises(ValueError):
                c.validate_physical(dict(self.physical,controls=controls[:i]+controls[i+1:]))
        with self.assertRaises(ValueError):
            c.validate_physical(dict(self.physical,controls=controls[::-1]))
        with self.assertRaises(ValueError):
            c.validate_physical(dict(self.physical,source='4e985fba8565c2a4dc59bc5fed15eabe93185793'))

    def test_reference_receipt(self):
        old = dict(exoboot_source=dict(tree='example tree'),native_source_archive_sha256=p.sha(b'export'))
        receipt = dict(skrillex_commit=p.SOURCE, skrillex_tree=p.TREE, exoboot_commit=c.EXPORT,
                       exoboot_tree='example tree', physical_execution=False,
                       sha256=c.REFERENCE_PACKAGE, bytes=8155796, binary_sha256=p.REFERENCE,
                       binary_bytes=668464, native_source_archive_sha256=p.sha(b'export'),
                       manifest_sha256=c.REFERENCE_MANIFEST, fixed_cache_diagnostics_version=2,
                       with_installed1280=True, cpu_profile='experimental-amd64-v1')
        c.reference_receipt(receipt, old)
        for key in receipt:
            with self.subTest(key=key), self.assertRaises(ValueError):
                c.reference_receipt(dict(receipt, **{key:None}), old)
        for value in (False, None, True):
            with self.assertRaises(ValueError):
                c.reference_receipt(dict(receipt,with_gpu_submits=value), old)
        for name in ('p1-runtime-probe-native16-20261220-01', 'p1-runtime-probe-native17-20261220-02'):
            with self.assertRaisesRegex(ValueError, 'wrong reference directory'):
                c.binding(EVIDENCE, self.root/name/'build-01')

    def test_previous_release(self):
        old = EVIDENCE/'p1-g08-native16-physical-20261220'/'g08-native16-physical-pins.json'
        record = p.parse(p.read(old))
        with self.assertRaises(ValueError):
            c.validate_physical(record)
        prev = p.read(EVIDENCE/'p1-stock-native16-candidate-20261220'/'pins08.json')
        with self.assertRaises(ValueError):
            p.validate(prev,p.sha(prev))
        for old_digest in (record['runtime']['sha256'],p.parse(prev)['binary_sha256']):
            changed = encoded(dict(simulated(),binary_sha256=old_digest))
            with self.assertRaises(ValueError):
                p.validate(changed,p.sha(changed))

    def control_fixture(self):
        # Substitute small fake file hashes in this isolated data object only.
        target = self.root/'make/aarch64'
        target.mkdir(parents=True)
        audit={}
        for key,row in zip(c.CONTROLS,self.physical['controls'],strict=True):
            path = target/row['name']
            # A synthetic instruction is the whole final test double. The
            # real control is a sealed AArch64 executable, never byte-scanned.
            path.write_bytes(bytes.fromhex('d2 c0') if key=='rotate_byte_controls'
                             else row['name'].encode())
            row['binary']=dict(bytes=path.stat().st_size,sha256=p.digest(path))
            audit[key]=dict(aarch64=dict(**row['binary'],stdout_sha256=row['stdout']['sha256'],
                                         stderr_sha256=row['stderr']['sha256']))
        c.compare_controls(self.physical,self.root,audit)
        return target,audit

    def test_control_files_match_independent_audit(self):
        target,audit = self.control_fixture()
        for key,row in zip(c.CONTROLS,self.physical['controls'],strict=True):
            path=target/row['name']
            original=path.read_bytes()
            path.write_bytes(b'changed')
            with self.assertRaises(ValueError):
                c.compare_controls(self.physical,self.root,audit)
            path.write_bytes(original)
            with patch.dict(audit[key]['aarch64'],stdout_sha256=p.sha(b'wrong')),self.assertRaises(ValueError):
                c.compare_controls(self.physical,self.root,audit)
        del audit['rotate_byte_controls']
        with self.assertRaises(KeyError):
            c.compare_controls(self.physical,self.root,audit)

    def test_rotate_substitution_and_truncation(self):
        target,audit = self.control_fixture()
        binary = target/'x64_rotate_byte_regression'
        self.assertEqual(binary.read_bytes(), bytes.fromhex('d2 c0'))
        for hexcode in ('d2 c8', 'd2 c1', 'd0 c0', 'd2', 'c0', '', 'd2 c0 00'):
            data = bytes.fromhex(hexcode)
            binary.write_bytes(data)
            # Changing both the local binary and the independent report
            # must still fail against the original physical receipt.
            with self.subTest(hexcode=hexcode), patch.dict(
                    audit['rotate_byte_controls']['aarch64'], bytes=len(data), sha256=p.sha(data)):
                with self.assertRaisesRegex(ValueError, 'G09 control identity'):
                    c.compare_controls(self.physical,self.root,audit)

    def test_rotate_requires_both_complete_outputs(self):
        _, full = c.TESTS['x64_rotate_byte_regression']
        self.assertEqual(full, b'Byte rotate USIR PASS cases=9312\nByte rotate AArch64 PASS cases=9312\n')
        row = self.physical['controls'][-1]
        usir,arm = full.splitlines(keepends=True)
        bad = [full[:i] for i in range(len(full))]
        bad.extend([arm,arm+usir,usir+usir,arm+arm,full+arm,
                    full.replace(b'9312',b'9311'),full.replace(b'\n',b'\r\n')])
        for i,data in enumerate(bad):
            with self.subTest(case=i),patch.dict(row,stdout=dict(bytes=len(data),sha256=p.sha(data))):
                with self.assertRaises(ValueError):
                    c.validate_physical(self.physical)
        c.validate_physical(self.physical)

    def test_unbound_and_previous_packages(self):
        raw = p.read(c.ROOT/'pins.template.json')
        self.assertEqual(p.parse(raw),p.measurement())
        with self.assertRaises(ValueError):
            c.verify(SimpleNamespace(pins=c.ROOT/'pins.template.json',pins_sha256=p.sha(raw)))
        prev=p.read(EVIDENCE/PRIOR/'pins07.json')
        with self.assertRaises(ValueError):
            p.validate(prev,p.sha(prev))
        fields=simulated()
        blob=encoded(fields)
        self.assertEqual(p.validate(blob,p.sha(blob)),fields)
        with self.assertRaises(ValueError):
            p.validate(blob+b' ',p.sha(blob))
        duplicate=b'{"schema":"foreign",'+blob[1:]
        with self.assertRaises(ValueError):
            p.validate(duplicate,p.sha(duplicate))
        changes=[dict(binary_sha256=item) for item in
                 (p.REFERENCE,p.OLD,*p.PRIOR_BINARIES,'0'*64,fields['manifest_sha256'])]
        changes += [dict(tree=p.SOURCE),dict(builder=c.REFERENCE_BUILDER),dict(binary_bytes=True)]
        changes += [{key:None} for key in fields]
        for change in changes:
            altered=encoded(dict(fields,**change))
            with self.assertRaises(ValueError):
                p.validate(altered,p.sha(altered))

    def test_measured_package_fields(self):
        build=self.root/'build-01'
        for table,directory in ((p.FILES,build),(p.PARENT,self.root)):
            for role,relative in table.items():
                dest=directory/relative
                dest.parent.mkdir(parents=True,exist_ok=True)
                dest.write_bytes(role.encode('ascii'))
        pins=p.measurement(build)
        raw=encoded(pins)
        self.assertEqual(p.validate(raw,p.sha(raw)),pins)
        self.assertEqual(pins['binary_bytes'],6)
        for role in (*p.FILES,*p.PARENT):
            self.assertEqual(pins[role+'_sha256'],p.sha(role.encode('ascii')))
        source=self.root/'measurement.json'
        source.write_bytes(raw)
        with self.assertRaisesRegex(ValueError,'foreign GPU launch'):
            c.verify(SimpleNamespace(pins=source,pins_sha256=p.sha(raw)))

    def test_command_shape(self):
        prev,new=commands()
        c.command_plan(prev,new)
        for altered in (new[:-1],new[::-1],new[:71]+new[72:]+new[71:72]):
            with self.assertRaises(ValueError):
                c.command_plan(prev,altered)
        for i,key,value in ((0,'exit_code',0),(0,'exit_code',3),(71,'exit_code',False),
                            (71,'name','../outside'),(75,'name',new[72]['name'])):
            bad=copy.deepcopy(new)
            bad[i][key]=value
            with self.assertRaises(ValueError):
                c.command_plan(prev,bad)

    def test_manifest(self):
        old,new,fields=manifests()
        c.manifest(old,new,fields)
        for path,value in [('skrillex_tree',p.SOURCE),('skrillex_commit',p.TREE),
                           ('source_bundle_sha256','other'),('exoboot_source.commit',p.BUILDER),
                           ('compiler_sha256','other'),('guest_modified',True),('physical_execution',True),
                           ('native_cache.sets',1024),('build_arguments.with_gpu_submits',1),
                           ('build_arguments.with_installed1280',False),('build_arguments.output_dir','control'),
                           ('fixed_cache_diagnostics.audit.pass',1),
                           ('fixed_cache_diagnostics.audit.commands_sha256',''),
                           ('fixed_cache_diagnostics.gpu_submits.runtime_binary_sha256',p.REFERENCE),
                           ('fixed_cache_diagnostics.gpu_submits.enabled',False),
                           ('fixed_cache_diagnostics.gpu_submits.control_binaries.on','one'),
                           ('fixed_cache_diagnostics.audit.expanded_compile.gpu_submits.control_count',0),
                           ('features_compiled',[c.FEATURE]),('files',[])]:
            obj=bad=copy.deepcopy(new)
            parts=path.split('.')
            for k in parts[:-1]:
                obj=obj[k]
            obj[parts[-1]]=value
            with self.subTest(field=path),self.assertRaises(ValueError):
                c.manifest(old,bad,fields)

    def test_three_replayed_argv_and_outputs(self):
        # Public commitments, synthetic files and no execution.
        build=self.root/'build-01'
        (build/'objects').mkdir(parents=True)
        replay=self.root/'path-difference-01'
        replay.mkdir()
        rows=[]
        for name,count,seal in c.REPLAY:
            data=name.encode()
            (replay/name).write_bytes(data)
            if name!='linux_direct16':
                (build/'objects'/name).write_bytes(data)
            rows.append(dict(name=name,argc=count,argv_nul_sha256=seal,expected_sha256=p.sha(data)))
        binary=rows[-1]['expected_sha256']
        receipt=dict(schema='native17-gpu-submit-replay-v1',commit=p.SOURCE,tree=p.TREE,
                     guest_execution=False,compiler_sha256='cc',commands=rows)
        record=replay/'receipt.json'
        record.write_bytes(encoded(receipt))
        review=dict(source_commit=p.SOURCE,source_tree=p.TREE,source_tree_recomputed=True,
                    baseline_binary_sha256=p.REFERENCE,baseline_manifest_sha256=c.REFERENCE_MANIFEST,
                    gpu_submit_counters=1,verified_replay_sha256=p.digest(record),review_sha256=c.PREFLIGHT)
        c.replay(build,review,'cc',binary)
        for key,value in [('review_sha256',p.OLD),('verified_replay_sha256',p.OLD),
                          ('source_tree_recomputed',1),('gpu_submit_counters',True),
                          ('baseline_binary_sha256',binary)]:
            with self.assertRaises(ValueError):
                c.replay(build,dict(review,**{key:value}),'cc',binary)
        for row in rows:
            for change in (dict(argv_nul_sha256=p.sha(b'wrong')),dict(argc=row['argc']-1),
                           dict(argc=float(row['argc'])),dict(expected_sha256=p.sha(b'wrong output'))):
                with self.subTest(row=row['name'],change=change),patch.dict(row,change):
                    record.write_bytes(encoded(receipt))
                    with self.assertRaises(ValueError):
                        c.replay(build,dict(review,verified_replay_sha256=p.digest(record)),'cc',binary)
        for change in ([],rows[:1],rows[:2],rows[::-1],rows+rows[:1]):
            record.write_bytes(encoded(dict(receipt,commands=change)))
            with self.assertRaises(ValueError):
                c.replay(build,dict(review,verified_replay_sha256=p.digest(record)),'cc',binary)
        record.write_bytes(encoded(receipt))
        (replay/'linux_direct16').write_bytes(b'wrong')
        with self.assertRaises(ValueError):
            c.replay(build,review,'cc',binary)

    def test_production_replay_binding(self):
        self.assertEqual(c.LAUNCH, '45752310c7711199b261de06db8eac35d4844a07ce01897cfcd761593193a09f')
        self.assertEqual(c.PREFLIGHT, '8323ed1402c8833e9ad5911deaa4bfd46b1cada2d67c81feb35f801e4ac8c12f')
        self.assertEqual(c.REPLAY, (
            ('nvgldemo_main.o',28,'9aba0203cf9a3026a5e893ff8e08fad60ee00f9bc206765aa53844ee4ab8f7fc'),
            ('nvgldemo_win_egldevice.o',30,'7e88485b5cddaa187d711081334c29c66eb07624ee9f3081397d4990e5fda8ef'),
            ('linux_direct16',132,'7ddf3584dd56969966f502fa1d31268994604f96cadd84c89b92d094b0004a46')))
        c.check_replay_seals()

    def test_unbound_replay_seals(self):
        pins = self.root/'unapproved.json'
        pins.write_bytes(encoded(dict(simulated(),launch_sha256=c.LAUNCH)))
        with patch.object(c,'PREFLIGHT',None), self.assertRaisesRegex(ValueError,'unbound replay'):
            c.verify(SimpleNamespace(pins=pins,pins_sha256=p.digest(pins)))
        for field in ('PREFLIGHT','LAUNCH'):
            for value in (None, '', '0'*64, p.REFERENCE):
                with patch.object(c,field,value),self.assertRaises(ValueError):
                    c.check_replay_seals()
        for i in range(3):
            rows = list(c.REPLAY)
            rows[i] = (*rows[i][:2], c.LAUNCH)
            with patch.object(c,'REPLAY',rows),self.assertRaises(ValueError):
                c.check_replay_seals()

    def test_cpu_argv_only(self):
        argv=cpu.command(self.legacy,*map(Path,('build','egl','virgl','kernel','base','out')))
        self.assertEqual(argv[10:20],['1280','262144','native','--graphics-boot-budget',
            '--max-calls=4096','--progress=65536','--installed1280','--native-kernel-zstd',
            '--runtime-stats','--code-fingerprint'])
        self.assertEqual(argv[-2:],['--disk-cow-limit-mib=128','--cmdline='+self.legacy.SYSTEM])
        self.assertFalse(any(x.startswith(('--serial','--gpu','--input','--net','--rng','--rtc')) for x in argv))
        raw=b''.join(a.encode('ascii')+b'\0' for a in self.legacy.profile())
        self.assertEqual(self.legacy.target(raw)['sha256'],
                         'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814')
        with self.assertRaises(ValueError):
            self.legacy.normalized(b''.join(f' elapsed-ns={n} \n'.encode() for n in range(1,6)))

    def test_partial_or_repeated_timing_records(self):
        complete = b''.join(f' elapsed-ns={n} \n'.encode() for n in range(1,6))
        # A synthetic normalization pin isolates structural checks without
        # requiring the private baseline or a QEMU run.
        with patch.object(self.legacy,'NORMAL',p.sha(b' elapsed-ns=0 \n'*5)):
            self.legacy.normalized(complete)
            for trace in (complete[:-1],b''.join(complete.splitlines(keepends=True)[:-1]),complete.replace(b'3',b'2'),
                          complete.replace(b'4',b'6'),complete+complete,complete+b'partial'):
                with self.assertRaises(ValueError):
                    self.legacy.normalized(trace)

    def test_cpu_receipt_join_and_anti_reuse(self):
        # Unit-test only the receipt join. No engine, real inputs or real logs.
        model=SimpleNamespace(interval=self.legacy.interval,COW=self.legacy.COW,
            seal=lambda *_:None,initrd=lambda *_:None,control=lambda _:b'identical normalization',
            target=self.legacy.target,profile=self.legacy.profile)
        fields=simulated()
        args=SimpleNamespace(left=self.root/'one',right=self.root/'two',kernel=None,base=None,
                             packed=None,pins_sha256=p.sha(encoded(fields)))
        def write(folder,body):
            folder.mkdir(exist_ok=True)
            (folder/'runner.log').write_bytes(body)
            (folder/'new-stock.cow').write_bytes(b'synthetic placeholder')
            receipt=c.receipt(folder,fields,args.pins_sha256)
            self.assertEqual(receipt['schema'],'native17-cpu-only-v1')
            (folder/'cpu09.json').write_bytes(encoded(receipt))
        write(args.left,b'first')
        write(args.right,b'second')
        self.assertEqual(c.controls(model,args,fields)['cpu_controls'],2)
        with self.assertRaises(ValueError):
            c.controls(model,SimpleNamespace(**dict(vars(args),right=args.left)),fields)
        write(args.right,b'first')
        with self.assertRaises(ValueError):
            c.controls(model,args,fields)
        write(args.right,b'second')
        path=args.right/'cpu09.json'
        altered=dict(p.parse(path.read_bytes()),binary_sha256=p.REFERENCE)
        path.write_bytes(encoded(altered))
        with self.assertRaises(ValueError):
            c.controls(model,args,fields)

    def test_partial_review(self):
        args=SimpleNamespace(kernel=Path('kernel'),packed=None,base=None,left=None,right=None)
        with self.assertRaisesRegex(ValueError,'all five'):
            c.review(args)


if __name__ == '__main__':
    unittest.main()
