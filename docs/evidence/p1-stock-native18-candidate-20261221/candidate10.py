#!/usr/bin/env python3
"""Read-only Native18 package, G10 controls and optional CPU evidence review."""
import argparse
import importlib.util
import json
import os
from pathlib import Path, PurePosixPath
import re
import tarfile

import pins10 as p
from pins10 import digest, need, parse, read, seal, sha
from inherit10 import inherit, EVIDENCE

ROOT = Path(__file__).resolve().parent
G10 = 'p1-g10-native18-physical-20261221/g10-native18-physical-pins.json'
PHYSICAL = '6bb6e7f121038fe6b8af0aa8cdde294011bdd71949a46e6f077ae0f3a87ea318'
REFERENCE_MANIFEST = '3b948d7159d447a8780c04db7293f9f3c1402cdfebed0e340c2cd6f25f948a51'
REFERENCE_PACKAGE = 'e6e95fb9218e8a6578378f9e173b02bd76cf9246bdd87b9335229ab38147e52e'
ADMISSION = 'd0b1124334d1228a409c53dcf907c78b33603f8d621cb3e8b3020b9f216846e1'
PREVIOUS_AUDIT = '3739b394643aef65c484087639e42c755ab8b2a5335315a6685bf7407f25f600'
PREVIOUS_LAUNCH = '8d8004df0b21bbf9e7ea2621492e60279d9c510eab23e35bd887a192cc8eabf2'
PREVIOUS_COMMANDS = '9164772443919610a38f851ac3dd574335c6e4d8aa302b5847af9f19f36b04b0'
REFERENCE_BUNDLE = '3107a369c530d1597abb033ec9c0d22fbda13c319916272a059782418363ba2f'
REFERENCE_RECEIPT = '42c67f31c68a97e6b16a7b064ccef7f567972a8360f54a1d2d9191e2a7e10b2e'
REFERENCE_PATH = ('p1-runtime-probe-native18-20261221-01','build-01')
LAUNCH = '539ade135e66c560b979ff446859c309be28ad9d1cdc0088d2f1458931ce23f0'
SOURCE_DIR = '/var/tmp/skr-native18-g10-20261221-01'
QUALIFICATION = ('gpu-submits-10','qualification-01','build-01')
CONTROLS = ('controls','tls_call_controls','half_store_controls','movups_controls','movlhps_controls','rotate_byte_controls','imul_word_controls')
PREFLIGHT = 'b2a9b0f37b2b47e91b91321c18b277e4ab371104f053889a79e2672e88f3ab2b'
DERIVED_REF = '318cd1469ab930877275d7c0ba66d6e4f527538c9971a24a4d9b558322f71209'
BASE_REF = '36993d7abdbd2dd03b3975afd48aca7a25eebcee18703d7cac4e0b757736a36d'
BASE_SUBMIT = '930533582f742df3cfcded36c3fd01389bab4b8b2199c23a98787affcb4c3cf3'
BUILDER_FILE = '36710e9693d12317deb0ff1876fb7eb8e677ca617e345f941a244bd0c677f4d8'
RECIPE = 'ea88319ed5eb6fb4f038b0852874b96157b3ce234800225895447b578e718e77'
BASE_MANIFEST = 'a76044f7a9fb71ee7a4faa7a97af575f12f9cc528edf7776541940ec0728f2b7'
BASE_FILE = '2c0fe91c043ed1d9275ca7f68f8be4d454336ca56808647f9cd41cdd72d57e28'
SELECTION = '1bfe00f1c4ba45f31f09e0222b57016cf406635a465bc9f17762d0c368032070'
S36 = '5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f'
ORIGINAL = 'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814'
HOAG = dict(
    overlay_commit='81f0b75f6eb82a02964a2c9bf0743523cf760636',
    archive_sha256='c4e33f0a47824302d2964f69342825d50c8d4ec5356a8b9d5f1c0c7ac2e97ff0',
    base_presenter_sha256='97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef',
    presenter_sha256='cd93b3c72289e71384d57f573ba1a045dd3d71a5d80859851edd53d88ebd33fc',
    header_sha256='7990ad22bb0edc349fb1ab38034b087ed172a49e3967cfe027c15ad6d590e485',
    patch_sha256='4f8248e2495e613a0b8d60d032b929400a0302ca6077906817705246885e66fd',
    required_output='--gpu-output=720x1280:0:wide-y',
    capture_schema='p1-hoag-virtual-capture-v1', mode='explicit-archive+hoag-virtual-v1')
# Independent SHA-256 values for the NUL-separated reference replay arguments.
REPLAY = (
    ('nvgldemo_main.o', 28, 'a9d9ef741287e15dcba4b69bc24a8280047a6731c3aed7770095a62e82e162b5'),
    ('nvgldemo_win_egldevice.o', 30, '3afffe6744c2a137bbcce904d19ab597a0689c666871837f534177f8f1626794'),
    ('linux_direct16', 132, 'dfa23b031828a5e942bda4a495e5e1c5dd88aecb630b35b60f6f21b594c5e76a'),
)

inherit('make_launcher.py', 'TESTS', globals())
inherit('candidate07.py', 'CONTROL LEGACY CPU REFERENCE_BUILDER EXPORT AUDITOR NATIVE '
        'QEMU NORMAL EXTRA OUTPUT FEATURE same matches legacy command_plan manifest package launch '
        'replay verified verify receipt controls common review', globals(), literals={
            'native15-gpu-submit-replay-v1':'native18-gpu-submit-replay-v1',
            'native15-cpu-only-v1':'native18-cpu-only-v1', 'cpu07.json':'cpu10.json'})
_original_verify, _original_review, _original_replay = verify, review, replay
_original_manifest, _original_verified, _original_controls = manifest, verified, controls


def source_view(m, builder):
    """Keep the seven-file Git export separate from the derived eight-file set."""
    need(builder in (BASE_REF,BASE_SUBMIT),'unknown builder')
    matches(m, native_source_mode=HOAG['mode'], native_source_archive_sha256=HOAG['archive_sha256'])
    source = m['exoboot_source']
    base = source['base_manifest']
    need(sha(json.dumps(base,sort_keys=True,allow_nan=False).encode())==BASE_MANIFEST,
         'immutable source manifest')
    matches(base,commit=EXPORT,immutable_git_objects_only=True)
    entries = [v for v in base['files'] if v['path']!='native-virgl-presenter.c']
    entries += [dict(path='native-virgl-presenter.c',bytes=31688,sha256=HOAG['presenter_sha256']),
                dict(path='hoag-virtual.h',bytes=2797,sha256=HOAG['header_sha256'])]
    expected = dict(schema='native18-derived-native-source-v1',immutable_git_objects_only=False,
                    commit=EXPORT,tree=base['tree'],base_manifest=base,files=entries,
                    overlay=dict(HOAG,base_builder_sha256=builder))
    need(same(source,expected),'derived presenter inventory or overlay')
    provenance = m['fixed_cache_diagnostics']['provenance']
    matches(provenance,native_source=source,native_source_archive_sha256=HOAG['archive_sha256'])
    root = PurePosixPath(m['build_arguments']['output_dir'])/'native-source'
    for row in entries[-2:]:
        name = str(root/row['path'])
        need(provenance['object_header_sha256'].get(name)==row['sha256'],'presenter header provenance')
    need(provenance['object_source_sha256'].get(str(root/'native-virgl-presenter.c'))==
         HOAG['presenter_sha256'],'presenter object provenance')
    return expected


def check_native(build, m, builder):
    source = source_view(m,builder)
    root = build/'native-source'
    need(root.is_dir() and not root.is_symlink() and
         {v.name for v in root.iterdir()}=={'source-manifest.json'}|{row['path'] for row in source['files']},
         'derived directory')
    need(same(parse(seal(root/'source-manifest.json',BASE_FILE)),source['base_manifest']),'base file')
    for row in source['files']:
        need(len(seal(root/row['path'],row['sha256']))==row['bytes'],'derived source identity')
    selection = parse(seal(build/'native-source-selection.json',SELECTION))
    need(same(selection,dict(mode=HOAG['mode'],archive_sha256=HOAG['archive_sha256'],
                             commit=EXPORT,tree=source['tree'],files=source['files'])),'derived selection')
    seal(build/'runtime/native-source.tgz',HOAG['archive_sha256'])
    binary = read(build/p.BINARY)
    need(all(binary.count(v)==1 for v in (b'native-presenter view=hoag-virtual-v1',
         HOAG['capture_schema'].encode())) and b'p1-composed-resource-capture-v1' not in binary,
         'virtual binary markers')
    submit = builder==BASE_SUBMIT
    flag = '-DSKR_DIAGNOSTIC_GPU_SUBMITS=1'
    def check(words, required):
        need([word for word in words if 'SKR_DIAGNOSTIC_GPU_SUBMITS' in word] ==
             ([flag] if required else []), 'submit ABI selection')
    check(m['fixed_cache_diagnostics']['provenance']['expanded_compile'],submit)
    adapters = {'compile-native-virgl-presenter','compile-replay-native-output'}
    rows = [r for r in m['commands'] if r['name'].startswith('compile-')]
    need(len(rows)==15 and adapters <= {r['name'] for r in rows},'adapter inventory')
    for row in rows:
        check(row['argv'],submit and row['name'] in adapters)


def manifest(old,new,pins):
    ref = source_view(old,BASE_REF)
    actual = source_view(new,BASE_SUBMIT)
    expected = dict(ref,overlay=dict(ref['overlay'],base_builder_sha256=BASE_SUBMIT))
    need(same(actual,expected),'unexpected native source change')
    _original_manifest(dict(old,exoboot_source=expected),new,pins)


def verified(ref,build,m,pins):
    _original_verified(ref,build,m,pins)
    check_native(build,m,BASE_SUBMIT)
    recipe = parse(seal(build.parent/'recipe.json',RECIPE))
    matches(recipe,**m['exoboot_source']['overlay'],derived_builder_sha256=BUILDER_FILE)
    matches(parse(seal(build/'bundle-receipt.json',pins['receipt_sha256'])),
            native_source_mode=HOAG['mode'],native_source_archive_sha256=HOAG['archive_sha256'])


def wide_target(c):
    """Only the output argument changes from the separately verified S36 control."""
    words = c.profile()
    def wire(values):
        return b''.join(a.encode('ascii')+b'\0' for a in values)
    data = wire(words)
    need(len(words)==30 and words[24]=='--gpu-output=720x1280:90' and len(data)==1040
         and sha(data)==ORIGINAL,'original S36 argv')
    old = c.target(data)
    matches(old,bytes=1040,sha256=ORIGINAL,argc_with_loader=30,issued=False,network=False,
            wall_seconds_proposed=24000)
    wide = wire(words[:24]+[HOAG['required_output']]+words[25:])
    need(len(wide)==1046 and sha(wide)==S36,'unreviewed S36 output')
    return dict(old,bytes=len(wide),sha256=sha(wide))


def controls(c,args,pins):
    report = _original_controls(c,args,pins)
    report['proposed_target'] = wide_target(c)
    return report


def validate_physical(record):
    need(type(record) is dict and set(record) == {
        'schema','source','tree','builder','builder_sha256','libraries_unchanged','runtime','controls'},
        'G10 reference fields')
    matches(record, schema='g10-native18-pins-v1', source=p.SOURCE, tree=p.TREE,
            builder=REFERENCE_BUILDER, builder_sha256=DERIVED_REF, libraries_unchanged=True,
            runtime={'bytes':668432,'sha256':p.REFERENCE})
    need(type(record['controls']) is list and len(record['controls']) == len(CONTROLS) == 7,
         'seven G10 hardware receipts required')
    binaries = {p.REFERENCE}
    for control, (name,(run,stdout)) in zip(record['controls'], TESTS.items(), strict=True):
        need(type(control) is dict and set(control) == {'name','run','status','binary','stdout','stderr'},
             'G10 receipt fields')
        matches(control, name=name, run=run, status=0,
                stdout=dict(bytes=len(stdout),sha256=sha(stdout)),
                stderr=dict(bytes=0,sha256=sha(b'')))
        binary = control['binary']
        need(type(binary) is dict and set(binary)=={'bytes','sha256'} and type(binary['bytes']) is int
             and binary['bytes'] > 0 and type(binary['sha256']) is str
             and re.fullmatch('[a-f0-9]{64}',binary['sha256']) and len(set(binary['sha256'])) > 1
             and binary['sha256'] not in binaries | p.PRIOR_BINARIES | {p.OLD,sha(b'')},
             'G10 control binary')
        binaries.add(binary['sha256'])
    need(len(binaries)==8, 'seven G10 control receipts required')


def compare_controls(record, ref, audit):
    validate_physical(record)
    for key, pin in zip(CONTROLS,record['controls'],strict=True):
        binary = ref/'make/aarch64'/pin['name']
        need(digest(binary)==pin['binary']['sha256'] and binary.stat().st_size==pin['binary']['bytes'],
             'G10 control identity')
        matches(audit[key]['aarch64'], **pin['binary'], stdout_sha256=pin['stdout']['sha256'],
                stderr_sha256=pin['stderr']['sha256'])


def reference_receipt(receipt, old):
    matches(receipt, skrillex_commit=p.SOURCE, skrillex_tree=p.TREE, exoboot_commit=EXPORT,
            exoboot_tree=old['exoboot_source']['tree'], physical_execution=False,
            sha256=REFERENCE_PACKAGE, bytes=8220293, binary_sha256=p.REFERENCE, binary_bytes=668432,
            native_source_archive_sha256=old['native_source_archive_sha256'],
            manifest_sha256=REFERENCE_MANIFEST, fixed_cache_diagnostics_version=2,
            with_installed1280=True, cpu_profile='experimental-amd64-v1')
    need('with_gpu_submits' not in receipt, 'instrumented reference receipt')


def binding(evidence, ref):
    need(ref.parts[-2:] == REFERENCE_PATH, 'wrong reference directory')
    record = parse(seal(evidence/G10, PHYSICAL))
    overlay = dict(HOAG,base_builder_sha256=BASE_REF)
    admission = parse(seal(ref.parent/'source-admission.json', ADMISSION))
    matches(admission, commit=p.SOURCE, tree=p.TREE, source=SOURCE_DIR,
            builder_commit=REFERENCE_BUILDER, with_installed1280=True, with_gpu_submits=False,
            bundle_sha256=REFERENCE_BUNDLE,hoag_virtual=overlay)
    matches(admission['files'], **{'build_runtime.py':DERIVED_REF,'native-source.tgz':HOAG['archive_sha256']})
    seal(ref.parent/'build_runtime.py',DERIVED_REF)
    seal(ref/'runtime/build_integrated_runtime.py',DERIVED_REF)
    seal(ref.parent/'build-command.json',PREVIOUS_LAUNCH)
    audit = parse(seal(ref.parent/'native18-independent-package-audit.json', PREVIOUS_AUDIT))
    matches(audit, source_commit=p.SOURCE, source_tree=p.TREE, command_count=156, verified_streams=312,
            runtime_sha256=p.REFERENCE, runtime_bytes=668432, archive_sha256=REFERENCE_PACKAGE,
            manifest_sha256=REFERENCE_MANIFEST, with_installed1280=True, with_gpu_submits=False,
            expected_nonzero=46, physical_execution=False, guest_modified=False,
            hoag_virtual=overlay, **{'pass': True})
    need(len(seal(ref/p.ARCHIVE, REFERENCE_PACKAGE))==8220293,'reference archive length')
    binary = seal(ref/p.BINARY,p.REFERENCE)
    need(len(binary)==668432 and b'gpu-submit-stats ' not in binary,'reference runtime')
    old = parse(seal(ref/'runtime/MANIFEST.json',REFERENCE_MANIFEST))
    matches(old, skrillex_commit=p.SOURCE, skrillex_tree=p.TREE, source_bundle_sha256=REFERENCE_BUNDLE)
    matches(old['build_arguments'], source=SOURCE_DIR, source_bundle_sha256=REFERENCE_BUNDLE,
            with_installed1280=True, fixed_cache_diagnostics=True, package=True)
    need(PurePosixPath(old['build_arguments']['output_dir']).parts[-2:] == REFERENCE_PATH,
         'wrong recorded reference directory')
    seal(ref/'runtime/source.bundle', REFERENCE_BUNDLE)
    reference_receipt(parse(seal(ref/'bundle-receipt.json',REFERENCE_RECEIPT)), old)
    check_native(ref,old,BASE_REF)
    need('with_gpu_submits' not in old['build_arguments'] and FEATURE not in old['features_compiled']
         and 'gpu_submits' not in old['fixed_cache_diagnostics'],'instrumented reference')
    compare_controls(record,ref,audit)
    need(same(old['commands'],parse(seal(ref/'commands.json',PREVIOUS_COMMANDS))),'reference commands')
    return old


def check_replay_seals():
    values = [LAUNCH, PREFLIGHT, *(value for _,_,value in REPLAY)]
    need(len(values)==5 and all(type(value) is str and re.fullmatch('[a-f0-9]{64}',value)
         and len(set(value)) > 1 and value not in p.PRIOR_BINARIES | {sha(b''),p.REFERENCE,p.OLD}
         for value in values) and len(set(values))==5, 'unbound replay argv digests')


def replay(build, review, compiler_sha256, binary_sha256):
    check_replay_seals()
    matches(review, review_sha256=PREFLIGHT)
    _original_replay(build,review,compiler_sha256,binary_sha256)


def verify(args):
    pins = p.validate(read(args.pins),args.pins_sha256)
    need(pins['launch_sha256']==LAUNCH,'foreign GPU launch')
    check_replay_seals()
    need(args.build.resolve(strict=True).parts[-3:]==QUALIFICATION,'wrong qualification directory')
    result = _original_verify(args)
    manifest_path = args.build/'runtime/MANIFEST.json'
    target = parse(seal(manifest_path,pins['manifest_sha256']))['build_arguments']['output_dir']
    need(PurePosixPath(target).parts[-3:]==QUALIFICATION, 'unexpected recorded destination')
    return result


def review(args):
    result = _original_review(args)
    result.update(reference_hardware_controls=len(CONTROLS), reference_commands_sha256=PREVIOUS_COMMANDS,
                  reference_bundle_sha256=REFERENCE_BUNDLE, reference_receipt_sha256=REFERENCE_RECEIPT,
                  reference_launch_sha256=PREVIOUS_LAUNCH,
                  derived_builder_sha256=BUILDER_FILE, presenter_sha256=HOAG['presenter_sha256'],
                  presenter_header_sha256=HOAG['header_sha256'], output_option=HOAG['required_output'])
    return result


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    common(cli)
    cli.set_defaults(evidence=EVIDENCE)
    for key in ('kernel','packed','base','left','right'):
        cli.add_argument('--'+key,type=Path)
    try:
        print(json.dumps(review(cli.parse_args()),indent=2))
    except (OSError,ValueError,TypeError,KeyError,IndexError,AttributeError,tarfile.TarError):
        cli.error('Native18 stock candidate verification failed')
