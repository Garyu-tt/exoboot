"""Bounded decoder for MEAPI independent LZ4 blocks; no external dependencies."""
import struct
BLOCK=65536

def lz4_block(src,expected):
    if not 0<expected<=BLOCK or not 0<len(src)<expected:
        raise ValueError("invalid block size")
    out=bytearray();i=0
    def length(n):
        nonlocal i
        if n==15:
            while True:
                if i>=len(src):raise ValueError("truncated length")
                x=src[i];i+=1;n+=x
                if n>expected:raise ValueError("length overflow")
                if x!=255:break
        return n
    while i<len(src):
        token=src[i];i+=1
        n=length(token>>4)
        if i+n>len(src) or len(out)+n>expected:raise ValueError("literal overflow")
        out.extend(src[i:i+n]);i+=n
        if i==len(src):break
        if i+2>len(src):raise ValueError("truncated offset")
        offset=src[i]|src[i+1]<<8;i+=2
        if not 0<offset<=len(out):raise ValueError("invalid offset")
        n=length(token&15)+4
        if len(out)+n>expected:raise ValueError("match overflow")
        pattern=out[-offset:]
        out.extend((pattern*((n+offset-1)//offset))[:n])
    if len(out)!=expected:raise ValueError("decoded size mismatch")
    return out

def unpack_frame(src,expected):
    if not 0<len(src)<expected or expected>1280*720*4:raise ValueError("stream size")
    i=0;out=bytearray()
    while len(out)<expected:
        if i+8>len(src):raise ValueError("truncated block header")
        raw,n=struct.unpack_from("<II",src,i);i+=8
        if raw!=min(BLOCK,expected-len(out)) or not 0<n<=raw or i+n>len(src):
            raise ValueError("invalid block header")
        block=src[i:i+n];i+=n
        out.extend(block if n==raw else lz4_block(block,raw))
    if i!=len(src):raise ValueError("trailing compressed data")
    return out
