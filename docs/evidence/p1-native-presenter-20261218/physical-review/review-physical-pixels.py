#!/usr/bin/env python3
"""Independent offline oracle for the frozen physical 720x1280/90-degree packet.

No production geometry, shader, probe expected_pixel(), GL, emulator, GPU or
device API is called. Paint rectangles are the captured probe's GPU-clear
inputs. Pixel-center projection and nearest sampling use exact integer ratios.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tarfile

import numpy as np

ARCHIVE_SHA = "213cf25821d1bc02de933f999b84786bbcb798b04abcd25974f60dfac36f064f"
MANIFEST_SHA = "a855317b369ccd72fc43dd417a75252375842078001347a506b5ab208b96e0f5"
SOURCE_SHA = "4ed44b7830199d64cf7de621825ddb76fa548a07804b24aa485e83a9a21f9e79"
PROBE_SHA = "436a1695bebdce20d1e056850947ecda86be7f8e86a52528ddd3989fb456297f"
EGL_SHA = "291a18b933acdbf02c42d598e1116c8f2f7517a5ea991c2b887efe6048850c9d"
VIRGL_SHA = "b3a19ac28524ccdde20dd3fbfa3cc38fdc159139179967923ae0306074ba1f87"
WIDTH, HEIGHT, DEN = 720, 1280, 1440
PAINT = [
    (0, 0, 64, 64, (17, 33, 65, 255)),
    (0, 0, 23, 64, (200, 30, 10, 255)),
    (23, 31, 41, 33, (10, 180, 40, 255)),
    (23, 0, 41, 31, (20, 40, 210, 255)),
    (11, 17, 9, 13, (220, 190, 20, 255)),
    (7, 43, 46, 3, (80, 20, 160, 255)),
]
CHANGE = (11, 13, 17, 19, (8, 112, 224, 255))
CURSOR = [
    (0, 0, 64, 64, (0, 0, 0, 0)),
    (0, 0, 19, 64, (96, 24, 8, 128)),
    (19, 0, 45, 21, (8, 72, 24, 96)),
    (19, 21, 45, 43, (12, 8, 60, 160)),
    (6, 9, 12, 8, (20, 180, 60, 255)),
]
# Defined by the actual probe control calls, independently of its JSON claims.
STATES = [
    ("flags0", 1, 0, 0, 0, (0, 0), (0, 0)),
    ("flush", 1, 0, 1, 0, (0, 0), (0, 0)),
    ("y0top", 1, 1, 0, 0, (0, 0), (0, 0)),
    ("cursor-negative", 1, 1, 0, 1, (-5, 8), (7, 9)),
    ("cursor-move", 1, 1, 0, 1, (24, 29), (7, 9)),
    ("cursor-hide", 1, 1, 0, 0, (0, 0), (0, 0)),
    ("unref-disable", 0, 0, 0, 0, (0, 0), (0, 0)),
    ("reset", 0, 0, 0, 0, (0, 0), (0, 0)),
]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def file_info(path):
    data = path.read_bytes()
    return {"bytes": len(data), "sha256": sha(data)}


def json_events(data):
    return [json.loads(line) for line in data.decode().splitlines() if line.startswith("{")]


def fnv(data):
    value = 0xCBF29CE484222325
    for byte in data:
        value = ((value ^ byte) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return f"{value:016x}"


def paint(rectangles):
    texture = np.zeros((64, 64, 4), dtype=np.uint8)
    for x, y, width, height, color in rectangles:
        texture[y:y + height, x:x + width] = color
    return texture


def oracle(state):
    _, active, flags, phase, pointer, (px, py), (hx, hy) = state
    frame = np.zeros((HEIGHT, WIDTH, 4), dtype=np.uint8)
    frame[..., 3] = 255
    details = {"active_pixels": 0, "letterbox_or_clear_pixels": WIDTH * HEIGHT,
               "cursor_covered_pixels": 0, "cursor_blended_pixels": 0,
               "cursor_opaque_pixels": 0}
    if not active:
        return frame, details
    # Crop size53x47 rotated clockwise fills width720 at scale720/47.
    # Vertical offset=(1280 - 53*720/47)/2=11000/47. In a bottom-first
    # dump, top_y=1279-y. Inverting that transform at pixel centers gives:
    # logical_x=(98273 - 94*y)/1440; logical_y=(67633 - 94*x)/1440.
    # No floating-point rounding or production transform is involved.
    raw_y, raw_x = np.indices((HEIGHT, WIDTH), dtype=np.int64)
    logical_x = 98273 - 94 * raw_y
    logical_y = 67633 - 94 * raw_x
    valid = ((logical_x >= 0) & (logical_x < 53 * DEN) &
             (logical_y >= 0) & (logical_y < 47 * DEN))
    source_x = (3 * DEN + logical_x) // DEN
    source_y_numerator = 5 * DEN + logical_y
    if flags:
        source_y_numerator = 64 * DEN - source_y_numerator
    source_y = source_y_numerator // DEN
    source = paint(PAINT + ([CHANGE] if phase else []))
    frame[valid] = source[source_y[valid], source_x[valid]]
    details["active_pixels"] = int(np.count_nonzero(valid))
    details["letterbox_or_clear_pixels"] -= details["active_pixels"]
    if pointer:
        cx = logical_x - (px - hx) * DEN
        cy = logical_y - (py - hy) * DEN
        visible = valid & (cx >= 0) & (cx < 64 * DEN) & (cy >= 0) & (cy < 64 * DEN)
        foreground = paint(CURSOR)[cy[visible] // DEN, cx[visible] // DEN].astype(np.uint32)
        background = frame[visible].astype(np.uint32)
        # Source is premultiplied. GL_ONE, GL_ONE_MINUS_SRC_ALPHA compositing,
        # nearest integer UNORM conversion; no +-1 tolerance is accepted.
        composed = (foreground[:, :3] * 255 + background[:, :3] * (255 - foreground[:, 3:4]) + 127) // 255
        result = np.empty_like(background, dtype=np.uint8)
        result[:, :3] = composed
        result[:, 3] = 255
        frame[visible] = result
        details.update(cursor_covered_pixels=int(np.count_nonzero(visible)),
                       cursor_blended_pixels=int(np.count_nonzero((foreground[:, 3] > 0) & (foreground[:, 3] < 255))),
                       cursor_opaque_pixels=int(np.count_nonzero(foreground[:, 3] == 255)))
    return frame, details


def source_closure(args, manifest):
    raw = args.source_archive.read_bytes()
    assert sha(raw) == SOURCE_SHA
    with tarfile.open(args.source_archive) as archive:
        members = {m.name: m for m in archive.getmembers()}
        assert len(members) == 53 and all(m.isfile() for m in members.values())
        files = {name: archive.extractfile(member).read() for name, member in members.items()}
    sources = manifest["source"]
    expected = sources["files"]
    assert len(expected) == 52
    repositories = {"exoboot": args.exoboot, "skrillex": args.skrillex}
    for entry in expected:
        data = files[entry["path"]]
        assert len(data) == entry["bytes"] and sha(data) == entry["sha256"]
        blob = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
        assert blob == entry["git_blob"]
        repo, relative = entry["path"].split("/", 1)
        committed = subprocess.check_output(["git", "-C", str(repositories[repo]), "show",
                                            sources["repositories"][repo]["commit"] + ":" + relative])
        assert committed == data, entry["path"]
    return {"source_archive": file_info(args.source_archive), "manifest_files_verified": len(expected),
            "git_blob_bytes_verified_against_commits": True,
            "repositories": sources["repositories"],
            "production_source": {e["path"]: {"bytes": e["bytes"], "sha256": e["sha256"]}
                                  for e in expected if e["path"].endswith(("native-virgl-presenter.c", "native-presenter-geometry.c",
                                                                          "native-output-device.c", "native-virgl-presenter-probe.c",
                                                                          "virtio_gpu_virgl.c", "egl_device.c"))}}, files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ["packet", "archive", "build-manifest", "build-receipt", "source-archive",
                   "egl-manifest", "virgl-manifest", "exoboot", "skrillex", "out"]:
        parser.add_argument("--" + option, type=Path, required=True)
    args = parser.parse_args()
    assert sha(args.archive.read_bytes()) == ARCHIVE_SHA
    assert sha(args.build_manifest.read_bytes()) == MANIFEST_SHA
    assert sha(args.egl_manifest.read_bytes()) == EGL_SHA
    assert sha(args.virgl_manifest.read_bytes()) == VIRGL_SHA
    manifest = json.loads(args.build_manifest.read_text())
    receipt = json.loads(args.build_receipt.read_text())
    assert receipt["manifest_sha256"] == MANIFEST_SHA and receipt["binary_sha256"] == PROBE_SHA
    binary = next(e for e in manifest["files"] if e["path"] == "native-virgl-presenter-probe")
    assert binary["sha256"] == PROBE_SHA and binary["bytes"] == receipt["binary_bytes"] == 156864
    provenance, sources = source_closure(args, manifest)
    raw_members = {}
    with tarfile.open(args.archive) as archive:
        for member in archive.getmembers():
            assert member.isdir() or member.isfile()
            if member.isdir(): continue
            relative = Path(member.name)
            assert relative.parts[0] == args.packet.name and ".." not in relative.parts
            relative = Path(*relative.parts[1:])
            data = archive.extractfile(member).read()
            assert (args.packet / relative).read_bytes() == data, str(relative)
            raw_members[str(relative)] = {"bytes": len(data), "sha256": sha(data)}
    physical_files = {str(p.relative_to(args.packet)) for p in args.packet.rglob("*") if p.is_file()}
    assert set(raw_members) == physical_files
    inputs = {}
    for line in (args.packet / "input-hashes").read_text().splitlines():
        digest, name = line.split(maxsplit=1)
        inputs[name] = digest
    assert inputs == {
        "/run/p0/p1-a6a743/native-presenter/native-virgl-presenter-probe": PROBE_SHA,
        "/run/p0/p1-a6a743/native-presenter/MANIFEST.json": MANIFEST_SHA,
        "/run/p0/p1-a6a743/egl/MANIFEST.json": EGL_SHA,
        "/run/p0/p1-a6a743/virgl/MANIFEST.json": VIRGL_SHA,
    }
    assert manifest["qualified_manifests"]["egl"] == EGL_SHA
    assert manifest["qualified_manifests"]["virgl"] == VIRGL_SHA
    negative_build_cases = {"cli-refuse-implicit-run", "cli-require-readback", "cli-refuse-software"}
    assert all(c["exit_code"] == (2 if c["name"] in negative_build_cases else 0) for c in manifest["commands"])
    frames_expected = [oracle(state) for state in STATES]
    expected_bytes = [value[0].tobytes() for value in frames_expected]
    hash_cache = {}
    def fnv_cached(data):
        digest = sha(data)
        if digest not in hash_cache: hash_cache[digest] = fnv(data)
        return hash_cache[digest]
    apis = {}
    api_raw = {}
    for api in ("gl", "gles"):
        assert (args.packet / (api + ".status")).read_text().strip() == "0"
        stdout = (args.packet / (api + ".stdout")).read_bytes()
        stderr = (args.packet / (api + ".stderr")).read_text()
        events = json_events(stdout)
        reported = json_events((args.packet / (api + "-pixels/report.jsonl")).read_bytes())
        assert reported == events
        assert not any(event.get("event") in {"error", "first_mismatch"} for event in events)
        start = next(e for e in events if e.get("event") == "start")
        assert start == {"event": "start", "source_api": api, "crop": [3, 5, 53, 47], "watchdog_seconds": 45,
                         "source_cpu_upload": False, "explicit_readback": True, "guest_os": False, "optical": False}
        caps = [e for e in events if e.get("event") == "capset"]
        assert caps == [{"event": "capset", "id": 1, "version": 1, "bytes": 308},
                        {"event": "capset", "id": 2, "version": 2, "bytes": 1408}]
        negative = [e for e in events if e.get("event") == "negative"]
        assert [e["name"] for e in negative] == ["hotspot_64", "unknown_cursor", "crop_overflow"]
        assert all(e["result"] == 3 and e["frames_unchanged"] and e["pass"] for e in negative)
        patterns = [e for e in events if e.get("event") == "gpu_pattern"]
        assert [(e["resource"], e["format"], e["flags"], e["phase"]) for e in patterns] == [
            (1, 67, 0, 0), (2, 67, 1, 0), (3, 1, 0, 0), (1, 67, 0, 1)]
        assert all(e["fbo_status"] == 36053 and e["draw_error"] == e["restore_error"] == 0 and
                   e["swizzle"] == [6403, 6404, 6405, 6406] and e["cpu_upload"] is False for e in patterns)
        frame_events = [e for e in events if e.get("event") == "frame"]
        assert len(frame_events) == 8
        stderr_frames = re.findall(r"native-presenter frame=(\d+) producer=(\d+) consumer=(\d+) resource=(\d+) cursor=(\d+) readback=(\d+)", stderr)
        assert len(stderr_frames) == 8
        api_raw[api] = []
        checked = []
        for number, (state, event, (expected, detail), stream) in enumerate(zip(STATES, frame_events, frames_expected, stderr_frames), 1):
            name, active, flags, phase, cursor, xy, hotspot = state
            assert (event["name"], event["frame"], event["active"], event["source_flags"], event["phase"],
                    event["cursor"], tuple(event["cursor_xy"]), tuple(event["hotspot"])) == (name, number, active, flags, phase, cursor, xy, hotspot)
            assert (event["width"], event["height"], event["format"], event["row_order"]) == (WIDTH, HEIGHT, "RGBA8", "bottom_first")
            assert event["pixels_checked"] == WIDTH * HEIGHT
            assert event["producer"] == event["consumer"] == number
            source_id = 1 if number <= 2 else 2 if number <= 6 else 0
            assert tuple(map(int, stream)) == (number, number, number, source_id, 3 if cursor else 0, 1)
            path = args.packet / f"{api}-pixels/{number:02d}-{name}.rgba"
            data = path.read_bytes(); assert len(data) == WIDTH * HEIGHT * 4
            actual = np.frombuffer(data, dtype=np.uint8).reshape(HEIGHT, WIDTH, 4)
            different = actual != expected
            mismatches = int(np.count_nonzero(np.any(different, axis=2)))
            maximum = int(np.abs(actual.astype(np.int16) - expected.astype(np.int16)).max())
            actual_hash = fnv_cached(data)
            expected_hash = fnv_cached(expected_bytes[number-1])
            assert event["fnv1a64"] == actual_hash and event["expected_fnv1a64"] == expected_hash
            assert mismatches == maximum == 0, (api, name, mismatches, maximum)
            assert event["mismatched_pixels"] == event["blend_rounding_pixels"] == event["max_channel_delta"] == 0
            api_raw[api].append(data)
            checked.append({"name": name, "frame": number, "bytes": len(data), "sha256": sha(data),
                            "fnv1a64": actual_hash, "expected_fnv1a64": expected_hash,
                            "pixels_compared": WIDTH * HEIGHT, "byte_mismatches": int(np.count_nonzero(different)),
                            "pixel_mismatches": mismatches, "maximum_channel_delta": maximum,
                            "producer": number, "consumer": number, **detail})
        final = next(e for e in events if e.get("event") == "final")
        assert final == {"event": "final", "pass": True, "frames": 8, "producer": 8, "consumer": 8,
                         "contexts_created": 3, "contexts_destroyed": 3, "fences": 4, "source_api": api,
                         "source_cpu_upload": False, "explicit_readback": True, "guest_os": False,
                         "optical": False, "performance_test": False}
        identities = {e["host_gpu"]: e["value"] for e in json_events(stderr.encode()) if "value" in e}
        assert identities["egl_vendor"] == "NVIDIA"
        assert identities["gl_vendor"] == "NVIDIA Corporation"
        assert identities["gl_renderer"] == "NVIDIA Tegra X1 (rev B) (nvgpu)/integrated"
        assert identities["gl_version"] == ("4.6.0 NVIDIA 32.3.1" if api == "gl" else "OpenGL ES 3.2 NVIDIA 32.3.1")
        contexts = [e for e in json_events(stderr.encode()) if e.get("host_gpu") == "context_create"]
        created = [e for e in contexts if e["success"]]
        rejected = [e for e in contexts if not e["success"]]
        assert len(created) == 3 and all(e["egl_error"] == 12288 for e in created)
        assert [(e["major"], e["minor"]) for e in created] == ([(4, 6)] * 3 if api == "gl" else [(3, 2)] * 3)
        assert len(rejected) == (0 if api == "gl" else 8)
        assert all(e["egl_error"] == 12297 for e in rejected)
        assert "native-presenter open native=720x1280 guest=1280x720 rotation=90" in stderr
        assert "cpu_upload=0 readback=0" in stderr
        assert "native-presenter qualification_readback=1 bytes=3686400" in stderr
        assert "native-presenter qualification_readback=0 bytes=0" in stderr
        assert "native-presenter close frames=8 success=1" in stderr
        apis[api] = {"exit_code": 0, "frames": checked, "renderer": identities,
                     "successful_upstream_context_callbacks": 3, "destroyed_upstream_context_callbacks": 3,
                     "expected_context_version_rejections": len(rejected), "upstream_finish_fences": 4,
                     "native_close_success": True, "negative_controls": negative,
                     "reported_capsets": caps,
                     "raw_diagnostic": "Unmodified NvGlDemo prints an out-of-range constant-blend alpha notice and uses alpha1.0; captured composed RGBA is independently exact."}
    assert all(a == b for a, b in zip(api_raw["gl"], api_raw["gles"]))
    changed_pixels = {}
    for left, right in [(0, 1), (0, 2), (2, 3), (3, 4), (2, 5), (6, 7)]:
        count = int(np.count_nonzero(np.any(frames_expected[left][0] != frames_expected[right][0], axis=2)))
        changed_pixels[STATES[left][0] + " -> " + STATES[right][0]] = count
    report = {"schema": "p1-native-presenter-physical-independent-review-v1",
              "reviewer": "CPU/input agent, independent from presenter/probe implementation and physical operator",
              "verdict": "PASS: all16 native composed frames byte-exact against a separate integer pixel oracle",
              "physical_archive": {**file_info(args.archive), "regular_files_verified": len(raw_members),
                                   "all_extracted_bytes_match_original_archive": True},
              "oracle": {"method": "Independent declarative GPU-clear textures plus exact rational pixel-center inverse rotation90, crop sampling and integer premultiplied-alpha composition; no production/probe oracle called.",
                         "native_size": [WIDTH, HEIGHT], "crop": [3, 5, 53, 47], "source_texture_size": [64, 64],
                         "clockwise_rotation": 90, "scale": "720/47", "top_letterbox_offset": "11000/47",
                         "dump_row_order": "bottom_first", "format": "RGBA8", "channel_tolerance": 0,
                         "logical_x_from_bottom_row_y": "(98273 - 94*y)/1440",
                         "logical_y_from_column_x": "(67633 - 94*x)/1440",
                         "physical_rotations_tested": [90], "frames": 16, "pixels_compared": WIDTH*HEIGHT*16,
                         "bytes_compared": WIDTH*HEIGHT*4*16, "pixel_mismatches": 0, "byte_mismatches": 0,
                         "gl_gles_pairwise_byte_identity": True, "state_change_pixel_counts_per_api": changed_pixels},
              "source_chain": {**provenance, "build_manifest": file_info(args.build_manifest),
                               "build_receipt": file_info(args.build_receipt), "probe": binary,
                               "physical_input_hashes": inputs, "compiler": manifest["compiler"],
                               "qualified_dependency_manifests": manifest["qualified_manifests"],
                               "dependency_qualification": "This packet rehashes the probe and prior qualified EGL/VirGL manifests, not each shared library again. NVIDIA identity is observed in raw context/renderer logs; source and prior package manifests are pinned.",
                               "builder_executed_gpu_or_display": manifest["gpu_or_display_executed_by_builder"],
                               "build_command_count": len(manifest["commands"])},
              "host": {"uname": (args.packet / "host-uname").read_text().strip(),
                       "boot_id": (args.packet / "host-boot-id").read_text().strip(),
                       "module_names": [line.split()[0] for line in (args.packet / "host-modules").read_text().splitlines()],
                       "gl_uptime_interval": [(args.packet / name).read_text().strip() for name in ("start.uptime", "end.uptime")],
                       "gles_uptime_interval": [(args.packet / name).read_text().strip() for name in ("gles-start.uptime", "gles-end.uptime")]},
              "presentation_path": {"source": "Real upstream VirGL resource textures painted solely by GPU FBO/scissor clears.",
                                    "import": "Production eglCreateImageKHR(GL_TEXTURE_2D) to glEGLImageTargetTexture2DOES; no CPU pixel upload.",
                                    "output": "Production native EGLStream/EGLOutput adapter, unchanged MIT NvGlDemo ownership; real query-stream producer and consumer counters1..8 each API.",
                                    "readback": "Explicit qualification-only glReadPixels captures composed back buffer before swap; no readback claim for ordinary runtime default.",
                                    "cleanup": "Adapter resource reset/unref, upstream cleanup, borrowed EGL close, readback disable and native owner close are on the success path. Upstream callbacks3created/3destroyed perAPI; separate anchor/output contexts have no independent numeric destruction counter."},
              "apis": apis, "raw_files": raw_members,
              "limitations": ["Native host qualification, not a standard guest driver or KDE session.",
                              "No optical display/video observation is present in this packet.",
                              "Explicit readback and bounded eight-frame runs are not FPS/latency or CPU/GPU utilization measurements.",
                              "Physical geometry in this packet covers720x1280 clockwise90 only; other rotations remain separate controls.",
                              "Driver/shared-library memory contents are not independently rehashed from the live process in this archive."],
              "review_script": file_info(Path(__file__))}
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with args.out.open("x") as output: json.dump(report, output, indent=2); output.write("\n")
    print(json.dumps({"verdict": report["verdict"], "pixels": WIDTH*HEIGHT*16,
                      "byte_mismatches": 0, "output": str(args.out), "sha256": sha(args.out.read_bytes())}))


if __name__ == "__main__":
    main()
