#!/usr/bin/env python3
"""Measure a local Native16 stock package. No digest is approved here."""
import argparse
import hashlib
import json
from pathlib import Path
import re
from inherit08 import inherit

SOURCE = '19768100914f53e569cf37faef57a68dd1af2186'
TREE = '01722923785318ffa17320880594a278dbf4f7df'
REFERENCE = '5aae28fdfff8ece7a8df532ff42dfe7629805d976da552807aa1f995d9b23a51'
PRIOR_BINARIES = {
    '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
    '74a22bb22cdc2f42e4bce4569fbe9b0e08c4a518468a470690ba4dd784990bd5',
    'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5',
}
inherit('pins07.py', 'BUILDER OLD FIXED BINARY ARCHIVE FILES PARENT need unique parse read sha '
        'digest seal measurement validate', globals(),
        literals={'native15-stock-submit-v1':'native16-stock-submit-v1'})
_base_validate = validate


def validate(raw, expected):
    pins = _base_validate(raw, expected)
    need(not PRIOR_BINARIES.intersection(pins[k+'_sha256'] for k in (*FILES,*PARENT)),
         'previous Native14 or Native15 executable')
    return pins


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument('build', type=Path, nargs='?', help='omit to print an unusable template')
    args = cli.parse_args()
    try:
        print(json.dumps(measurement(args.build), indent=2))
    except (ValueError, OSError):
        cli.error('package incomplete')
