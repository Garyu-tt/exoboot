# R68n24 - diagnostic input origin preview

Baseline 1fd04351. Track sampled press/release provenance per LVGL
device: touchscreen, physical pad, virtual remote pad, remote
pointer, or unknown/mixed. The pad reader shares a device between
local and remote input, so the actual selected source is tracked
rather than device type alone. Require a prior known neutral
sample; mixed-source gestures and forced pad release are unknown.
Only the existing synthetic Wi-Fi keyboard preview displays a
diagnostic label. No key values, coordinates, logs or secrets
recorded by this component. No access checks or restrictions
changed, no credential UI enabled. Existing LVGL dispatch remains.

Conservative diagnostic: touch_poll can report no event or an
error; uncertain samples are unknown, so real touch gestures may
also be unknown. LVGL synthetic release/reset, reentry and actual
hardware origin still require qualification; do not use the label
as security evidence. No production isolation or authentication.

433 enumerated gesture cases per architecture/sanitizer.
Existing navigation test extraction updated for raw pad reader
wrapper; all original assertions retained. No console contact
or firmware installation. Next: explicit non-secret input
qualification and review of real LVGL reset/release behavior.
