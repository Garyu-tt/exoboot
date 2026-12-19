# Physical S31: initramfs release observed

This continues the same f393/v3 physical run and sole serial capture. The two
text slices cover receive offsets 54025..61367, immediately after progress-01.
At both observations the native process is PID 14550/starttime 6181371 and
state R. No final sample completion/raw-status is returned.

| Device UTC | Retired | Calls | Native blocks | Cache hits |
| --- | ---: | ---: | ---: | ---: |
| 16:45:27 | 1,810,616,632 | 221,037 | 887,052,483 | 412,381,022 |
| 16:48:29 | 1,894,732,275 | 233,222 | 927,513,384 | 425,193,160 |

The second slice adds the original kernel message `Freeing initrd memory:
19200K`, followed by IPv6/PF_PACKET registration, DNS resolver registration
and microcode/IPI initialization messages. This establishes that this physical
attempt has progressed beyond initramfs unpacking. It does not by itself prove
which userspace loader instruction executed, a successful `/init`, root mount,
systemd, KDE or guest graphics.

Both stats are non-final normal slice-budget results with valid monotonic
clock and zero overflow/accounting-fault flags. The final saved sample reports
RSS 218,708 KiB, peak RSS 221,536 KiB, and CmaFree 515,072 KiB. No new runtime,
guest input or transport configuration was installed during these reads.

Run `python3 verify_progress.py` here to check transcript byte extents,
continuous offsets, process identities, monotonic stats and the saved summary.
