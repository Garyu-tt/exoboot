# R66 - virtual WLAN control-plane reference

Shared scan/status/profile views for Exoboot and one active guest.
Uses R63 AccessPoint records and R65 shared profile metadata. Scan records
are supplied by a trusted supervisor; verified BSSID-to-profile identity
is external evidence, never inferred from SSID. A 30-second scan cache
and 20-second single pending association intent are reference policy.
Guest requests produce inert proposals requiring local review. Approval
does not execute an association or expose a credential reference.
Only a separate trusted observation of an active AP records association.
Guest handoff preserves observed link state while invalidating client
tokens and pending requests. Owner/epoch changes invalidate all state.
No secrets, live connection changes, radio calls, browser or USB endpoints.
This is a Python contract, not a native WLAN driver or secure IPC boundary.
Future adapters: Linux cfg80211/nl80211, Windows WiFiCx, Horizon wlan/nifm
compatibility, Exoboot native settings. Native drivers, physical backend
qualification, secure credential provider, actual network transitions and
authenticated IPMI remain open. Observed status is last known association,
not continuous reachability; stale observations are flagged, contradictory scans clear the old link, and the backend must report disconnect events.
Eleven synthetic tests cover views, identity, expiry, review, handoff, owner,
invalid observations and cancellation. No hardware or firmware changes.
