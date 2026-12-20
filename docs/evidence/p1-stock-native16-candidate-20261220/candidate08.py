#!/usr/bin/env python3
"""Read-only Native16 package, G08 controls and optional CPU evidence review."""
import argparse
import importlib.util
import json
import os
from pathlib import Path, PurePosixPath
import re
import tarfile

import pins08 as p
from pins08 import digest, need, parse, read, seal, sha
from inherit08 import inherit, EVIDENCE

ROOT = Path(__file__).resolve().parent
G08 = 'p1-g08-native16-physical-20261220/g08-native16-physical-pins.json'
PHYSICAL = '27a0dccdf66db20deb7195400f5a52a237dfb059f28dff96c6a2aa6d2ff8a63d'
REFERENCE_MANIFEST = 'a38f5e3fdcb37e2377d45b842c31d1da053e138d4a15ffe962fc1397279ff352'
REFERENCE_PACKAGE = 'be23ba9128fca123b3fed8a7c069c804fd5f579879b73ae217a08104b5a9504e'
ADMISSION = '33c145fd91e5e03d85fa949cf456a0692fddb07de68993c9c3e4d8475f03264b'
PREVIOUS_AUDIT = 'b9d2cead9d926e5f34a07ebecd7cb3051eb527a4c1548e9ea12a62ed2d3d1b58'
PREVIOUS_LAUNCH = 'dee7e5f9e3259bdf5c0bb952ebf8a82b8e878c1aef4ceb6f3faf59045e053c37'
PREVIOUS_COMMANDS = 'c13d6cfa51bba1bda019c36d75eaa84b1b684dbb4911ed71388129f5df9ec9cb'
LAUNCH = '3469c863845be99c2d6cd005e28ce4bdf354b8733bf3cae70fb5874fb606781b'
SOURCE_DIR = '/var/tmp/skr-native16-g08-20261220-01'
QUALIFICATION = ('gpu-submits-08','qualification-01','build-01')
CONTROLS = ('controls','tls_call_controls','half_store_controls','movups_controls','movlhps_controls')
PREFLIGHT = '74e769249a465eb29da7862a7f601578591c0c4b611e27b50395bc536688f360'
# Independent SHA-256 values for the NUL-separated reference replay arguments.
REPLAY = (
    ('nvgldemo_main.o', 28, '35502f51048f6a2fd71a42935b9ff9b5e5b409ca59bd9e1963da63d5ae9098a0'),
    ('nvgldemo_win_egldevice.o', 30, 'b80fc9a3205f54bf288655694cbc57f78a55561ebb5fadfb51b3f038fa44ca82'),
    ('linux_direct16', 132, '78baff9970edcf824688cf4aed767f3476c283565d7e3cc4e611a81e76305a3a'),
)

inherit('make_launcher.py', 'TESTS', globals())
inherit('candidate07.py', 'CONTROL LEGACY CPU REFERENCE_BUILDER EXPORT BUILDER_FILE AUDITOR NATIVE '
        'QEMU NORMAL EXTRA OUTPUT FEATURE same matches legacy command_plan manifest package launch '
        'replay verified verify receipt controls common review', globals(), literals={
            'native15-gpu-submit-replay-v1':'native16-gpu-submit-replay-v1',
            'native15-cpu-only-v1':'native16-cpu-only-v1', 'cpu07.json':'cpu08.json'})
_original_verify, _original_review, _original_replay = verify, review, replay


def validate_physical(record):
    matches(record, schema='g08-native16-pins-v1', source=p.SOURCE, tree=p.TREE,
            builder=REFERENCE_BUILDER, libraries_unchanged=True,
            runtime={'bytes':668464,'sha256':p.REFERENCE})
    binaries = {p.REFERENCE}
    for control, (name,(run,stdout)) in zip(record['controls'], TESTS.items(), strict=True):
        matches(control, name=name, run=run, status=0,
                stdout=dict(bytes=len(stdout),sha256=sha(stdout)),
                stderr=dict(bytes=0,sha256=sha(b'')))
        binary = control['binary']
        need(set(binary)=={'bytes','sha256'} and type(binary['bytes']) is int and binary['bytes'] > 0
             and re.fullmatch('[a-f0-9]{64}',binary['sha256']) and binary['sha256'] not in binaries,
             'G08 control binary')
        binaries.add(binary['sha256'])
    need(len(binaries)==6, 'five G08 control receipts required')


def compare_controls(record, ref, audit):
    validate_physical(record)
    for key, pin in zip(CONTROLS,record['controls'],strict=True):
        binary = ref/'make/aarch64'/pin['name']
        need(digest(binary)==pin['binary']['sha256'] and binary.stat().st_size==pin['binary']['bytes'],
             'G08 control identity')
        matches(audit[key]['aarch64'], **pin['binary'], stdout_sha256=pin['stdout']['sha256'],
                stderr_sha256=pin['stderr']['sha256'])


def binding(evidence, ref):
    record = parse(seal(evidence/G08, PHYSICAL))
    admission = parse(seal(ref.parent/'source-admission.json', ADMISSION))
    matches(admission, commit=p.SOURCE, tree=p.TREE, source=SOURCE_DIR,
            builder_commit=REFERENCE_BUILDER, with_installed1280=True, with_gpu_submits=False)
    audit = parse(seal(ref.parent/'native16-independent-package-audit.json', PREVIOUS_AUDIT))
    matches(audit, source_commit=p.SOURCE, source_tree=p.TREE, command_count=156, verified_streams=312,
            runtime_sha256=p.REFERENCE, runtime_bytes=668464, archive_sha256=REFERENCE_PACKAGE,
            manifest_sha256=REFERENCE_MANIFEST, with_installed1280=True, with_gpu_submits=False,
            expected_nonzero=46, physical_execution=False, guest_modified=False, **{'pass': True})
    need(len(seal(ref/p.ARCHIVE, REFERENCE_PACKAGE))==8029187,'reference archive length')
    binary = seal(ref/p.BINARY,p.REFERENCE)
    need(len(binary)==668464 and b'gpu-submit-stats ' not in binary,'reference runtime')
    old = parse(seal(ref/'runtime/MANIFEST.json',REFERENCE_MANIFEST))
    matches(old, skrillex_commit=p.SOURCE, skrillex_tree=p.TREE, source_bundle_sha256=admission['bundle_sha256'])
    need('with_gpu_submits' not in old['build_arguments'] and FEATURE not in old['features_compiled']
         and 'gpu_submits' not in old['fixed_cache_diagnostics'],'instrumented reference')
    compare_controls(record,ref,audit)
    need(same(old['commands'],parse(seal(ref/'commands.json',PREVIOUS_COMMANDS))),'reference commands')
    return old


def check_replay_seals():
    values = [value for _,_,value in REPLAY]
    need(len(values)==3 and all(type(value) is str and re.fullmatch('[a-f0-9]{64}',value)
         and len(set(value)) > 1 and value not in {sha(b''),p.REFERENCE,p.OLD} for value in values)
         and len(set(values))==3, 'unbound replay argv digests')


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
    result.update(reference_hardware_controls=5, reference_commands_sha256=PREVIOUS_COMMANDS,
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
        cli.error('Native16 stock candidate verification failed')
