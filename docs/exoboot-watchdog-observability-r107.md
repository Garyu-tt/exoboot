# R107 - watchdog observability and A/B sequence budget

The existing passive watchdog observes completed enumeration/bulk polls.
Expose those three counters through authenticated read-only
MA_WATCHDOG_STATUS (0x210): completed, overruns and maximum milliseconds.
Host validates envelope and counter consistency. These are not evidence
of hardware timeout recovery and cannot detect a call which never returns.
No remote arm/reset operation added.

A/B arm now reserves journal sequence space for both trial attempts and
the terminal confirmation or rollback. Test sequence exhaustion boundaries.
Existing journal ABI and IPL selection unchanged.

Local C A/B, watchdog and 200-session link tests PASS; Python admin 15/15.
Native Nyx build PASS, 598077 bytes, SHA256
b446b62594004c211c751a4047c7fc4837260901c37ccd92e0438a5e746d7caf.
Existing RWX warning remains. Physical R106 slot B was verified before
development, sequence 9, both hashes matched. Deployment call blocked
by tool safety controls; R107 not physically accepted. No hardware
watchdog activation, PMIC writes or independent recovery qualification.
Hosted CI and Safe profile not checked.
