# Independent review: native presenter frame categories

**PASS** for production C SHA256
`522cfdcf70b4490c26b2389653ad9d3b9501d5cec09a2dcdf1d0967fbf035398`
and header SHA256
`a36aa2b10924fe6f28cafb82479796f8c90cc12267d6b6b455683497481ba43a`.
The reviewer read the complete source, all changed call sites and the actual
callback test. No production files were changed by the reviewer.

The categories describe the callback that requested a successful presentation.
Scanout/flush require a validated nonzero resource; cursor update/hide remains
cursor presentation even when it recomposes the existing scanout. Disable and
reset remove the scanout before clearing. Counter updates occur only after
swap and validated producer/consumer progress. The invalid-cause branch
precedes all success-counter changes. Existing totals and close behavior are
preserved, and opening resets the appended fields through normal zero
initialization. No blocking semantic defect was found.

The reviewer verified all five source seals and 14 stdout/stderr hashes in
qualification result SHA256
`de2daa908338085a605e0013c3743021142802d51ed2c6046d802f8bfa784035`.
The old source control reaches a real opaque-black cleanup presentation with
zero guest commands and logs frame1/resource0; it then fails exactly because
the classification is absent. The candidate and ASan/UBSan controls both pass:
cleanup gives resource0/cursor0/clear1, typed callbacks give2+2+2, and swap or
consumer-query failure publishes no frame. Leak checking is not claimed.
No repeated expensive build or new physical execution was needed for review.

The controls use actual presenter callbacks and portable GPU cleanup with a
Mesa pbuffer, replacing the native-device and EGLStream-counter boundaries.
They do not qualify physical NVIDIA output. Resource-frame counts do not prove
changed content, guest rendering, a visible desktop or KDE. The running S31
uses its original frozen presenter/runtime; this diagnostic change requires
its own later build and qualification before deployment.
