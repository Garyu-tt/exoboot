# Integrated ARM64 NVIDIA runtime — qualification only

Source `37c66b9c6fd4dbb337d325592789675758e9b64f`, exact tree
`e39c1599cfdcc39d8d88baa26dfc7a2dbc14d30e`, clean source status. The original
v2 builder and every dependency seal were retained. Actual configuration is
the direct fixed cache; earlier shorthand assuming two-way was incorrect.

All 49 original build/qualification steps completed with their expected exit
codes. A separate native prefix/warm-alias gate on this exact integrated source
also passed. These are AArch64/QEMU component controls and a complete native
NVIDIA-presenter build, not a physical execution or guest desktop result.

`qualification.json` preserves 110 records containing commands, raw outputs,
source/build identities and manifests. Its SHA256 is
`34421749aa7470bc8f1bc7eb59f6e8673048eab292a42dff679ad202ba413578`.
Each embedded artifact was checked against its recorded hash after export.

| Artifact | Bytes | SHA256 |
| --- | ---: | --- |
| `linux_direct16` | 522120 | `42cb1bf825f96c2597a8c35eb4446591cc6911e97dea232dbfd6ecde1a929242` |
| Full source/build/runtime addon | 4249812 | `b5086bdbcc836008ec4477112ae8f60ef3f9fd94d7e178103b7bc1ddbbc83f8b` |
| Runtime manifest | 111054 | `770dc512d81bdbb85d655d79ef5e32839e3566a746d660474ebbb98c844eb2c3` |

The complete addon remains in the persistent laptop continuation directory
`p0/p1-integrated-runtime-proshka-20261218-v1/build-v1/` with the raw build
records. The committed builder, source Git tree, dependency artifacts and
qualification record define its reproduction. S27 and the prior native v2
runtime remain available; this build did not replace them on the Switch.
