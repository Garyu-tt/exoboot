#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check both hosted layouts against synthetic compiler and GPU submission receipts."""
import contextlib
import copy
import io
import json
from pathlib import Path
import shlex
import sys
import tempfile
import unittest
from unittest.mock import patch


import gpu_submit_builder_gates as gpu

prior, g = gpu.prior, gpu.g
SHARED = 'tools/linux/replay_installed.h'
SMALL = 'tools/linux/replay_installed1216.h'
LARGE = 'tools/linux/replay_installed1280.h'


def put(path, data):
    path.write_text(json.dumps(data), encoding='utf-8')


class Sources(unittest.TestCase):
    def test_selectors_precede_file_reads(self):
        for fn, n in ((g.audit, 6), (g.audit_compile_inputs, 4)):
            for a, b in ((True, True), (True, 1), (False, None)):
                self.assertRaises(RuntimeError, fn, *([None]*n), installed1280=a, installed1216=b)

    def test_plans(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'tools/linux').mkdir(parents=True)
            for name in (LARGE, g.INSTALLED_C):
                (root/name).write_bytes(b'old')
            opts = prior.opts
            small = [g.INSTALLED1216_FLAG if v == g.INSTALLED_FLAG else v for v in opts]
            before = g.installed1280_inputs(opts, True, root)
            self.assertEqual(set(before['installed1280_sources']), {LARGE, g.INSTALLED_C})
            self.assertEqual(g.installed1280_inputs([], False, root), {})
            self.assertRaises(RuntimeError, g.installed_inputs, small, False, True, root)
            (root/SMALL).write_bytes(b'new')
            self.assertRaises(RuntimeError, g.installed_inputs, opts, True, False, root)
            (root/SHARED).write_bytes(b'shared')
            for size, words, header in [('1280', opts, LARGE), ('1216', small, SMALL)]:
                on = (size == '1280', size == '1216')
                seals = g.installed_inputs(words, *on, root)
                self.assertEqual(set(seals['installed'+size+'_sources']), {header, SHARED, g.INSTALLED_C})
                for bad in ([g.INSTALLED_FLAG], [g.INSTALLED1216_FLAG], ['-DSKR_REPLAY_INSTALLED1216=0'],
                            ['-USKR_REPLAY_INSTALLED1280'], ['-D', 'SKR_REPLAY_INSTALLED1216=1'],
                            ['other/replay_installed1216.c'], ['other/replay_installed1280.c'],
                            ['-DREPLAY_INSTALLED_MIB=1216'], ['-DSKR_REPLAY_INSTALLED1130=1']):
                    self.assertRaises(RuntimeError, g.installed_inputs, words+bad, *on, root)
                for i in range(len(words)):
                    self.assertRaises(RuntimeError, g.installed_inputs, words[:i]+words[i+1:], *on, root)
            for a, b in ((True, True), (1, False), (False, 1), (False, False)):
                self.assertRaises(RuntimeError, g.installed_inputs, small, a, b, root)
            (root/SHARED).unlink()
            (root/SHARED).symlink_to(root/LARGE)
            self.assertRaises(RuntimeError, g.installed_inputs, small, False, True, root)
            self.assertRaises(RuntimeError, g.installed_inputs, opts, True, False, root)

    def test_cli_before_files(self):
        base = ['audit', '--source', 's', '--output-dir', 'o', '--commit', 'c', '--tree', 't']
        a, b, gpu_flag = '--with-installed1280', '--with-installed1216', '--with-gpu-submits'
        with patch.object(g, 'load_record', return_value={}) as records, \
             patch.object(g, 'audit', return_value={}) as audit, \
             patch.object(g, 'audit_submit_binding') as binding, \
             contextlib.redirect_stderr(io.StringIO()), contextlib.redirect_stdout(io.StringIO()):
            for bad in ([a,b], [b,a], [a,a], [b,b], [b,b,gpu_flag], [gpu_flag],
                        [a,gpu_flag,gpu_flag], ['--with-installed12'], [b+'=1'], ['--with-ins']):
                with patch.object(sys, 'argv', base+bad), self.assertRaises(SystemExit) as exc:
                    g.main()
                self.assertEqual(exc.exception.code, 2)
            records.assert_not_called()
            for good in ([], [a], [b], [a,gpu_flag], [b,gpu_flag]):
                with patch.object(sys, 'argv', base+good):
                    g.main()
                self.assertEqual(audit.call_args.kwargs, dict(installed1280=a in good,
                                 installed1216=b in good, gpu_submits=gpu_flag in good))
            self.assertEqual(binding.call_count, 2)


class NoSubmit(unittest.TestCase):
    def test_selected_non_gpu(self):
        f = prior.RecordedAudit
        f.setUpClass()
        self.addCleanup(f.doClassCleanups)
        self.addCleanup(f.tearDownClass)
        for path in (SHARED, g.INSTALLED_C, LARGE, SMALL):
            (f.source/path).write_text('/* recorded source */')
        for size in ('1280', '1216'):
            small = size == '1216'
            flag = g.INSTALLED1216_FLAG if small else g.INSTALLED_FLAG
            commands = copy.deepcopy(f.commands)
            metadata = copy.deepcopy(f.metadata)
            words = f.words[:1]+[flag if w==g.INSTALLED_FLAG else w for w in prior.opts]+f.words[1:]
            row = next(r for r in commands if r['name']=='build-integrated-runtime')
            row['argv'] = ['make', 'REPLAY_CPU_FLAGS='+' '.join(g.CPU_FLAGS+g.CACHE_FLAGS+[g.FLAG, flag])]
            stream = f.output/'build-integrated-runtime.stdout'
            stream.write_text(shlex.join(words)+'\n')
            row['stdout_sha256'] = g.file_sha(stream)
            p = metadata['provenance']
            p['expanded_compile'] = words
            p['compiled_sources'][str(f.source/g.INSTALLED_C)] = g.file_sha(f.source/g.INSTALLED_C)
            metadata.update(g.installed_inputs(words, not small, small, f.source))
            report = g.audit(f.output,f.source,f.commit,f.tree,metadata,commands,
                             installed1280=not small,installed1216=small)
            self.assertNotIn('gpu_submits', report['expanded_compile'])
            self.assertTrue(report['pass'])
            self.assertEqual(g.installed_fields(report['expanded_compile']),g.installed_fields(metadata))


class Shared(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        gpu.Recorded.setUpClass()
        cls.addClassCleanup(gpu.Recorded.doClassCleanups)
        cls.f = gpu.Recorded.f
        f = cls.f
        (f.source/SMALL).write_text('#include "replay_installed.h"\n')
        (f.source/SHARED).write_text('/* hosted */\n')

    def test_both_shared_profiles(self):
        f = self.f
        for size in ('1280', '1216'):
            name = 'installed'+size
            other = 'installed' + ('1216' if size == '1280' else '1280')
            small = size == '1216'
            key = 'with_'+name
            flags = dict(installed1280=not small, installed1216=small, gpu_submits=True)
            compiled = copy.deepcopy(f.metadata)
            del compiled['audit'], compiled['installed1280_sources']
            commands = copy.deepcopy(f.commands)
            row = next(r for r in commands if r['name']=='build-integrated-runtime')
            if small:
                row['argv'] = [x.replace(g.INSTALLED_FLAG,g.INSTALLED1216_FLAG) for x in row['argv']]
            p = compiled['provenance']
            words = p['expanded_compile']
            if small:
                words[words.index(g.INSTALLED_FLAG)] = g.INSTALLED1216_FLAG
            stream = f.output/'build-integrated-runtime.stdout'
            stream.write_text(shlex.join(words)+'\n')
            row['stdout_sha256'] = g.file_sha(stream)
            sources = g.installed_inputs(words, not small, small, f.source)
            compiled.update(sources)
            report = g.audit(f.output,f.source,f.commit,f.tree,compiled,commands,**flags)
            self.assertEqual(report['expanded_compile'][name+'_sources'], sources[name+'_sources'])
            bad = copy.deepcopy(compiled)
            bad[other+'_sources'] = {}
            self.assertRaises(RuntimeError, g.audit_compile_inputs, f.output,f.source,bad,commands,**flags)
            bad = copy.deepcopy(compiled)
            del bad[name+'_sources'][SHARED]
            self.assertRaises(RuntimeError, g.audit_compile_inputs, f.output,f.source,bad,commands,**flags)
            bad = copy.deepcopy(commands)
            next(r for r in bad if r['name']=='build-integrated-runtime')['argv'][1] += ' '+g.INSTALLED_FLAG
            self.assertRaises(RuntimeError, g.audit_compile_inputs, f.output,f.source,compiled,bad,**flags)
            bad = copy.deepcopy(commands)
            next(r for r in bad if r['name']=='build-integrated-runtime')['argv'].append('CFLAGS='+g.INSTALLED_FLAG)
            self.assertRaises(RuntimeError, g.audit_compile_inputs, f.output,f.source,compiled,bad,**flags)
            compiled['audit'] = report
            audit = f.output/'fixed-cache-diagnostics-audit.json'
            runtime = f.output/'runtime'
            put(f.output/'fixed-cache-diagnostics.json',compiled)
            put(audit,report)
            put(runtime/audit.name,report)
            layout = (f'hosted-layout={name} installer-capable=0 ram-mib={size} mapped={int(size)<<20} '
                      f'e820-ram={(int(size)<<20)-0x60000} kernel=4096 initrd=38792704 initrd-at='
                      + ('49f01000' if small else '4df01000'))
            control = dict(synthetic_initrd_sha256='a6a4bf314d4045fccc4fae1ac17505f041918bfa6b1f53cca04c20f4fe6af351',
                           cow_bytes=134164480,layout=layout,gpu_opened=False,whole_guest_boot=False,
                           physical_execution=False)
            core = dict(cpu_profile='experimental-amd64-v1', native_cache={'profile':'dense-two-way'},
                        fixed_cache_diagnostics=compiled,commands=commands,physical_execution=False,**sources)
            core[name+'_control'] = control
            qualification = f.output/'qualification-receipt.json'
            receipt = dict(core,source_commit=f.commit,source_tree=f.tree,package_created=False,
                   with_gpu_submits=True,binary_sha256=g.file_sha(f.binary),**{'pass':True})
            if small:
                receipt[key] = True
            put(qualification,receipt)
            g.audit_submit_binding(f.output,compiled,report,package=False)
            for change in ('control','flag','sources','old','layout','boolean','claim','cow','hash'):
                bad = copy.deepcopy(receipt)
                ctrl = bad[name+'_control']
                if change=='control': del bad[name+'_control']
                if change=='flag': bad[key] = 1
                if change=='sources': bad[other+'_sources'] = {}
                if change=='old': bad['with_'+other] = False
                if change=='layout': ctrl['layout'] = layout.replace(name,other)
                if change=='boolean': ctrl['physical_execution'] = 0
                if change=='claim': ctrl['gpu_opened'] = True
                if change=='cow': ctrl['cow_bytes'] = 0
                if change=='hash': ctrl['synthetic_initrd_sha256'] = '0'*64
                put(qualification,bad)
                self.assertRaises(RuntimeError,g.audit_submit_binding,f.output,compiled,report,package=False)
            qualification.unlink()
            path = runtime/'MANIFEST.json'
            manifest = dict(core,schema='p1-integrated-native-runtime-v2',
                    skrillex_commit=f.commit,skrillex_tree=f.tree,
                    build_arguments={key:True,'fixed_cache_diagnostics':True,'with_gpu_submits':True,
                                     'cpu_profile':'experimental-amd64-v1','native_cache':'dense-two-way'},
                    features_compiled=[g.SUBMIT_FEATURE,'optional-fixed-cache-diagnostics-v2','optional-hosted-'+name],
                    files=[{'path':x,'sha256':g.file_sha(runtime/x)} for x in ('bin/linux_direct16',audit.name)])
            bundle = f.output/'bundle-receipt.json'
            for change in ('ok','flag','argument','feature','stale','control','layout'):
                m = copy.deepcopy(manifest)
                if change=='argument': m['build_arguments']['with_'+other] = True
                if change=='feature': m['features_compiled'].append('optional-hosted-'+other)
                if change=='stale': m[other+'_sources'] = {}
                if change=='control': m[other+'_control'] = control
                if change=='layout': m[name+'_control']['layout'] = layout.replace(size,'9999')
                put(path,m)
                b = {key:True,'with_gpu_submits':True,'binary_sha256':g.file_sha(f.binary),
                     'manifest_sha256':g.file_sha(path)}
                if change=='flag': b['with_'+other] = True
                put(bundle,b)
                ctx = contextlib.nullcontext() if change=='ok' else self.assertRaises(RuntimeError)
                with ctx:
                    g.audit_submit_binding(f.output,compiled,report,package=True)
            path.unlink()
            bundle.unlink()


if __name__ == '__main__':
    unittest.main(verbosity=2)
