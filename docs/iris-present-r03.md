# IRIS R03 — damage and two-buffer presentation contract

Two caller-owned CPU output buffers track separate accumulated damage.
Scene metadata changes automatically invalidate both old and new bounds.
The producer explicitly reports in-place pixel damage in screen
coordinates; a changed base backing forces full composition. Damage
accumulates as a conservative bounding rectangle for each buffer, so
widely separated updates may redraw intervening pixels. Each prepared
back buffer is reconstructed from current base plus all intersecting
visible layers in z order. The front is not written. Acknowledgement
changes the front only after the platform confirms successful display
and retirement of the previous front. Failure retains the prior front.

No actual page flip, hardware fence, vsync, GPU, scanout, or OS driver.
Provider must serialize operations, retain stable disjoint buffers and
report all in-place content changes. Reinitialize only after retirement
on resize. The CPU reference is not a measured performance claim.
Regression compares each prepared image with full composition, including
both buffer ages, moving/hiding layers, overlapping transparency,
explicit damage and failed presentation (256 mixed iterations).
Nyx and Horizon unchanged. R02 host jobs passed in run 49668422800;
Obsidian Visual remains independently failing.
