# Attributing a guest VirtIO GPU request to a stock GLX client

An application can own a render node while another process submits every GPU command on the desktop. This check uses the stock Ubuntu driver's queue and response records to distinguish the submitting application from KWin and from the worker that handles a response. It can optionally bound the number of nonempty requests made by the application using a separate, enclosing interval of host counters.

**Only the read-only stock image review has actual input data here.** All positive application, session, trace and host combinations in this directory are synthetic tests. There is no physical capture, trace collection, process control, launch script, guest modification or runtime change. Retain the raw archive privately if this experiment becomes feasible. No live trace format, three-dimensional workload or device acceleration has been validated by these tests.

## What the original files establish

[stock.json](stock.json) records checks of the original 3 GiB ext4, the kernel, the compressed and expanded VirtIO GPU driver and selected ELF files. It contains hashes and metadata only. The audit uses the adjacent [read-only image reader](../p1-stock-plasma-route-20261220/audit_stock.py), Python 3, debugfs and zstd under Linux. No mount or execution of software from the disk is necessary.

* The stock `virtio_gpu_dri.so` and `swrast_dri.so` both resolve to `libdril_dri.so`. Even a matching mapped file hash for that shim would leave the selected renderer unknown.
* The stock `es2gears_wayland` ELF contains `glDrawArrays`, `eglSwapBuffers` and an EGL vendor format. It lacks the GL renderer format and a literal `glGetString` import. A separate `eglinfo` process can only report on its own contexts.
* The stock `glxgears -info` path has a renderer query and frame reports in the same executable. On this pinned x86-64 ELF the code at 0x328e supplies GL_RENDERER (0x1f01) to glGetString, selects the format at 0x5510 and calls the printing routine. The next three calls read version, vendor and extensions. The executable also imports glXSwapBuffers. GLX is an X11 API. Running a GLX client in a Wayland session does not establish a native Wayland application or independently verify the Xwayland peer.
* Ubuntu 6.8.0-151-generic has tracepoints and tracing configured. The original module contains both `virtio_gpu_cmd_queue` and `virtio_gpu_cmd_response` and their common event format. Static inspection does not establish that tracing works on this emulator, that its overhead is affordable, or that a trace capture is authorized.

The following offsets are in the unrelocated `.text` of the exact module recorded in stock.json. The reader checks ten instruction locations and the full module digest. The interpretation also used an offline `objdump -dr` review of that module.

| Site | Relevant observation |
| --- | --- |
| 0xa692, 0x5331 | The execbuffer ioctl calls virtio_gpu_cmd_submit. That routine uses type 0x207 and the fenced control queue path. |
| 0x34ec, 0x3580 | The control path stores the new sequence number in its buffer at +0x58, loads the request header at +0 and passes it to the queue event. |
| 0x3be1, 0x3c51 | The completion path loads the response at +0x20, recovers the sequence number at +0x58, and passes the response header to the response event. |
| 0x998c through 0x99b9 | The trace callback records the supplied header's type, flags, fence, context and the separately supplied sequence number. |

The trace event does not carry the submission size or command words. In Skrillex `source/virtio_gpu.c`, the SUBMIT_3D branch accepts zero bytes. It increments completed on OK_NODATA and nonempty only on a nonzero size when diagnostics are compiled. A fenced response copies the request's fence and context, while an unfenced response leaves them zero. These semantics motivate the separate host bound below.

## Reproduction

Run in this directory beside the stock-route, session, G03 and submission-interval evidence directories. The application tests work in memory. They reuse only the artificial builders in `test_submits.py`. No historical serial or runner file is needed for the tests.

```sh
python3 -B -m unittest -v test_application
python3 -B review_stock.py "$STOCK_EXT4" | cmp - stock.json
```

For a future frozen archive, obtain all pins independently of the files being reviewed.

```sh
python3 -B review_application.py "$ARCHIVE" \
  --application-sha256 "$APP_PIN" --plasma-receipt-sha256 "$SESSION_PIN"

python3 -B review_application.py "$ARCHIVE" \
  --application-sha256 "$APP_PIN" --plasma-receipt-sha256 "$SESSION_PIN" \
  --interval-sha256 "$INTERVAL_PIN" --binary-sha256 "$AUDITED_BINARY_PIN"
```

The optional host form also accepts `--backing v1` or `--backing v2` for exactly the corresponding supported fifth row. The [interval checker](../p1-guest-3d-interval-20261220/README.md) accepts profile16 or a separately pinned stock installed1280 launch with its own input measurements. Both require GPU_SUBMITS. The current Native14 installed1280 G06 configuration cannot supply this host evidence. There is no conversion or backfill for older logs.

## Future archive contract

The app receipt `application.json` is a private ASCII object up to 32 KiB. Duplicate keys, extra or missing fields, wrong types and changed files fail. The [session checker](../p1-plasma-session-20261220/README.md) validates its own `receipt.json` and `serial.log`. Its KWin renderer must report VirGL. If the optional Wayland client pair exists it must succeed consistently. Its output remains a separate observation.

| Field | Required contents |
| --- | --- |
| schema | `p1-glx-control-queue-v1` |
| owner | The session receipt's exact host_pid, host_start_ticks, host_boot_id and guest_boot_id |
| plasma_receipt_sha256 | The independently retained session pin |
| host_start_ns, host_end_ns | Independent host CLOCK_MONOTONIC bounds enclosing the full acquisition, including the guest trace, both snapshots and the session probe. The host clock and guest clock are distinct. |
| ext4_sha256, kernel, module_sha256 | Stock base SHA-256, kernel release, SHA-256 of the decompressed kernel module from stock.json |
| before, after | Two independently measured guest snapshots as defined below |
| trace | sha256 of control.trace, clock equal to mono, integer entries, written, overrun, dropped and commit_overrun from an isolated capture. Require entries = written, 4 to 8192 events, and all loss counters zero. |
| environment_sha256, stderr_sha256 | SHA-256 of application.env and application.stderr |

Each snapshot contains only the following fields. A trusted collector must measure them directly and retain evidence of the original paths, file descriptors, process start and observation times. Use a fresh direct stdout channel with no other writers. The verifier cannot authenticate a collector or eliminate replacement between snapshots.

| Field | Required contents |
| --- | --- |
| guest_boot_id, guest_ns | Guest boot UUID and CLOCK_MONOTONIC nanoseconds. Timestamp after measuring the first identity and before measuring the second identity so the trace lies strictly inside. |
| pid, start_ticks, uid, tasks | Positive process ID, start ticks, UID 1000, and a dictionary mapping each decimal thread ID to its measured start ticks, including the leader. Record the same stable set on both sides. |
| argv, exe_sha256, mapped_sha256 | Exactly `["/usr/bin/glxgears","-info"]`, digest of the process executable, and the four resolved executable mapping names and file digests listed in `review_stock.MAPPED`. Match open mapped files by inode and device before hashing. Never rely on path text alone. |
| render_dev, driver, virtio_index, mmio | One observed open render node with character device `226:128`, its `virtio_gpu` driver, integer VirtIO device index and MMIO base `f0003000` from the measured device relationship. |
| stdout_inode, stdout_bytes, stdout_sha256 | Same open output channel's inode, exact prefix length and SHA-256 at each snapshot. |

The receipt must be bound to the exact boot, process and private collection. The app environment in `application.env` follows the session checker's filtered process format with UID and PID. DISPLAY must be present by name only. Never copy full environments or X authorization values. The empty `application.stderr` and the complete direct LF-terminated `application.stdout` through the second snapshot must be retained. Require an initial stock GL renderer report, version, vendor, extensions and consistent VisualID, plus a new valid frame-rate report after the earlier prefix. This is progress reported by the application. Neither visible pixels nor the displayed frame can be inferred from that text.

`control.trace` contains all original LF-terminated event rows from one isolated, single-vCPU, queue-zero capture. Preserve the task, numeric TID, parenthesized TGID, [000], flags, mono seconds with six fractional digits, event label and stock fields from stock.json. Keep trace metadata and original headers privately. Only queue and response events for the complete control queue are supported. Filtering to one PID would discard unrelated intervening sequence numbers and worker completions. No lost events, partial pairs, unsupported commands, failed replies, sequence gaps, wraps or ambiguous boundaries are accepted. This narrow profile may reject real captures.

Every request is paired FIFO with its expected successful response and sequence number. Every SUBMIT_3D must have a nonzero context and a matching strictly advancing fence. Only queue records with the application's process TGID and a stable member TID can count for that application. Response workers are never used to identify the submitting process. Require at least two such pairs in a single context with no context creation, destruction or third-party submissions under that ID during the window. An open node alone does not identify which file descriptor an ioctl used.

## Enclosing host interval

The optional check reuses the original host parser over pinned interval, argv and runner bytes. It requires the very same owner and session receipt and checks the stock kernel hash and size, block size and original disk digest from the startup rows. The host checker independently requires an inner positive interval inside the Plasma probe. This additional check needs the converse containment for the **outer** host samples. For every permissible runner clock origin, the first sample must precede the host start of application acquisition and the last sample must follow its end. Clock uncertainty or too short an interval causes refusal.

Let A be the successful application pairs and C and N be completed and nonempty **device-wide** deltas in this outer interval. The number of all traced successful submits cannot exceed C. At most C − N of A could be empty, even if every empty request in the outer interval belonged to the application. The lower bound is therefore A − (C − N). The optional host check requires this to be positive. With two successful app pairs and one device-wide empty submit, at least one of the pairs must be nonempty. With two empty submits that conclusion is unavailable.

The reasoning assumes authentic, complete measurements of the same single device, an audited runtime and no intervening resets or log substitution. A nonempty command stream can consist only of state changes. The report never asserts a specific draw, a particular GPU execution, physical acceleration, visibility on the panel or an authenticated origin.
