# G08 preparation on 20 December 2026

[G07 closed during GLX initialization](../p1-g07-native15-physical-20261220/g07-closure.json).
[Skrillex 1976810](https://github.com/Garyu-tt/skrillex/commit/19768100914f53e569cf37faef57a68dd1af2186)
implements the register form of MOVLHPS observed in the original guest
libgallium. G08 targets the installed1280 diagnostic profile with the original
G02 initramfs, read-only Ubuntu root and a new process. No physical result
is established by this preparation.

## What was replayed

The [46-file manifest](preparation.sha256) covers the original source templates.
Its SHA-256 is `25f3140f7c324d3e19ab929821f3d1fcee5f6b6e0ed66d661549544e407f858d`.
The original CPIO regenerated [the payload inventory](payloads.json) byte for byte.
The public launcher template refuses to launch until the independent package
and all five hardware controls have been checked. The public reader refuses
an unsealed runtime and launcher.

| Local checks | Passed | Inputs |
| --- | ---: | --- |
| [Guest phases and capture controls](G08-CONTROLS.md) | 71 | Includes three private G01, G02 and G03 cases |
| [Reader and synthetic marker replay](G08-PROOFS.md) | 39 | 36 reader cases and 3 synthetic coordinate cases |
| [Geometry](coordinates/README.md) | 12 | Presenter source and archived G01 |
| Panel analyzer | 9 | Archived G01, original kernel and X font |
| Launch generation | 9 | Repeated under optimized Python with identical results |

The 68 public control checks are included in the 71. Run `python3 -B test_g08_suite.py`
with the inputs documented in G08-CONTROLS.md. With G08_BUSYBOX and G08_MUSL
set to the pinned offline copies, run `python3 -B -m unittest -q test_launcher`.
Follow the [coordinate instructions](coordinates/README.md) for the combined
reader replay. Public tests skip the two optional G01 geometry cases.

A separate private observer passed 12 offline tests. Its source hash is
`6f49ceb25258694d9b6a0c16ca84900da3b6379d6a717f442d6d6bcd8b05dab6`.
The four archived G07 process IDs must not be used for a new identity.
An actual panel orientation result requires a matching guest capture and
physical observation. A working host presenter alone cannot establish
the guest renderer.
