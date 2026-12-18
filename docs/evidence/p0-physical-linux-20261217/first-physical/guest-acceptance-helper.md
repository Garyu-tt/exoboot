# One guest challenge after a physically observed prompt

These helpers are prepared files. They have not been run on the Switch and
have not sent any physical guest input.

The operator must first observe the actual trailing `skrillex-p0# ` prompt in
the selected live sample's own `serial.log`. Supply that exact byte count,
the explicit sample directory, the expected runtime path and SHA256, and a
fresh 32-character lowercase hexadecimal nonce. The helper does not wait for
or discover a prompt and does not choose a sample automatically.

The BusyBox-shell sender takes five positional arguments:

```text
guest-accept-once.sh SAMPLE_DIR RUNTIME EXPECTED_SHA256 NONCE_HEX32 OBSERVED_BYTES
```

The normal BusyBox path is `/p0/busybox`. `P0_ACCEPT_BUSYBOX` exists only to
allow a different explicit local applet dispatcher during synthetic tests.
No package installation is needed. The sender writes only to the selected
sample's new `acceptance-once/` directory and its existing input FIFO.

Before writing, it checks the runtime file and live `/proc/PID/exe` hashes,
PID/starttime, `--serial-stdin`, the FIFO identity and runner fd0, the serial
file identity and runner fd1, host boot ID, absent `raw-status`, and the exact
observed serial length and trailing prompt. It preserves those serial bytes.
A new `acceptance-once/` directory reserves the single attempt. It remains
reserved on a refusal or uncertain result; do not remove it to retry.

The single input line contains only formatted nonce markers, `uname -m`,
`uname -r`, and shell arithmetic `17 * 19 + 23`. The expected response block is:

```text
P0-BEGIN:<fresh nonce>
x86_64
6.12.117-skrillex-p0
P0-ARITH:346
P0-END:<fresh nonce>
skrillex-p0# 
```

The complete nonce markers do not occur verbatim in the echoed command.
The FIFO open and write occur inside a three-second timed child, with a
one-second KILL grace. The child rechecks process and FIFO identity before
the write. Identity is checked again afterward. The FIFO keeper can make a
write succeed even if a reader stops racing with it; writer success therefore
is **not guest acknowledgement**. Any uncertain result must not be resent.

`delivery.json` records delivery status only. The directory also retains the
exact command, pre-delivery serial, an immediate post-delivery serial snapshot,
writer diagnostics and host uptime. The immediate snapshot may precede the
guest's response. A later copy of the same sample's complete UART log can be
examined offline with:

```text
python3 guest-accept-observe.py delivery.json before.serial current-serial.log
```

The observer requires an exact pre-delivery prefix and searches only the new
bytes. It checks complete anchored lines, an ordered contiguous response
block, the exact kernel release, arithmetic result, and a subsequent standalone
prompt. Echo alone, a different nonce/architecture/kernel/result, incomplete
output and a substituted prefix fail these checks. Its JSON reports pattern
observations and explicitly leaves guest acceptance unclaimed. Root still
owns physical source attribution, the final command/response judgment and
display verification. No framebuffer or panel observation is made here.

`test-guest-accept-local.py` uses a local native process that records FIFO bytes
without interpreting them. It verifies delivery, one-attempt rejection, wrong
hash, missing prompt, completed sample, reused nonce and a raced FIFO replacement
whose blocking open is bounded by the timeout. The response checks use explicitly
synthetic byte strings. All passed; `guest-accept-local-validation.json` records
the results and source hashes. Local validation used POSIX shell and GNU applets
because a runnable BusyBox was unavailable. BusyBox behavior on the physical host
has not been exercised by these tests.
