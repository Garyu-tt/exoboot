# R97 - shared PADCTL/UPHY software lease

Physical Hoag USB host observation: libusb speed 3 (High-Speed),
bcdUSB 0x0200. The B01 passive path selects XUSB, whose current
driver initializes USB2 pads and explicitly leaves USB3 TODO.
This does not establish exclusive ownership of shared PADCTL:
xusb_device_init clears its reset and teardown asserts it.
Normal USB disconnect is therefore not a proof of PHY readiness.

Introduce cooperative exclusive PHY reservation in the existing USB
session state, with monotonic nonzero token, independent recovery
precondition, exclusion of USB gadget acquisitions and quarantine on
an uncertain UPHY transaction. Stale tokens cannot release a lease.
Quarantine cannot be cleared by the ordinary release API.
The experimental BDK UPHY entry checks the reservation in addition
to existing proof, clock, resource and topology checks.
This is software arbitration, not electrical qualification.
No runtime caller takes the new lease and no active USB session is
automatically stopped. Power/reset hardware transition, independent
recovery and a separate qualified handoff remain unimplemented.

Host BDK matrix: 131072 admission cases, 512 clock cases, 10 clock
fault cases and 60 shared-lease admission combinations plus stale
token/quarantine/exclusion checks. USB arbitration: 13000 checks.
Legacy USB session regression and ARMv4T experimental BDK compile pass.
No SD/NAND or physical power/reset changes. USB remains the only
verified live management path; do not take it down for an unqualified
PHY operation.
