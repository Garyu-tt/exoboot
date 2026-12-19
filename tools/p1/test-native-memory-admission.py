#!/usr/bin/env python3
"""Exercise the portable admission predicate with independent byte arithmetic."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess

MIB = 1024 * 1024
BASE = 682305938
BASE_ROUNDED = (BASE + 4095) // 4096 * 4096
COPIES = 15128968 + 19657493 + 66692624
CORE_RESERVE = 16 * MIB
DEFAULT = dict(phase="prestage", base_bytes=BASE, base_resident_bytes=0,
               guest_mib=1536, cow_cap_mib=256, backend_mib=8,
               # The 128 MiB decoder startup allowance exceeds the separate
               # 38 MiB staging phase; these two allocations do not overlap.
               startup_runtime_bytes=COPIES + 128 * MIB + CORE_RESERVE,
               steady_runtime_bytes=COPIES + CORE_RESERVE,
               gpu_shadow_mib=256, host_reserve_mib=128)
MEMINFO = "MemFree: 3481124 kB\nMemAvailable: 3891120 kB\nCached: 999999 kB\nCmaFree: 515072 kB\nSwapTotal: 0 kB\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--awk", default=shutil.which("awk"))
    parser.add_argument("--script", type=Path, default=Path(__file__).with_name("native-memory-admission.awk"))
    args = parser.parse_args()
    args.output.mkdir(parents=True)
    receipts = []

    def run(name, expected_code, inputs=None, meminfo=MEMINFO):
        values = DEFAULT | (inputs or {})
        argv = [args.awk]
        for key, value in values.items():
            if value is not None:
                argv.extend(["-v", f"{key}={value}"])
        argv.extend(["-f", str(args.script)])
        proc = subprocess.run(argv, input=meminfo, text=True, capture_output=True, timeout=3)
        result = json.loads(proc.stdout)
        receipt = dict(name=name, argv=argv, meminfo=meminfo, code=proc.returncode,
                       result=result, stderr=proc.stderr)
        receipts.append(receipt)
        assert proc.returncode == expected_code, receipt
        return result

    current = run("actual-reported-snapshot-retained-copies-refused", 3)
    expected_required = (1536 + 256 + 8 + 128 + 16 + 256) * MIB + BASE_ROUNDED + COPIES
    expected_remaining = (3481124 - 515072) * 1024 - expected_required
    assert current["remaining_unreserved_bytes"] == expected_remaining < 0

    released = run("planning-only-qualified-early-release-fits", 0,
                   dict(steady_runtime_bytes=CORE_RESERVE))
    expected_released = (3481124 - 515072) * 1024 - ((1536 + 256 + 8 + 128 + 16 + 256) * MIB + BASE_ROUNDED)
    assert released["remaining_unreserved_bytes"] == expected_released > 0
    assert released["cow_full_cap_including_metadata_bytes"] == 256 * MIB

    for cached, available in [("0", "0"), ("99999999", "99999999")]:
        changed = MEMINFO.replace("Cached: 999999", "Cached: " + cached).replace("MemAvailable: 3891120", "MemAvailable: " + available)
        same = run("cached-and-available-give-no-credit-" + cached, 3, meminfo=changed)
        assert same == current

    staged_free_kib = 3481124 - BASE_ROUNDED // 1024
    staged = run("poststage-does-not-double-count-base", 0,
                 dict(phase="poststage", base_resident_bytes=BASE_ROUNDED,
                      steady_runtime_bytes=CORE_RESERVE),
                 MEMINFO.replace("MemFree: 3481124", f"MemFree: {staged_free_kib}"))
    assert staged["base_additional_bytes"] == 0
    assert staged["remaining_unreserved_bytes"] == released["remaining_unreserved_bytes"]

    partial = BASE_ROUNDED - 4096
    staged_partial = run("poststage-reserves-unallocated-last-page", 0,
                         dict(phase="poststage", base_resident_bytes=partial,
                              steady_runtime_bytes=CORE_RESERVE),
                         MEMINFO.replace("MemFree: 3481124", f"MemFree: {3481124-partial//1024}"))
    assert staged_partial["base_additional_bytes"] == 4096
    assert staged_partial["remaining_unreserved_bytes"] == released["remaining_unreserved_bytes"]

    startup_peak = run("startup-staging-can-dominate-released-steady", 3,
                       dict(startup_runtime_bytes=700 * MIB, steady_runtime_bytes=CORE_RESERVE))
    assert startup_peak["peak_additional_required_bytes"] == startup_peak["startup_additional_required_bytes"]

    # All reservations are in bytes; 1 KiB below the exact threshold refuses.
    simple = dict(base_bytes=4096, steady_runtime_bytes=0, startup_runtime_bytes=0,
                  gpu_shadow_mib=0, backend_mib=1, host_reserve_mib=1)
    threshold = (1536 + 256 + 1 + 1) * MIB + 4096 + 515072 * 1024
    exact_mem = MEMINFO.replace("MemFree: 3481124", f"MemFree: {threshold//1024}")
    exact = run("exact-integer-capacity-boundary", 0, simple, exact_mem)
    assert exact["remaining_unreserved_bytes"] == 0
    below = run("one-kib-below-boundary", 3, simple,
                exact_mem.replace(f"MemFree: {threshold//1024}", f"MemFree: {threshold//1024-1}"))
    assert below["remaining_unreserved_bytes"] == -1024

    for name, changes in {
        "unsupported-1024-contract": dict(guest_mib=1024),
        "prestage-credit-forbidden": dict(base_resident_bytes=4096),
        "poststage-overcredit": dict(phase="poststage", base_resident_bytes=BASE_ROUNDED+4096),
        "poststage-unaligned-credit": dict(phase="poststage", base_resident_bytes=4097),
        "missing-residency": dict(base_resident_bytes=None),
        "missing-host-reserve": dict(host_reserve_mib=None),
        "missing-runtime-budget": dict(steady_runtime_bytes=None),
        "negative-input": dict(base_bytes=-1),
        "precision-overflow-input": dict(base_bytes="99999999999999999999"),
        "nondecimal-input": dict(cow_cap_mib="1.5"),
    }.items():
        run(name, 2, changes)

    for name, data in {
        "duplicate-field": MEMINFO + "MemFree: 3481124 kB\n",
        "missing-cma": MEMINFO.replace("CmaFree: 515072 kB\n", ""),
        "missing-free": MEMINFO.replace("MemFree: 3481124 kB\n", ""),
        "wrong-unit": MEMINFO.replace("MemFree: 3481124 kB", "MemFree: 3481124 MB"),
        "negative-memory": MEMINFO.replace("MemFree: 3481124", "MemFree: -1"),
        "cma-exceeds-free": MEMINFO.replace("MemFree: 3481124", "MemFree: 1"),
        "swap-needs-other-residency-model": MEMINFO.replace("SwapTotal: 0", "SwapTotal: 1024"),
    }.items():
        run(name, 2, meminfo=data)

    result = dict(schema="p1-native-memory-admission-offline-v1", passed=len(receipts),
                  script_sha256=hashlib.sha256(args.script.read_bytes()).hexdigest(),
                  test_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                  awk=args.awk, physical_actions=False,
                  snapshot_scope="Reconstructed from four parent-reported physical values; Cached is synthetic and deliberately irrelevant.",
                  current_retained_remaining_bytes=expected_remaining,
                  planning_early_release_remaining_bytes=expected_released,
                  receipts=receipts)
    (args.output / "result.json").write_text(json.dumps(result, indent=2) + "\n")
    print(f"PASS {len(receipts)} read-only arithmetic/admission controls")
    print(f"Current retained buffers: {expected_remaining} B; early-release planning: {expected_released} B")


if __name__ == "__main__":
    main()
