# R113 - bounded A/B confirmation read recovery

Previously Nyx consumed the handoff and marked confirmation done before
mount/read success. A temporary SD error could leave a healthy trial
unconfirmed. Keep the exact receipt in a single confirmation job.
Retry mount or explicitly uncertain read failures up to three total
attempts, 250 ms apart, while the existing GUI readiness gate permits
processing. Reject a changed marker or invalid/ambiguous journal.
After a commit invocation, success or uncertainty is terminal; no
second write. Legacy confirmation path is unchanged.

The production Nyx tick uses the same job tested by host C.
32 mount/read fault combinations, tick wraparound, rate limit, stale
marker, ambiguous journal and uncertain commit PASS. CI test added.
Native Nyx build PASS: 603405 bytes, SHA256
288e10b09a18a751ea0c7f0ee8450be3ad1d9e88c390444f7a613ef6f9c968f0.
Existing linker RWX warning remains. USB enumerated before work.
No firmware deployment, no retry of previously blocked installation.
No physical watchdog provider, hardware expiry or recovery test.
Safe profile and hosted CI not verified.
