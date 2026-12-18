#!/usr/bin/env python3
"""Validate the bounded, flat native-source archive used by the ARM64 builder."""
import gzip
import hashlib
import io
import json
from pathlib import Path
import re
import tarfile

NATIVE_FILES = (
    'native-output-device.c', 'native-output-device.h',
    'native-virgl-presenter.c', 'native-virgl-presenter.h',
    'native-presenter-geometry.c', 'native-presenter-geometry.h',
    'replay-native-output.c',
)
SCHEMA = 'p1-integrated-native-source-v1'
MAX_ARCHIVE_BYTES = 1024 * 1024
MAX_TAR_BYTES = 1024 * 1024


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def git_blob(data):
    return hashlib.sha1(b'blob ' + str(len(data)).encode('ascii') + b'\0' + data).hexdigest()


def hash_text(value, width):
    return isinstance(value, str) and re.fullmatch('[0-9a-f]{' + str(width) + '}', value) is not None


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError('duplicate manifest key: ' + key)
        result[key] = value
    return result


def read_native_archive(data, expected_sha256, *, allow_legacy=False):
    if not hash_text(expected_sha256, 64) or len(data) > MAX_ARCHIVE_BYTES or sha256(data) != expected_sha256:
        raise ValueError('native-source archive size or SHA256 mismatch')
    with gzip.GzipFile(fileobj=io.BytesIO(data), mode='rb') as compressed:
        raw = compressed.read(MAX_TAR_BYTES + 1)
    if len(raw) > MAX_TAR_BYTES:
        raise ValueError('native-source tar exceeds its bound')
    names = set(NATIVE_FILES) | {'source-manifest.json'}
    payloads = {}
    with tarfile.open(fileobj=io.BytesIO(raw), mode='r:') as archive:
        for item in archive:
            if not item.isfile() or item.name not in names or item.name in payloads:
                raise ValueError('unexpected, duplicate or non-regular native-source member')
            if item.size < 0 or item.size > MAX_TAR_BYTES:
                raise ValueError('native-source member exceeds its bound')
            content = archive.extractfile(item).read()
            if len(content) != item.size:
                raise ValueError('short native-source member')
            payloads[item.name] = content
    if set(payloads) != names:
        raise ValueError('incomplete native-source inventory')
    manifest = json.loads(payloads['source-manifest.json'], object_pairs_hook=unique_object)
    if not isinstance(manifest, dict) or not hash_text(manifest.get('commit'), 40) or not hash_text(manifest.get('tree'), 40):
        raise ValueError('invalid native-source commit/tree identity')
    legacy = allow_legacy and manifest.get('schema') is None
    if not legacy and (manifest.get('schema') != SCHEMA or manifest.get('immutable_git_objects_only') is not True):
        raise ValueError('explicit native sources require an immutable Git export')
    entries = manifest.get('files')
    if not isinstance(entries, list) or len(entries) != len(NATIVE_FILES):
        raise ValueError('invalid native-source manifest inventory')
    seen = set()
    for item in entries:
        if not isinstance(item, dict):
            raise ValueError('invalid native-source manifest entry')
        name = item.get('path')
        if not isinstance(name, str) or name not in NATIVE_FILES or name in seen:
            raise ValueError('invalid or duplicate native-source path')
        seen.add(name)
        content = payloads[name]
        if type(item.get('bytes')) is not int or item['bytes'] != len(content):
            raise ValueError('native-source length mismatch: ' + name)
        if item.get('sha256') != sha256(content) or item.get('git_blob') != git_blob(content):
            raise ValueError('native-source SHA256/Git blob mismatch: ' + name)
        if not legacy and item.get('git_path') != 'tools/p1/' + name:
            raise ValueError('native-source Git path mismatch: ' + name)
    return payloads, manifest


def unpack_native_source(data, expected_sha256, destination, *, allow_legacy=False):
    # Validate the entire archive before creating any output file.
    payloads, manifest = read_native_archive(data, expected_sha256, allow_legacy=allow_legacy)
    destination = Path(destination)
    destination.mkdir(exist_ok=False)
    for name, content in sorted(payloads.items()):
        with (destination / name).open('xb') as stream:
            stream.write(content)
    return manifest
