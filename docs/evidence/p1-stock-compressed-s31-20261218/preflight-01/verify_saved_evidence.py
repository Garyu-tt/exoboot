#!/usr/bin/env python3
"""Read-only validation of the exported physical native-preflight snapshot."""
import hashlib
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
digest = lambda data: hashlib.sha256(data).hexdigest()
manifest = json.loads((HERE / "artifact-hashes.json").read_bytes())
for entry in manifest["files"]:
    data = (HERE / "raw" / entry["path"]).read_bytes()
    assert len(data) == entry["bytes"]
    assert digest(data) == entry["sha256"]
assert len(manifest["files"]) == 16

prefix = (HERE / "raw/serial11/received-prefix-28541.bin").read_bytes()
older = (HERE.parent / "staging-01/raw/serial11/received-prefix-15927.bin").read_bytes()
assert prefix[:len(older)] == older
sent = sorted((HERE / "raw/serial11/commands").glob("*.sent.json"))
assert len(sent) == 5
for path in sent:
    record = json.loads(path.read_bytes())
    command = path.with_name(path.name.replace(".sent.json", ".txt")).read_bytes()
    assert record["outcome"] == "sent-once"
    assert record["bytes"] == len(command)
    assert record["sha256"] == digest(command)

# CR is terminal translation. The primary byte-preserving prefix is retained.
text = prefix.replace(b"\r", b"").decode()
markers = {
    "runtime_delivery_raw": ("__S31_RDSSP_RUNTIME_DELIVERY__", 0),
    "runtime_unpack_raw": ("__S31_RUNTIME_UNPACK__", 0),
    "synthetic_preflight_raw": ("__S31_NATIVE_PREFLIGHT__", 3),
}
for marker, expected in markers.values():
    assert re.findall(r"^" + re.escape(marker) + r" raw=(\d+)$", text, re.M) == [str(expected)]

pins = {
    "bin/linux_direct16": "1c4a1519a73cda93bf999d1f8debde4b51918b46579f44e81492257423a1a3f9",
    "MANIFEST.json": "e57614660f7a26f4e74c00a8002a6e10abd5d6c2bac56724497bdf401a48d6cb",
    "SHA256SUMS": "2b12886c17a0ae35f8c4a2a2c5d2d78969b4f313deaaed72d7b6fd4d55a40344",
}
for name, sha in pins.items():
    assert f"\n{sha}  /run/p0/p1-proshka-s31-01/runtime/{name}\n" in text

runtime_packet = HERE.parents[1] / "p1-integrated-native-runtime-rdssp-proshka-20261218"
checksums = (runtime_packet / "SHA256SUMS").read_bytes()
assert digest(checksums) == pins["SHA256SUMS"]
assert digest((runtime_packet / "MANIFEST.json").read_bytes()) == pins["MANIFEST.json"]
unpack_start = text.index("\nMANIFEST.json: OK\n", text.index("__S31_RDSSP_RUNTIME_DELIVERY__ raw=0"))
unpack_end = text.index("\n__S31_RUNTIME_UNPACK__ raw=0", unpack_start)
unpack = text[unpack_start:unpack_end]
runtime_files = []
for line in checksums.decode().splitlines():
    sha, name = line.split("  ", 1)
    assert re.fullmatch("[0-9a-f]{64}", sha)
    assert f"\n{name}: OK\n" in unpack
    runtime_files.append(name)

legacy_start = text.index("\n__S31_DEPENDENCY_PROBE__\n")
legacy_end = text.index("\n__S31_DEPENDENCY_PROBE_END__\n", legacy_start)
legacy = text[legacy_start:legacy_end]
legacy_ok = re.findall(r"^(/run/p0/p1-a6a743/[^\n]+): OK$", legacy, re.M)
assert len(legacy_ok) == len(set(legacy_ok)) and len(legacy_ok) > 60
assert "\n6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6\n143\n" in legacy
assert "177cace0eceaf49f29114d45ca43c2d816605c34db642da5e31c24f236cff539  /run/p0/p1-a6a743/s30/native-runtime-v1-inputs.sha256\n" in legacy
assert "de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b  /run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1\n" in legacy

start = text.index("\nnative-presenter open native=720x1280 ") + 1
end = text.index("\nMemFree:", start) + 1
runner = text[start:end].encode()
assert len(runner) == 3240
assert runner == (HERE / "runner-from-serial-cat.log").read_bytes()
hex_start = text.index("     3369 total\n") + len("     3369 total\n")
stdout = bytes.fromhex(text[hex_start:start])
assert len(stdout) == 129 and stdout[-2:] == b"cI"
assert stdout == (HERE / "stdout-from-serial-hex.bin").read_bytes()
assert stdout[:-2] == b"Alpha value specified for constant blending is not in range [0, 1]. Using alpha 1.0.\nDemo Mode: 720 x 1280 @ 60\nAtomic_request\n"
expected_lines = [
    "rng-seed-host setup-type=9 bytes=32 source=getrandom guest-consumption=unverified sensitive-diagnostics=omitted",
    "native-presenter frame=1 producer=1 consumer=1 resource=0 cursor=0 readback=0",
    "gpu-virgl close-ok=1 contexts-created=3 contexts-destroyed=3 fences=0 commands=0 rejected=0 backend-failures=0 fence-waits=0 polls=1 copied-from-guest=0 copied-to-guest=0",
    "native-presenter close frames=1 success=1",
]
for line in expected_lines:
    assert "\n" + line + "\n" in "\n" + runner.decode()
assert '"host_gpu":"gl_version","value":"4.6.0 NVIDIA 32.3.1"' in runner.decode()
assert re.search(r"^runtime-stats final=1 mode=native .* retired=8 calls=1 .* native-blocks=5 .* accounting-fault=0$", runner.decode(), re.M)
assert re.search(r"^stop=guest halted until an eligible interrupt .* retired=8 .* calls=1$", runner.decode(), re.M)
assert "\nFri Dec 18 15:41:58 UTC 2026\nFri Dec 18 15:41:59 UTC 2026\n3\n" in text
assert re.findall(r"^MemFree:\s+(\d+) kB$", text[end:], re.M) == ["2776584"]
assert re.findall(r"^CmaFree:\s+(\d+) kB$", text[end:], re.M) == ["515072"]
assert re.findall(r"^SwapTotal:\s+(\d+) kB$", text[end:], re.M) == ["0"]

plan = json.loads((HERE / "raw/runtime-server-02/plan.json").read_bytes())
ready = json.loads((HERE / "raw/runtime-server-02/ready.json").read_bytes())
transfers = [json.loads(line) for line in (HERE / "raw/runtime-server-02/transfers.jsonl").read_text().splitlines()]
assert len(transfers) == 1
transfer = transfers[0]
archive_sha = "c920d716bbc41fbc16ab30a0f3e76a622e5919f0458fe07ab533475d504b70ae"
assert plan["nonce"] == ready["nonce"] == "e66a019d9be537e0205ab6fe8ebbf4f9"
assert plan["port"] == ready["bind"][1] == 26322
for record in [plan, ready]:
    assert set(record["files"]) == {"runtime-rdssp-addon.tgz"}
    assert record["files"]["runtime-rdssp-addon.tgz"]["bytes"] == 4423652
    assert record["files"]["runtime-rdssp-addon.tgz"]["sha256"] == archive_sha
assert transfer["file"] == "runtime-rdssp-addon.tgz"
assert transfer["bytes"] == 4423652 and transfer["expected_sha256"] == archive_sha

print(json.dumps({
    "schema": "p1-s31-native-preflight-saved-verification-v1",
    "artifact_hashes_verified": 16,
    "sent_once_command_hashes_verified": 5,
    "older_prefix_bytes_unchanged": len(older),
    "prefix_sha256": digest(prefix),
    "legacy_dependency_ok_lines": len(legacy_ok),
    "new_runtime_checksum_ok_lines": len(runtime_files),
    "target_runtime_pins": pins,
    "runtime_archive_bytes": transfer["bytes"],
    "runtime_archive_sha256": archive_sha,
    "synthetic_preflight": {
        "device_start_utc": "2026-12-18T15:41:58Z",
        "device_end_utc": "2026-12-18T15:41:59Z",
        "raw_status": 3, "retired": 8, "calls": 1,
        "stdout_bytes": len(stdout), "stdout_host_diagnostics_bytes": 127,
        "stdout_guest_suffix_hex": "6349", "stdout_from_hex_sha256": digest(stdout),
        "runner_log_bytes": len(runner), "runner_from_cat_sha256": digest(runner),
        "host_contexts_created": 3, "host_contexts_destroyed": 3,
        "host_backend_failures": 0, "guest_gpu_commands": 0,
        "guest_gpu_fences": 0, "presenter_frames": 1,
        "frame_resource": 0, "frame_scope": "cleanup blank only; no guest rendering"
    },
    "postpreflight_memory_kib": {"MemFree": 2776584, "CmaFree": 515072, "SwapTotal": 0},
    "stock_s31_guest_launched_in_snapshot": False,
    "kde_accepted": False,
    "scope": "Independent reads of saved artifacts; no physical action. Derived stdout is reconstructed from od; runner log is CR-normalized cat output, not a separately device-hashed file."
}, indent=2))
