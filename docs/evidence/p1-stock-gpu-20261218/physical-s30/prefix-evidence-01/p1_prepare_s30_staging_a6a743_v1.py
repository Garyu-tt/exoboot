from pathlib import Path,PurePosixPath
import base64,gzip,hashlib,io,json,tarfile
BASE=Path(__file__).resolve().parent
OUT=BASE/"p1-s30-staging-a6a743-v1"
OUT.mkdir(exist_ok=False)
addon=BASE/"p1-integrated-runtime-20261218-v1/build-v4/integrated-runtime-arm64-addon.tar.gz"
b=addon.read_bytes()
sha=lambda x:hashlib.sha256(x).hexdigest()
assert len(b)==1371264 and sha(b)=="e3c75100fa16565a70d678c7ce549079e7f11719939f09d27015941861d50e00"
with tarfile.open(fileobj=io.BytesIO(b),mode="r:gz") as t:
 for member in t.getmembers():
  p=PurePosixPath(member.name)
  assert not p.is_absolute() and ".." not in p.parts and (member.isfile() or member.issym())
  if member.issym():
   assert p.parent.as_posix()=="lib" and "/" not in member.linkname and member.linkname not in ("..",".")
   assert t.getmember("lib/"+member.linkname).isfile()
 manifest_data=t.extractfile("MANIFEST.json").read()
 assert sha(manifest_data)=="df7530d52f1114a7c1c45618f30082bf29db49df85ec342f981de00688fa99df"
 manifest=json.loads(manifest_data)
 assert manifest["skrillex_commit"]=="d664a40d456fafca979ea6f6ea6b8cac2b570455"
 for record in manifest["files"]:
  payload=t.extractfile(record["path"]).read()
  assert len(payload)==record["bytes"] and sha(payload)==record["sha256"]
 sums=t.extractfile("SHA256SUMS").read()
 assert sha(sums)=="5f836e91d8079068319d9d82b3d920e82720e5f1d2ea80496f609ac48d9b6c86"
control=json.loads((BASE/"p1-stock-gpu-controls-a6a743-v1.json").read_text())
files=[("integrated-runtime-arm64-addon.tar.gz",b)]
for record in control["files"]:
 p=PurePosixPath(record["name"]);assert p.name==str(p) and p.name in ["launch30.sh","guest-accept-once.sh"]
 payload=base64.b64decode(record["base64"],validate=True)
 assert sha(payload)==record["sha256"] and len(payload)==record["bytes"]
 files.append((str(p),payload))
checks=list(control["base_input_checks"])
checks += [{"path":"/run/p0/p1-a6a743/native-runtime-v1/"+r["path"],"sha256":r["sha256"]} for r in manifest["files"]]
checks += [{"path":"/run/p0/p1-a6a743/native-runtime-v1/MANIFEST.json","sha256":sha(manifest_data)},{"path":"/run/p0/p1-a6a743/native-runtime-v1/SHA256SUMS","sha256":sha(sums)}]
for name,payload in files[1:]:checks.append({"path":"/run/p0/p1-a6a743/s30/"+name,"sha256":sha(payload)})
assert len({c["path"] for c in checks})==len(checks)
checkdata="".join(c["sha256"]+"  "+c["path"]+"\n" for c in sorted(checks,key=lambda c:c["path"])).encode("ascii")
files.append(("native-runtime-v1-inputs.sha256",checkdata))
receipt={"schema":"p1-s30-staging-wrapper-v1","runtime_sha256":"73cde071b1df44047c75026a5f0f21c2a214a6b7aca2f181cb653e6886845df8","runtime_manifest_sha256":sha(manifest_data),"input_list_sha256":sha(checkdata),"checks":len(checks),"files":[{"path":n,"bytes":len(d),"sha256":sha(d)} for n,d in files],"physical_execution":False}
files.append(("staging.json",(json.dumps(receipt,indent=2)+"\n").encode()))
buffer=io.BytesIO()
with tarfile.open(fileobj=buffer,mode="w",format=tarfile.USTAR_FORMAT) as t:
 for name,data in files:
  info=tarfile.TarInfo(name);info.size=len(data);info.mode=0o644;info.mtime=0;t.addfile(info,io.BytesIO(data))
raw=gzip.compress(buffer.getvalue(),compresslevel=9,mtime=0)
(OUT/"s30-staging.tar.gz").write_bytes(raw)
receipt.update({"archive":"s30-staging.tar.gz","bytes":len(raw),"sha256":sha(raw)})
(OUT/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
print(json.dumps(receipt),flush=True)
