# R68n21 - reusable credential-entry primitive

Baseline 821dff48. New C-only component for future local WLAN and
IPMI secret entry. No UI or backend binding; no real secret used.
Bounded printable ASCII buffers, WLAN passphrase 8..63 and proposed
IPMI password policy 12..64. This is a conservative local policy,
not complete WPA3/SAE or Unicode support. WPA raw PSK not supported.
Two-phase entry and confirmation, masked display, explicit backspace
and clear, generation checks, synchronous one-shot consumer. Wipe
both buffers on cancel, mismatch, consumer failure/success or loss
of required isolation. Volatile zero writes do not guarantee wiping
registers, copies or physical remnants. Caller owns initialized state
and must serialize access, continuously check gates and cancel on
reset/disconnect/cleanup even with no incoming key event.

Trusted supervisor must independently establish all five gates:
local input, remote input quiesced, capture quiesced, local screenshot
blocked, credential consumer ready. Gate flags are a contract, not
hardware attestation. Do not expose them to a remote request.
Audit found GUI remote pointer reader, synthesized gamepad path,
_exo_screen_source, and three-finger local screenshot path. Need
end-to-end isolation including already queued frames/events,
pending LVGL releases, USB disconnect and reentry before enabling
real secret entry. Existing UI remains preview/public draft only.
No change to remote access, hardware, storage or firmware binaries.
No custom cryptographic KDF; credential consumer and protected
storage are separate work. No password in public IMP1 file.

895 counted cases: gate combinations, all input bytes, length
bounds, mismatch, stale generations, wipe on every gate-loss
operation, confirmation edits and consumer refusal. CI extended.
No hardware contact or firmware activation. Next: audit and qualify
local-only input boundary using synthetic events.
