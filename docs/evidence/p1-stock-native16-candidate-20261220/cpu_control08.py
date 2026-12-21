#!/usr/bin/env python3
"""Opt-in QEMU CPU control. Importing this module never starts QEMU."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tarfile

import candidate08 as check
from inherit08 import inherit
from pins08 import BINARY, need, seal

inherit('cpu_control07.py', 'QEMU command run', globals(), literals={
    'cpu07.json':'cpu08.json',
    'Native15 CPU control passed, 262144 instructions, 32 calls, no physical result':
    'Native16 CPU control passed, 262144 instructions, 32 calls, no physical result',
})


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    check.common(cli)
    cli.set_defaults(evidence=check.EVIDENCE)
    for name in ('egl', 'virgl', 'kernel', 'packed', 'base', 'out'):
        cli.add_argument(name, type=Path)
    try:
        run(cli.parse_args())
    except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError,
            subprocess.SubprocessError, tarfile.TarError):
        cli.error('Native16 CPU control failed')
