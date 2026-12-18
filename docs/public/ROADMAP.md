# Roadmap

[Overview](../../README.md) · [Русское описание](../../README.ru.md) · [Evidence and current status](STATUS.md)

The direction is an understandable, recoverable Switch platform with coherent
local and remote interfaces, and eventually a standard x86-64 guest system
through Skrillex. This is a sequence of acceptance goals, not a schedule or an
announcement that every component is already integrated.

## 1. Complete the guest CPU baseline

The latest physical stock-Ubuntu attempt reached `/init` and stopped at glibc's
ISA requirement. Finish and independently qualify the relevant instruction
semantics, floating-point/vector state, exceptions and feature reporting before
advertising CPU features to the guest.

Acceptance: the unchanged userspace passes its own startup checks using a
qualified runtime; no patch to libc or a guest ISA gate masks an unsupported
instruction. Track the [P1 queue](https://github.com/Garyu-tt/exoboot/blob/59c530516ad567b4f9e3d3287c8bc563ea9e68d1/docs/P1-TASK-QUEUE.md)
and [Skrillex work](https://github.com/Garyu-tt/skrillex/pulls).

## 2. Reach a complete physical Linux session

Keep the original distribution kernel and stock libc, systemd, Mesa, KDE and
applications. Continue through init and services using standard guest hardware
interfaces. Reuse ARM64 native device backends where available. Host and guest
errors need precise attribution and reproducible evidence.

Acceptance: fresh physical boot, usable userspace, storage checks, correct
process exit/status records and preserved recovery inputs. A hosted control or
an earlier diagnostic shell is not this milestone.
[Unchanged-guest contract](https://github.com/Garyu-tt/exoboot/blob/383b570d87ad35225b56b9809fd72fb9a4130d69/docs/P1-ARCHITECTURE-CONTRACT.md).

## 3. Qualify display, input and networking end to end

Connect guest-standard interfaces to the proven portions of native backends.
Native shader/presenter controls are a starting point. Record separately whether
a frame is a cleanup clear, cursor update or guest resource, then verify actual
guest-rendered pixels and interaction on the physical display.

Acceptance: the guest produces and presents content, physical input reaches the
intended guest, and the agreed network transactions finish. Only then measure
end-to-end latency and performance. A native demo, DHCP response, zero-command
clear or software-rendered QEMU desktop is a narrower result.
[P1 controls](https://github.com/Garyu-tt/exoboot/pull/287) ·
[Presenter accounting](https://github.com/Garyu-tt/exoboot/pull/291).

## 4. Reach KDE, then qualify hardware acceleration

Bring up the stock desktop through Skrillex on Switch Lite. Identify the actual
guest renderer, exercise ordinary applications and retain serial, guest and
framebuffer evidence. Acceleration is a separate acceptance step with measured
rendering behavior; it is not inferred from a successfully opened host EGL device.

Acceptance: a usable physical KDE session, reproducible launch, documented
renderer and backend, validated display/input path, and measured stability.
[S31 boundary](https://github.com/Garyu-tt/exoboot/pull/290).

## 5. Finish the shared interface and recovery qualification

Preserve the established two-chevron identity and the approved visual direction.
Advance Exoboot, Companion and Web through their separate integration PRs;
continue ExoUI components and Zephyr host adapters without duplicating domain
services. Verify clipping, scrolling, focus versus activation, transitions,
input modalities, localization and DPI on the platforms they actually target.

A/B work needs physical fault, power-loss, watchdog and reset-destination
qualification alongside journal tests. Keep the known-working slot and common
IPL available. Neither visual completeness nor a successful normal update is a
substitute for recovery acceptance.
[UI integration](https://github.com/Garyu-tt/exoboot/pull/283) ·
[ExoUI #14](https://github.com/Garyu-tt/ExoUI/issues/14) ·
[A/B evidence](../exoboot-nyx-ab-physical-r104.md).

## Longer term: Exodus

Exodus is the broader direction for running guest systems on the platform with
shared, explicit interfaces. Preserve the same unchanged-guest principle as
future operating systems are investigated. At present, a generally compatible
PC replacement, Windows guest support and a production-ready accelerated desktop
are not release claims.

The [existing virtual-platform backlog](../backlog/virtual-platform-storage-remote-bmc-r01.md),
[Skrillex](https://github.com/Garyu-tt/skrillex) and the evidence-linked queue carry
the concrete work. New milestones should link their exact source, build,
inputs, observations and remaining limits.
