#!/usr/bin/env python3
"""Read-only Native17 package, G09 controls and optional CPU evidence review."""
import argparse
import importlib.util
import json
import os
from pathlib import Path, PurePosixPath
import re
import tarfile

import pins09 as p
from pins09 import digest, need, parse, read, seal, sha
from inherit09 import inherit, EVIDENCE

ROOT = Path(__file__).resolve().parent
G09 = 'p1-g09-native17-physical-20261220/g09-native17-physical-pins.json'
PHYSICAL = '82e293b83c78e732f58d0a526fe29a3165ab2b40d140654ed6559fd01b1bc68d'
REFERENCE_MANIFEST = '275984e3f540eeaf5ef992b085ae96d6180292a7123716c082f92e471a3d7e93'
REFERENCE_PACKAGE = '36d7fce85ef2df1e12fe092ef2e50b7eae001d3c4d886b41583d8e2741bcf746'
ADMISSION = 'b6f34e70c3e2a41e05b5ade6add6bd4fe8e5b3255603a7cf2e5a661433f30650'
PREVIOUS_AUDIT = 'bc84ea77ddb46c6fe2ab5b3d81267d1a40e70741fdb9cd7e8adf7e8874c7ac1d'
PREVIOUS_LAUNCH = '0ff8eb8c5d58661f12654f1ea491b303a1f88b363aaf480b49c4af79d0a27f19'
PREVIOUS_COMMANDS = 'e92a8dce5480214794786801440502eb519c12eadcd82a7d417c87b3383f964a'
REFERENCE_BUNDLE = 'ecde57732bd8d2157299705ab6bcfcfeb4aedb5f88b5ad7666d54ea5aa2f05e2'
REFERENCE_RECEIPT = 'adaa2fcf1d9bbd511c8615aafda733a6457eba356560d79ff9cf461c79e7d416'
REFERENCE_PATH = ('p1-runtime-probe-native17-20261220-01','build-01')
LAUNCH = '45752310c7711199b261de06db8eac35d4844a07ce01897cfcd761593193a09f'
SOURCE_DIR = '/var/tmp/skr-native17-g09-20261220-01'
QUALIFICATION = ('gpu-submits-09','qualification-01','build-01')
CONTROLS = ('controls','tls_call_controls','half_store_controls','movups_controls','movlhps_controls','rotate_byte_controls')
PREFLIGHT = '8323ed1402c8833e9ad5911deaa4bfd46b1cada2d67c81feb35f801e4ac8c12f'
# Independent SHA-256 values for the NUL-separated reference replay arguments.
REPLAY = (
    ('nvgldemo_main.o', 28, '9aba0203cf9a3026a5e893ff8e08fad60ee00f9bc206765aa53844ee4ab8f7fc'),
    ('nvgldemo_win_egldevice.o', 30, '7e88485b5cddaa187d711081334c29c66eb07624ee9f3081397d4990e5fda8ef'),
    ('linux_direct16', 132, '7ddf3584dd56969966f502fa1d31268994604f96cadd84c89b92d094b0004a46'),
)

inherit('make_launcher.py', 'TESTS', globals())
inherit('candidate07.py', 'CONTROL LEGACY CPU REFERENCE_BUILDER EXPORT BUILDER_FILE AUDITOR NATIVE '
        'QEMU NORMAL EXTRA OUTPUT FEATURE same matches legacy command_plan manifest package launch '
        'replay verified verify receipt controls common review', globals(), literals={
            'native15-gpu-submit-replay-v1':'native17-gpu-submit-replay-v1',
            'native15-cpu-only-v1':'native17-cpu-only-v1', 'cpu07.json':'cpu09.json'})
_original_verify, _original_review, _original_replay = verify, review, replay


def validate_physical(record):
    need(type(record) is dict and set(record) == {
        'schema','source','tree','builder','libraries_unchanged','runtime','controls'},
        'G09 reference fields')
    matches(record, schema='g09-native17-pins-v1', source=p.SOURCE, tree=p.TREE,
            builder=REFERENCE_BUILDER, libraries_unchanged=True,
            runtime={'bytes':668464,'sha256':p.REFERENCE})
    need(type(record['controls']) is list and len(record['controls']) == len(CONTROLS) == 6,
         'six G09 hardware receipts required')
    binaries = {p.REFERENCE}
    for control, (name,(run,stdout)) in zip(record['controls'], TESTS.items(), strict=True):
        need(type(control) is dict and set(control) == {'name','run','status','binary','stdout','stderr'},
             'G09 receipt fields')
        matches(control, name=name, run=run, status=0,
                stdout=dict(bytes=len(stdout),sha256=sha(stdout)),
                stderr=dict(bytes=0,sha256=sha(b'')))
        binary = control['binary']
        need(type(binary) is dict and set(binary)=={'bytes','sha256'} and type(binary['bytes']) is int
             and binary['bytes'] > 0 and type(binary['sha256']) is str
             and re.fullmatch('[a-f0-9]{64}',binary['sha256']) and len(set(binary['sha256'])) > 1
             and binary['sha256'] not in binaries | p.PRIOR_BINARIES | {p.OLD,sha(b'')},
             'G09 control binary')
        binaries.add(binary['sha256'])
    need(len(binaries)==7, 'six G09 control receipts required')


def compare_controls(record, ref, audit):
    validate_physical(record)
    for key, pin in zip(CONTROLS,record['controls'],strict=True):
        binary = ref/'make/aarch64'/pin['name']
        need(digest(binary)==pin['binary']['sha256'] and binary.stat().st_size==pin['binary']['bytes'],
             'G09 control identity')
        matches(audit[key]['aarch64'], **pin['binary'], stdout_sha256=pin['stdout']['sha256'],
                stderr_sha256=pin['stderr']['sha256'])


def reference_receipt(receipt, old):
    matches(receipt, skrillex_commit=p.SOURCE, skrillex_tree=p.TREE, exoboot_commit=EXPORT,
            exoboot_tree=old['exoboot_source']['tree'], physical_execution=False,
            sha256=REFERENCE_PACKAGE, bytes=8155796, binary_sha256=p.REFERENCE, binary_bytes=668464,
            native_source_archive_sha256=old['native_source_archive_sha256'],
            manifest_sha256=REFERENCE_MANIFEST, fixed_cache_diagnostics_version=2,
            with_installed1280=True, cpu_profile='experimental-amd64-v1')
    need('with_gpu_submits' not in receipt, 'instrumented reference receipt')


def binding(evidence, ref):
    need(ref.parts[-2:] == REFERENCE_PATH, 'wrong reference directory')
    record = parse(seal(evidence/G09, PHYSICAL))
    admission = parse(seal(ref.parent/'source-admission.json', ADMISSION))
    matches(admission, commit=p.SOURCE, tree=p.TREE, source=SOURCE_DIR,
            builder_commit=REFERENCE_BUILDER, with_installed1280=True, with_gpu_submits=False,
            bundle_sha256=REFERENCE_BUNDLE)
    audit = parse(seal(ref.parent/'native17-independent-package-audit.json', PREVIOUS_AUDIT))
    matches(audit, source_commit=p.SOURCE, source_tree=p.TREE, command_count=156, verified_streams=312,
            runtime_sha256=p.REFERENCE, runtime_bytes=668464, archive_sha256=REFERENCE_PACKAGE,
            manifest_sha256=REFERENCE_MANIFEST, with_installed1280=True, with_gpu_submits=False,
            expected_nonzero=46, physical_execution=False, guest_modified=False, **{'pass': True})
    need(len(seal(ref/p.ARCHIVE, REFERENCE_PACKAGE))==8155796,'reference archive length')
    binary = seal(ref/p.BINARY,p.REFERENCE)
    need(len(binary)==668464 and b'gpu-submit-stats ' not in binary,'reference runtime')
    old = parse(seal(ref/'runtime/MANIFEST.json',REFERENCE_MANIFEST))
    matches(old, skrillex_commit=p.SOURCE, skrillex_tree=p.TREE, source_bundle_sha256=REFERENCE_BUNDLE)
    matches(old['build_arguments'], source=SOURCE_DIR, source_bundle_sha256=REFERENCE_BUNDLE,
            with_installed1280=True, fixed_cache_diagnostics=True, package=True)
    need(PurePosixPath(old['build_arguments']['output_dir']).parts[-2:] == REFERENCE_PATH,
         'wrong recorded reference directory')
    seal(ref/'runtime/source.bundle', REFERENCE_BUNDLE)
    reference_receipt(parse(seal(ref/'bundle-receipt.json',REFERENCE_RECEIPT)), old)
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
                  reference_launch_sha256=PREVIOUS_LAUNCH)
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
        cli.error('Native17 stock candidate verification failed')
