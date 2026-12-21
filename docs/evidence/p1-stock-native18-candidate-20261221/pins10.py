#!/usr/bin/env python3
"""Measure a local Native18 stock package. No digest is approved here."""
import argparse
import hashlib
import json
from pathlib import Path
import re
from inherit10 import inherit

SOURCE = '8725ef5df3d32e8d699586880e7f425cba21dd72'
TREE = '4296242fe3615e7777b647e2127fdd730509a739'
REFERENCE = '9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015'
PRIOR_BINARIES = {
    '9ebe719a70107be986e2eee91edf9c30c4ab38beaea1dabac0bc8c7b0b903a41',
    '1c6348d5547b4b0415cd146e0f88a628af53f9f1fa90b9b27fbf9a10a2589618',
    '01d3a99667a0439c73ac3722804d84e54f66e6c0a20267021480b598e405513a',
    '5aae28fdfff8ece7a8df532ff42dfe7629805d976da552807aa1f995d9b23a51',
    'cf842a4d4f7721aa663f188078007f66d289011bffccff9f963f690be3beb938',
    '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
    '74a22bb22cdc2f42e4bce4569fbe9b0e08c4a518468a470690ba4dd784990bd5',
    'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5',
}
inherit('pins07.py', 'BUILDER OLD FIXED BINARY ARCHIVE FILES PARENT need unique parse read sha '
        'digest seal measurement validate', globals(),
        literals={'native15-stock-submit-v1':'native18-stock-submit-v1'})
_base_validate = validate


def validate(raw, expected):
    pins = _base_validate(raw, expected)
    need(not PRIOR_BINARIES.intersection(pins[k+'_sha256'] for k in (*FILES,*PARENT)),
         'previous Native14-17 executable')
    return pins


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument('build', type=Path, nargs='?', help='omit to print an unusable template')
    args = cli.parse_args()
    try:
        print(json.dumps(measurement(args.build), indent=2))
    except (ValueError, OSError):
        cli.error('package incomplete')
