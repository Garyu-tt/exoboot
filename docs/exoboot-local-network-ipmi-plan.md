# Local Exoboot networking and IPMI-like management plan

Operator requirements: connect to WLAN directly from Exoboot before
any OS boots; carry that connection into guest virtual Ethernet.
Configure management in Exoboot itself, not in a guest OS or an
external PC application. IPMI here is the Exoboot/MEAPI management
plane, not a claim of IPMI 2.0 protocol compatibility.

## Local Connectivity
- Wireless Networks: scan/refresh, SSID, signal, security, manual
  hidden SSID, connect/disconnect, status, remembered profiles.
- Shared keyboard: touch, D-pad/controller, upper/lower case,
  numbers, symbols, backspace, clear, cancel/confirm. Mask secrets.
  R68n16 keyboard preview retains count only; not real entry yet.
- Qualified WLAN driver, WPA2/WPA3 backend, association and DHCP
  before enabling actual connection. No pretend successful link.
- Persistent profiles with non-secret metadata and protected
  credential references; no plaintext passwords in logs/SD/exports.
- Bridge when supported, same-subnet Proxy with validated upstream
  reservation otherwise, separate NAT fallback. Stable guest MAC.
- Guest OS never receives WLAN password.

## Remote Management / IPMI Settings
- Enable/disable management service and browser console; default
  disabled until local initial setup. Separate physical/local USB
  management recovery. No automatic Internet-facing exposure.
- Dedicated management MAC and IP: DHCP or static IPv4, subnet,
  gateway, DNS, optional IPv6 later; preserve across OS changes.
- Hostname (operator editable, e.g. exoboot), optional mDNS
  exoboot.local, optional configured LAN DNS suffix or FQDN.
  DNS registration and mDNS must be implemented and verified;
  no claim that changing a hostname automatically creates DNS.
- User accounts: local administrator creation, username, password,
  confirmation, change/reset, optional read-only operator roles.
  No default shared password. Password verifier via reviewed
  salted KDF; protected key storage; no plaintext password field
  in persisted configuration, logs, guest memory or export.
- Browser access: bind address/interface, HTTPS port (default 443
  proposal), certificate provisioning/fingerprint, session expiry,
  logout/revoke, rate limiting, audit and CSRF protection.
  No unauthenticated remote operations, no WAN by default.
- Local-only credential entry must blank/disable remote captures
  and remote pointer/control during entry; verify fail-closed
  across cancellation, reset, disconnect and nested UI cleanup.
  This is a prerequisite for real credential entry, not implemented.
- Remote console: display, controller, keyboard, power, virtual
  media, status and logs only where qualified backend supports them.
  Role separation; management traffic independent of guest data.
- Apply / test / cancel / rollback configuration; maintain local
  recovery path if bad network or credentials lock out browser.

## Acceptance order
1. Reusable keyboard preview, local protected input and secret storage.
2. Native WLAN association and IP configuration in Exoboot.
3. Management settings schema, validation, persistence and recovery.
4. Resident network owner, authenticated HTTPS management service,
   browser login/logout and audit.
5. VirtIO transport and Horizon adapter; test OS handoff without
   losing management reachability. Physical hardware qualification.
6. Verify reboot, guest switch, link loss, malformed input, local
   recovery and permissions. No claim of real IPMI until qualified.

Existing R53/R54 web observer is a local host service, not resident
firmware. Reuse existing MEAPI models and authenticated service
contracts rather than duplicating them. Default values above are
proposals, not applied configuration. No live credential or network
configuration changed in this revision.
