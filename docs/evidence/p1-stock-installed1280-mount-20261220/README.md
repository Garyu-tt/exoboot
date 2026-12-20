# S36 empty COW mount check

Embed the **definition** in `s36_empty_cow.sh` in the sealed launcher. The standalone fragment only defines the function. Call it in the runner's mount namespace after the fresh mount succeeds and again immediately before starting the runner if any other work intervenes.

```sh
s36_empty_cow || die cow_mount_identity
```

The function has no arguments, prints no receipt, and returns zero only on success. Its shell variables stay in a subshell. It assumes the launcher already established root identity, 4 KiB pages, freshness, sole ownership, memory capacity, predecessor closure and a verified BusyBox executable in `B`. Keep the separate mount and inode evidence outside the COW filesystem.

* The expected candidate paths are `D=/run/p0/p1-stock-amd64v1-s36-01`, `COW_MOUNT=$D/cow/tmpfs` and `COW=$COW_MOUNT/root.cow`.
* The proposed tmpfs source name is `p1-s36-cow`, following S35. Use its same 128 MiB size, 0700 mode and rw,nodev,nosuid,noexec options. Directory ownership must be UID 0. No other files belong on this filesystem.
* The check requires a unique target and a unique tmpfs device in the current mountinfo, a filesystem root, no nested mount, matching Linux device number, all 32,768 blocks free and available, and at least one free inode. The file may consume 32,755 pages. A mount showing 32,767 free pages fails the fresh-mount requirement even though the file could fit.
* Both BusyBox stat block-size fields must report 4096. Directory entries include dotfiles and dangling links. A sentinel preserves newline-only names in the listing check. Device/inode, mode and filesystem counts are rechecked. This is a sequence of observations. It cannot lock out changes from another privileged process or establish absence of aliases in another namespace.

Run here on Linux with Python 3 and the pinned offline x86-64 Alpine BusyBox 1.38.0 and musl loader. The tests skip if no paths are supplied. Tests substitute only the candidate root and mountinfo filename, provide synthetic status values, and exercise the real applets against private temporary fixtures. No mount, live mount table, ARM64 BusyBox or guest is involved.

```sh
export G06_BUSYBOX=/path/to/busybox G06_MUSL=/path/to/ld-musl-x86_64.so.1
sha256sum -c SHA256SUMS
python3 -B -m unittest -v test_mount
python3 -B -O -m unittest -q test_mount
```
