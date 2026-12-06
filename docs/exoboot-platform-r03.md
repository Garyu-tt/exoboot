# Virtual platform readiness contract R03 (#7, #8, #9)
Capability and resource gate for proposed x64 PC and ARM64 UEFI profiles.
Native route remains independent and opt-in is mandatory for virtual mode.
Require independently verified CPU/interrupt/MMU/timer/firmware/display/input
services, compatible storage and optical when requested. Network/audio/GPU
are optional in this first baseline. ARM64 PSCI and platform requirements
are provisional; expand firmware/device-description validation before use.
The actual provider must publish only available verified services and
post-reservation CPU/RAM budgets. No PicoFly dependency.
Not an emulated device, runtime, OS requirements checker, or new machine
descriptor schema. This header has no bootloader caller yet. Coordinate
capability mapping with Skrillex before adding any persisted config fields.
