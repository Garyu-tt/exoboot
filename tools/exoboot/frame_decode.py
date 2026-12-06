#!/usr/bin/env python3
"""Convert a local EXR v1 packet recording into the last complete PPM frame."""
import argparse
import struct
from pathlib import Path

HEADER = struct.Struct("<4sIII")
META = struct.Struct("<7I")
LIMIT = 65536
MAX_DIM = 4096
MAX_PACKETS = 65536

class Receiver:
    """Ordered stream, one in-progress frame. Drops incomplete frames on restart."""
    def __init__(self):
        self.seq = None
        self.active = None
        self.last = None
        self.rows = 0
        self.pixels = None

    def accept(self, kind, seq, payload):
        if self.seq is not None and seq != (self.seq + 1) & 0xffffffff:
            self.active = None
            self.pixels = None
            self.rows = 0
        self.seq = seq
        if kind == 1:
            if payload:
                raise ValueError("invalid hello")
            self.active = None
            self.pixels = None
            self.rows = 0
            return
        if kind == 3:
            if not 16 <= len(payload) <= 1552 or (len(payload)-16) % 24:
                raise ValueError("invalid trace length")
            return
        if kind != 2 or len(payload) < META.size:
            raise ValueError("unsupported or truncated frame packet")
        frame, w, h, fmt, first, rows, rowbytes = META.unpack_from(payload)
        bpp = {1: 4, 2: 2}.get(fmt)
        if (not bpp or not 1 <= w <= MAX_DIM or not 1 <= h <= MAX_DIM
            or rowbytes != w*bpp or not rows or first >= h or rows > h-first
            or len(payload) != META.size + rows*rowbytes):
            raise ValueError("invalid frame geometry")
        key = (frame,w,h,fmt)
        if first == 0:
            self.active = key
            self.rows = 0
            self.pixels = bytearray(w*h*bpp)
        if self.active != key or first != self.rows:
            self.active = None
            self.pixels = None
            self.rows = 0
            return
        self.pixels[first*rowbytes:(first+rows)*rowbytes] = payload[META.size:]
        self.rows += rows
        if self.rows == h:
            self.last = (w,h,fmt,self.pixels)
            self.active = None
            self.pixels = None
            self.rows = 0

def read_frames(stream):
    receiver = Receiver()
    for _ in range(MAX_PACKETS):
        head = stream.read(HEADER.size)
        if not head:
            return receiver.last
        if len(head) != HEADER.size:
            raise ValueError("truncated packet header")
        magic, kind, seq, length = HEADER.unpack(head)
        if magic != b"EXR\x01" or length > LIMIT:
            raise ValueError("invalid packet header")
        payload = stream.read(length)
        if len(payload) != length:
            raise ValueError("truncated packet payload")
        receiver.accept(kind, seq, payload)
    if stream.read(1):
        raise ValueError("recording packet limit exceeded")
    return receiver.last

def ppm(frame):
    if frame is None:
        raise ValueError("no complete frame")
    w,h,fmt,pixels = frame
    rgb = bytearray(w*h*3)
    if fmt == 1:
        rgb[0::3] = pixels[2::4]
        rgb[1::3] = pixels[1::4]
        rgb[2::3] = pixels[0::4]
    else:
        for i,(v,) in enumerate(struct.iter_unpack("<H",pixels)):
            r,g,b = (v>>11)&31,(v>>5)&63,v&31
            rgb[3*i:3*i+3] = bytes(((r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2)))
    return f"P6\n{w} {h}\n255\n".encode() + rgb

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("recording",type=Path)
    p.add_argument("output",type=Path)
    a = p.parse_args()
    try:
        with a.recording.open("rb") as f:
            data = ppm(read_frames(f))
        with a.output.open("xb") as f:
            f.write(data)
    except (OSError,ValueError) as e:
        p.exit(2,f"frame: {e}\n")

if __name__ == "__main__":
    main()
