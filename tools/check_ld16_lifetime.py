#!/usr/bin/env python3
"""Host-only, full duplex ABI2 lifetime test with the Skrillex test peer."""
from pathlib import Path
import os
import select
import shlex
import subprocess as sp
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
if len(sys.argv) != 2:
    raise SystemExit("usage: check_ld16_lifetime.py /path/to/ld16-completion")
peer = Path(sys.argv[1]).resolve(strict=True)
runner = shlex.split(os.environ.get("LD16_PEER_RUNNER", ""))
early = ("no owner", "owner veto", "empty pool", "B102 C0NC",
         "B122 reset mask alone", "missing CPU read", "CPUG mismatch",
         "zero TTBR0", "misaligned TTBR0", "TTBR0 below tables",
         "TTBR0 overlaps guard", "TTBR0 high alias", "veto release failed")
denied = ("17 banks exceed capacity", "geometry MATCH, Nyx RANGE")
unpublished = (*early, *denied)
fragmented = ("16 banks halt", "16 banks foreign snapshot")
names = ("halt", *early, "start veto",
         "start uncertain", "bad start report", "timeout", "poll uncertain",
         "lost exclusion", "stop failed", "false stop", "invalidate failed",
         "snapshot failed", "corrupt terminal", "release failed", "invalid release result",
         *denied, *fragmented)

def cases():
    for i, name in enumerate(names):
        yield name, [str(i)], name not in unpublished, name in fragmented
    boundaries = ("after acquire", "after power sample", "after accept", "before start",
                  "before poll", "after poll", "after stop", "after invalidate",
                  "before snapshot", "after snapshot", "before release")
    for i, boundary in enumerate(boundaries, 1):
        for rc in (0, -1, 2):
            # prepare_and_clean publishes immediately before the start check.
            yield f"held={rc} {boundary}", [str(i), str(rc)], i >= 4, True

def refused(mode, bad):
    result = sp.run([*runner, peer, mode], input=bad, capture_output=True, timeout=5)
    if result.returncode != 1 or result.stdout:
        raise ValueError(f"{mode}: peer failed to reject the other bank layout")

with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    (path / "utils").mkdir()
    # Match the BDK's 32-bit FatFs ABI, as in check_sd_mount.sh.
    types = (root / "bdk/utils/types.h").read_text()
    (path / "utils/types.h").write_text(types.replace("long LONG;", "int LONG;")
                                       .replace("long DWORD;", "int DWORD;"))
    exe = path / "lifetime"
    flags = ["-std=gnu11", "-O2", "-ffunction-sections", "-fdata-sections",
             "-Itests/sd_mount_mock", "-I" + tmp, "-Ibdk",
             '-DFFCFG_INC="../nyx/nyx_gui/libs/fatfs/ffconf.h"', '-DGFX_INC="gfx_utils.h"',
             "-DEXO_LD16_WINDOW", "-DEXO_LD16_RAM_GUARD", "-DEXO_LD16_HOLD",
             "-DEXO_LD16_RETAIN", "-DEXO_LD16_FENCE"]
    cc = [os.environ.get("CC", "cc"), *flags, *shlex.split(os.environ.get("EXTRA_CFLAGS", ""))]
    sp.run([*cc, "-c", "bdk/storage/ramdisk.c", "-o", path / "ram.o"], cwd=root, check=True)
    sp.run([*cc, "-Wall", "-Wextra", "-Werror", "tests/exoboot_linux_direct16_lifetime.c",
            path / "ram.o", "-Wl,--gc-sections", "-o", exe], cwd=root, check=True)
    single_page = single_reply = None
    for name, args, publishes, multi in cases():
        with sp.Popen([exe, *args], stdin=sp.PIPE, stdout=sp.PIPE, stderr=sp.PIPE) as p:
            try:
                if not select.select([p.stdout], [], [], 5)[0]:
                    raise TimeoutError(f"{name}: missing request")
                page = os.read(p.stdout.fileno(), 4096)
                if len(page) not in (0, 4096):
                    raise ValueError("truncated test request")
                if bool(page) != publishes:
                    raise RuntimeError(f"{name}: unexpected publication")
                reply = b""
                if page:
                    mode = "--transaction-fragmented" if multi else "--transaction"
                    reply = sp.run([*runner, peer, mode], input=page, stdout=sp.PIPE,
                                   timeout=5, check=True).stdout
                    request = slice(160 * 4, 336 * 4)
                    if len(reply) != 4096 or reply[request] != page[request]:
                        raise ValueError("incomplete or unbound test peer reply")
                    if name == "halt":
                        single_page, single_reply = page, reply
                    elif name == "16 banks halt":
                        refused("--transaction", page)
                        refused(mode, single_page)
                        print("Both mismatched bank layouts refused by Skrillex")
                    elif name == "16 banks foreign snapshot":
                        # Replay a complete, previously accepted one-bank response.
                        reply = single_reply
                # The controller may never request a snapshot after a failure.
                more, err = p.communicate(reply, timeout=5)
                if p.returncode or more:
                    raise RuntimeError(f"{name}: producer exit {p.returncode}, {err!r}")
                print(name, err.decode().strip())
                if name == "halt":
                    stale = bytearray(page)
                    stale[368*4:369*4] = b"STOP"
                    for bad in (page[:-1], page+b"!", bytes(stale), reply):
                        rejected = sp.run([*runner, peer, "--transaction"], input=bad,
                                          capture_output=True, timeout=5)
                        if rejected.returncode not in (1, 2) or rejected.stdout:
                            raise ValueError("peer accepted invalid length or stale state")
                    print("Four stale/length refusals PASS")
            finally:
                if p.poll() is None:
                    p.kill()
    print("PASS: real driver pins, synthetic owner and CPU, ABI2 test peer only")
