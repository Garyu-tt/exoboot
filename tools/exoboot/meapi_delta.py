import struct,time
from frame_decode import ppm
from meapi_screen import SIZE,WIDTH,HEIGHT,read_pixels
from meapi_lz4 import unpack_frame,lz4_block
BLOCK=4096

def decode(payload,base):
    if len(payload)==SIZE:return bytes(payload)
    if not 4<=len(payload)<SIZE:raise ValueError("delta size")
    if payload[:4]==b"KEY1":return bytes(unpack_frame(payload[4:],SIZE))
    if payload[:4] not in (b"DLT1",b"DLT2") or len(payload)<8 or base is None or len(base)!=SIZE:
        raise ValueError("missing delta base or bad magic")
    count=struct.unpack_from("<I",payload,4)[0]
    if count>(SIZE+BLOCK-1)//BLOCK:raise ValueError("delta count")
    compressed=payload[:4]==b"DLT2"
    out=bytearray(base);i=8;prev=-1
    for _ in range(count):
        if i+4>len(payload):raise ValueError("truncated delta index")
        index=struct.unpack_from("<I",payload,i)[0];i+=4
        off=index*BLOCK;n=min(BLOCK,SIZE-off)
        if index<=prev or n<=0:raise ValueError("delta block")
        stored=n
        if compressed:
            if i+4>len(payload):raise ValueError("truncated stored length")
            stored=struct.unpack_from("<I",payload,i)[0];i+=4
        if not 0<stored<=n or i+stored>len(payload):raise ValueError("delta stored size")
        block=payload[i:i+stored]
        out[off:off+n]=block if stored==n else lz4_block(block,n)
        i+=stored;prev=index
    if i!=len(payload):raise ValueError("delta trailing data")
    return bytes(out)

class Delta:
    def __init__(self,compressed=False):self.id=0;self.base=None;self.op=0x105 if compressed else 0x104
    def grab(self,exchange,report=lambda n:None,between=lambda:None,clock=time.monotonic,batch=None,**kw):
        st,n,frame_id,data=exchange(struct.pack("<II",self.op,self.id))
        if st or not 0<n<=SIZE or not 0<frame_id<=0xffffffff or frame_id<=self.id or data:
            raise ValueError("invalid delta capture receipt")
        payload=read_pixels(exchange,n,clock=clock,report=report,between=between,batch=batch)
        if not self.id and len(payload)!=SIZE and payload[:4] in (b"DLT1",b"DLT2"):
            raise ValueError("unexpected delta keyframe")
        frame=decode(payload,self.base)
        self.base=frame;self.id=frame_id
        return ppm((WIDTH,HEIGHT,1,frame))
