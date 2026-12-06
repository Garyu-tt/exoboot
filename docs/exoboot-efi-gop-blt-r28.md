# GOP BLT R28
Four operations on the fixed BGRX8888 framebuffer: fill, video-to-buffer,
buffer-to-video and overlapping video-to-video. Bounds and guest spans
checked before writes; row-sized scratch and reverse vertical traversal
for overlapping downward copies. Ten marshaled arguments; the existing
five-argument router does not invoke this method yet. No physical
display, host GPU or guest CPU execution. Stable guest mappings required.
