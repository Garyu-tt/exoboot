import gzip, hashlib, io, json, os, re, tarfile, urllib.request
from pathlib import Path, PurePosixPath

BASE = Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
D = BASE / 'p1-native06-evidence-bbd0941-01'
SHA = '771d803a4230fc45fdc9417808f095d94c0a9061c29297784048e0acc6edefa1'
SIZE = 445026
ROOT = 'p1-native06-cpu-control-01'
META = 'p1-native06-export-01/source.sha256'
CPU_SHA = '18fa595cb78b014183ad7f7c635a12f7f2ef60bd5a9b541a9aa8172b65ce0a35'
SCRIPT_SHA = '80a8bc0a5b9f32c58ff6dd8cef923719436c10b1b12b2bedc80f7f738ac91698'
sha = lambda b: hashlib.sha256(b).hexdigest()

os.umask(0o077)
D.mkdir(mode=0o700, exist_ok=False)
with urllib.request.urlopen('http://172.31.0.2:26372/native06-pf-control.tar.gz', timeout=20) as response:
    data = response.read(SIZE + 1)
assert len(data) == SIZE and sha(data) == SHA
archive = D / 'native06-pf-control.tar.gz'
with archive.open('xb') as out:
    out.write(data)
    out.flush()
    os.fsync(out.fileno())
assert sha(archive.read_bytes()) == SHA
with gzip.GzipFile(fileobj=io.BytesIO(data)) as src:
    inflated = src.read(8 * 1024 * 1024 + 1)
assert len(inflated) <= 8 * 1024 * 1024
names, members = set(), {}
with tarfile.open(fileobj=io.BytesIO(inflated), mode='r:') as src:
    for member in src:
        name = member.name.rstrip('/') if member.isdir() else member.name
        path = PurePosixPath(name)
        assert str(path) == name and not path.is_absolute() and '..' not in path.parts
        assert re.fullmatch(r'[A-Za-z0-9_./-]+', name)
        assert path.parts[0] == ROOT or name == META
        assert name not in names and len(names) < 96
        names.add(name)
        assert not member.sparse and not member.pax_headers
        assert member.type in (tarfile.REGTYPE, tarfile.AREGTYPE, tarfile.DIRTYPE)
        if member.isdir():
            assert member.size == 0
            continue
        assert 0 <= member.size <= 4 * 1024 * 1024
        members[name] = src.extractfile(member).read()
        assert len(members[name]) == member.size
expected = {}
for line in members[META].decode('ascii').splitlines():
    match = re.fullmatch(r'([0-9a-f]{64})  (.+)', line)
    assert match
    digest, name = match.groups()
    assert name not in expected
    expected[name] = digest
assert expected.keys() == members.keys() - {META}
assert all(sha(members[name]) == digest for name, digest in expected.items())
assert len(members[ROOT + '/x64-pf-continuation']) == 992336
assert sha(members[ROOT + '/x64-pf-continuation']) == CPU_SHA
assert sha(members[ROOT + '/control.sh']) == SCRIPT_SHA
R = ROOT + '/run-attempt-28379/'
read = lambda name: members[R + name].decode('ascii')
assert read('raw-status').strip() == '0' and read('stderr') == ''
markers = [f'Page-fault continuation {mode}: recovery and precise retry guards PASS' for mode in ('reference', 'native')]
assert all(read('stdout').splitlines().count(marker) == 1 for marker in markers)
closed = 'closed status=3 end=2026-12-18T22:41:42Z'
assert read('s33.before').strip() == closed == read('s33.after').strip()
assert read('priority-policy').strip() == 'requested_nice=19 verified_owner_nice=19 method=self-renice-before-fork'
stat = lambda name: read(name).rsplit(') ', 1)[1].split()
before, after = stat('priority-owner.before.stat'), stat('priority-owner.after.stat')
assert before[19] == after[19] and after[16] == '19'
assert stat('control-start.stat')[16] == '19'
result = dict(schema='p1-native06-physical-control-evidence-v1', verified=True,
    physical_cpu_pass=True, guest_boot_qualified=False, kde_qualified=False,
    archive=str(archive), archive_bytes=SIZE, archive_sha256=SHA,
    archive_fsync_and_readback=True, all_member_source_hashes_verified=True,
    regular_member_count=len(members), member_total_bytes=sum(map(len, members.values())),
    start_utc=read('before.utc').strip(), end_utc=read('after.utc').strip(),
    raw_status=0, markers=markers, binary_sha256=CPU_SHA, control_sha256=SCRIPT_SHA,
    source_commit='7ab2dba946c5c89ef3e161faefe6e0fb8d29e134',
    record='/run/p0/' + R.rstrip('/'), nice=19, admission=json.loads(read('admission.json')),
    directory_power_loss_durability_claimed=False)
with (D / 'verification.json').open('x') as out:
    json.dump(result, out, indent=2)
    out.write('\n')
    out.flush()
    os.fsync(out.fileno())
print(json.dumps(result, indent=2))
