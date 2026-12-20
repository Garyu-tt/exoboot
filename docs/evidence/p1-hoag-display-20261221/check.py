#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Verify the landscape 1280x720 producer at absolute 0 degrees using local CPU tools."""
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
EXO = Path(os.getenv("EXOBOOT_ROOT", HERE.parents[2])).resolve()
SKR = Path(os.getenv("SKRILLEX_ROOT", HERE.parents[3] / "skrillex")).resolve()
COORD = EXO / "docs/evidence/p1-g09-native17-physical-20261220/coordinates"
P1 = EXO / "tools/p1"


def reviewed(path, digest):
    data = path.read_bytes()
    if path.is_symlink() or sha256(data).hexdigest() != digest:
        raise ValueError(f"review changed input {path.name}")
    return data.decode("ascii")


def emit(temp):
    generator = COORD / "source_check.py"
    reviewed(generator, "aa9a04abbfae8452dd02609e0cdf254b4690f364c00bcf668d35fc7d02ad425d")
    code = subprocess.check_output([sys.executable, "-IB", generator, EXO, SKR],
                                   cwd=temp).decode("ascii")
    source = reviewed(P1 / "native-virgl-presenter.c",
                      "97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef")
    reviewed(P1 / "native-output-device.c",
             "31755704c2a19267a3049e17520bdf5644f0e7b5c7748244c8149cfd003c216e")
    reviewed(P1 / "native-output-device.h",
             "e94b4d981a91c8d152c5084edf4c6a165b8c5c72736ddea5f47193d6c69a5726")
    if (P1 / "nvgldemo.h").exists():
        raise ValueError("the CPU stub must own the demonstration interface")
    # Change only the CPU stubs preceding the extracted presenter functions.
    # Preserve the original G09 coordinate_test for a 90-degree control.
    edits = [
        ("typedef struct { int opaque; } NativeState;", ""),
        ("static float attr[2][8];", """typedef struct { unsigned rotation; SkrVirglPresenter sink; } Owner;
typedef struct { int opaque; ImportedImage scanout, cursor; SkrVirtioGpuRect crop;
    P1NativeOutputDevice native;
    Owner *owner; SkrVirtioGpuCursor pointer; } NativeState;
static float attr[2][8];
static unsigned bound;"""),
        ("calls = (target == GL_TEXTURE_2D && texture == 7)",
         "bound = texture;\n    calls = (target == GL_TEXTURE_2D && (texture == 7 || texture == 8))"),
        ("opacity == 1.0f", "opacity == (bound == 7 ? 1.0f : 0.0f)"),
    ]
    for before, after in edits:
        if code.count(before) != 1 or code.index(before) > code.index("static int valid_rect("):
            raise ValueError("unexpected stub")
        code = code.replace(before, after)
    lines = source.splitlines(keepends=True)
    for begin, end in [(265, 288), (464, 484)]:
        if code.count("".join(lines[begin-1:end])) != 1:
            raise ValueError("production function changed")
    (temp / "reviewed.inc").write_text(code, encoding="ascii")
    (temp / "draw.inc").write_text("".join(lines[305:333]), encoding="ascii")
    (temp / "viewport.inc").write_text(lines[300], encoding="ascii")
    (temp / "mode.inc").write_text("".join(lines[524:526]), encoding="ascii")


def main():
    variants = [
        ("gcc", []),
        ("clang", []),
        ("aarch64-linux-gnu-gcc", ["qemu-aarch64", "-cpu", "cortex-a57"]),
    ]
    with tempfile.TemporaryDirectory(prefix=".cpu-", dir=HERE) as name:
        temp = Path(name)
        os.environ["TMPDIR"] = str(temp)
        emit(temp)
        for cc, emulator in variants:
            cmd = [cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic",
                   "-I", temp, "-I", HERE, "-I", P1, "-I", SKR / "tools/virgl", "-I", SKR / "include"]
            if emulator:
                cmd.append("-static")
            exe = temp / (cc + "-check")
            print(" ".join([cc, *emulator]), flush=True)
            subprocess.run([*cmd, HERE / "landscape.c", P1 / "native-output-device.c",
                            P1 / "native-presenter-geometry.c",
                            "-lm", "-o", exe], cwd=temp, check=True)
            for args in (["mismatch"], ["missing-stream"], []):
                subprocess.run([*emulator, exe, *args], cwd=temp, check=True)


if __name__ == "__main__":
    main()
