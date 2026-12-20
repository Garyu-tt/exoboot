#!/usr/bin/env python3
"""Measure a local Native17 stock package. No digest is approved here."""
import argparse
import hashlib
import json
from pathlib import Path
import re
from inherit09 import inherit

SOURCE = 'c84b347c01184a3dbbba8d80ca5927938fd53df8'
TREE = '4d8f8d3e77996feb57293fb7e82d51b2f4163dee'
REFERENCE = '9ebe719a70107be986e2eee91edf9c30c4ab38beaea1dabac0bc8c7b0b903a41'
PRIOR_BINARIES = {
    '5aae28fdfff8ece7a8df532ff42dfe7629805d976da552807aa1f995d9b23a51',
    'cf842a4d4f7721aa663f188078007f66d289011bffccff9f963f690be3beb938',
    '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
    '74a22bb22cdc2f42e4bce4569fbe9b0e08c4a518468a470690ba4dd784990bd5',
    'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5',
}
inherit('pins07.py', 'BUILDER OLD FIXED BINARY ARCHIVE FILES PARENT need unique parse read sha '
        'digest seal measurement validate', globals(),
        literals={'native15-stock-submit-v1':'native17-stock-submit-v1'})
_base_validate = validate


def validate(raw, expected):
    pins = _base_validate(raw, expected)
    need(not PRIOR_BINARIES.intersection(pins[k+'_sha256'] for k in (*FILES,*PARENT)),
         'previous Native14, Native15 or Native16 executable')
    return pins


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument('build', type=Path, nargs='?', help='omit to print an unusable template')
    args = cli.parse_args()
    try:
        print(json.dumps(measurement(args.build), indent=2))
    except (ValueError, OSError):
        cli.error('package incomplete')
