#!/usr/bin/env python3
"""Cross-build a frozen continuation's CPU checks without touching the console."""
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys
import tarfile

ROOT = pathlib.Path(__file__).resolve().parent
GIT = ["git", "-c", "safe.directory=" + str(ROOT / "source")]
HEAD = "ac016239697f56ff6284000f7d8c20c1becd838d"
TREE = "4f4e9dbc4a046b8660a04272b4b6baacaead9fc5"
TESTS = ["x64-x87-arithmetic", "x64-sse-unmasked", "x64-x87-environment",
         "x64-mmx-memory", "x64-mmx-lock"]


def save(name, value):
    (ROOT / name).write_text(json.dumps(value, indent=2) + "\n")


def run(name, argv, cwd=None):
    with (ROOT / (name + ".log")).open("xb") as log:
        result = subprocess.run(argv, cwd=cwd, stdout=log, stderr=log, timeout=600)
    save(name + ".json", {"argv": argv, "rc": result.returncode})
    if result.returncode:
        raise RuntimeError(name + " failed")


def main():
    if sys.argv[1:] in (["start"], ["start-resume"]):
        resume = sys.argv[1] == "start-resume"
        with (ROOT / ("driver-resume.log" if resume else "driver.log")).open("xb") as log:
            child = subprocess.Popen([sys.executable, __file__, "resume" if resume else "run"],
                stdin=subprocess.DEVNULL, stdout=log, stderr=log, start_new_session=True)
        save("launch-resume.json" if resume else "launch.json", {"pid": child.pid, "source": HEAD})
        print(json.dumps({"pid": child.pid, "root": str(ROOT)}))
        return
    if sys.argv[1:] not in (["run"], ["resume"]):
        raise SystemExit("Use start or run in a fresh build directory")
    try:
        save("status.json", {"phase": "clone", "source": HEAD})
        source = ROOT / "source"
        resumed = sys.argv[1] == "resume"
        if not resumed:
            run("clone", GIT + ["clone", "--filter=blob:none", "--no-checkout", "--depth=1",
                "--single-branch", "--branch", "p1/continuation-20261218-proshka",
                "https://github.com/Garyu-tt/skrillex.git", str(source)])
        run("sparse-02" if resumed else "sparse", GIT + ["sparse-checkout", "set", "source", "include", "tests",
            "third_party", "tools"], source)
        run("checkout", GIT + ["checkout", "--detach", HEAD], source)
        actual = subprocess.check_output(GIT + ["rev-parse", "HEAD^{tree}"], cwd=source, text=True).strip()
        if actual != TREE or subprocess.check_output(GIT + ["status", "--porcelain"], cwd=source).strip():
            raise RuntimeError("Source identity or cleanliness differs")
        build = ROOT / "build"
        common = ["make", "-j3", "BUILD_DIR=" + str(build),
                  "CFLAGS=-O2 -std=c11 -mcpu=cortex-a57 -mno-outline-atomics"]
        libs = [str(build / "aarch64" / name) for name in
                ("libskrillex-x87-softfloat.a", "libskrillex-softfloat.a")]
        save("status.json", {"phase": "libraries", "source": HEAD, "tree": TREE})
        run("libraries", common + libs, source)
        flags = "CPPFLAGS=-Iinclude -DSKR_DIAGNOSTIC_TRACK_OS_XMM -DSKR_DIAGNOSTIC_X87_SOFTFLOAT "
        flags += "-DSKR_DIAGNOSTIC_SSE_SOFTFLOAT -DSKR_DIAGNOSTIC_SSE_UNMASKED"
        save("status.json", {"phase": "cross-build", "source": HEAD, "tree": TREE})
        run("cpu-build", common + [flags, "LDFLAGS=" + " ".join(libs)] +
            [str(build / "aarch64" / name) for name in TESTS], source)
        package = ROOT / "package"
        (package / "bin").mkdir(parents=True)
        records = {}
        for name in TESTS:
            path = package / "bin" / name
            shutil.copyfile(build / "aarch64" / name, path)
            path.chmod(0o755)
            records["bin/" + name] = {"bytes": path.stat().st_size,
                "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
        manifest = {"source_remote": HEAD, "source_tree": TREE, "files": records,
                    "scope": "CPU instruction tests; no desktop acceptance"}
        (package / "MANIFEST.json").write_text(json.dumps(manifest, indent=2) + "\n")
        (package / "SHA256SUMS").write_text("".join(v["sha256"] + "  " + k + "\n" for k, v in records.items()))
        archive = ROOT / "cpu-tests.tar.gz"
        with tarfile.open(archive, "w:gz") as tar:
            for path in sorted(package.rglob("*")):
                tar.add(path, arcname=str(path.relative_to(package)), recursive=False)
        network = [{"interface": p.name, "mac": (p / "address").read_text().strip()}
            for p in pathlib.Path("/sys/class/net").iterdir()
            if (p / "device/driver").resolve().name == "cdc_ncm"]
        save("network.json", network)
        save("status.json", {"phase": "ready", **manifest, "archive_bytes": archive.stat().st_size,
            "archive_sha256": hashlib.sha256(archive.read_bytes()).hexdigest()})
    except BaseException as error:
        save("status.json", {"phase": "failed", "error": str(error)})
        raise


if __name__ == "__main__":
    main()
