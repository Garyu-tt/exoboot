#!/usr/bin/env python3
"""Receive one EXR snapshot from an explicitly selected, configured USB interface."""
import argparse
from pathlib import Path
from time import monotonic
from frame_decode import HEADER, LIMIT, Receiver, ppm

TRANSFER = 65536
MAX_BYTES = 80 * 1024 * 1024

def receive(read, timeout=15, clock=monotonic):
    """read(size, timeout_ms) returns a bulk chunk; no outbound messages."""
    if not 0 < timeout <= 120:
        raise ValueError("timeout must be in (0,120]")
    end = clock() + timeout
    pending = bytearray()
    total = 0
    receiver = Receiver()
    while total < MAX_BYTES:
        remaining = end - clock()
        if remaining <= 0:
            raise TimeoutError("snapshot deadline expired")
        chunk = read(TRANSFER, max(1, min(1000, int(remaining * 1000))))
        if not chunk:
            continue
        if len(chunk) > TRANSFER or total + len(chunk) > MAX_BYTES:
            raise ValueError("bulk size limit exceeded")
        total += len(chunk)
        pending.extend(chunk)
        while len(pending) >= HEADER.size:
            magic, kind, seq, length = HEADER.unpack_from(pending)
            if magic != b"EXR\x01" or length > min(LIMIT, TRANSFER-HEADER.size):
                raise ValueError("invalid USB EXR header")
            n = HEADER.size + length
            if len(pending) < n:
                break
            receiver.accept(kind, seq, bytes(pending[HEADER.size:n]))
            del pending[:n]
            if receiver.last is not None:
                return receiver.last
    raise ValueError("snapshot byte limit exceeded")

def select_interface(config):
    matches = []
    for intf in config:
        if (intf.bInterfaceNumber, intf.bAlternateSetting,
            intf.bInterfaceClass, intf.bInterfaceSubClass,
            intf.bInterfaceProtocol) != (0,0,0xff,0,1):
            continue
        eps = list(intf)
        if sorted((e.bEndpointAddress, e.bmAttributes & 3) for e in eps) == [(1,2),(129,2)]:
            matches.append(intf)
    if len(matches) != 1:
        raise ValueError("expected exactly one EXR vendor interface")
    return matches[0]

def usb_receive(vid, pid, timeout):
    import usb.core
    import usb.util
    devices = list(usb.core.find(find_all=True,idVendor=vid,idProduct=pid))
    if len(devices) != 1:
        raise ValueError("expected exactly one device with the supplied VID/PID")
    dev = devices[0]
    claimed = False
    try:
        intf = select_interface(dev.get_active_configuration())
        usb.util.claim_interface(dev, intf.bInterfaceNumber)
        claimed = True
        def read(size, ms):
            try:
                return dev.read(0x81,size,timeout=ms)
            except usb.core.USBTimeoutError:
                return b""
        return receive(read, timeout)
    finally:
        try:
            if claimed:
                usb.util.release_interface(dev,0)
        finally:
            usb.util.dispose_resources(dev)

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vid", required=True, type=lambda s:int(s,0))
    p.add_argument("--pid", required=True, type=lambda s:int(s,0))
    p.add_argument("--timeout", type=float, default=15)
    p.add_argument("output", type=Path)
    a = p.parse_args()
    try:
        if not 0 < a.vid < 65535 or not 0 < a.pid < 65535:
            raise ValueError("invalid VID/PID")
        if a.output.exists():
            raise ValueError("output already exists")
        data = ppm(usb_receive(a.vid,a.pid,a.timeout))
        with a.output.open("xb") as f:
            f.write(data)
    except (ImportError,OSError,ValueError) as e:
        p.exit(2,f"USB snapshot: {e}\n")

if __name__ == "__main__":
    main()
