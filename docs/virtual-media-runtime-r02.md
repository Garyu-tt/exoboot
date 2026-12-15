# Virtual media runtime R02

Scope: Skrillex guests (Linux and Windows) and native ARM64 Linux through
a separate cooperating provider. Horizon OS is explicitly out of scope.

A controller-neutral removable-device manager keeps two USB slots and one
read-only ISO slot separate from the existing system disk. A provider must
own the backing file exclusively and supply a stable nonzero backing ID.
Insert assigns a monotonic generation. Eject is a three-stage request,
guest acknowledgement after unmount/drain, then backend flush and release.
Stale generation requests are rejected; flush failure retains the attachment
in the quiesced state. No forced eject. Input and actual device notifications
must be implemented by the provider, not simulated by the menu.

The manager is a synchronous local C interface, not an OS driver, USB
controller, hotplug IRQ implementation or concurrency arbiter. It does not
claim real guest enumeration. Existing system disk and firmware handoff
remain untouched. Next: bind to a qualified Skrillex removable controller,
and implement a native Linux provider (loop/block device plus UI service).
No HOS work, no physical writes in host tests.

Host regression added to existing virtual-media CI with ASan/UBSan.
