# Exoboot machine editor draft v1

This is an **editor proposal**, not a Skrillex runtime descriptor specification.
The existing SKRHAND1 handoff remains unchanged and does not negotiate this
schema. Never assume a runtime understands the fields below.

```ini
[exoboot-machine-draft-v1]
arch=x86_64
vcpus=1
ram_mib=512
```

All three fields are required, exactly once, in any order after the marker.
Version 1 recognizes x86_64 only. CPU count 1..64 and RAM 1..65536 MiB are
representation limits, not physical availability or guest execution guarantees.
The format uses exact ASCII keys, canonical positive decimal values, LF/CRLF,
and a 1024-byte maximum. Blank lines are permitted. Unknown fields, duplicate
fields and incomplete descriptors are invalid. Legacy files remain opaque.
No automatic migration or persistence is implemented.

Nyx displays recognized values as requested resources only. It does not create,
rewrite, allocate or boot from the draft on the basis of this parser. Existing
launch routing remains independent. GPU, disk/ISO, firmware and boot policies
require agreed runtime semantics before being added. The next gate is a matching
Skrillex reader plus capability negotiation and transactional SD persistence.

Host test:
```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic tests/test_machine_profile_draft.c -o /tmp/test-machine-profile
/tmp/test-machine-profile
```
