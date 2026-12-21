"""Synthetic-only G12 closure fixtures. Nothing from an observation directory."""
import contextlib
import io
import json
import sys
import unittest
from unittest.mock import patch

import verify_g12_closed as v
import test_g12_proofs as phase
from test_g12_reader import group
import g12_interval_fixture as frame


# Every process identity, timestamp, capture and stop is synthetic.
START, END = '2100-01-01T00:00:00Z', '2100-01-01T00:01:55Z'
PID, TICK, SUPERVISOR = 500002, 1800000001, 500001
OWNER = dict(runner_pid=PID, start_utc=START)
REQUEST = b'native-presenter capture=requested after_frame=3\n'
NO_RESOURCE = b'native-presenter capture=failed stage=closed_without_resource code=125\n'
RIP = '0000000000000010'
CTX = '{"host_gpu":"context_create","major":3,"minor":1,"shared":false,"compat":false,"success":true,"egl_error":12288}'
STAT = f'{PID} (synthetic) R {SUPERVISOR} '.encode()+b'0 '*17+f'{TICK}\n'.encode()
MEM = (b'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB\n'
       b'18000000.02 500002 1800000001 600 100 200 300\n'
       b'18000030.02 500002 1800000001 610 100 250 300\n'
       b'18000060.02 500002 1800000001 630 100 260 300\n')


def raw(value):
    return json.dumps(value, separators=(',',':')).encode()


def header():
    kernel = list(v.stats.INSTALLED_KERNEL)
    kernel[3] = v.boot.PROFILE[2]
    host = [raw(dict(host_gpu=k,value=value or 'EGL_TEST')).decode() for k,value in v.stats.GPU_ID]
    rows = [v.stats.PROBE,v.boot.PROFILE[0],*kernel,
            f'rtc-host utc={START} unix={int(v.stamp(START).timestamp())}',
            *v.boot.PROFILE[3:5],v.VIEW,v.OPEN,v.stats.CAPTURE.format(PID),*host,CTX,CTX,
            v.stats.ATTACH,v.SEED]
    return ('\n'.join(rows)+'\n').encode()


def synthetic_runner(status=5, capture=False, same_call=False, limit=False):
    first = group(1)
    if same_call:
        first = first.replace(b'status=6',f'status={status}'.encode())
    before = header()+first
    before += frame.RUNNER if capture else frame.RUNNER.split(b'native-presenter capture=requested')[0]
    retired = 8000000 if same_call else 8000001
    calls = 1650000 if limit else 1000 if same_call else 1001
    final = first.split(b'\n',1)[1].replace(b'final=0',b'final=1').replace(b'elapsed-ns=99',b'elapsed-ns=102')
    final = final.replace(b'8000000',str(retired).encode()).replace(b'1000',str(calls).encode())
    final = final.replace(b'status=6',f'status={status}'.encode())
    rows = [f'stop={v.STOPS[status]} rip={RIP} retired={retired} opcode=f memory={RIP} port=0000 calls={calls}']
    if status == 5:
        rows.append(f'guest-code-fingerprint version=1 rip={RIP} window=15 length=15 complete=1 sha256={v.digest(bytes(15))}')
    if limit:
        rows.append('runner-call limit reached')
    n,resources,cursor = (6,3,1) if capture else (4,2,0)
    rows += [f'native-presenter frame={n} producer=9 consumer=9 resource=0 cursor=0 readback=0 kind=clear cause=reset '
             f'resource_frames={resources} cursor_frames={cursor} clear_frames=2',CTX,
             'gpu-virgl close-ok=1 contexts-created=3 contexts-destroyed=3 fences=1 commands=2 rejected=0 '
             f'backend-failures=0 fence-waits=1 polls={calls} copied-from-guest=4 copied-to-guest=4']
    if not capture:
        rows.append('native-presenter capture=failed stage=closed_without_resource code=125')
    rows += [f'native-presenter close frames={n} success=1 resource_frames={resources} cursor_frames={cursor} clear_frames=2',
             'virtio-blk read=512 written=0 guest-flushes=0','native replay total syncs=0']
    return before+final+('\n'.join(rows)+'\n').encode()


def reset_request():
    # A pending signal can be consumed by present() during the teardown reset.
    swap = b'native-presenter frame=4 '
    return synthetic_runner().replace(swap,REQUEST+swap,1)


class Runtime(unittest.TestCase):
    def test_virtual_backend_has_one_precise_mode(self):
        data = synthetic_runner(capture=True)
        row = v.runner(data,END,OWNER)['presenter']
        self.assertEqual(row,dict(mode='720x1280:0:wide-y',native=[720,1280],guest=[1280,720],
                                  view=[1280,720],rotation=0,flip_y=1,cpu_upload=0))
        view = (v.VIEW+'\n').encode()
        for old,new in [(view,b''),(view,view+view),(view,view+b'gap\n'),
                        (b'native=720x1280',b'native=1280x720'),(b'rotation=0',b'rotation=90'),
                        (b'flip_y=1',b'flip_y=0'),(b'flags=1',b'flags=2'),
                        (b'filter=linear-full-nearest-crop',b'filter=nearest'),
                        (b'guest=1280x720',b'guest=720x1280'),(b'cpu_upload=0',b'cpu_upload=1')]:
            self.assertIn(old,data)
            with self.subTest(field=old),self.assertRaises(v.reader.ERRORS):
                v.runner(data.replace(old,new,1),END,OWNER)
        with self.assertRaises(v.reader.ERRORS):
            v.runner(data.replace(view,b'').replace(b'rotation=0',b'rotation=90'),END,OWNER)

    def test_different_stops_do_not_predict_the_terminal(self):
        for status in (5,6,12,16):
            for capture in (False,True):
                r = v.runner(synthetic_runner(status,capture,limit=status==6),END,OWNER)
                self.assertEqual(r['status'],status)
                self.assertEqual(r['capture_completion_logged'],capture)
                self.assertEqual(r['readbacks'],int(capture))
                self.assertEqual(r['call_limit_reached'],status==6)
                self.assertEqual('fingerprint_sha256' in r,status==5)
                self.assertFalse(r['capture_artifacts_verified'])

    def test_instruction_ceiling_and_exact_last_pair(self):
        # A natural instruction-budget stop may report progress and final
        # state at the same retired count and call count.
        n = v.MAX_INS // v.INTERVAL
        calls = n * 1000
        self.assertEqual(n, 1500)
        final = group(n).split(b'\n', 1)[1].replace(b'final=0', b'final=1')
        tail = synthetic_runner(status=6)
        tail = tail[tail.index(b'stop='):].replace(b'retired=8000001', b'retired=12000000000')
        tail = tail.replace(b'calls=1001', f'calls={calls}'.encode())
        tail = tail.replace(b'polls=1001', f'polls={calls}'.encode())
        prefix = header()+group(1)+frame.RUNNER.split(REQUEST)[0]
        prefix += b''.join(group(i) for i in range(2,n+1))
        report = v.runner(prefix+final+tail, END, OWNER)
        self.assertEqual(report['status'], 6)
        self.assertTrue(report['retired_limit_reached'])
        self.assertFalse(report['call_limit_reached'])
        self.assertEqual(report['paired_runtime_and_fixed_samples'], 1501)
        self.assertEqual(report['capture_outcome'], 'no_request_logged')
        for bad in (prefix+final+tail.replace(b'native-presenter frame=4 ',
                                             b'runner-call limit reached\nnative-presenter frame=4 '),
                    prefix.replace(group(n-1), b'')+final+tail,
                    prefix+final.replace(b'12000000000', b'12000000001')+tail):
            with self.assertRaises(v.reader.ERRORS):
                v.runner(bad, END, OWNER)

    def test_call_limit_marker_and_early_slice_stop(self):
        raw = synthetic_runner(status=6, limit=True)
        proof = v.runner(raw, END, OWNER)
        self.assertTrue(proof['call_limit_reached'])
        self.assertFalse(proof['retired_limit_reached'])
        with self.assertRaises(ValueError):
            v.runner(raw.replace(b'runner-call limit reached\n', b''), END, OWNER)
        # A no-progress slice can stop with status 6 before either ceiling.
        early = v.runner(synthetic_runner(status=6), END, OWNER)
        self.assertFalse(early['call_limit_reached'] or early['retired_limit_reached'])

    def test_last_progress_and_final_same_call(self):
        data = synthetic_runner(same_call=True)
        self.assertEqual(v.runner(data,END,OWNER)['final_runtime']['calls'],1000)
        with self.assertRaises(ValueError):
            v.runner(data.replace(b'elapsed-ns=102',b'elapsed-ns=98'),END,OWNER)

    def test_stops_and_counters(self):
        data = synthetic_runner()
        for old,new in ((b'final=1',b'final=0'),(b'calls=1001',b'calls=1000'),
                        (b'lookups=0',b'lookups=1'), (b'accounting-fault=0',b'accounting-fault=1'),
                        (b'length=15',b'length=14'),(b'written=0',b'written=1'),
                        (b'closed_without_resource code=125',b'closed_without_resource code=124'),
                        (b'unsupported guest instruction',b'guest page fault'),
                        (b'gpu-virgl api=gl', b'gpu-virgl api=no'), (b'pid=500002', b'pid=32224'),
                        (b'ram-mib=1280', b'ram-mib=1536'),(b'total syncs=0',b'total syncs=1'),
                        (b'contexts-destroyed=3',b'contexts-destroyed=2')):
            with self.subTest(field=old),self.assertRaises(v.reader.ERRORS):
                v.runner(data.replace(old,new,1),END,OWNER)
        for bad in (data[:-1], data+b'unknown\n', data.replace(group(1),b'')):
            with self.assertRaises(v.reader.ERRORS):
                v.runner(bad,END,OWNER)

    def test_capture_consistency(self):
        data = synthetic_runner(capture=True)
        req = b'native-presenter capture=requested after_frame=3\n'
        for old,new in ((req,req*2),(req,b''),(b'readback=1',b'readback=0'),
                        (b'complete frame=5',b'complete frame=4'),(b'producer=7',b'producer=3'),
                        (b'frame=6',b'frame=8'),(b'cursor_frames=1',b'cursor_frames=2'),
                        (b'import resource=1',b'import resource=7')):
            with self.subTest(field=old),self.assertRaises(v.reader.ERRORS):
                v.runner(data.replace(old,new,1),END,OWNER)

    def test_request_consumed_by_reset(self):
        data = reset_request()
        r = v.runner(data,END,OWNER)
        self.assertEqual((r['capture_outcome'],r['capture_failure_code'],r['readbacks']),
                         ('request_without_resource',125,0))
        self.assertTrue(r['capture_request_logged'])
        self.assertFalse(r['capture_completion_logged'])
        for bad in (data.replace(NO_RESOURCE,b''), data.replace(REQUEST,REQUEST*2),
                    data.replace(NO_RESOURCE,NO_RESOURCE*2),
                    data.replace(REQUEST,b'').replace(b'gpu-virgl close-ok=',
                        REQUEST.replace(b'=3',b'=4')+b'gpu-virgl close-ok=')):
            with self.assertRaises(v.reader.ERRORS):
                v.runner(bad,END,OWNER)

    def test_failure_after_readback(self):
        data = synthetic_runner(capture=True)
        row = frame.RUNNER.splitlines(keepends=True)[-1]
        failure = b'native-presenter capture=failed stage=publish code=5\n'
        report = v.runner(data.replace(row,failure),END,OWNER)
        self.assertEqual((report['capture_outcome'],report['readbacks']),('publication_failed',1))
        self.assertFalse(report['capture_completion_logged'])
        self.assertIsNone(report['capture_producer'])
        for replacement in (b'',NO_RESOURCE,failure+row,row+failure,
                            b'native-presenter capture=failed stage=readback_gl code=1280\n'):
            with self.assertRaises(v.reader.ERRORS):
                v.runner(data.replace(row,replacement),END,OWNER)

    def test_readback_failure_precedes_resource_swap(self):
        data = synthetic_runner(capture=True).replace(frame.RUNNER.splitlines(keepends=True)[-1],b'')
        data = data.replace(b'readback=1',b'readback=0')
        error = b'native-presenter capture=failed stage=readback_gl code=1280\n'
        resource = b'native-presenter frame=5 '
        cursor = b'native-presenter frame=4 '
        report = v.runner(data.replace(resource,error+resource),END,OWNER)
        self.assertEqual((report['capture_outcome'],report['readbacks']),('readback_gl_failed',0))
        with self.assertRaises(v.reader.ERRORS):
            v.runner(data.replace(cursor,error+cursor),END,OWNER)

    def test_fault_requires_matching_code_and_suppresses_bytes(self):
        executable = bytes(range(15))
        end = f'version=1 rip={RIP} window=15 length=15 complete=1'
        rows = [f'stop=guest page fault rip={RIP} retired=1 opcode=4 memory={RIP} port=0000 calls=1',
                f'guest-code-fingerprint {end} sha256={v.digest(executable)}',
                f'fault-code {end} bytes={executable.hex()}']
        for tag,schema in v.FAULT.items():
            fields = []
            for entry in schema.split():
                key,kind = entry.split(':')
                w = 1 if kind in ('d','b') else int(kind)
                word = RIP if key in ('rip','memory') else '0'*w
                fields.append(key+'='+word)
            rows.append('fault-'+tag+' '+' '.join(fields))
        rows.append('gpu-virgl')
        cur = dict(status=10, rip=RIP, retired=1, calls=1)
        i,result = v.stop_records(rows,cur)
        self.assertEqual(i,len(rows)-1)
        self.assertNotIn(executable.hex(),json.dumps(result))
        for idx,key in [(2,'bytes='),(3,'rip='),(4,'cr2='),(5,'memory='),(7,'vector=')]:
            bad = rows.copy()
            bad[idx] = bad[idx].replace(key,key+'1')
            if idx == 7:
                bad[idx] += ' vector=1'
            with self.assertRaises(ValueError):
                v.stop_records(bad,cur)
        rows[2] = rows[2][:-1]+'0'
        with self.assertRaises(ValueError):
            v.stop_records(rows,cur)


class LocalArchive(unittest.TestCase):
    def setUp(self):
        self.example = phase.Chain()
        self.addCleanup(self.example.doCleanups)
        self.example.setUp()
        self.root = self.example.root
        self.config = self.example.config
        self.cfg = self.example.cfg
        self.cfg['binding'].update(runner_pid=PID,runner_starttime=TICK,
            server_pid=500003,server_starttime=TICK+1,start_utc=START)
        self.cfg['supervisor_pid'] = SUPERVISOR
        self.identity = {k:self.cfg['binding'][k] for k in v.boot.binding.IDENTITY}
        self.external = dict(binding_sha256=v.boot.binding.binding_sha(self.cfg['binding']),
                             observer_identity_sha256=self.cfg['observer_identity_sha256'],
                             runner_start_stat_sha256=v.digest(STAT))
        self.command = b'synthetic-client'
        self.example.patch(patch.object(v.interval,'CLIENTS',(len(self.command)+1,v.digest(self.command+b'\n'))))

    def folder(self, second, serial, runner, present, stage=None):
        path = self.root/f'proof-21000101T0001{second:02d}.000000Z'
        path.mkdir()
        t = f'2100-01-01T00:01:{second:02d}'
        start,finish = t+'.000000+00:00',t+'.100000+00:00'
        done = len(present)==3
        status = int(present['raw-status']) if 'raw-status' in present else None
        owner = {'runner-pid':f'{PID}\n'.encode(),'runner-start.stat':STAT,
                 'start.utc':(START+'\n').encode(),'host-boot-id':(self.identity['host_boot_id']+'\n').encode()}
        for name,value in owner.items():
            for suffix in ('.before','.after'):
                (path/(name+suffix)).write_bytes(value)
        memory = MEM if present else b''.join(MEM.splitlines(keepends=True)[:2])
        files = {'serial.log':serial,'runner.log':runner,'memory-samples.tsv':memory,**present}
        for name,value in files.items():
            (path/name).write_bytes(value)
            if name in present and done:
                (path/(name+'.after')).write_bytes(value)
        meta = dict(identity=self.identity,identity_sha256=self.cfg['observer_identity_sha256'],
            expected_boot_header=True, base_url=v.boot.BASE,snapshot_atomic=False,
            physical_frame_claimed=False,process_liveness_claimed=False,terminal_checkpoint=done,
            terminal_records=dict(raw_status=status,end_utc=END if 'end.utc' in present else None,
                                  both_observed=status is not None),
            observed_utc=start,finished_utc=finish,files={k:v.file_info(b) for k,b in files.items()},
            prompt_suffix=serial.endswith((v.boot.PROMPT,phase.PROMPT)))
        (path/'snapshot.json').write_bytes(raw(meta))
        records = []
        order = list(owner)+['raw-status','end.utc','completion.json','serial.log','runner.log','memory-samples.tsv']
        if done:
            order += ['raw-status','end.utc','completion.json']
        for k in order+list(owner):
            n = len(owner.get(k,files.get(k,b'')))
            lengths = [['Content-Length',str(n)]]
            records.append(dict(name=k,method='HEAD',status=200 if n else 404,requested_range=None,
                                headers=lengths,requested_utc=start))
            if n:
                records.append(dict(name=k,method='GET',status=206,requested_range=[0,n-1],
                                    headers=lengths+[['Content-Range',f'bytes 0-{n-1}/{n}']],requested_utc=start))
        (path/'requests.json').write_bytes(raw(records))
        if stage:
            self.cfg['anchors'][stage] = dict(stage=stage, owner_sha256=v.boot.owner(self.cfg),
                                              snapshot=path.name,snapshot_sha256=v.digest(raw(meta)))
        return path

    def build(self, capture=False, status=3, middle=True, data=None):
        f = self.example
        live = header()+group(1)
        self.first = self.folder(1,f.prompt,live,{},'prompt')
        self.folder(2,f.ready,live,{},'readiness')
        self.manifest = self.folder(3,f.manifests,live,{},'manifests')
        serial = f.pending
        if capture:
            serial = f.ok+self.command+b'\r\n'+v.interval.SEALS+frame.SERIAL+phase.PROMPT
        if data is None:
            data = synthetic_runner(capture=capture) if status==3 else live
        receipts = v.terminal(status,END,START)
        if middle:
            self.interim = self.folder(56,serial,data,{k:receipts[k] for k in v.TERMS[:2]})
        self.last = self.folder(58,serial,data,receipts)
        self.config.write_bytes(raw(self.cfg))
        self.pins = self.index()

    def index(self):
        records = [(p.name,v.digest((p/'snapshot.json').read_bytes()),v.digest((p/'requests.json').read_bytes()))
                   for p in sorted(self.root.glob('proof-*'))]
        return v.pins_from_public_index(v.digest(self.config.read_bytes()),records, **self.external)

    def verify(self,pins=None):
        return v.verify(self.root,self.config,self.pins if pins is None else pins)

    def collection(self, status=3, changed_terminal=False):
        first = header()+group(1)
        all_rows = first+frame.RUNNER
        terminal = synthetic_runner(capture=True) if status==3 else all_rows
        resource = all_rows
        if changed_terminal:
            # Both streams agree through the independent completion witness.
            # Only the later collection diverges from the terminal stream.
            extra = b'native-presenter import resource=3 texture=6 size=64x64 format=2 flags=1\n'
            terminal = terminal.replace(all_rows, all_rows+extra.replace(b'texture=6 ',b'texture=17 '), 1)
            all_rows += extra
        self.build(capture=True,middle=False,status=status,data=terminal)
        start = all_rows.split(b'native-presenter import resource=1')[0]
        clients = self.example.ok+self.command+b'\r\n'+v.interval.SEALS+frame.SERIAL
        serial = clients+phase.PROMPT
        self.paths = [self.folder(i,s,r,{}) for i,s,r in
                      ((4,self.example.ok,start),(5,clients,start),(6,serial,start),(7,serial,resource))]
        self.pins = self.index()
        c = v.interval.capture
        path = self.root/'synthetic-collection'
        path.mkdir()
        pins = self.cfg['binding']
        f = dict(frame.fixture(),pins=pins,runner=all_rows,serial=serial,request=c.binding.intent(pins))
        static = dict(zip(c.STATIC_CAPTURE,(f[k] for k in ('meta_raw','ppm','request','status','baseline_raw'))))
        logs = {'serial.log':serial,'runner.log':all_rows}
        for name,value in static.items():
            (path/name).write_bytes(value)
            (path/(name+'.after')).write_bytes(value)
        for name,value in logs.items():
            (path/name).write_bytes(value)
        root = c.binding.SAMPLE.rsplit('/',1)[0]+'/live-http-01/'
        publication = ''.join(v.digest(value)+'  '+root+key+'\n' for key,value in static.items())
        (path/'publication').write_bytes((publication+'G12_EXPORT_LINKED_5\n').encode())
        receipt = dict(schema='g12-capture-collection-v1', binding=pins,identity=self.identity,
                       binding_sha256=self.external['binding_sha256'],reader_sha256=c.READER_SHA,
                       sample=c.binding.SAMPLE,runtime=c.binding.RUNTIME,publication_hashes_checked=True,
                       static_capture_reread_equal=True,stored_identity_reread_equal=True,
                       snapshot_atomic=False,live_owner_checked_here=False,validation=c.validate_g12(**f),
                       files=c.manifest(static),private_source_hashes=c.manifest(logs))
        (path/'receipt.json').write_bytes(raw(receipt))
        check = v.collection.review(self.config,self.paths,path,path/'publication')
        review = (json.dumps(dict(verified=True,**check),indent=2)+'\n').encode()
        (path/'review').write_bytes(review)
        return dict(collected=path,publication=path/'publication',review=path/'review',review_sha256=v.digest(review))

    def joined(self, options):
        return v.verify(self.root,self.config,self.pins,**options)

    def test_optional_collection_full_recheck(self):
        opts = self.collection()
        self.assertFalse(self.verify()['capture_artifacts_verified'])
        result = self.joined(opts)
        self.assertTrue(result['capture_artifacts_verified'] and result['runner']['capture_artifacts_verified'])
        self.assertEqual(result['capture']['ppm_sha256'], v.digest(frame.PPM))
        self.assertEqual(result['capture']['crop'], [0,0,1280,720])
        self.assertEqual(result['capture']['review_sha256'],opts['review_sha256'])
        self.assertEqual(set(result['capture']['observation_sha256']),set(v.interval.STAGES))
        self.assertFalse(result['capture']['visual_content_reviewed'] or result['panel_verified']
                         or result['guest_3d_verified'] or result['kde_verified'])
        for forbidden in ('http://','G02_','/run/','synthetic','host_boot_id',v.boot.binding.NONCE):
            self.assertNotIn(forbidden,json.dumps(result))

    def test_capture_before_signal_is_separate_from_replay_completion(self):
        opts = self.collection(status=143)
        result = self.joined(opts)
        self.assertTrue(result['capture_artifacts_verified'])
        self.assertIsNone(result['runner'])
        self.assertFalse(result['replay_stop_verified'] or result['panel_verified'])

    def test_reject_otherwise_valid_capture_from_different_log(self):
        opts = self.collection(changed_terminal=True)
        self.assertTrue(self.verify()['runner']['capture_completion_logged'])
        with self.assertRaisesRegex(ValueError,'diverges from terminal'):
            self.joined(opts)

    def test_exact_review_membership_and_independent_digest(self):
        opts = self.collection()
        with self.assertRaises(ValueError):
            self.joined(dict(opts,review_sha256=v.digest(b'wrong')))
        for key in opts:
            with self.subTest(missing=key),self.assertRaises(ValueError):
                self.joined({k:p for k,p in opts.items() if k!=key})
        original = opts['review'].read_bytes()
        for key,value in [('verified',1),('phase','ready'),('ppm_sha256',v.digest(b'stale')),('extra',1),
                          ('capture_producer',8.0),('snapshot_atomic',0)]:
            data = raw(dict(json.loads(original),**{key:value}))
            opts['review'].write_bytes(data)
            with self.subTest(key=key),self.assertRaises(v.reader.ERRORS):
                self.joined(dict(opts,review_sha256=v.digest(data)))
        for role in v.interval.STAGES:
            changed = json.loads(original)
            changed['observations'][role]['snapshot_sha256'] = v.digest(b'other checkpoint')
            opts['review'].write_bytes(raw(changed))
            with self.subTest(role=role),self.assertRaisesRegex(ValueError,'foreign capture snapshot'):
                self.joined(dict(opts,review_sha256=v.digest(raw(changed))))

    def test_receipt_publication_and_rereads(self):
        opts = self.collection()
        for name in ('receipt.json','publication','frame.ppm','frame.json','frame.ppm.after',
                     'frame.json.after','capture-status.txt','preclient-producer.txt','capture-request.txt'):
            path = opts['collected']/name
            old = path.read_bytes()
            path.write_bytes(b'!'+old[1:])
            try:
                with self.subTest(name=name),self.assertRaises(v.reader.ERRORS):
                    self.joined(opts)
            finally:
                path.write_bytes(old)

    def test_collection_cli(self):
        opts = self.collection()
        path = self.root/'pins.json'
        path.write_bytes(raw(self.pins))
        args = ['closure',str(self.root),'--config',str(self.config),'--closure-pins',str(path),
                '--closure-pins-sha256',v.digest(path.read_bytes())]
        for key,value in opts.items():
            args.extend(['--'+key.replace('_','-'),str(value)])
        for cmd,expected in [(args,0),(args[:-2],2)]:
            with patch.object(sys,'argv',cmd),contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(v.cli(),expected)
            result = json.loads(out.getvalue())
            if expected==0:
                self.assertTrue(result['capture_artifacts_verified'])
            else:
                self.assertEqual(result,dict(terminal_checkpoint=False,replay_stop_verified=False))

    def test_intermediate_and_no_disclosure(self):
        self.build()
        r = self.verify()
        self.assertEqual(r['recorded_requests'],3*25+27+34)
        self.assertEqual(len(r['intermediate_receipts']),1)
        self.assertEqual(r['serial']['completed_status_responses'],1)
        self.assertFalse(r['serial']['ready_marker_verified'])
        self.assertTrue(r['replay_stop_verified'])
        self.assertEqual(r['runner']['capture_outcome'],'no_request_logged')
        for word in ('http://','G02_','/run/','synthetic','host_boot_id',v.boot.binding.NONCE):
            self.assertNotIn(word,json.dumps(r))

    def test_capture_is_not_a_frame_claim(self):
        self.build(capture=True,middle=False)
        r = self.verify()
        self.assertTrue(r['serial']['client_dispatch_verified'])
        self.assertTrue(r['runner']['capture_completion_logged'])
        self.assertEqual(r['runner']['capture_outcome'],'completion_logged')
        self.assertFalse(r['capture_artifacts_verified'])
        self.assertFalse(r['panel_verified'])

    def test_request_with_no_confirmation(self):
        self.build(capture=True, data=reset_request())
        r = self.verify()
        self.assertTrue(r['replay_stop_verified'] and r['authenticated_client_verified'])
        self.assertTrue(r['runner']['capture_request_logged'])
        self.assertFalse(r['runner']['capture_completion_logged'])
        self.assertEqual(r['runner']['capture_failure_stage'],'closed_without_resource')
        self.assertFalse(r['capture_artifacts_verified'] or r['panel_verified'])

    def test_request_without_verified_client(self):
        self.build(data=reset_request())
        with self.assertRaisesRegex(ValueError, 'authenticated dispatch'):
            self.verify()

    def test_signal_after_request_does_not_infer_completion(self):
        cut = header()+group(1)+frame.RUNNER.split(REQUEST)[0]+REQUEST
        self.build(capture=True, status=143, data=cut)
        r = self.verify()
        self.assertIsNone(r['runner'])
        self.assertFalse(r['replay_stop_verified'] or r['capture_artifacts_verified'])

    def test_owner_inputs_are_separate_and_mandatory(self):
        self.build()
        for key in v.PINS:
            for value in (None, v.reader.G11_STAT, v.reader.G11, v.digest(b'other')):
                with self.subTest(field=key), self.assertRaises(v.reader.ERRORS):
                    self.verify(dict(self.pins, **{key:value}))
            with self.assertRaises(v.reader.ERRORS):
                self.verify({k:x for k,x in self.pins.items() if k != key})
        with self.assertRaises(ValueError):
            self.verify(dict(self.pins,schema='g11-closure-inputs-v1'))

    def test_reject_foreign_serial_even_after_dispatch(self):
        for row in (b'G11_XORG_SEALED', b'/run/g11/readiness.sh: OK', b'G10_XORG_SEALED', b'/run/g10/readiness.sh: OK', b'G09_XORG_SEALED', b'/run/g09/readiness.sh: OK',
                    b'G12_XORG_REFUSED', v.boot.binding.PREVIOUS_NONCE.encode()):
            with self.assertRaises(ValueError):
                v.transcript(self.example.pending+row+b'\r\n',self.example.sizes)

    def test_signal_exit_is_not_a_verified_replay(self):
        self.build(status=143)
        r = self.verify()
        self.assertEqual(r['raw_status'],143)
        self.assertTrue(r['terminal_checkpoint'])
        self.assertFalse(r['replay_stop_verified'])
        self.assertIsNone(r['runner'])

    def test_end_only_and_missing_completion(self):
        self.build()
        f = self.folder(55,self.example.pending,synthetic_runner(),{'end.utc':(END+'\n').encode()})
        r = self.verify(self.index())
        self.assertEqual(r['intermediate_receipts'][0]['terminal_files'],['end.utc'])
        self.assertEqual(len(r['intermediate_receipts']),2)
        self.assertTrue(f.is_dir())
        with self.assertRaises(v.reader.ERRORS):
            self.verify()

    def test_end_already_follows_runner_exit(self):
        self.build()
        self.folder(55,self.example.pending,header()+group(1),{'end.utc':(END+'\n').encode()})
        with self.assertRaisesRegex(ValueError, 'after process exit'):
            self.verify(self.index())

    def test_earlier_get_total_bounds_next_head(self):
        self.build()
        path=self.first/'requests.json'
        records=json.loads(path.read_bytes())
        get, = (r for r in records if r['name']=='serial.log' and r['method']=='GET')
        n=len(self.example.prompt)
        get['headers'][1][1]=f'bytes 0-{n-1}/{n+1}'
        path.write_bytes(raw(records))
        self.assertEqual(self.verify(self.index())['ranges_observing_growth'],1)
        get['headers'][1][1]=f'bytes 0-{n-1}/{len(self.example.pending)}'
        path.write_bytes(raw(records))
        with self.assertRaisesRegex(ValueError, 'prefix mismatch'):
            self.verify(self.index())

    def test_cli_outer_pin_and_failure_output(self):
        self.build()
        path=self.root/'inputs.json'
        path.write_bytes(raw(self.pins))
        args=['closure',str(self.root),'--config',str(self.config),'--closure-pins',str(path),
              '--closure-pins-sha256']
        for pin,expected in [(v.digest(path.read_bytes()),0),(v.digest(b'stale'),2)]:
            with patch.object(sys,'argv',args+[pin]),contextlib.redirect_stdout(io.StringIO()) as out:
                status=v.cli()
            self.assertEqual(status,expected)
            report=json.loads(out.getvalue())
            self.assertIs(report['replay_stop_verified'],expected==0)
            if expected==2:
                self.assertEqual(report,dict(terminal_checkpoint=False,replay_stop_verified=False))

    def test_terminal_status_and_memory_fields(self):
        for status in (True, 256, -1, 3.0):
            with self.assertRaises(ValueError):
                v.terminal(status,END,START)
        for changed in (MEM.replace(b'500002', b'500004'), MEM.replace(b'1800000001',b'1800000000'),
                        MEM.replace(b'200 300',b'200 150'), MEM[:-1]):
            with self.assertRaises(ValueError):
                v.timeline.memory(changed, self.cfg['binding'])

    def test_reject_modified_history(self):
        self.build()
        for key in ('chain_sha256','first_snapshot_sha256','terminal_snapshot_sha256','terminal_requests_sha256',
                    'config_sha256','observations','last','first'):
            with self.subTest(key=key),self.assertRaises(v.reader.ERRORS):
                self.verify(dict(self.pins,**{key:'0'*64}))
        for path in (self.first/'runner-start.stat.before',self.manifest/'runner-pid.after',
                     self.interim/'raw-status',self.interim/'end.utc',self.last/'serial.log',
                     self.last/'runner.log',self.last/'memory-samples.tsv',self.last/'completion.json',
                     self.last/'completion.json.after',self.last/'raw-status.after',self.last/'end.utc.after'):
            old=path.read_bytes()
            path.write_bytes(b'!'+old[1:])
            with self.subTest(field=path.name), self.assertRaises(v.reader.ERRORS):
                self.verify()
            path.write_bytes(old)

    def test_recomputed_pins_do_not_allow_lies(self):
        self.build()
        for name,change in [('snapshot.json',dict(terminal_checkpoint=True)),
                            ('snapshot.json',dict(snapshot_atomic=0)),
                            ('snapshot.json',dict(terminal_records=dict(raw_status=True,end_utc=END,both_observed=True))),
                            ('requests.json',dict(requested_range=[1,4])),
                            ('requests.json',dict(requested_utc=END)),('requests.json',dict(status=404))]:
            path=self.interim/name
            old=path.read_bytes()
            obj=json.loads(old)
            (obj if type(obj) is dict else obj[-1]).update(change)
            path.write_bytes(raw(obj))
            with self.subTest(file=name), self.assertRaises(v.reader.ERRORS):
                self.verify(self.index())
            path.write_bytes(old)


if __name__ == '__main__':
    unittest.main()
