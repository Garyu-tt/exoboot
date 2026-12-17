# Existing telemetry contract — baseline and current integration

The original Companion reference was `Garyu-tt/exoboot@fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`. A read-only `git grep` of its admin header, USB dispatcher and telemetry-registry path found no `MA_TELEMETRY`, `0x21c` or `EXO_TM_COUNT`. The newer five-root branch `46b741f4f51efd6525c22e1aa53caa2538a34815`, retained in isolated merge `575b521debadb94074cf71643db8207a4ccdf3e0`, contains an actual production read contract. Earlier missing-telemetry statements apply to the old reference, not this newer source.

Primary paths in the newer revision:

- `exoboot/remote/meapi_admin.h`: existing opcodes `MA_TELEMETRY_SNAPSHOT=0x21c`, `MA_TELEMETRY_HISTORY=0x21d`.
- `exoboot/remote/meapi_link.h`: routes those commands to the authenticated admin dispatcher.
- `bdk/usb/usb_gadget_exr.c`: existing challenge/HMAC validation happens before the telemetry cases; callbacks return at most500extra reply bytes.
- `nyx/nyx_gui/frontend/gui.c`: registers `_exo_telemetry_snapshot` / `_exo_telemetry_history`; reads the existing Nyx owner registry, without a new sampler.
- `nyx/nyx_gui/frontend/widgets/telemetry_{registry,wire,engine}.h`: stable IDs, integer units, states, freshness, history and serialization.
- `tools/exoboot/meapi_telemetry.py`: authoritative strict host decoder; `meapi_admin.py` provides authenticated requests and version negotiation.

All fields below are LE32. Signed values are represented by their int32 bit pattern. Standard MEAPI generation/sequence/CRC/status validation still applies.

## Snapshot commands and bounds

| Version | Request body before HMAC | Extra reply bytes | Layout |
| --- | --- | --- | --- |
| 1 | `[0x21c]` (4bytes) |156 | `version,count,device_ms`, then9rows |
| 2 | `[0x21c,2]` (8bytes) |444 | Same header,27rows |
| 3 | `[0x21c,3]` (8bytes) |492 | Same header,30rows |
| 4 | `[0x21c,4,offset,anchor]` (16bytes) |24+16×count, max488 | `version,total,offset,count,generation,device_ms`, at most29rows |

Each row is `id,at_ms,value,state` (16bytes). Reply status must be0, `a` the requested version and `b` the actual extra-byte count. IDs must occur in their defined order.

Version4 currently has31metrics. The first request has offset0/anchor0. Continuations must use the first page's publication generation; mismatch is denied instead of silently joining different snapshots. Freshness is evaluated at each page's read time. The штатный Python client negotiates4→3→2→1 only after an initial explicit DENIED/BAD_REQUEST; it never downgrades or returns partial data after a failed continuation.

The new Companion C++ port intentionally requests and decodes **v1 only** for this integration. This avoids pretending that later fan/storage metrics are already mapped to the UI. It does not use these values to authorize a mutation.

## Version1 metrics

| ID | Meaning | Raw integer unit | Display scale |
| --- | --- | --- | --- |
|0 | SoC temperature |0.01°C |raw/100°C |
|1 | Battery voltage |mV |raw mV |
|2 | Battery current |µA |raw/1000mA |
|3 | Battery net power |mW |raw/1000W |
|4 | Last UI work |µs |raw/1000ms |
|5 | PCB temperature |°C |raw°C |
|6 | CPU clock |kHz |raw/1000MHz |
|7 | System clock |kHz |raw/1000MHz |
|8 | EMC clock |kHz |raw/1000MHz |

**Battery charge percentage is not exported by this contract.** The Nyx status task separately reads RepSOC for its own local status, but no percent ID exists here. Battery net power is signed and is not total device consumption. A zero or negative valid observation must not be treated as missing.

IDs9–26 add fan command/tachometer, heap/DRAM/VPR/capacities, logical storage rates, passive USB counters and sampler statistics. IDs27–30 add ACTMON weighted counts and status-task share. These are measurements/counters with their original meanings, not automatically calibrated CPU/GPU utilization. GPU frequency is not in the registry.

## State, missing values and age

States are0unobserved,1valid,2failed,3stale. Missing sentinel is `INT32_MIN`. A valid state must carry a nonsentinel value; every nonvalid state must carry the sentinel. An unobserved sample must also have timestamp0. The typed port rejects malformed state/sentinel combinations, unknown state values, reordered IDs, incompatible schema and wrong lengths.

The firmware uses unsigned32-bit subtraction for device-time wrap. Poll intervals are5s by default,10s for PCB temperature,15s for CPU/SCLK/EMC clocks. A sample becomes stale at three intervals. The C++ `FreshRaw` helper uses these same thresholds and accepts a device-time estimate; parsing itself preserves the source state without inventing a new wire rule. Host code must not display a cached sample indefinitely after disconnect or after its observation ages.

## History

Request is `[0x21d,id,age,limit,anchor]` (20bytes before HMAC). ID must be within the31metric registry, age<60 and limit1..32. Age0 requires anchor0; a continuation must match the newest sample timestamp from the initial page.

Reply status0, `a=1`, `b=16+12×count`, maximum400bytes. Header: `version,id,count,device_ms`. Newest-first rows: `at_ms,value,state`. Historical states are onlyvalid orfailed; unobserved/stale rows are rejected by the штатный host decoder. Each metric retains at most60observations. Companion history integration is separate from this v1 snapshot port.

## Source integration and acceptance

New files are `include/companion/telemetry.hpp`, `src/telemetry.cpp`, `tests/telemetry_tests.cpp`. `DecodeTelemetryV1(span)` validates extra data; its `protocol::Reply` overload validates the success/version/length envelope too. The public command constant is the existing opcode, not a newly assigned MEAPI number. The DeviceClient must call it through its authenticated request helper, with no Guest/offline access.

Synthetic tests cover the exact schema, signed/zero values, all malformed sample states, every truncated prefix, trailing data, reordered IDs, status/version/length errors and freshness across device timer wrap. At this source checkpoint they are written but **not yet run**. No physical telemetry or battery/temperature measurement was collected by this investigation.

