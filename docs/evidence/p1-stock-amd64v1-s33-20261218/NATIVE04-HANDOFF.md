# Native04 to S33

## S33 native04 sealed; physical launch still pending

S32 ended2026-12-18T20:53:18Z with raw143 after an owner-requested stop,
not an observed physical /init failure. Its last periodic retired897305703.
The full43-file final archive and exact128MiB COW were transferred, extracted,
fsynced and rehashed on the laptop (see S32 verified evidence). USB0073 then
normally unmounted only the closed owned S32 COW tmpfs after hash/PID checks.
The complete archive remains on Switch and laptop; no S31 base, SD or A slot
was changed. Last issued USB command0074. No physical guest currently runs.

Native04 completed2026-12-18T21:20:34Z. Source b3a033fa20ade974e2ad7276a0cd155670b989cc,
tree bb04096c8d3f56e8f28767d70463ab4d6754a1c3; builder59c530516ad567b4f9e3d3287c8bc563ea9e68d1.
The experimental virtual Intel vendor enables original glibc2.39 leaf1
initialization; MSR0x8b and precise guest #GP recovery qualify both the
reference and native paths. The original loader and five-flag MSR gates pass.
See native04-artifact-audit.json for all hashes and25 regular/4 symlink audit.

S33 launcher pins the601112-byte binary81d08ef4..., manifest3ee082c4... and
sums58137c22... . Archive6746652 bytes SHA3638012a1f7aaf9d579776e2a8444ef2704b1ecaa47a7836e87d8a608c9ffa52.
Page-rounded archive6750208 +regular files8953856 +control4194304 =19898368
bytes, within the full32MiB transfer reserve. Original expanded initrd is
reused in S32; no copy is required. Preliminary USB0074 memory admission fits
with20647936 bytes remaining, all CMA excluded; actual prestage/poststage and
child admission are still required. S33 root exists with preliminary checks
only: no sample, runtime or COW has been created. Next is sealed transfer and
once-only launch. Do not treat preparation as physical execution or KDE.

Hosted b3a033 candidate is prepared but UNLAUNCHED: VM available3.3GiB fails
its unchanged4GiB guard. Leave unrelated services alone. Physical S33 is the
primary next experiment. See graphics acceptance handoff for exact existing
root serial autologin, Plasma session and framebuffer evidence limitations.
