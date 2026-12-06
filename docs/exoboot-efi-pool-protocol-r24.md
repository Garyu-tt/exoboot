# EFI pool and static protocol dispatch R24
Builds on #64. AllocatePool/FreePool use whole pages, separate ownership
tracking, checked guest output pointers and memory-map key updates.
HandleProtocol and LocateProtocol use a bounded host-populated GUID
registry and return guest interface addresses. Duplicate handle/GUID
pairs rejected. Pool objects cannot be released via FreePages.
No sub-page packing, dynamic protocol install/uninstall, notifications,
open tracking or protocol method implementation. No actual CPU calls.
Combined dispatcher signature matches the R24 AMD64 marshaller, but
that component is independently reviewed in #65. Tests are host-only.
