# Hosted 1,216 MiB feasibility on the Hoag display path

**Retain the 128 MiB COW reservation.** A synthetic workload using a
single sector in each new 64 KiB chunk filled an 80 MiB overlay after
651,776 bytes of guest writes. A 128 MiB overlay reached the same limit
after 1,044,992 sparse bytes. This measures a worst-case allocation
pattern. The demand of a writable Ubuntu desktop remains unknown.

The [disk tests](cow/README.md) include six capacity limits, reopening,
writes to existing slots and an attempt to allocate beyond capacity.
The [layout measurements](https://github.com/Garyu-tt/skrillex/tree/6f49ee1b1cc4541cad1db3cb0624d9dd1120a13d/docs/evidence/p1-installed1216-20261221)
show a separate option for reducing the memory budget by 64 MiB while
keeping the overlay size. Early Ubuntu available memory declined by
63,360 KiB. Less guest memory may affect desktop startup.

## Memory arithmetic

Use the [original preflight](../p1-stock-installed1280-preflight-20261220)
allowances and the [G11 closing measurement](../p1-g11-native18-physical-20261221/G11-CLOSED-1239.md)
of 1,925,848 KiB free outside CMA for a historical comparison only.

| Proposed guest MiB | COW MiB | Required before transfer, KiB | Required after transfer, KiB | Historical margin before transfer, KiB |
| ---: | ---: | ---: | ---: | ---: |
| 1,280 | 128 | 1,941,504 | 1,908,736 | −15,656 |
| 1,216 | 128 | 1,875,968 | 1,843,200 | +49,880 |

The second row subtracts exactly 65,536 KiB from each requirement,
preserving the 32 MiB transfer reserve. Retained artifacts and a new
runtime can change the next measurement. A future decision requires
fresh readings and a full review of the integrated build and peak use.

## Virtual output

The [six parser and decoder controls](virtual/README.md) preserved the
404-byte guest command line and the virtual display setting
`--gpu-output=720x1280:0:wide-y`. The two 1,046-byte argument vectors
differ only at the RAM size and installed selector. Their SHA-256 values
are in [result.json](virtual/result.json). The fixture checks the 128 MiB
cap separately because the generic CLI accepts other valid sizes.

This directory contains no executable package or authorization to start
a session. Existing S36 and Native18 checks remain specific to 1,280 MiB.
Neither the parser fixture nor the anonymous overlay exercise boots an OS,
validates a physical frame or measures guest 3D.

## Reproduction

Use a fresh private BUILD_TMP and git archives of the following revisions.
The input digests can be checked without modifying a running tree.

| Variable | Project and revision |
| --- | --- |
| SKRILLEX_PARENT | Skrillex 641471e010fe0cec76ba336bf00b7dd5d7d017ef |
| SKRILLEX_ROOT | Skrillex 6f49ee1b1cc4541cad1db3cb0624d9dd1120a13d |
| EXOBOOT_ROOT | Exoboot d650bf606236e4e8a8434f79afa1669e68cfe982 |

Run `sha256sum -c SHA256SUMS` here. To verify cow/sources.sha256, run
sha256sum from a directory with SKRILLEX_PARENT under skrillex and
EXOBOOT_ROOT under exoboot. The CLI fixture uses SKRILLEX_ROOT for both
variants. The historical disk probe uses SKRILLEX_PARENT. Follow the
individual reproduction instructions in each subdirectory.
