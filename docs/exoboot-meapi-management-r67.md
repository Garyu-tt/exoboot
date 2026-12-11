# R67 - offline management policy contract (R67a)

Separate management-plane policy using R64b IPMI lease state. Read-only
health/network snapshots are permitted only for an allowlisted identity
with trusted authenticated, confidential, management-only channel evidence.
No actual authentication or TLS implementation: evidence is an input from
a future independently qualified transport, not a wire field. Session
objects are local lifecycle handles, not transferable credentials.
Default no allowed identities. Four sessions, 300-second maximum lifetime,
32 reads per session, explicit close/revoke. Network epoch or management
lease reissue/expiry invalidates sessions; guest handoff alone does not.
No password, SSID, credential references, packet contents or guest
memory in snapshots. Physical reachability explicitly false.

No socket, network listener, IPMI-over-Wi-Fi transport, control commands,
radio changes, device actions or firmware changes. Existing guest isolation
in R64 remains unchanged. This reference policy cannot guarantee physical
isolation or verify channel evidence; the final transport must enforce
these properties with independent tests. No remote mutation or automatic
replay. No real identities or secrets used in tests.

R67a acceptance: ten synthetic cases, including denial, capacity, revocation,
expiry, generation/lease changes and guest handoff. R67 real transport
remains open; next qualify the physical WLAN and cooperative execution
environment separately before claiming any network management availability.
