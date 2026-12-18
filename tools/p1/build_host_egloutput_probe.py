#!/usr/bin/env python3
"""Build optional native EGLStream probe using unchanged NVIDIA MIT samples.
No host installation, no guest changes; all outputs go to a fresh directory.
"""
from pathlib import Path, PurePosixPath
import argparse, base64, gzip, hashlib, io, json, os, shutil, subprocess, tarfile

def sha(b): return hashlib.sha256(b).hexdigest()

def unpack(encoded, digest, destination):
    b=base64.b64decode(encoded.read_bytes(),validate=True)
    if sha(b)!=digest: raise ValueError("archive hash mismatch: "+str(encoded))
    destination.mkdir()
    with tarfile.open(fileobj=io.BytesIO(b),mode="r:gz") as t:
        for m in t:
            p=PurePosixPath(m.name)
            if not m.isfile() or p.is_absolute() or ".." in p.parts:
                raise ValueError("unsafe source archive")
            q=destination/Path(*p.parts);q.parent.mkdir(parents=True,exist_ok=True)
            with q.open("xb") as f: f.write(t.extractfile(m).read())
    return b

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--work-dir",type=Path,required=True)
    ap.add_argument("--sources",type=Path,required=True)
    ap.add_argument("--nvgldemo",type=Path,required=True)
    ap.add_argument("--drm-headers",type=Path,required=True)
    ap.add_argument("--egl-build",type=Path,required=True)
    ap.add_argument("--virgl-build",type=Path,required=True)
    ap.add_argument("--gles-package",type=Path,required=True)
    a=ap.parse_args()
    work=a.work_dir.resolve();work.mkdir(exist_ok=False)
    source=work/"src";source.mkdir()
    entries=json.loads(a.sources.read_text())
    expected={"host-virgl-probe.c","native-egloutput.c","native-egloutput.h"}
    if set(entries)!=expected: raise ValueError("unexpected probe source set")
    for name,item in entries.items():
        b=item["content"].encode()
        if sha(b)!=item["sha256"]: raise ValueError("probe source mismatch")
        (source/name).write_bytes(b)
    nv=work/"nvgldemo"
    nv_archive=unpack(a.nvgldemo,"81c82e4d4ccdbeb6fbe83cf0a4450dfcca7517e09205746a6c3004abc5b13746",nv)
    headers=work/"drm-headers"
    drm_archive=unpack(a.drm_headers,"81be549120f3b470e7a46a91065387c746f9f726c3647e8fdf6eb82fd36a3fff",headers)
    egl=a.egl_build.resolve();virgl=a.virgl_build.resolve()
    runtimes=[(egl/"runtime","291a18b933acdbf02c42d598e1116c8f2f7517a5ea991c2b887efe6048850c9d"),
              (virgl/"runtime","b3a19ac28524ccdde20dd3fbfa3cc38fdc159139179967923ae0306074ba1f87")]
    for runtime,digest in runtimes:
        manifest=runtime/"MANIFEST.json"
        if sha(manifest.read_bytes())!=digest: raise ValueError("runtime manifest mismatch")
        for item in json.loads(manifest.read_text())["files"]:
            q=runtime/item["path"]
            if sha(q.read_bytes())!=item["sha256"]: raise ValueError("qualified runtime changed: "+str(q))
    pkg=a.gles_package
    if sha(pkg.read_bytes())!="eff08d1b443dd36d30b908d0122c8085319445d190040db1ff50eb244a28fb3a":
        raise ValueError("GLES development package mismatch")
    gles=work/"gles-headers";gles.mkdir()
    proc=subprocess.Popen(["dpkg-deb","--fsys-tarfile",str(pkg)],stdout=subprocess.PIPE)
    with tarfile.open(fileobj=proc.stdout,mode="r|") as t:
        for m in t:
            name=m.name.removeprefix("./")
            if m.isfile() and name.startswith(("usr/include/GLES2/", "usr/include/GLES3/")) and name.endswith(".h"):
                q=gles/Path(name).relative_to("usr/include")
                q.parent.mkdir(parents=True,exist_ok=True)
                q.write_bytes(t.extractfile(m).read())
    if proc.wait()!=0 or not (gles/"GLES2/gl2ext.h").is_file(): raise ValueError("missing GLES headers")
    upstream=list((virgl/"source").glob("virglrenderer-*"))
    if len(upstream)!=1: raise ValueError("ambiguous existing VirGL source")
    upstream=upstream[0];vbuild=virgl/"build"
    if not (vbuild/"config.h").is_file(): raise ValueError("existing VirGL config absent")
    cc=shutil.which("aarch64-linux-gnu-gcc")
    if not cc: raise ValueError("existing ARM64 compiler absent")
    obj=work/"objects";obj.mkdir()
    commands=[]
    def run(name,argv,expected_status=0):
        r=subprocess.run([str(x) for x in argv],capture_output=True,timeout=45)
        (work/(name+".stdout")).write_bytes(r.stdout)
        (work/(name+".stderr")).write_bytes(r.stderr)
        commands.append({"name":name,"argv":[str(x) for x in argv],"exit_code":r.returncode,
                         "stdout_sha256":sha(r.stdout),"stderr_sha256":sha(r.stderr)})
        (work/"commands.json").write_text(json.dumps(commands,indent=2)+"\n")
        print(json.dumps({"command":name,"exit_code":r.returncode}),flush=True)
        if r.returncode!=expected_status: raise RuntimeError("command failed: "+name)
    common=[cc,"-std=gnu11","-O2","-Wall","-Wextra","-DEGL_NO_PLATFORM_SPECIFIC_TYPES=1",
            "-DGL_GLEXT_PROTOTYPES=1","-DEGL_EGLEXT_PROTOTYPES=1","-DNVGLDEMO_HAS_DEVICE=1",
            "-I"+str(gles),"-I"+str(egl/"include"),"-I"+str(headers/"include"),
            "-I"+str(headers/"include/libdrm"),"-I"+str(nv),"-I"+str(source)]
    nv_names=["nvgldemo_main.c","nvgldemo_parse.c","nvgldemo_shader.c","nvgldemo_math.c",
              "nvgldemo_texture.c","nvgldemo_socket.c","nvgldemo_os_posix.c",
              "nvgldemo_preswap.c","nvgldemo_cqueue.c","nvgldemo_win_egldevice.c"]
    # New libdrm headers use stdbool; the unchanged 2019 sample has its own
    # enum bool. Parse public DRM declarations first, then remove only those
    # macros before the sample declaration. Both source/header byte sets stay exact.
    compat=source/"native-drm-headers-compat.h"
    compat.write_text("#include <xf86drmMode.h>\n#undef bool\n#undef true\n#undef false\n")
    objects=[]
    for name in nv_names:
        target=obj/(Path(name).stem+".o")
        prefix=["-include",compat] if name=="nvgldemo_win_egldevice.c" else []
        run("compile-"+Path(name).stem,common+prefix+["-c",nv/name,"-o",target])
        objects.append(target)
    helper=obj/"native-egloutput.o"
    run("compile-native-output",common+["-Werror","-Wpedantic","-c",source/"native-egloutput.c","-o",helper])
    objects.append(helper)
    includes=[upstream/"src",vbuild,vbuild/"src",upstream/"tests",
              upstream/"src/gallium/include",upstream/"src/gallium/auxiliary",
              upstream/"src/mesa",upstream/"src/mesa/compat",upstream/"src/mesa/pipe",
              upstream/"src/mesa/util",vbuild/"src/gallium",
              virgl/"dependencies/usr/include",egl/"include",source]
    probe_common=[cc,"-std=c11","-O2","-Wall","-Wextra","-Werror","-DHAVE_CONFIG_H=1",
                  "-include",vbuild/"config.h"]+["-I"+str(p) for p in includes]
    encoder=obj/"testvirgl_encode.o"
    run("compile-upstream-encoder",probe_common+["-c",upstream/"tests/testvirgl_encode.c","-o",encoder])
    probe=obj/"host-virgl-output.o"
    run("compile-output-probe",probe_common+["-DP1_NATIVE_OUTPUT=1","-c",source/"host-virgl-probe.c","-o",probe])
    runtime=work/"runtime";runtime.mkdir()
    binary=runtime/"host-virgl-egloutput-probe"
    er=egl/"runtime";vr=virgl/"runtime"
    static_libraries=[vbuild/"src/gallium/libgallium.a",vbuild/"src/mesa/libmesa.a"]
    libraries=[vr/"lib/libvirglrenderer.so.1"]+static_libraries+[vr/"lib/libepoxy.so.0",
               er/"lib/libEGL.so.1",er/"lib/libGLESv2.so.2",
               "-Wl,-rpath-link,"+str(vr/"lib"),"-Wl,-rpath-link,"+str(er/"lib"),
               "-ldl","-lm","-pthread"]
    run("link-output-probe",[cc,probe,encoder]+objects+libraries+["-o",binary])
    baseline=obj/"host-virgl-baseline.o"
    run("compile-baseline-probe",probe_common+["-c",source/"host-virgl-probe.c","-o",baseline])
    base_binary=work/"host-virgl-default"
    run("link-baseline-probe",[cc,baseline,encoder]+libraries+["-o",base_binary])
    qemu=["qemu-aarch64","-cpu","cortex-a57",er/"lib/ld-linux-aarch64.so.1",
          "--inhibit-cache","--library-path",str(vr/"lib")+":"+str(er/"lib")]
    run("loader-help",qemu+[binary,"--help"])
    run("loader-list",qemu[:8]+["--list",binary])
    run("refuse-software-presentation",qemu+[binary,"--present-egloutput","--allow-software-for-testing"],2)
    run("baseline-no-presentation",qemu+[base_binary,"--present-egloutput"],2)
    launcher="""#!/bin/sh
set -eu
test "$#" -ge 2
probe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
egl_dir=$1
virgl_dir=$2
shift 2
case "$egl_dir:$virgl_dir" in /*:/*) ;; *) exit 2;; esac
unset LD_PRELOAD LD_AUDIT
export __EGL_VENDOR_LIBRARY_FILENAMES="$egl_dir/nvidia.json"
exec "$egl_dir/lib/ld-linux-aarch64.so.1" --inhibit-cache --library-path "$virgl_dir/lib:$egl_dir/lib" "$probe_dir/host-virgl-egloutput-probe" "$@"
"""
    (runtime/"run-host-virgl-egloutput.sh").write_text(launcher)
    (runtime/"run-host-virgl-egloutput.sh").chmod(0o755)
    (runtime/"src").mkdir()
    for p in source.iterdir(): shutil.copyfile(p,runtime/"src"/p.name)
    (runtime/"nvgldemo-mit-sources-v1.tgz").write_bytes(nv_archive)
    (runtime/"libdrm-headers-only-v1.tgz").write_bytes(drm_archive)
    shutil.copyfile(__file__,runtime/"build_host_egloutput_probe.py")
    files=[]
    for p in sorted(runtime.rglob("*")):
        if p.is_file(): files.append({"path":p.relative_to(runtime).as_posix(),"bytes":p.stat().st_size,"sha256":sha(p.read_bytes())})
    manifest={"schema":"p1-native-virgl-egloutput-probe-v1","scope":"native host GPU image/stream qualification; no guest OS or optical evidence",
              "compiler":{"path":cc,"sha256":sha(Path(cc).read_bytes())},
              "upstream_nvgldemo_modified":False,"native_driver_modified":False,
              "source_hashes":{k:v["sha256"] for k,v in entries.items()},
              "encoder_static_libraries":[{"path":str(p),"bytes":p.stat().st_size,
                                            "sha256":sha(p.read_bytes())} for p in static_libraries],
              "base_egl_manifest_sha256":runtimes[0][1],"base_virgl_manifest_sha256":runtimes[1][1],
              "commands":commands,"files":files,"physical_execution":False}
    (runtime/"MANIFEST.json").write_text(json.dumps(manifest,indent=2)+"\n")
    buf=io.BytesIO()
    with tarfile.open(fileobj=buf,mode="w",format=tarfile.USTAR_FORMAT) as t:
        for p in sorted(runtime.rglob("*")):
            if p.is_file():
                b=p.read_bytes();m=tarfile.TarInfo(p.relative_to(runtime).as_posix())
                m.size=len(b);m.mode=0o755 if os.access(p,os.X_OK) else 0o644;m.mtime=0
                t.addfile(m,io.BytesIO(b))
    data=gzip.compress(buf.getvalue(),9,mtime=0);archive=work/"native-egloutput-arm64-addon.tar.gz"
    archive.write_bytes(data)
    receipt={"archive":str(archive),"bytes":len(data),"sha256":sha(data),
             "binary_bytes":binary.stat().st_size,"binary_sha256":sha(binary.read_bytes()),
             "manifest_sha256":sha((runtime/"MANIFEST.json").read_bytes()),"physical_execution":False}
    (work/"bundle-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
    print(json.dumps(receipt),flush=True)

if __name__=="__main__": main()

