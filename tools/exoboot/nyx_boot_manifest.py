#!/usr/bin/env python3
# Offline artifact creation only. Never provisions the console.
import argparse
import hashlib
from pathlib import Path

def manifest(image):
    if not 160<=len(image)<=16*1024*1024 or image[152:156]!=b"GCTC" or not image[156:159].isdigit():
        raise ValueError("invalid Nyx image header")
    return hashlib.sha256(image).digest()

def main():
    p=argparse.ArgumentParser(description="Create an opt-in digest for a handshake-capable Nyx image")
    p.add_argument("image",type=Path)
    p.add_argument("output",type=Path)
    a=p.parse_args()
    digest=manifest(a.image.read_bytes())
    with a.output.open("xb") as f:f.write(digest)
    print(digest.hex())

if __name__=="__main__":main()
