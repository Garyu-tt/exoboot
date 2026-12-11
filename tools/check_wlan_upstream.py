#!/usr/bin/env python3
"""Verify cached upstream reference files; never fetch, build or deploy."""
import argparse
import hashlib
from pathlib import Path

PINS = {
    "LICENSE": "8177f97513213526df2cf6184d8ff986c675afb514d4e68a404010521b880643",
    "bcm.c": "964f1ec46957b8684bf6e2525a4ad27b80abcba54f9688a73d18dbbb94888169",
    "bcm.h": "aaa6183656d93701c3a0c8feaf852a428803551436f9b449b01926e7ce441d62",
    "wlan.cpp": "642e9f5e944e840146d21de57e39bbda43588571dff4394ea7c41fc95be5f139",
    "win-switch-LICENSE": "640d90f6ee401241ff62834d0d1b33f83049e99b8bfdfa04ed1b0a1635dde3e7",
    "win-switch-nintendoswitchpkg-zzzzzzzzzzzzzzzzzzzwifi-win11only.patch": "a893a2a43c835935ee49b0f4f3fd3a30e03f9c4c2716c0951bd23baf394ec70a",
}

def verify(root):
    errors = []
    for name, expected in PINS.items():
        try:
            actual = hashlib.sha256((root / name).read_bytes()).hexdigest()
        except OSError:
            errors.append(f"{name}: unavailable")
            continue
        if actual != expected:
            errors.append(f"{name}: SHA-256 mismatch")
    return errors

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    errors = verify(args.directory)
    if errors:
        print("\n".join(errors))
        raise SystemExit(1)
    print(f"Upstream reference integrity: {len(PINS)} files PASS")
