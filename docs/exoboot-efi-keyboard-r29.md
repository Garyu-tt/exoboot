# EFI virtual keyboard R29
Basic Simple Text Input table and bounded 64-key host-owned queue.
Reset, ReadKeyStroke, NOT_READY, guest pointer validation, FIFO and
overflow handling. WaitForKey is an opaque caller-supplied event token
and readiness can be polled by future event services. No real event
scheduler, physical keyboard capture, USB or controller mapping,
modifier state or actual guest CPU execution. Only an authorized
caller can enqueue events. Host fixture routes ReadKeyStroke through
synthetic AMD64 protocol trap.
