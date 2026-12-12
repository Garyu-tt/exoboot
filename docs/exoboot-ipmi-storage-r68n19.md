# R68n19 - local IPMI configuration storage

Baseline 88562064. Add IPMI Settings / Settings storage with
explicit Save settings to SD, Load saved settings and Load backup
into RAM. No automatic application, account creation or listener.
No password, key, token or enable-service field in the record.

IMP1 fixed 128-byte record: magic at 0, version at 4, flags at 5,
LE port at 6, LE IPv4 values at 8..23, canonical zero-padded
hostname at 24..87 and username at 88..120, reserved zeros at
121..123, LE CRC32/IEEE at 124. CRC detects accidental corruption,
not malicious modification or authentication. Validate full record
and static address combination before publishing or saving.
DHCP may retain individually valid incomplete static fields.

Files: exoboot/ipmi.cfg, exoboot/ipmi.tmp, exoboot/ipmi.bak.
Existing exoboot directory required. Reuse config_commit.h:
recover missing canonical from backup, flush/close stage, read
and compare stage, then rotate canonical to backup and stage
to canonical. Never read staging as a committed record. Fallback
to backup only when canonical is absent; corrupt canonical or
ambiguous I/O blocks save and preserves existing files. Explicit
backup load changes RAM only, not disk. Loading replaces RAM
draft; settings are not automatically loaded on boot in this
revision. Save only from explicit UI; no actual network change.

1172 counted cases on x86-64, AArch64/QEMU and ASan/UBSan:
1024 single-bit corruption cases, 128 truncations, all 15
modeled save-operation faults, short write, interrupted rename,
corrupt canonical, first save and failed rollback. Existing
config commit fault matrix passed; 22 UI/source and 34 route
tests passed; 239 MEAPI tests (233 pass, six skipped).
Mock faults occur before operations; torn FAT sectors, SD
controller caching and abrupt real power loss not qualified.
Nyx build 556541 bytes (+5632). SHA256
eabf220e0c2a98f4264c2b10ffdd0d61f5d101b1e788caaac575d108d29716e3.
Existing unused helper and RWX linker warnings remain.
No physical SD write, console contact, installation or activation.

Next: explicitly qualified boot-time configuration load and
configuration status display; preserve local recovery and keep
the service disabled until credential and network backends exist.
