import struct,time
from frame_decode import ppm
from meapi_screen import SIZE,WIDTH,HEIGHT,read_pixels
from meapi_lz4 import unpack_frame
BLOCK=4096

def decode(payload,base):
    if len(payload)==SIZE:return bytes(payload)
    if not 4<=len(payload)<SIZE:raise ValueError("delta size")
    if payload[:4]==b"KEY1":return bytes(unpack_frame(payload[4:],SIZE))
    if payload[:4]!=b"DLT1" or len(payload)<8 or base is None or len(base)!=SIZE:
        raise ValueError("missing delta base or bad magic")
    count=struct.unpack_from("<I",payload,4)[0]
    if count>(SIZE+BLOCK-1)//BLOCK:raise ValueError("delta count")
    out=bytearray(base);i=8;prev=-1
    for _ in range(count):
        if i+4>len(payload):raise ValueError("truncated delta index")
        index=struct.unpack_from("<I",payload,i)[0];i+=4
        off=index*BLOCK;n=min(BLOCK,SIZE-off)
        if index<=prev or n<=0 or i+n>len(payload):raise ValueError("delta block")
        out[off:off+n]=payload[i:i+n];i+=n;prev=index
    if i!=len(payload):raise ValueError("delta trailing data")
    return bytes(out)

class Delta:
    def __init__(self):self.id=0;self.base=None
    def grab(self,exchange,report=lambda n:None,between=lambda:None,clock=time.monotonic,**kw):
        st,n,frame_id,data=exchange(struct.pack("<II",0x104,self.id))
        if st or not 0<n<=SIZE or not 0<frame_id<=0xffffffff or frame_id<=self.id or data:
            raise ValueError("invalid delta capture receipt")
        payload=read_pixels(exchange,n,clock=clock,report=report,between=between)
        if not self.id and len(payload)!=SIZE and payload[:4]==b"DLT1":
            raise ValueError("unexpected delta keyframe")
        frame=decode(payload,self.base)
        self.base=frame;self.id=frame_id
        return ppm((WIDTH,HEIGHT,1,frame))
