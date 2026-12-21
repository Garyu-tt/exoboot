"""Offline capacity arithmetic. No image, host input, launcher or admission."""
import csv
from pathlib import Path

MIB = 1 << 20
PAGE = 4096
CHUNK = 65536
LOGICAL = 3 << 30
FREE_KIB = 1_925_848  # Historical post-G11 scalar only.
FIXED = 1280 + 8 + 128 + 8 + 16 + 16 + max(280, 24 + 256)
TRANSFER = 32


def page(n):
    return (n + PAGE - 1) // PAGE * PAGE


def geometry(cap):
    if type(cap) is not int or not 1 <= cap <= 1024:
        raise ValueError("whole MiB from 1 through 1024 required")
    mapsize = page(64 + LOGICAL // CHUNK * 4)
    offset = page(192 + 2 * mapsize)
    slots = (cap * MIB - offset) // CHUNK
    if slots <= 0:
        raise ValueError("no slot")
    return slots, offset + slots * CHUNK


def compare(cap):
    slots, length = geometry(cap)
    post = (FIXED + cap) * 1024
    pre = post + TRANSFER * 1024
    return (cap, cap * MIB // PAGE, length, slots, slots * 512, pre, post, FREE_KIB - pre)


def check():
    with Path(__file__).with_name("probe.csv").open("r", encoding="ascii", newline="") as src:
        rows = list(csv.reader(src))
    if rows[0] != "cap_mib,slots,file_bytes,sparse_write_bytes,ioerr_requests,one_segment_changed,split_changed,generation".split(","):
        raise ValueError("unexpected columns")
    expected = []
    for cap in (1, 64, 80, 96, 112, 128):
        slots, size = geometry(cap)
        expected.append(list(map(str, (cap, slots, size, slots*512, 4, 0, 512, 2))))
    if rows[1:] != expected or compare(128) != (128, 32768, 134164480, 2041, 1044992, 1941504, 1908736, -15656):
        raise ValueError("probe or old policy mismatch")
    for cap in (False, 0, 1.5, 1025):
        try:
            geometry(cap)
        except ValueError:
            continue
        raise ValueError("bad cap accepted")
    if compare(112)[-1] != 728 or compare(113)[-1] != -296:
        raise ValueError("wrong whole-MiB boundary")


if __name__ == "__main__":
    check()
    print("cap_mib,pages,file_bytes,slots,sparse_write_bytes,pre_kib,post_kib,historical_pre_margin_kib")
    for mib in (64, 80, 96, 112, 113, 128):
        print(*compare(mib), sep=",")
