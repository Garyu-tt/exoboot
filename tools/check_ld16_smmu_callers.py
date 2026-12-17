#!/usr/bin/env python3
"""Run only the host SMMU bounds and legacy-caller refusal regressions.

Requires Linux, Python 3 and a GNU-compatible C compiler. No USB, firmware
installation or board operations are performed. The bounds fixture reserves
anonymous host virtual memory with MAP_FIXED_NOREPLACE; use UBSan, not ASan,
whose shadow layout conflicts with that numeric address window.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
CASES = (
    ("smmu-cursor", ["tests/exoboot_ld16_smmu_cursor.c"], ["-DEXO_LD16_WINDOW"]),
    ("smmu-guard", ["tests/exoboot_ld16_smmu_guard.c"], []),
    ("smmu-bounds", ["tests/exoboot_ld16_smmu_bounds.c"], []),
    ("tsec-refusal", ["tests/exoboot_ld16_tsec_refusal.c"], []),
    ("nyx-hos-refusal", ["tests/exoboot_ld16_hos_refusal.c",
                         "tests/exoboot_ld16_hos_unexpected.c"], ["-Wno-unused-parameter"]),
    ("bootloader-hos-refusal", ["tests/exoboot_ld16_hos_refusal.c",
                                "tests/exoboot_ld16_hos_unexpected.c"],
     ["-Wno-unused-parameter", "-DTEST_BOOTLOADER_HOS"]),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--ubsan", action="store_true", help="enable undefined-behavior checks")
    parser.add_argument("--report", type=Path, help="write a JSON receipt, including failures")
    args = parser.parse_args()
    flags = ["-std=gnu11", "-O1" if args.ubsan else "-O2", "-Wall", "-Wextra", "-Werror",
             "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast", "-fno-builtin",
             "-ffunction-sections", "-fdata-sections", "-Ibdk", "-I."]
    if args.ubsan:
        flags += ["-g", "-fsanitize=undefined", "-fno-sanitize-recover=undefined",
                  "-fno-omit-frame-pointer"]
    cc = shlex.split(args.cc)
    report = {"status": "FAIL", "scope": "host-only; no board launch authorization",
              "platform": platform.system(), "machine": platform.machine(),
              "python": platform.python_version(), "compiler": cc, "flags": flags,
              "cases": []}
    current = None
    try:
        if sys.platform != "linux":
            raise RuntimeError("the anonymous MAP_FIXED_NOREPLACE fixture requires Linux")
        if not cc:
            raise RuntimeError("empty compiler command")
        version = subprocess.run([*cc, "--version"], check=True, capture_output=True,
                                 text=True, timeout=15)
        report["compiler_version"] = version.stdout.splitlines()[0]
        inputs = {p for _, paths, _ in CASES for p in paths}
        inputs.update(("bdk/mem/smmu.c", "bdk/mem/smmu.h", "bdk/sec/tsec.c",
                       "bdk/memory_map.h", "bdk/storage/ld16_hold.h", "bootloader/hos/hos.c",
                       "nyx/nyx_gui/hos/hos.c", "tools/check_ld16_smmu_callers.py"))
        report["source_sha256"] = {
            p: hashlib.sha256((ROOT / p).read_bytes()).hexdigest() for p in sorted(inputs)}
        with tempfile.TemporaryDirectory(prefix="ld16-smmu-") as tmp:
            for name, paths, extra in CASES:
                current = {"name": name, "status": "FAIL", "phase": "compile",
                           "sources": paths, "extra_flags": extra}
                report["cases"].append(current)
                binary = Path(tmp) / name
                subprocess.run([*cc, *flags, *extra, *paths, "-Wl,--gc-sections", "-o", binary],
                               cwd=ROOT, check=True, capture_output=True, text=True, timeout=120)
                current["phase"] = "execute"
                subprocess.run([binary], cwd=ROOT, check=True, capture_output=True,
                               text=True, timeout=15)
                current.update(status="PASS", phase="complete")
                print(f"PASS {name}", flush=True)
        report["status"] = "PASS"
    except (OSError, RuntimeError, IndexError, subprocess.SubprocessError) as error:
        details = str(error)
        if isinstance(error, subprocess.CalledProcessError):
            details += "\n" + (error.stdout or "") + (error.stderr or "")
        report["error"] = details
        print(f"FAIL {current['name'] if current else 'prerequisites'}: {details}", file=sys.stderr)
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{report['status']}: {len(report['cases'])}/{len(CASES)} targeted host suites")
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
