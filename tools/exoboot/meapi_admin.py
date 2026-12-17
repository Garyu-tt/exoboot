#!/usr/bin/env python3
"""Cable-local authenticated preboot management; never retries a mutation."""
import argparse, hashlib, hmac, secrets, struct, time
from pathlib import Path
from meapi_usb import encode, HELLO, REQUEST, SLOT
from meapi_screen import reply
from usb_snapshot import select_interface
from meapi_telemetry import decode_snapshot, decode_snapshot_page, decode_history, METRICS
from meapi_interface import (ABI as INTERFACE_ABI, PROBE as INTERFACE_PROBE,
                             MUTATE as INTERFACE_MUTATE, FEATURE_CHANGE as INTERFACE_FEATURE_CHANGE,
                             InterfaceUnavailable, request_command as interface_command,
                             reply_header as interface_reply_header)

def sign(key,nonce,gen,seq,body):
    if len(key)!=32 or len(nonce)!=32 or not 4<=len(body)<=480:
        raise ValueError("invalid management request")
    return body+hmac.digest(key,nonce+struct.pack("<II",gen,seq)+body,"sha256")
def words(*v):return struct.pack("<"+"I"*len(v),*v)

ACT_ERRORS={1:"SD_ERROR",2:"NO_CANDIDATE",3:"IMAGE_INVALID",4:"NO_MEMORY",
            5:"READ_FAILED",6:"HASH_FAILED",7:"HASH_MISMATCH",8:"NO_ACTIVE",
            9:"BACKUP_PATH",10:"BACKUP_FAILED",11:"PROMOTE_FAILED",12:"VERIFY_FAILED",
            13:"ROLLBACK_FAILED",14:"BUSY",15:"VERIFY_OLD_FAILED",16:"BOOT_TRACKED"}
R228_RUNTIME_SHA=bytes.fromhex("846e1b195f4b9bce30c20f93b678bfd55573633c226262c3099ba6d69f5e7bcd")
R228_LOADER_SHA=bytes.fromhex("08a90dd9953adf1e8da62c8c71505e35bba1e1f107bf5c3fd0fef115055d0035")
R228_SNAPSHOT_SHA=bytes.fromhex("fd5580d4c538308bc48e0907405e72f8e258ef0660cc9018312bc2527acd235d")
R228_VERSION=2
R228_TIMEOUT_MS=30000
R228_MAX_ELAPSED_MS=R228_TIMEOUT_MS+5000
R228_TRANSCRIPT=(b"../systemd/src/boot/boot.c:3469@run: No loader found. "
                 b"Configuration files in \\loader\\entries\\*.conf are needed.\r\n")
LD14_ASSET_VERSION=1
LD14_ASSET_CHUNK=472
LD14_ASSETS={
    "runtime":(1,0x00200000,bytes.fromhex("70cfe0f3896bd819ea04165d2196bbe4f6db4b926559a72d920ac00c20a1511f")),
    "kernel":(2,0x01088200,bytes.fromhex("d540850bfbf1beba3ded6b2965b9d0249b23fbcb3e90e7dc0845ac7ad86bc861")),
    "initramfs":(3,0x000000d1,bytes.fromhex("1d4f46893301bd15c214524dab0e44c33d79cf549bc0bb14711ab2224b548d40")),
}
LD14_ASSET_BY_ID={v[0]:(name,*v[1:]) for name,v in LD14_ASSETS.items()}
LD14_DIAGNOSTIC_RUNTIME_SHA=bytes.fromhex(
    "f14742d0fb014d0a3486f9ed3d4cf4c3136b5c98a6f9d579dc34e2207a52ecb6")
LD14_DIAGNOSTIC_ASSETS={
    **LD14_ASSETS,
    "runtime":(1,0x00200000,LD14_DIAGNOSTIC_RUNTIME_SHA),
}
LD14_DIAGNOSTIC_ASSET_BY_ID={
    v[0]:(name,*v[1:]) for name,v in LD14_DIAGNOSTIC_ASSETS.items()
}
LD14_CACHE_V3_RUNTIME_SHA=bytes.fromhex(
    "fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e")
LD14_CACHE_V3_ASSETS={
    **LD14_ASSETS,
    "runtime":(1,0x00200000,LD14_CACHE_V3_RUNTIME_SHA),
}
LD14_CACHE_V3_ASSET_BY_ID={
    v[0]:(name,*v[1:]) for name,v in LD14_CACHE_V3_ASSETS.items()
}
LD14_ASSET_RESULT_UNCERTAIN=12
LINUX_DIRECT14_VERSION=1
LINUX_DIRECT14_DIAGNOSTIC_VERSION=2
LINUX_DIRECT14_CACHE_V3_VERSION=3
LINUX_DIRECT14_DIAGNOSTIC_PROGRESS_PHASE_MAX=16
LINUX_DIRECT14_CACHE_V3_PROGRESS_PHASE_MAX=19
LINUX_DIRECT14_TIMEOUT_MS=600000
LINUX_DIRECT14_MAX_ELAPSED_MS=LINUX_DIRECT14_TIMEOUT_MS+10000
LINUX_DIRECT14_RUNTIME_SHA=bytes.fromhex(
    "70cfe0f3896bd819ea04165d2196bbe4f6db4b926559a72d920ac00c20a1511f")
LINUX_DIRECT14_KERNEL_SHA=bytes.fromhex(
    "d540850bfbf1beba3ded6b2965b9d0249b23fbcb3e90e7dc0845ac7ad86bc861")
LINUX_DIRECT14_INITRAMFS_SHA=bytes.fromhex(
    "1d4f46893301bd15c214524dab0e44c33d79cf549bc0bb14711ab2224b548d40")
LINUX_DIRECT14_REPORT_SHA=bytes.fromhex(
    "b79d00cf54e0c33199fae9585de0c711af7f41ddc08dafcc931a8fe61b23e64f")
LINUX_DIRECT14_INPUT=(0x3431444c,1,24,14,1,0,
    0xb4000000,0,0x01088200,0,0xb5100000,0,0xd1,0,
    0xe5000000,0,0x05000000,0,0xb0201220,0,0x504f5453,0,0,0)
LINUX_DIRECT14_PROGRESS_MAGIC=0x3250444c

def linux_direct14_crc32c(values):
    crc=0xffffffff
    for value in values:
        if not isinstance(value,int) or not 0<=value<=0xffffffff:return None
        for _ in range(4):
            crc^=value&0xff;value>>=8
            for _ in range(8):crc=(crc>>1)^((-(crc&1))&0x82f63b78)
    return (~crc)&0xffffffff

def decode_linux_direct14_progress(
        values,phase_max=LINUX_DIRECT14_DIAGNOSTIC_PROGRESS_PHASE_MAX):
    r=tuple(values)
    if phase_max not in (LINUX_DIRECT14_DIAGNOSTIC_PROGRESS_PHASE_MAX,
                         LINUX_DIRECT14_CACHE_V3_PROGRESS_PHASE_MAX):
        raise ValueError("invalid profile14 progress phase ceiling")
    if (len(r)!=137 or r[88]!=LINUX_DIRECT14_PROGRESS_MAGIC or not r[89]
            or r[90]&0xffff0000):
        return None
    phase=r[90]&0xff;runner_status=(r[90]>>8)&0xff
    if not 1<=phase<=phase_max:return None
    crc=linux_direct14_crc32c(r[88:95])
    if crc is None or crc!=r[95]:return None
    packed=r[92];runner_calls=packed>>16
    unit=("bytes" if 5<=phase<=11 else
          "instructions" if 12<=phase<=15 else
          "registers" if 17<=phase<=19 else "none")
    result=dict(sequence=r[89],phase=phase,
                runner_status=runner_status,progress_value=r[91],unit=unit,
                retired=(r[91] if unit=="instructions" else None),
                runner_calls=runner_calls,
                runner_calls_saturated=runner_calls==0xffff,
                heartbeat=packed&0xffff,
                rip=(r[94]<<32)|r[93],crc32c=r[95])
    if unit=="registers":
        result["mmu_readback"]={"tcr_el3_low32":r[91],
            "mair_el3_low16":runner_calls,
            "sctlr_el3_low16":packed&0xffff,
            "ttbr0_el3":(r[94]<<32)|r[93]}
    return result

def verify_r228_profile7(values):
    r=tuple(values)
    if len(r)!=320:return False
    try:raw=struct.pack("<320I",*r)
    except (struct.error,TypeError):return False
    return hashlib.sha256(raw).digest()==R228_SNAPSHOT_SHA

def verify_linux_direct14(values):
    r=tuple(values)
    if len(r)!=137:return False
    try:raw=struct.pack("<137I",*r)
    except (struct.error,TypeError):return False
    if hashlib.sha256(raw[:87*4]).digest()!=LINUX_DIRECT14_REPORT_SHA:return False
    if any(r[87:96]) or tuple(r[96:120])!=LINUX_DIRECT14_INPUT:return False
    if (r[120]!=5 or r[121]!=12 or any(r[122:129]) or
        r[129]!=0xf0000 or r[130]!=0xef000 or not 0<r[131]<=0xef000 or
        r[132]!=1 or r[133]!=0 or r[134]!=1 or r[135]!=0x6682f6a2 or
        r[136]!=0x504f5453):return False
    return True
class CommandRejected(RuntimeError):
    def __init__(self, opcode, result):
        self.opcode, self.status, self.detail_a, self.detail_b = opcode, *result[:3]
        self.data = result[3]
        super().__init__(f"command {words(opcode).hex()} rejected: {result[:3]}")

def _ld16_sd_sequence(sequence):
    if type(sequence) is not int or not 1<=sequence<=0xfffffffd:
        raise ValueError("invalid LD16 SD test sequence")
    return sequence

# The v2 response is ordered. Neither request carries a path or a digest.
LD16_SD_INPUTS=(
    ("kernel",15128968,bytes.fromhex("fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be")),
    ("initramfs",209,bytes.fromhex("b16de6eb52651e62bd363383c1e5f6d7bc33f9386ee83050fe31d886b6eec85d")),
)

def _ld16_sd_version(verify_inputs):
    if type(verify_inputs) is not bool:
        raise ValueError("LD16 input verification requires a boolean")
    return 2 if verify_inputs else 1

def _ld16_sd_input(data,offset,result,expected_size,expected_sha):
    code,size,digest=struct.unpack_from("<II32s",data,offset)
    if code not in ((1,2,3,4) if result==1 else (0,)):
        raise ValueError("LD16 input code inconsistent with SD result")
    if code in (0,2):  # NOT_RUN or MISSING
        valid=size==0 and digest==bytes(32)
    elif code==1:  # VERIFIED
        valid=size==expected_size and digest==expected_sha
    elif code==3:  # SIZE
        valid=size!=expected_size and digest==bytes(32)
    else:  # HASH
        valid=size==expected_size and digest not in (bytes(32),expected_sha)
    if not valid:
        raise ValueError("inconsistent LD16 input size or SHA-256")
    return dict(code=code,size=size,sha256=digest.hex())

class Client:
    def __init__(self,exchange,key,gen,read_window=None):
        self.exchange=exchange;self.key=key;self.gen=gen;self.seq=0
        self.nonce=None;self.read_window=read_window;self.failed=False;self._telemetry_version=None
        self._interface_ready=False
    def request(self,body,auth=True):
        if self.failed:raise RuntimeError("session unusable; reconnect explicitly")
        self.seq+=1
        p=sign(self.key,self.nonce,self.gen,self.seq,body) if auth else body
        result=self.exchange(encode(REQUEST,0,self.gen,self.seq,p),self.seq)
        if result[0]:
            if body[:4] in (words(0x205),words(0x20b)) and result[0]==2 and result[1] in ACT_ERRORS:
                raise RuntimeError(f"Update {ACT_ERRORS[result[1]]}; detail={result[2]} (no automatic retry)")
            raise CommandRejected(struct.unpack_from("<I",body)[0], result)
        return result
    def read_batch(self,offsets):
        if self.failed:raise RuntimeError("session unusable; reconnect explicitly")
        offsets=tuple(offsets)
        if not 1<=len(offsets)<=4 or any(not isinstance(o,int) or not 0<=o<3686400 for o in offsets):
            raise ValueError("invalid read window")
        if any(b-a!=500 for a,b in zip(offsets,offsets[1:])):
            raise ValueError("nonconsecutive read window")
        if self.read_window is None:
            return [self.request(words(0x101,o),auth=False) for o in offsets]
        if self.seq+len(offsets)>=0xffffffff:raise ValueError("sequence exhausted")
        requests=[]
        for o in offsets:
            self.seq+=1
            requests.append((encode(REQUEST,0,self.gen,self.seq,words(0x101,o)),self.seq))
        try:
            results=list(self.read_window(requests))
            if len(results)!=len(requests) or any(v[0] for v in results):
                raise RuntimeError("read window rejected or incomplete")
            return results
        except BaseException:
            self.failed=True
            raise
    def open(self):
        self._interface_ready=False
        if self.exchange(encode(HELLO,0,self.gen,0),0)!=(0,512,4,b""):
            raise ValueError("unexpected HELLO")
        st,a,b,self.nonce=self.request(words(0x200),False)
        if (a,b)!=(1,480) or len(self.nonce)!=32:raise ValueError("unexpected challenge")
    def info(self):
        st,rev,route,data=self.request(words(0x208))
        if len(data)!=8:raise ValueError("invalid info response")
        samples,can_power=struct.unpack("<II",data)
        return rev,route,samples,can_power
    def interface_exchange(self,body):
        """One new EXUI extension request on this already opened HMAC session.

        This method never opens another USB owner and never retries a command.
        Availability comes from a successful authenticated PROBE, not INFO's
        revision/route or the mere presence of a key file.
        """
        command=interface_command(body)
        if command!=INTERFACE_PROBE and not self._interface_ready:
            raise InterfaceUnavailable("shared interface has not been negotiated")
        if self.nonce is None or len(self.nonce)!=32:
            raise InterfaceUnavailable("authenticated management session is not open")
        if command==INTERFACE_PROBE:self._interface_ready=False
        try:
            st,abi,size,data=self.request(body,auth=True)
        except CommandRejected as exc:
            self._interface_ready=False
            # DENIED/BAD_REQUEST are dispatched replies and consume this
            # sequence. Mux FULL happens before admission; continuing would
            # desynchronize this Client. Unknown statuses are not evidence
            # of a safely consumed optional request either. Retire, no replay.
            if exc.status not in (2,3):
                self.failed=True
                raise
            raise InterfaceUnavailable("firmware rejected the authenticated shared interface") from exc
        except BaseException:
            self._interface_ready=False
            raise
        try:
            if st or abi!=INTERFACE_ABI or size!=len(data):
                raise ValueError("invalid interface management receipt")
            result=interface_reply_header(data,command)
            if command==INTERFACE_PROBE:
                if result:raise ValueError("shared interface negotiation rejected")
                self._interface_ready=True
        except (ValueError,TypeError) as exc:
            self._interface_ready=False
            raise InterfaceUnavailable("malformed or unsupported shared-interface receipt",
                unknown=command in (INTERFACE_MUTATE,INTERFACE_FEATURE_CHANGE)) from exc
        return data
    def _telemetry_finish_pages(self, first):
        rows=list(first['metrics'])
        now=first['device_ms']
        while len(rows)<first['total']:
            page=decode_snapshot_page(self.request(words(0x21c,4,len(rows),first['generation'])),
                                      len(rows),first['generation'])
            rows.extend(page['metrics'])
            now=page['device_ms']
        return {'version':4,'device_ms':now,'metrics':rows}
    def telemetry_snapshot(self):
        version=getattr(self,'_telemetry_version',None)
        if version==4:
            return self._telemetry_finish_pages(decode_snapshot_page(self.request(words(0x21c,4,0,0)),0))
        if version is not None:
            snapshot=decode_snapshot(self.request(words(0x21c,version) if version>1 else words(0x21c)))
            if snapshot['version']!=version:raise ValueError('unexpected snapshot version')
            return snapshot
        # Only the initial negotiation may fall back. A failed continuation
        # never returns a partial snapshot or silently downgrades the schema.
        try:
            first=decode_snapshot_page(self.request(words(0x21c,4,0,0)),0)
        except CommandRejected as exc:
            if exc.status not in (2,3):raise
        else:
            self._telemetry_version=4
            return self._telemetry_finish_pages(first)
        for candidate in (3,2,1):
            try:
                snapshot=decode_snapshot(self.request(words(0x21c,candidate) if candidate>1 else words(0x21c)))
            except CommandRejected as exc:
                if candidate==1 or exc.status not in (2,3):raise
                continue
            if snapshot['version']!=candidate:raise ValueError('unexpected snapshot version')
            self._telemetry_version=candidate
            return snapshot
        raise ValueError('no supported telemetry version')
    def telemetry_history(self, ident, age=0, limit=32, anchor=0):
        if (not all(type(v) is int for v in (ident,age,limit,anchor)) or
                not 0<=ident<len(METRICS) or not 0<=age<60 or
                not 1<=limit<=32 or not 0<=anchor<=0xffffffff or (not age and anchor)):
            raise ValueError("invalid telemetry history request")
        return decode_history(self.request(words(0x21d,ident,age,limit,anchor)),ident,limit)
    def ld16_reservations(self,observation=False):
        """Read the T210B01 slots in hardware order. V2 only observes state."""
        expected,length=(2,160) if observation else (1,152)
        st,version,size,data=self.request(words(0x226,2) if observation else words(0x226))
        if (st,version,size)!=(0,expected,length) or len(data)!=length:
            raise ValueError("invalid LD16 reservation envelope")
        schema,chip,device_ms,dram_mib,slots,flags=struct.unpack_from("<6I",data)
        if (schema,chip,slots,flags)!=(expected,2,8,0) or dram_mib not in (4096,8192):
            raise ValueError("invalid LD16 reservation header")
        base=0x80000000
        limit=base+(dram_mib<<20)
        names=("VPR","SEC","MTS","GEN1","GEN2","GEN3","GEN4","GEN5")
        if observation:
            base_mask,busy_mask=struct.unpack_from("<II",data,152)
            if base_mask & ~0xff or busy_mask & ~0x1f:
                raise ValueError("invalid LD16 observation masks")
        reservations=[]
        for i,name in enumerate(names):
            begin,end=struct.unpack_from("<QQ",data,24+16*i)
            unit=1<<20 if i<3 else 1<<17
            if (begin or end) and (not base<=begin<end<=limit or
                    begin%unit or end%unit or end-begin>4095*unit):
                raise ValueError(f"invalid LD16 reservation {name}")
            if observation and begin and not (base_mask & (1<<i)):
                raise ValueError(f"missing LD16 base bit for {name}")
            reservations.append(dict(name=name,begin=begin,end=end))
        result=dict(version=schema,chip=chip,device_ms=device_ms,dram_mib=dram_mib,
                    slots=slots,flags=flags,reservations=reservations)
        if observation:
            busy_names=("ram_disk_active","sd_not_quiesced","emmc_not_quiesced",
                        "ums_active","usb_dma_not_quiesced")
            result.update(base_nonzero_mask=base_mask,busy_mask=busy_mask,
                base_nonzero={name:bool(base_mask & (1<<i)) for i,name in enumerate(names)},
                busy={name:bool(busy_mask & (1<<i)) for i,name in enumerate(busy_names)},
                memory_ownership_verified=False,launch_authorized=False)
        return result
    def ld16_release(self):
        """Read the previous USB session's release snapshot without changing device state."""
        st,version,size,data=self.request(words(0x226,3))
        if (st,version,size)!=(0,3,36) or not data or len(data)!=36:
            raise ValueError("invalid LD16 release envelope")
        schema,chip,current,released,ms,busy0,busy1,flags0,flags1=struct.unpack("<9I",data)
        if (schema,chip)!=(3,2) or not released or current!=released+1:
            raise ValueError("invalid LD16 release identity or session sequence")
        if busy0!=busy1 or flags0!=flags1 or busy0 & ~0x1f or flags0 & ~7:
            raise ValueError("unstable or unknown LD16 release flags")
        # Owner NONE and phase IDLE require both UMS and USB DMA to be clear.
        # Full idle also requires an inactive chainloader and all storage idle.
        return dict(version=schema,chip=chip,current_session=current,released_session=released,
                    release_ms=ms,busy_before=busy0,busy_after=busy1,
                    flags_before=flags0,flags_after=flags1,
                    usb_released=(flags0 & 3)==3 and not (busy0 & 0x18),
                    handoff_observed_idle=flags0==7 and busy0==0,
                    memory_ownership_verified=False,launch_authorized=False)
    def ld16_sd_test(self,sequence,verify_inputs=False):
        """Arm one diagnostic on a supporting build. An ACK is not an observation."""
        _ld16_sd_sequence(sequence)
        version=_ld16_sd_version(verify_inputs)
        if self.request(words(0x227,version,sequence))!=(0,version,sequence,b""):
            raise ValueError("invalid LD16 SD test acknowledgement")
        return dict(accepted=True,sequence=sequence)
    def ld16_sd_status(self,verify_inputs=False):
        """Read the most recent SD diagnostic. Match sequence to the original ACK."""
        version=_ld16_sd_version(verify_inputs)
        size=128 if verify_inputs else 48
        st,v,n,data=self.request(words(0x228,version) if verify_inputs else words(0x228))
        if (st,v,n)!=(0,version,size) or not data or len(data)!=size:
            raise ValueError("invalid LD16 SD status envelope")
        schema,sequence,released,result,start,end,busy0,busy1,flags0,flags1,sd0,sd1=struct.unpack_from("<12I",data)
        _ld16_sd_sequence(sequence)
        results=(1,2) if verify_inputs else (1,2,3)
        if schema!=version or not 1<=released<=0xfffffffe or result not in results:
            raise ValueError("invalid LD16 SD status identity or result")
        if (busy0|busy1)&~0x1f or (flags0|flags1)&~7 or (sd0|sd1)&~0x1ff:
            raise ValueError("unknown LD16 SD status flags")
        if result==1 and (busy0,busy1,flags0,flags1,sd0,sd1)!=(2,0,7,7,0x1c1,0x100):
            raise ValueError("inconsistent LD16 SD retirement")
        status=dict(version=schema,sequence=sequence,released_session=released,result=result,
                    start_ms=start,end_ms=end,busy_before=busy0,busy_after=busy1,
                    flags_before=flags0,flags_after=flags1,sd_before=sd0,sd_after=sd1,
                    sd_retired=result==1,memory_ownership_verified=False,launch_authorized=False)
        if verify_inputs:
            for i,(name,length,digest) in enumerate(LD16_SD_INPUTS):
                status[name]=_ld16_sd_input(data,48+40*i,result,length,digest)
            status["inputs_verified"]=all(status[name]["code"]==1 for name,_,_ in LD16_SD_INPUTS)
        return status
    def ld16_sd_ready(self):
        """Observe the live SD test gates without reserving an attempt."""
        st,version,size,data=self.request(words(0x228,4))
        if (st,version,size)!=(0,4,32) or not data or len(data)!=32:
            raise ValueError("invalid LD16 SD readiness envelope")
        schema,sequence,session,flags,card,busy,controller,unused=struct.unpack("<8I",data)
        if schema!=4 or sequence>0xfffffffd or not 1<=session<=0xfffffffe:
            raise ValueError("invalid LD16 SD readiness identity")
        if flags & ~0xff or card & ~0x1ff or busy & ~0x1f or controller>1 or unused>1:
            raise ValueError("unknown LD16 SD readiness flags")
        ready=sequence!=0 and (flags,card,busy,controller,unused)==(0xff,0x1c1,0x12,1,1)
        return dict(version=schema,sequence=sequence,session=session,flags=flags,
                    card=card,busy=busy,controller_ready=controller,unused=unused,
                    ready=ready,launch_authorized=False)
    def ld16_ui_status(self):
        """Read the current UI gates and the last physical input sample."""
        st,version,size,data=self.request(words(0x228,5))
        if (st,version,size)!=(0,5,24) or not data or len(data)!=24:
            raise ValueError("invalid LD16 UI status envelope")
        schema,sequence,session,passed,activity,age_ms=struct.unpack("<6I",data)
        if schema!=5 or sequence>0xfffffffd or not 1<=session<=0xfffffffe:
            raise ValueError("invalid LD16 UI status identity")
        if passed & ~0xff or activity & ~0x1f:
            raise ValueError("unknown LD16 UI status flags")
        if bool(passed & 0x80)!=(age_ms>=250):
            raise ValueError("inconsistent LD16 UI input age")
        return dict(version=schema,sequence=sequence,session=session,passed=passed,
                    activity=activity,age_ms=age_ms,ui_eligible=passed==0xff,
                    launch_authorized=False)
    def ld16_sio_status(self):
        """Read the latest Switch Lite SIO button sample before and after HOME substitution."""
        st,version,size,data=self.request(words(0x228,6))
        if (st,version,size)!=(0,6,32) or not data or len(data)!=32:
            raise ValueError("invalid LD16 SIO status envelope")
        schema,sequence,session,reports,age_ms,raw,effective,flags=struct.unpack("<8I",data)
        _ld16_sd_sequence(sequence)
        if schema!=6 or not 1<=session<=0xfffffffe or not reports:
            raise ValueError("invalid LD16 SIO status identity or counter")
        if flags & ~0xf or not flags & 1 or (raw|effective) & ~0xffffff:
            raise ValueError("invalid LD16 SIO mode, flags or button mask")
        if (raw^effective) & ~0x1000 or bool(flags & 4)!=bool(effective & 0x1000):
            raise ValueError("inconsistent LD16 SIO HOME substitution")
        return dict(version=schema,sequence=sequence,session=session,reports=reports,
                    age_ms=age_ms,raw=raw,effective=effective,flags=flags,launch_authorized=False)
    def ld16_window(self):
        """Read the guarded observations around SD retirement. No memory grant is implied."""
        st,version,size,data=self.request(words(0x228,3))
        if (st,version,size)!=(0,3,80) or not data or len(data)!=80:
            raise ValueError("invalid LD16 window envelope")
        fields=struct.unpack("<20I",data)
        schema,sequence,released,dram=fields[:4]
        _ld16_sd_sequence(sequence)
        if schema!=3 or not 1<=released<=0xfffffffe or dram not in (4096,8192):
            raise ValueError("invalid LD16 window identity or DRAM size")
        def sample(values,expected_busy):
            busy,flags,heap,pages,local,pending,guard,overlap=values
            if (busy!=expected_busy or flags!=7 or not 1<=heap<=0x10000000 or
                    pages>12288 or local>1 or pending>1 or guard!=1 or overlap>0xff):
                raise ValueError("invalid LD16 window observation")
            return dict(busy=busy,flags=flags,heap_span_bytes=heap,smmu_pages=pages,
                        smmu_local_enabled=local,se_write_pending=pending,ram_guard_held=guard,
                        high_overlap_mask=overlap)
        before=sample(fields[4:12],2)
        after=sample(fields[12:20],0)
        if before["high_overlap_mask"]!=after["high_overlap_mask"]:
            raise ValueError("inconsistent LD16 window overlap masks")
        return dict(version=schema,sequence=sequence,released_session=released,dram_mib=dram,
                    before=before,after=after,memory_ownership_verified=False,
                    launch_authorized=False,all_dma_verified=False)
    def ld16_hold(self):
        """Read the historical 64-sample software driver hold.

        Conflict masks and flags are bitwise ORs across samples. The SMMU
        page count is the maximum observed. This software check cannot
        establish exclusive memory ownership or quiescence of all DMA.
        """
        st,version,size,data=self.request(words(0x228,7))
        if (st,version,size)!=(0,7,48) or not data or len(data)!=48:
            raise ValueError("invalid LD16 hold envelope")
        (schema,sequence,released,samples,start,end,flags,busy,
         overlap,pending,local,pages)=struct.unpack("<12I",data)
        _ld16_sd_sequence(sequence)
        if schema!=7 or not 1<=released<=0xfffffffe:
            raise ValueError("invalid LD16 hold identity")
        elapsed=(end-start)&0xffffffff
        if samples!=64 or not 63000<=elapsed<=500000:
            raise ValueError("invalid LD16 hold sample count or elapsed time")
        if flags!=7 or busy or overlap>0xff or pending>1 or local>1 or pages>12288:
            raise ValueError("invalid LD16 hold observation")
        return dict(version=schema,sequence=sequence,released_session=released,samples=samples,
                    start_us=start,end_us=end,elapsed_us=elapsed,flags=flags,busy=busy,
                    high_overlap_mask=overlap,se_write_pending=pending,smmu_local_enabled=local,
                    smmu_pages=pages,driver_hold_verified=True,all_dma_verified=False,
                    memory_ownership_verified=False,launch_authorized=False)
    def ld16_boundary(self,sequence,*,handoff=False):
        """Observe both sides of the receipt reads without reopening SD.
        These v2 endpoints are samples, never an exclusion guarantee.
        """
        _ld16_sd_sequence(sequence)
        before=self.ld16_reservations(observation=True)
        if before["busy_mask"]!=16:
            raise ValueError("expected only USB active before remount")
        release=self.ld16_release()
        sd=self.ld16_sd_status(verify_inputs=True)
        hold=self.ld16_hold()
        retained=self.ld16_retained()
        extra={}
        if handoff:
            fence=self.ld16_fence()
            entry=self.ld16_handoff()
            shared=("sequence","released_session","samples","elapsed_us",
                    "clocks_all","reset_any","cpu_rails_any","cpu_rails_all")
            if (fence["sequence"]!=sequence or
                    fence["released_session"]!=release["released_session"] or
                    any(fence[k]!=entry[k] for k in shared)):
                raise ValueError("LD16 handoff does not match the fenced session")
            extra=dict(fence=fence,handoff=entry)
        after=self.ld16_reservations(observation=True)
        if (any(row["sequence"]!=sequence or row["released_session"]!=release["released_session"]
                for row in (sd,hold,retained)) or not release["usb_released"] or
                (release["flags_before"],release["busy_before"])!=(7,2) or
                not sd["sd_retired"] or not sd["inputs_verified"] or
                not hold["driver_hold_verified"] or not retained["retained_verified"] or
                not retained["buffers_released"] or
                any(hold[k]!=retained[k] for k in ("samples","elapsed_us")) or
                any(sd[name][k]!=retained[name+"_"+k]
                    for name,_,_ in LD16_SD_INPUTS for k in ("size","sha256"))):
            raise ValueError("LD16 boundary receipt mismatch")
        times=(release["release_ms"],sd["start_ms"],sd["end_ms"],
               before["device_ms"],after["device_ms"])
        if (dict(before,device_ms=after["device_ms"])!=after or
                any(((b-a)&0xffffffff)>=0x80000000 for a,b in zip(times,times[1:]))):
            raise ValueError("LD16 device timestamps or observations changed")
        return dict(sequence=sequence,release=release,sd=sd,hold=hold,retained=retained,
                    before=before,after=after,memory_ownership_verified=False,
                    all_dma_verified=False,launch_authorized=False,**extra)
    def ld16_retained(self):
        """Read the historical rehash of both #1523 inputs held in the Nyx heap.

        The device publishes this receipt after releasing both buffers.
        It cannot establish a guest memory lease or quiescence of all DMA.
        """
        st,version,size,data=self.request(words(0x228,8))
        if (st,version,size)!=(0,8,92) or not data or len(data)!=92:
            raise ValueError("invalid LD16 retained input envelope")
        (schema,sequence,released,samples,elapsed,kernel_size,initramfs_size,
         kernel,initramfs)=struct.unpack("<7I32s32s",data)
        _ld16_sd_sequence(sequence)
        if schema!=8 or not 1<=released<=0xfffffffe:
            raise ValueError("invalid LD16 retained input identity")
        if samples!=64 or not 63000<=elapsed<=500000:
            raise ValueError("invalid LD16 retained sample count or elapsed time")
        if (("kernel",kernel_size,kernel),("initramfs",initramfs_size,initramfs))!=LD16_SD_INPUTS:
            raise ValueError("invalid LD16 retained input size or SHA-256")
        return dict(version=schema,sequence=sequence,released_session=released,samples=samples,
                    elapsed_us=elapsed,kernel_size=kernel_size,initramfs_size=initramfs_size,
                    kernel_sha256=kernel.hex(),initramfs_sha256=initramfs.hex(),
                    retained_verified=True,buffers_released=True,memory_ownership_verified=False,
                    all_dma_verified=False,launch_authorized=False)
    def ld16_fence(self):
        """Read observations after the input rehash while new SE work was excluded.

        ANY and ALL are the union and intersection across eight samples.
        Clock and reset bits 0..6 cover display1, display2, host1x, VIC,
        AHBDMA, APBDMA and CPUG. Rail bits 0..2 cover CRAIL, C0NC and CE0.
        This request does not change power state or establish CPU stop,
        complete DMA quiescence or memory ownership.
        """
        st,version,size,data=self.request(words(0x228,9))
        if (st,version,size)!=(0,9,48) or not data or len(data)!=48:
            raise ValueError("invalid LD16 fence envelope")
        (schema,sequence,released,samples,elapsed,clocks_any,clocks_all,reset_any,
         reset_all,rails_any,rails_all,idle)=struct.unpack("<12I",data)
        _ld16_sd_sequence(sequence)
        if schema!=9 or not 1<=released<=0xfffffffe:
            raise ValueError("invalid LD16 fence identity")
        if samples!=8 or idle!=samples or not 7000<=elapsed<=500000:
            raise ValueError("invalid LD16 fence samples or elapsed time")
        for union,common,mask in ((clocks_any,clocks_all,0x7f),(reset_any,reset_all,0x7f),
                                  (rails_any,rails_all,0x07)):
            if union & ~mask or common & ~union:
                raise ValueError("invalid LD16 fence observation masks")
        return dict(version=schema,sequence=sequence,released_session=released,samples=samples,
                    elapsed_us=elapsed,clocks_any=clocks_any,clocks_all=clocks_all,
                    reset_any=reset_any,reset_all=reset_all,cpu_rails_any=rails_any,
                    cpu_rails_all=rails_all,se_idle_samples=idle,se_fence_verified=True,
                    memory_ownership_verified=False,cpu_stop_verified=False,
                    all_dma_verified=False,launch_authorized=False)
    def ld16_origin(self):
        """Read Nyx entry, post-resource and live masks without reading guest files.

        The three snapshots use the same bit order as ld16_fence and cannot
        establish CPU stop, complete DMA quiescence or memory ownership.
        """
        st,version,size,data=self.request(words(0x228,10))
        if (st,version,size)!=(0,10,48) or not data or len(data)!=48:
            raise ValueError("invalid LD16 origin envelope")
        fields=struct.unpack("<12I",data)
        schema,sequence,session=fields[:3]
        _ld16_sd_sequence(sequence)
        if schema!=10 or session!=1:
            raise ValueError("invalid LD16 origin identity")
        def sample(offset):
            clocks,resets,rails=fields[offset:offset+3]
            if clocks>0x7f or resets>0x7f or rails>7:
                raise ValueError("invalid LD16 origin observation masks")
            return dict(clocks=clocks,resets=resets,rails=rails)
        return dict(version=schema,sequence=sequence,session=session,
                    entry=sample(3),resources=sample(6),live=sample(9),
                    cpu_stop_verified=False,launch_authorized=False,
                    memory_ownership_verified=False,all_dma_verified=False)
    def ld16_handoff(self):
        """Read the first held trial's rail history and post-SD VIC samples.

        Each VIC bit represents one guarded sample. An unreadable sample
        cannot establish idle. CPU stop and DMA ownership remain unverified.
        """
        st,version,size,data=self.request(words(0x228,11))
        if (st,version,size)!=(0,11,60) or not data or len(data)!=60:
            raise ValueError("invalid LD16 handoff envelope")
        (schema,sequence,released,vector,entry,resources,clocks,reset,rails_any,rails_all,
         samples,elapsed,readable,idle,guard)=struct.unpack("<15I",data)
        _ld16_sd_sequence(sequence)
        if schema!=11 or released!=1:
            raise ValueError("invalid LD16 handoff identity")
        if samples!=8 or not 7000<=elapsed<=500000:
            raise ValueError("invalid LD16 handoff samples or elapsed time")
        if ((clocks|reset) & ~0x7f or (vector|entry|resources|rails_any) & ~7 or
                rails_all & ~rails_any):
            raise ValueError("invalid LD16 handoff clock, reset or rail masks")
        if guard!=0xff or readable & ~guard or idle & ~readable:
            raise ValueError("invalid LD16 handoff VIC sample masks")
        if readable==0xff and (not clocks & 8 or reset & 8):
            raise ValueError("inconsistent LD16 handoff VIC clock or reset")
        return dict(version=schema,sequence=sequence,released_session=released,
                    vector_rails=vector,entry_rails=entry,resources_rails=resources,
                    clocks_all=clocks,reset_any=reset,cpu_rails_any=rails_any,cpu_rails_all=rails_all,
                    samples=samples,elapsed_us=elapsed,vic_readable_mask=readable,
                    vic_idle_mask=idle,vic_guard_mask=guard,cpu_stop_verified=False,
                    launch_authorized=False,memory_ownership_verified=False,all_dma_verified=False)
    def ld16_platform(self):
        """Read the first trial's IPL, CPU and display controller observations.

        Missing IPL or CPU entry data stays distinct from a measured zero.
        Readability masks identify which post-SD samples contributed to each
        union and intersection. The observations do not authorize a launch.
        """
        st,version,size,data=self.request(words(0x228,12))
        if (st,version,size)!=(0,12,72) or not data or len(data)!=72:
            raise ValueError("invalid LD16 platform envelope")
        fields=struct.unpack("<18I",data)
        schema,sequence,released,samples,elapsed,vector,valid=fields[:7]
        ipl=fields[7:11]
        entry,cpu_mask,cpu_any,cpu_all,dc_mask,dc_any,dc_all=fields[11:]
        _ld16_sd_sequence(sequence)
        if schema!=12 or released!=1:
            raise ValueError("invalid LD16 platform identity")
        if samples!=8 or not 7000<=elapsed<=500000:
            raise ValueError("invalid LD16 platform samples or elapsed time")
        if vector>7 or valid>1 or (valid and max(ipl)>7) or (not valid and ipl!=(0xffffffff,)*4):
            raise ValueError("invalid LD16 platform rail observations")
        if entry!=0xffffffff and entry>0x7f:
            raise ValueError("invalid LD16 platform CPU entry")
        for mask,union,common,limit in ((cpu_mask,cpu_any,cpu_all,0x7f),
                                        (dc_mask,dc_any,dc_all,0x1fff)):
            if mask>0xff or union>limit or common & ~union or (not mask and union):
                raise ValueError("invalid LD16 platform observation masks")
        return dict(version=schema,sequence=sequence,released_session=released,
                    samples=samples,elapsed_us=elapsed,vector_rails=vector,
                    ipl_valid=bool(valid),ipl_rails=list(ipl) if valid else None,
                    cpu_entry=None if entry==0xffffffff else entry,
                    cpu_readable_mask=cpu_mask,cpu_any=cpu_any,cpu_all=cpu_all,
                    dc_readable_mask=dc_mask,dc_any=dc_any,dc_all=dc_all,
                    cpu_stop_verified=False,launch_authorized=False,
                    memory_ownership_verified=False,all_dma_verified=False)
    def ld16_vector(self):
        """Read vector, entry and live observations before the SD trial.

        Only the live sample determines the power conflict flag. A clear
        flag cannot establish CPU stop, memory ownership or DMA quiescence.
        """
        st,version,size,data=self.request(words(0x228,13))
        if (st,version,size)!=(0,13,52) or not data or len(data)!=52:
            raise ValueError("invalid LD16 vector envelope")
        (schema,sequence,session,vector_rails,vector_resets,vector_slow,entry_cpu,
         entry_slow,live_clocks,live_rails,live_cpu,live_slow,conflict)=struct.unpack("<13I",data)
        _ld16_sd_sequence(sequence)
        if schema!=13 or session!=1:
            raise ValueError("invalid LD16 vector identity")
        if ((vector_rails|live_rails)>7 or vector_resets>31 or
                (entry_cpu|live_clocks|live_cpu)>127 or (vector_slow|entry_slow|live_slow)>1):
            raise ValueError("invalid LD16 vector observations")
        live_conflict=bool(live_rails or (live_clocks & 64) or (live_cpu & ~32)!=31)
        if conflict!=int(live_conflict):
            raise ValueError("inconsistent LD16 live power conflict")
        return dict(version=schema,sequence=sequence,session=session,vector_rails=vector_rails,
                    vector_resets=vector_resets,vector_slow=vector_slow,entry_cpu=entry_cpu,
                    entry_slow=entry_slow,live_clocks=live_clocks,live_rails=live_rails,
                    live_cpu=live_cpu,live_slow=live_slow,live_power_conflict=live_conflict,
                    cpu_stop_verified=False,launch_authorized=False,
                    memory_ownership_verified=False,all_dma_verified=False)
    def ld16_banks(self):
        """Read the historical cooperative Nyx range lock observation.

        Only participating Nyx users honor the lock. Even a full stability
        mask cannot establish CPU stop, DMA quiescence or memory ownership.
        """
        st,version,size,data=self.request(words(0x228,14))
        if (st,version,size)!=(0,14,48) or not data or len(data)!=48:
            raise ValueError("invalid LD16 banks envelope")
        (schema,sequence,session,samples,elapsed,first,blocks,count,
         held,refused,stable,released)=struct.unpack("<12I",data)
        _ld16_sd_sequence(sequence)
        if schema!=14 or session!=1:
            raise ValueError("invalid LD16 banks identity")
        if samples!=8 or not 7000<=elapsed<=500000:
            raise ValueError("invalid LD16 banks samples or elapsed time")
        if (first,blocks,count)!=(2048,768,1):
            raise ValueError("unexpected LD16 bank range")
        if held!=0xff or refused!=0xff or stable>0xff or released!=1:
            raise ValueError("invalid LD16 cooperative lock observation")
        return dict(version=schema,sequence=sequence,released_session=session,
                    samples=samples,elapsed_us=elapsed,first_2m_block=first,blocks=blocks,
                    bank_count=count,held_mask=held,duplicate_refused_mask=refused,
                    stable_mask=stable,released=bool(released),cpu_stop_verified=False,
                    launch_authorized=False,memory_ownership_verified=False,all_dma_verified=False)
    def pcie_evidence(self):
        st,version,size,data=self.request(words(0x20a))
        if version!=1 or size!=32 or len(data)!=32:
            raise ValueError("invalid PCIe evidence envelope")
        chip,flags,board,clamp,base,misc,aux,decoded=struct.unpack("<8I",data)
        if (chip,board) not in ((1,1),(2,2),(2,3),(2,4)) or flags>255 or decoded!=int(chip==1):
            raise ValueError("invalid PCIe evidence identity")
        if 0xffffffff in (clamp,base,misc,aux):
            raise ValueError("invalid PCIe register sample")
        return dict(chip=chip,flags=flags,board=board,clamp_raw=clamp,
                    plle_base=base,plle_misc=misc,plle_aux=aux,decoded=decoded)
    def pcie_supplies(self):
        st,version,size,data=self.request(words(0x20c))
        if (version,size,len(data))!=(1,32,32):
            raise ValueError("invalid supply envelope")
        chip,flags,board,sd3,sd3_cfg,statsd,ldo1,ldo1_cfg2=struct.unpack("<8I",data)
        if chip!=2 or board not in (2,3,4) or flags>255 or any(v>255 for v in (sd3,sd3_cfg,statsd,ldo1,ldo1_cfg2)):
            raise ValueError("invalid B01 supply evidence")
        return dict(chip=chip,flags=flags,board=board,sd3=sd3,sd3_cfg=sd3_cfg,statsd=statsd,
                    ldo1=ldo1,ldo1_cfg2=ldo1_cfg2,sd3_mode=(sd3_cfg>>4)&3,
                    ldo1_mode=(ldo1>>6)&3,sd3_pok=int(not(statsd&16)),
                    ldo1_pok=int(bool(ldo1_cfg2&8)))
    def watchdog_evidence(self):
        st,version,size,data=self.request(words(0x210,2))
        if (version,size,len(data))!=(2,8,8):
            raise ValueError("invalid watchdog evidence envelope")
        ptv,config=struct.unpack("<2I",data)
        if 0xffffffff in (ptv,config):
            raise ValueError("invalid watchdog observation")
        return dict(timer9_ptv_raw=ptv,wdt4_config_raw=config,
                    timer_enable_bit=bool(ptv&(1<<31)),
                    periodic_bit=bool(ptv&(1<<30)),
                    timer_count_programmed=ptv&0x1fffffff,
                    source=config&15,periods=(config>>4)&255,
                    pmc_reset_configured=bool(config&(1<<15)),
                    timer_ownership_verified=False,hardware_recovery_verified=False)
    def watchdog_status(self):
        st,version,size,data=self.request(words(0x210))
        if (version,size,len(data))!=(1,12,12):
            raise ValueError("invalid watchdog envelope")
        completed,overruns,max_ms=struct.unpack("<3I",data)
        if (overruns>completed or (not completed and max_ms) or
            bool(overruns)!=(max_ms>=5000)):
            raise ValueError("invalid watchdog counters")
        return dict(completed_polls=completed,overruns=overruns,max_poll_ms=max_ms,
                    threshold_ms=5000,hardware_recovery_verified=False)
    def r228_start(self):
        preflight=self.r228_status()
        if preflight["state"]!=1:
            raise ValueError("R228 start requires IDLE v2 preflight")
        result=self.request(words(0x211,R228_VERSION,R228_TIMEOUT_MS))
        if result!=(0,R228_VERSION,R228_TIMEOUT_MS,b""):
            raise ValueError("invalid R228 start receipt")
        return dict(accepted=True,version=R228_VERSION,timeout_ms=R228_TIMEOUT_MS,
                    preflight_state=preflight["state"],
                    expected_disconnect=True,linux_boot=False)
    def r228_status(self):
        st,version,size,data=self.request(words(0x212))
        if (version,size,len(data))!=(R228_VERSION,176,176):
            raise ValueError("invalid R228 status envelope")
        version2,state,run_id,verdict,error,elapsed,mailbox_words,timeout=struct.unpack_from("<8I",data)
        runtime_sha,loader_sha,snapshot_sha=data[32:64],data[64:96],data[96:128]
        reports=[]
        for offset in (128,152):
            result,phase,repair,failures,mutations,flags=struct.unpack_from("<6I",data,offset)
            if result>4 or phase>7 or repair>5 or failures>0x1fffff or flags>3:
                raise ValueError("invalid R228 checked-power report")
            reports.append(dict(result=result,phase=phase,repair_wait=repair,
                failures=failures,mutations=mutations,
                release_attempted=bool(flags&1),stop_attempted=bool(flags&2)))
        start_power,stop_power=reports
        if (version2!=R228_VERSION or state>4 or verdict>3 or error>14 or
            timeout not in (0,R228_TIMEOUT_MS) or mailbox_words not in (0,320) or
            (state==3 and (run_id!=1 or verdict not in (1,2) or error or
                           mailbox_words!=320 or timeout!=R228_TIMEOUT_MS or
                           not R228_TIMEOUT_MS<=elapsed<=R228_MAX_ELAPSED_MS)) or
            (state==4 and (run_id!=1 or verdict!=3 or not error or timeout!=R228_TIMEOUT_MS)) or
            (state==2 and (run_id!=1 or verdict or error or timeout!=R228_TIMEOUT_MS)) or
            (state in (0,1) and (run_id or verdict or error or elapsed or mailbox_words or timeout)) or
            (state in (0,1) and any(data[32:]))):
            raise ValueError("invalid R228 job state")
        if state==3 and (runtime_sha!=R228_RUNTIME_SHA or loader_sha!=R228_LOADER_SHA or not any(snapshot_sha)):
            raise ValueError("invalid R228 completed asset identity")
        if state==3 and not (start_power==dict(result=2,phase=4,repair_wait=0,
                failures=0,mutations=8,release_attempted=True,stop_attempted=False)
                and stop_power==dict(result=2,phase=6,repair_wait=1,
                failures=0,mutations=6,release_attempted=False,stop_attempted=True)):
            raise ValueError("invalid R228 completed power lifecycle")
        if state in (0,1) and any(data[128:]):
            raise ValueError("invalid R228 idle power lifecycle")
        if state==4 and error==10 and start_power["result"]==2:
            raise ValueError("invalid R228 start failure report")
        if state==4 and error==11 and (start_power["result"]!=2 or stop_power["result"]==2):
            raise ValueError("invalid R228 stop failure report")
        if state==4 and error in (10,11,13,14) and (runtime_sha!=R228_RUNTIME_SHA or loader_sha!=R228_LOADER_SHA):
            raise ValueError("invalid R228 hardware failure asset identity")
        return dict(version=version2,state=state,run_id=run_id,verdict=verdict,
                    error=error,elapsed_ms=elapsed,mailbox_words=mailbox_words,
                    timeout_ms=timeout,runtime_sha256=runtime_sha.hex(),
                    loader_sha256=loader_sha.hex(),snapshot_sha256=snapshot_sha.hex(),
                    quarantined=error in (11,13,14) or
                        any(r["result"]==4 or r["phase"]==7 for r in reports),
                    start_power=start_power,stop_power=stop_power)
    def r228_read(self,run_id,offset,count):
        if run_id!=1 or not 0<=offset<320 or not 1<=count<=120 or offset+count>320:
            raise ValueError("invalid R228 read window")
        st,reply_offset,reply_count,data=self.request(words(0x213,run_id,offset,count))
        if (reply_offset,reply_count,len(data))!=(offset,count,4*count):
            raise ValueError("invalid R228 read receipt")
        return struct.unpack("<"+"I"*count,data)
    def r228_snapshot(self):
        before=self.r228_status()
        if before["state"]!=3 or before["mailbox_words"]!=320:
            raise ValueError("R228 snapshot is not complete")
        values=[]
        for offset in range(0,320,120):
            values.extend(self.r228_read(before["run_id"],offset,min(120,320-offset)))
        raw=struct.pack("<320I",*values)
        if hashlib.sha256(raw).hexdigest()!=before["snapshot_sha256"]:
            raise ValueError("R228 snapshot SHA256 mismatch")
        after=self.r228_status()
        if after!=before:
            raise ValueError("R228 status changed during snapshot read")
        strict=verify_r228_profile7(values)
        if strict!=(before["verdict"]==1):
            raise ValueError("R228 firmware/host verdict mismatch")
        transcript_length=values[128]
        transcript=(raw[129*4:129*4+transcript_length].decode("ascii","replace")
                    if transcript_length<=507 else "")
        return dict(status=before,strict_pass=strict,linux_boot=False,
                    words=list(values),transcript=transcript)
    def linux_direct14_start(self):
        preflight=self.linux_direct14_status()
        if preflight["state"]!=1:
            raise ValueError("profile14 start requires IDLE v1 preflight")
        result=self.request(words(0x219,LINUX_DIRECT14_VERSION,
                                  LINUX_DIRECT14_TIMEOUT_MS))
        if result!=(0,LINUX_DIRECT14_VERSION,LINUX_DIRECT14_TIMEOUT_MS,b""):
            raise ValueError("invalid profile14 start receipt")
        return dict(accepted=True,version=LINUX_DIRECT14_VERSION,
                    timeout_ms=LINUX_DIRECT14_TIMEOUT_MS,poll_ms=100,
                    preflight_state=preflight["state"],expected_disconnect=True,
                    linux_boot=False,checkpoint="page-fault-elf4")
    def linux_direct14_diagnostic_start(self):
        preflight=self.linux_direct14_diagnostic_status()
        if preflight["state"]!=1:
            raise ValueError("profile14 diagnostic start requires IDLE v2 preflight")
        result=self.request(words(0x219,LINUX_DIRECT14_DIAGNOSTIC_VERSION,
                                  LINUX_DIRECT14_TIMEOUT_MS))
        expected=(0,LINUX_DIRECT14_DIAGNOSTIC_VERSION,
                  LINUX_DIRECT14_TIMEOUT_MS,b"")
        if result!=expected:
            raise ValueError("invalid profile14 diagnostic start receipt")
        return dict(accepted=True,version=LINUX_DIRECT14_DIAGNOSTIC_VERSION,
                    timeout_ms=LINUX_DIRECT14_TIMEOUT_MS,poll_ms=100,
                    preflight_state=preflight["state"],expected_disconnect=True,
                    linux_boot=False,checkpoint="page-fault-elf4-progress")
    def linux_direct14_cache_v3_start(self):
        preflight=self.linux_direct14_cache_v3_status()
        if preflight["state"]!=1:
            raise ValueError("profile14 cache v3 start requires IDLE v3 preflight")
        result=self.request(words(0x219,LINUX_DIRECT14_CACHE_V3_VERSION,
                                  LINUX_DIRECT14_TIMEOUT_MS))
        expected=(0,LINUX_DIRECT14_CACHE_V3_VERSION,
                  LINUX_DIRECT14_TIMEOUT_MS,b"")
        if result!=expected:
            raise ValueError("invalid profile14 cache v3 start receipt")
        return dict(accepted=True,version=LINUX_DIRECT14_CACHE_V3_VERSION,
                    timeout_ms=LINUX_DIRECT14_TIMEOUT_MS,poll_ms=100,
                    preflight_state=preflight["state"],expected_disconnect=True,
                    linux_boot=False,checkpoint="page-fault-elf4-cache-v3")
    def _linux_direct14_status(self,expected_version,expected_runtime_sha,
                               diagnostic):
        st,version,size,data=self.request(words(0x21a))
        if (version,size,len(data))!=(expected_version,300,300):
            raise ValueError("invalid profile14 status envelope")
        header=struct.unpack_from("<16I",data)
        (version2,state,run_id,verdict,error,elapsed,mailbox_words,timeout,
         stop_observed,poll_count,quiesce,content_check,flags,r0,r1,r2)=header
        runtime_sha,kernel_sha=data[64:96],data[96:128]
        initramfs_sha,snapshot_sha=data[128:160],data[160:192]
        reports=[]
        for offset in (192,216):
            result,phase,repair,failures,mutations,power_flags=struct.unpack_from(
                "<6I",data,offset)
            if result>4 or phase>7 or repair>5 or failures>0x1fffff or power_flags>3:
                raise ValueError("invalid profile14 checked-power report")
            reports.append(dict(result=result,phase=phase,repair_wait=repair,
                failures=failures,mutations=mutations,
                release_attempted=bool(power_flags&1),
                stop_attempted=bool(power_flags&2)))
        start_power,stop_power=reports
        line_values=struct.unpack_from("<15I",data,240)
        line_names=("requested_address","initial_config","initial_events",
            "armed_config","armed_events","observed_address","final_config",
            "final_events","final_address","post_clear_events","request",
            "flags","clear_count","result","failure")
        line=dict(zip(line_names,line_values))
        if diagnostic:
            thermal_flags,thermal_packed,thermal_counts=r0,r1,r2
            start_temp=thermal_packed&0xff
            maximum_temp=(thermal_packed>>8)&0xff
            last_temp=(thermal_packed>>16)&0xff
            armed_fan_duty=(thermal_packed>>24)&0xff
            sample_count=thermal_counts&0xffff
            sample_failures=thermal_counts>>16
            if (thermal_flags&~7 or sample_failures>1 or
                armed_fan_duty not in (0,235) or
                bool(thermal_flags&1)!=(armed_fan_duty==235) or
                bool(thermal_flags&2)!=bool(sample_count) or
                (not sample_count and (start_temp or maximum_temp or last_temp)) or
                (sample_count and maximum_temp<max(start_temp,last_temp)) or
                (error in (25,26,27) and not thermal_flags&4)):
                raise ValueError("invalid profile14 thermal telemetry")
        elif r0 or r1 or r2:
            raise ValueError("invalid profile14 reserved status")
        if (version2!=expected_version or state>4 or verdict>3 or
            error>(27 if diagnostic else 24) or
            timeout not in (0,LINUX_DIRECT14_TIMEOUT_MS) or
            mailbox_words not in (0,137) or stop_observed>1 or poll_count>6001 or
            quiesce>5 or content_check>7 or flags&~0xff or
            line["result"]>5 or line["failure"]>17 or line["flags"]&~0x7ff or
            line["clear_count"]>2 or bool(stop_observed)!=bool(flags&0x80)):
            raise ValueError("invalid profile14 job state")
        if state in (0,1):
            if (run_id or verdict or error or elapsed or mailbox_words or timeout or
                stop_observed or poll_count or quiesce or content_check or flags or
                any(data[64:])):
                raise ValueError("invalid profile14 idle state")
        elif state==2:
            if run_id!=1 or verdict or error or timeout!=LINUX_DIRECT14_TIMEOUT_MS:
                raise ValueError("invalid profile14 running state")
        elif state==3:
            if (run_id!=1 or verdict not in (1,2) or error or
                not 0<elapsed<=LINUX_DIRECT14_MAX_ELAPSED_MS or
                mailbox_words!=137 or timeout!=LINUX_DIRECT14_TIMEOUT_MS or
                not stop_observed or not 1<=poll_count<=6001 or quiesce or
                ((content_check==0)!=(verdict==1)) or flags!=0xfe or
                runtime_sha!=expected_runtime_sha or
                kernel_sha!=LINUX_DIRECT14_KERNEL_SHA or
                initramfs_sha!=LINUX_DIRECT14_INITRAMFS_SHA or
                not any(snapshot_sha)):
                raise ValueError("invalid profile14 completed state")
            expected_start=dict(result=2,phase=4,repair_wait=0,failures=0,
                mutations=8,release_attempted=True,stop_attempted=False)
            expected_stop=dict(result=2,phase=6,repair_wait=1,failures=0,
                mutations=6,release_attempted=False,stop_attempted=True)
            if start_power!=expected_start or stop_power!=expected_stop:
                raise ValueError("invalid profile14 completed power lifecycle")
            if (line["requested_address"]!=0xb0201220 or
                line["observed_address"]!=0xb0201220 or
                line["final_address"]!=0xb0201220 or line["request"]!=10 or
                line["flags"]!=0x7ff or line["clear_count"]!=2 or
                line["result"] or line["failure"]):
                raise ValueError("invalid profile14 completed STOP receipt")
        else:
            if (run_id!=1 or verdict!=3 or not error or
                timeout!=LINUX_DIRECT14_TIMEOUT_MS or
                elapsed>LINUX_DIRECT14_MAX_ELAPSED_MS):
                raise ValueError("invalid profile14 failed state")
            if mailbox_words==137 and (not any(snapshot_sha) or
                flags&0x0c!=0x0c or flags&1):
                raise ValueError("invalid profile14 diagnostic snapshot lifecycle")
            if error==21 and (mailbox_words!=137 or stop_observed):
                raise ValueError("invalid profile14 timeout lifecycle")
        if poll_count and (line["requested_address"]!=0xb0201220 or
                           line["request"]!=10):
            raise ValueError("invalid profile14 STOP poll identity")
        result=dict(version=version2,state=state,run_id=run_id,
            verdict=verdict,error=error,elapsed_ms=elapsed,
            mailbox_words=mailbox_words,timeout_ms=timeout,
            stop_observed=bool(stop_observed),poll_count=poll_count,
            quiesce_result=quiesce,content_check=content_check,flags=flags,
            runtime_sha256=runtime_sha.hex(),kernel_sha256=kernel_sha.hex(),
            initramfs_sha256=initramfs_sha.hex(),
            snapshot_sha256=snapshot_sha.hex(),quarantined=bool(flags&1),
            start_power=start_power,stop_power=stop_power,
            stop_invalidate=line)
        if diagnostic:
            result["thermal"]=dict(flags=thermal_flags,start_c=start_temp,
                maximum_c=maximum_temp,last_c=last_temp,
                armed_fan_duty=armed_fan_duty,
                sample_count=sample_count,sample_failures=sample_failures)
        return result
    def linux_direct14_status(self):
        return self._linux_direct14_status(LINUX_DIRECT14_VERSION,
            LINUX_DIRECT14_RUNTIME_SHA,False)
    def linux_direct14_diagnostic_status(self):
        return self._linux_direct14_status(LINUX_DIRECT14_DIAGNOSTIC_VERSION,
            LD14_DIAGNOSTIC_RUNTIME_SHA,True)
    def linux_direct14_cache_v3_status(self):
        return self._linux_direct14_status(LINUX_DIRECT14_CACHE_V3_VERSION,
            LD14_CACHE_V3_RUNTIME_SHA,True)
    def linux_direct14_read(self,run_id,offset,count):
        if (run_id!=1 or not 0<=offset<137 or not 1<=count<=120 or
            offset+count>137):
            raise ValueError("invalid profile14 read window")
        st,reply_offset,reply_count,data=self.request(
            words(0x21b,run_id,offset,count))
        if (reply_offset,reply_count,len(data))!=(offset,count,4*count):
            raise ValueError("invalid profile14 read receipt")
        return struct.unpack("<"+"I"*count,data)
    def _linux_direct14_snapshot(self,status_reader,diagnostic,
                                 progress_phase_max=None,checkpoint=None):
        before=status_reader()
        if before["state"] not in (3,4) or before["mailbox_words"]!=137:
            raise ValueError("profile14 snapshot is not safely available")
        values=list(self.linux_direct14_read(before["run_id"],0,120))
        values.extend(self.linux_direct14_read(before["run_id"],120,17))
        raw=struct.pack("<137I",*values)
        if hashlib.sha256(raw).hexdigest()!=before["snapshot_sha256"]:
            raise ValueError("profile14 snapshot SHA256 mismatch")
        after=status_reader()
        if after!=before:
            raise ValueError("profile14 status changed during snapshot read")
        strict=verify_linux_direct14(values)
        if before["state"]==3 and strict!=(before["verdict"]==1):
            raise ValueError("profile14 firmware/host verdict mismatch")
        if diagnostic:
            progress=decode_linux_direct14_progress(
                values,progress_phase_max or
                LINUX_DIRECT14_DIAGNOSTIC_PROGRESS_PHASE_MAX)
        else:
            progress=None
        return dict(status=before,strict_content_pass=strict,
                    lifecycle_pass=before["state"]==3 and before["verdict"]==1,
                    linux_boot=False,checkpoint=(checkpoint or
                        ("page-fault-elf4-progress" if diagnostic else
                         "page-fault-elf4")),
                    progress_valid=progress is not None,
                    progress=progress,words=values)
    def linux_direct14_snapshot(self):
        result=self._linux_direct14_snapshot(self.linux_direct14_status,False)
        result.pop("progress")
        result.pop("progress_valid")
        return result
    def linux_direct14_diagnostic_snapshot(self):
        return self._linux_direct14_snapshot(
            self.linux_direct14_diagnostic_status,True,
            LINUX_DIRECT14_DIAGNOSTIC_PROGRESS_PHASE_MAX,
            "page-fault-elf4-progress")
    def linux_direct14_cache_v3_snapshot(self):
        return self._linux_direct14_snapshot(
            self.linux_direct14_cache_v3_status,True,
            LINUX_DIRECT14_CACHE_V3_PROGRESS_PHASE_MAX,
            "page-fault-elf4-cache-v3")
    def ab_status(self):
        st,version,size,data=self.request(words(0x20f))
        if (version,size,len(data))!=(1,96,96):
            raise ValueError("invalid A/B envelope")
        seq,good,trial,tries,running,mask,match,index=struct.unpack_from("<8I",data)
        hashes=[data[32:64],data[64:96]]
        if (not seq or good>1 or trial>2 or running>2 or index>1 or mask>3 or
            match&~mask or (trial==2 and tries!=0) or
            (trial!=2 and (trial==good or tries>2)) or
            any(bool(mask&(1<<i))!=any(hashes[i]) for i in range(2))):
            raise ValueError("invalid A/B state")
        return dict(sequence=seq,confirmed_slot="AB"[good],
                    trial_slot=None if trial==2 else "AB"[trial],attempts_remaining=tries,
                    running_slot=None if running==2 else "AB"[running],record_index=index,
                    slots={ "AB"[i]:dict(sha256=hashes[i].hex() if mask&(1<<i) else None,
                         matches_journal=bool(match&(1<<i))) for i in range(2)})
    @staticmethod
    def _ld14_asset(name,assets=LD14_ASSETS):
        try:return assets[name]
        except KeyError:raise ValueError("unknown profile14 asset") from None
    def _profile14_asset_status(self,name,assets,by_id):
        asset_id,expected_size,expected_sha=self._ld14_asset(name,assets)
        st,version,size,data=self.request(words(0x214,asset_id))
        if (version,size,len(data))!=(LD14_ASSET_VERSION,96,96):
            raise ValueError("invalid profile14 asset status envelope")
        fields=struct.unpack_from("<8I",data)
        wire_version,reply_id,canonical,session,active,received,wire_size,flags=fields
        expected_wire,actual=data[32:64],data[64:96]
        if (wire_version!=LD14_ASSET_VERSION or reply_id!=asset_id or
            canonical>4 or session>2 or active>3 or wire_size!=expected_size or
            expected_wire!=expected_sha or flags&~3 or received>0x01088200 or
            (session==0 and (active or received)) or
            (session==1 and (active not in by_id or
                received>by_id[active][1])) or
            (canonical==2 and actual!=expected_sha) or
            (canonical==1 and any(actual)) or
            (flags&2 and (not flags&1 or canonical!=2 or session or active or
                received))):
            raise ValueError("invalid profile14 asset status")
        return dict(name=name,asset_id=asset_id,size=wire_size,
            expected_sha256=expected_sha.hex(),observed_sha256=actual.hex(),
            canonical_state=canonical,session_state=session,
            active_asset_id=active,received=received,
            trial_gate_open=bool(flags&1),all_assets_ready=bool(flags&2))
    def profile14_asset_status(self,name):
        return self._profile14_asset_status(name,LD14_ASSETS,
            LD14_ASSET_BY_ID)
    def profile14_diagnostic_asset_status(self,name):
        return self._profile14_asset_status(name,LD14_DIAGNOSTIC_ASSETS,
            LD14_DIAGNOSTIC_ASSET_BY_ID)
    def profile14_cache_v3_asset_status(self,name):
        return self._profile14_asset_status(name,LD14_CACHE_V3_ASSETS,
            LD14_CACHE_V3_ASSET_BY_ID)
    def _profile14_mutation(self,body):
        try:return self.request(body)
        except CommandRejected as exc:
            if exc.detail_a==LD14_ASSET_RESULT_UNCERTAIN:
                self.failed=True
            raise
        except BaseException:
            # A lost receipt is ambiguous.  Never reuse this generation or
            # automatically replay a chunk/rename operation.
            self.failed=True
            raise
    def _profile14_receipt(self,result,allowed,message):
        if result not in allowed:
            # An authenticated success with an incoherent receipt leaves the
            # target state unknowable to this client.  Reconnect explicitly;
            # never continue mutating in the same generation.
            self.failed=True
            raise ValueError(message)
        return result
    def _profile14_stage_asset(self,name,path,assets,status_reader):
        asset_id,expected_size,expected_sha=self._ld14_asset(name,assets)
        path=Path(path)
        if path.stat().st_size!=expected_size:
            raise ValueError("profile14 asset size mismatch")
        digest=hashlib.sha256()
        with path.open("rb") as source:
            for chunk in iter(lambda:source.read(1024*1024),b""):
                digest.update(chunk)
        if digest.digest()!=expected_sha:
            raise ValueError("profile14 asset SHA256 mismatch")
        before=status_reader(name)
        if before["canonical_state"]==2:
            return dict(status=before,uploaded=False,idempotent=True)
        result=self._profile14_receipt(
            self._profile14_mutation(words(0x215,asset_id)),
            ((0,1,expected_size,b""),(0,2,expected_size,b"")),
            "invalid profile14 asset begin receipt")
        if result[1]==2:
            after=status_reader(name)
            if after["canonical_state"]!=2:
                raise ValueError("profile14 idempotent begin without READY")
            return dict(status=after,uploaded=False,idempotent=True)
        offset=0
        with path.open("rb") as source:
            while offset<expected_size:
                chunk=source.read(min(LD14_ASSET_CHUNK,expected_size-offset))
                if not chunk:raise ValueError("profile14 asset shortened during upload")
                receipt=self._profile14_mutation(words(0x216,offset)+chunk)
                offset+=len(chunk)
                self._profile14_receipt(receipt,
                    ((0,offset,expected_size,b""),),
                    "invalid profile14 asset data receipt")
                if (offset-len(chunk))//(1024*1024)!=offset//(1024*1024):
                    print(f"{name}: {offset}/{expected_size}",flush=True)
            if source.read(1):raise ValueError("profile14 asset grew during upload")
        self._profile14_receipt(
            self._profile14_mutation(words(0x217,asset_id)),
            ((0,2,expected_size,b""),),
            "invalid profile14 asset finish receipt")
        after=status_reader(name)
        if after["canonical_state"]!=2 or after["observed_sha256"]!=expected_sha.hex():
            raise ValueError("profile14 asset not READY after finish")
        return dict(status=after,uploaded=True,idempotent=False)
    def profile14_stage_asset(self,name,path):
        return self._profile14_stage_asset(name,path,LD14_ASSETS,
            self.profile14_asset_status)
    def profile14_stage_diagnostic_asset(self,name,path):
        return self._profile14_stage_asset(name,path,LD14_DIAGNOSTIC_ASSETS,
            self.profile14_diagnostic_asset_status)
    def profile14_stage_cache_v3_asset(self,name,path):
        return self._profile14_stage_asset(name,path,LD14_CACHE_V3_ASSETS,
            self.profile14_cache_v3_asset_status)
    def profile14_asset_abort(self):
        result=self._profile14_mutation(words(0x218))
        if result[0] or result[1] or result[3] or result[2]>3:
            self.failed=True
            raise ValueError("invalid profile14 asset abort receipt")
        return dict(aborted_asset_id=result[2])
    def pcie_fps(self):
        st,version,size,data=self.request(words(0x20e))
        if (version,size,len(data))!=(1,32,32):
            raise ValueError("invalid FPS envelope")
        chip,flags,board,sd3,ldo1,cfg0,cfg1,cfg2=struct.unpack("<8I",data)
        if chip!=2 or board not in (2,3,4) or flags>255 or any(v>255 for v in (sd3,ldo1,cfg0,cfg1,cfg2)):
            raise ValueError("invalid B01 FPS evidence")
        return dict(chip=chip,flags=flags,board=board,sd3=sd3,ldo1=ldo1,
                    cfg0=cfg0,cfg1=cfg1,cfg2=cfg2)
    def uphy_clock(self):
        st,version,size,data=self.request(words(0x20d))
        if (version,size,len(data))!=(1,16,16):
            raise ValueError("invalid UPHY clock envelope")
        chip,flags,board,raw=struct.unpack("<4I",data)
        if chip!=2 or board not in (2,3,4) or flags>255 or raw==0xffffffff:
            raise ValueError("invalid B01 UPHY clock sample")
        return dict(chip=chip,flags=flags,board=board,raw=raw,
                    gate_enabled=bool(raw&256),divider_raw=raw&255,
                    physical_frequency_hz=None)
    def pcie_readiness(self):
        from pcie_readiness import report
        rev,route,samples,can_power=self.info()
        resource=self.pcie_evidence()
        supply=None
        supply_status={"state":"not_applicable"}
        if resource["chip"]==2:
            try:
                supply=self.pcie_supplies()
                supply_status={"state":"received"}
            except CommandRejected as exc:
                # ML_DENIED=2; ML_BAD_REQUEST=3 (also legacy dispatch).
                # Neither establishes the cause or a physical supply value.
                if (exc.opcode,exc.detail_a,exc.detail_b,exc.data)!=(0x20c,0,0,b"") or exc.status not in (2,3):
                    raise
                supply_status={"state":"rejected","status":exc.status,
                               "protocol_status":"denied" if exc.status==2 else "bad_request"}
        return dict(info=dict(revision=rev,route=route,pointer_samples=samples,
                              power_allowed=can_power),
                    resource=resource,supply_status=supply_status,
                    supply=supply,readiness=report(resource,supply))

    def pcie_readiness_full(self, include_fps=False):
        from pcie_readiness import full_report
        result=self.pcie_readiness()
        clock=None
        status={"state":"not_applicable"}
        if result["resource"]["chip"]==2:
            try:
                clock=self.uphy_clock()
                status={"state":"received"}
            except CommandRejected as exc:
                if (exc.opcode,exc.detail_a,exc.detail_b,exc.data)!=(0x20d,0,0,b"") or exc.status not in (2,3):
                    raise
                status={"state":"rejected","status":exc.status}
        fps=None
        fps_status={"state":"not_applicable" if result["resource"]["chip"]!=2 else "not_requested"}
        if include_fps and result["resource"]["chip"]==2:
            try:
                fps=self.pcie_fps()
                fps_status={"state":"received"}
            except CommandRejected as exc:
                if (exc.opcode,exc.detail_a,exc.detail_b,exc.data)!=(0x20e,0,0,b"") or exc.status not in (2,3):
                    raise
                fps_status={"state":"rejected","status":exc.status}
        if self.pcie_evidence()!=result["resource"]:
            raise ValueError("resource evidence changed during full sample")
        result["clock"]=clock
        result["clock_status"]=status
        if include_fps:
            result["fps"]=fps
            result["fps_status"]=fps_status
        result["readiness"]=full_report(result["resource"],result["supply"],clock,fps)
        return result
    def stage(self,image):
        if not 0xa0<=len(image)<=2*1024*1024 or image[0x98:0x9c]!=b"GCTC":
            raise ValueError("invalid Nyx image")
        digest=hashlib.sha256(image).digest()
        if self.request(words(0x202,len(image)))!=(0,472,len(image),b""):
            raise ValueError("unexpected begin receipt")
        for off in range(0,len(image),472):
            chunk=image[off:off+472]
            if self.request(words(0x203,off)+chunk)!=(0,off+len(chunk),len(image),b""):
                raise ValueError("unexpected data receipt")
            if off//65536!=(off+len(chunk))//65536:print(f"{off+len(chunk)}/{len(image)}",flush=True)
        if self.request(words(0x204)+digest)!=(0,len(image),0,b""):
            raise ValueError("unexpected finish receipt")
        return digest.hex()
    def update_preflight(self,digest):
        if len(digest)!=32:raise ValueError("SHA256 must be 32 bytes")
        st,code,slot,data=self.request(words(0x20b)+digest)
        if code or slot>=100 or data:
            raise ValueError("invalid update preflight response")
        return slot
    def _ab_preflight_state(self,digest):
        if len(digest)!=32:raise ValueError("SHA256 must be 32 bytes")
        before=self.ab_status()
        good=before["confirmed_slot"]
        target="B" if good=="A" else "A"
        if before["running_slot"]!=good or before["trial_slot"] is not None:
            raise ValueError("A/B not in confirmed running state")
        if not before["slots"][good]["matches_journal"]:
            raise ValueError("confirmed slot integrity not established")
        if before["slots"][target]["sha256"]!=digest.hex():
            raise ValueError("inactive slot digest mismatch")
        slot=self.update_preflight(digest)
        if slot!="AB".index(target):
            raise ValueError("unexpected A/B target")
        if self.ab_status()!=before:
            raise ValueError("A/B state changed during preflight")
        return before,target
    def ab_preflight(self,digest):
        before,target=self._ab_preflight_state(digest)
        return dict(confirmed_slot=before["confirmed_slot"],target_slot=target,
                    sequence=before["sequence"],sha256=digest.hex(),activated=False)
    def activate(self,digest):
        before,target=self._ab_preflight_state(digest)
        target_index="AB".index(target)
        try:result=self.request(words(0x205)+digest)
        except BaseException:
            self.failed=True
            raise
        if result!=(0,0,target_index,b""):
            self.failed=True
            raise ValueError("unexpected activation receipt; reconnect and inspect A/B state")
        try:after=self.ab_status()
        except BaseException:
            self.failed=True
            raise
        good=before["confirmed_slot"]
        expected=(before["sequence"]+1,good,target,2,good,
                  1-before["record_index"])
        observed=(after["sequence"],after["confirmed_slot"],
                  after["trial_slot"],after["attempts_remaining"],
                  after["running_slot"],after["record_index"])
        if (observed!=expected or
            after["slots"][target]["sha256"]!=digest.hex() or
            not after["slots"][target]["matches_journal"] or
            after["slots"][good]!=before["slots"][good]):
            self.failed=True
            raise ValueError("activation state not proven; reconnect and inspect A/B state")
        return dict(after,activated=True,previous_sequence=before["sequence"])
    def power(self,action):
        if action not in (4,5,6):raise ValueError("invalid power action")
        try:result=self.request(words(0x201,action))
        except BaseException:
            self.failed=True
            raise
        if result!=(0,action,0,b""):
            self.failed=True
            raise ValueError("unexpected power receipt")
        return dict(action=action,expected_disconnect=True)
    def gamepad(self,buttons,axes=(2048,2048,2048,2048),triggers=(0,0)):
        if not 0<=buttons<=0x00ff3fff or buttons & ~0x00ff3fff or len(axes)!=4 or len(triggers)!=2 or any(not 0<=v<=4095 for v in axes) or any(not 0<=v<=255 for v in triggers):
            raise ValueError("invalid gamepad state")
        if self.request(words(0x209,buttons,*axes,*triggers))!=(0,0,0,b""):
            raise ValueError("unexpected gamepad receipt")
    def click(self,x,y):
        if not 0<=x<1280 or not 0<=y<720:raise ValueError("outside screen")
        self.request(words(0x206,x,y))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vid",type=lambda s:int(s,0),required=True)
    p.add_argument("--pid",type=lambda s:int(s,0),required=True)
    p.add_argument("--key",type=Path,required=True)
    s=p.add_subparsers(dest="cmd",required=True)
    s.add_parser("probe")
    s.add_parser("info")
    s.add_parser("telemetry-snapshot",help="read a complete telemetry sample as JSON")
    ld16=s.add_parser("ld16-reservations",help="read T210B01 DRAM reservation ranges as JSON")
    ld16.add_argument("--observation",action="store_true",
                      help="require v2 base and busy masks, without ownership or launch authorization")
    s.add_parser("ld16-release",help="read the previous USB session's release snapshot as JSON")
    ld16sd=s.add_parser("ld16-sd-test",help="arm one SD retirement test on a diagnostic build")
    ld16sd.add_argument("sequence",type=lambda s:_ld16_sd_sequence(int(s,0)),help="1..4294967293")
    ld16status=s.add_parser("ld16-sd-status",help="read the latest SD test result as JSON for comparison with the ACK sequence")
    for parser in (ld16sd,ld16status):
        parser.add_argument("--verify-inputs",action="store_true",
                            help="require the v2 diagnostic for the fixed kernel and initramfs")
    s.add_parser("ld16-sd-ready",help="read the SD test gates as JSON without reserving an attempt")
    s.add_parser("ld16-ui-status",help="read the UI gates and last Joy-Con activity as JSON")
    s.add_parser("ld16-sio-status",help="read the latest Switch Lite SIO button sample as JSON")
    s.add_parser("ld16-window",help="read the historical guarded memory observations as JSON")
    s.add_parser("ld16-hold",help="read the historical 64-sample software driver hold as JSON")
    s.add_parser("ld16-retained",help="read the retained kernel and initramfs rehash receipt as JSON")
    s.add_parser("ld16-fence",help="read the post-rehash SE fence and clock, reset and rail masks as JSON")
    s.add_parser("ld16-origin",help="read Nyx entry, post-resource and live hardware masks as JSON")
    s.add_parser("ld16-handoff",help="read the first trial's rail history and post-SD VIC samples as JSON")
    s.add_parser("ld16-platform",help="read the first trial's IPL, CPU and display controller observations as JSON")
    s.add_parser("ld16-vector",help="read pre-SD vector, entry and live power observations as JSON")
    s.add_parser("ld16-banks",help="read the cooperative Nyx range lock observation as JSON")
    boundary=s.add_parser("ld16-boundary",help="read v2 observations around the receipts before SD remount")
    boundary.add_argument("sequence",type=lambda s:_ld16_sd_sequence(int(s,0)))
    boundary.add_argument("--handoff",action="store_true",
                          help="require matching v9 and v11 evidence inside the USB-only interval")
    s.add_parser("pcie-evidence")
    s.add_parser("pcie-supplies")
    s.add_parser("pcie-readiness")
    s.add_parser("pcie-readiness-full")
    s.add_parser("pcie-readiness-fps")
    s.add_parser("uphy-clock")
    s.add_parser("pcie-fps")
    s.add_parser("ab-status")
    s.add_parser("watchdog-status")
    s.add_parser("watchdog-evidence")
    s.add_parser("r228-start")
    s.add_parser("r228-status")
    s.add_parser("r228-snapshot")
    assets=s.add_parser("profile14-assets-status")
    assets.add_argument("asset",nargs="?",choices=("all",*LD14_ASSETS),default="all")
    asset_stage=s.add_parser("profile14-stage-asset")
    asset_stage.add_argument("asset",choices=tuple(LD14_ASSETS))
    asset_stage.add_argument("file",type=Path)
    s.add_parser("profile14-assets-abort")
    diagnostic_assets=s.add_parser("profile14-diagnostic-assets-status")
    diagnostic_assets.add_argument("asset",nargs="?",
        choices=("all",*LD14_DIAGNOSTIC_ASSETS),default="all")
    diagnostic_stage=s.add_parser("profile14-stage-diagnostic-asset")
    diagnostic_stage.add_argument("asset",choices=tuple(LD14_DIAGNOSTIC_ASSETS))
    diagnostic_stage.add_argument("file",type=Path)
    s.add_parser("profile14-diagnostic-assets-abort")
    cache_v3_assets=s.add_parser("profile14-cache-v3-assets-status")
    cache_v3_assets.add_argument("asset",nargs="?",
        choices=("all",*LD14_CACHE_V3_ASSETS),default="all")
    cache_v3_stage=s.add_parser("profile14-stage-cache-v3-asset")
    cache_v3_stage.add_argument("asset",choices=tuple(LD14_CACHE_V3_ASSETS))
    cache_v3_stage.add_argument("file",type=Path)
    s.add_parser("profile14-cache-v3-assets-abort")
    s.add_parser("linux-direct14-start")
    s.add_parser("linux-direct14-status")
    s.add_parser("linux-direct14-snapshot")
    s.add_parser("linux-direct14-diagnostic-start")
    s.add_parser("linux-direct14-diagnostic-status")
    s.add_parser("linux-direct14-diagnostic-snapshot")
    s.add_parser("linux-direct14-cache-v3-start")
    s.add_parser("linux-direct14-cache-v3-status")
    s.add_parser("linux-direct14-cache-v3-snapshot")
    s.add_parser("abort")
    s.add_parser("reload")
    s.add_parser("reboot")
    s.add_parser("poweroff")
    stage=s.add_parser("stage");stage.add_argument("image",type=Path)
    activate=s.add_parser("activate");activate.add_argument("sha256")
    preflight=s.add_parser("update-preflight");preflight.add_argument("sha256")
    ab_preflight=s.add_parser("ab-preflight");ab_preflight.add_argument("sha256")
    click=s.add_parser("click");click.add_argument("x",type=int);click.add_argument("y",type=int)
    pad=s.add_parser("gamepad")
    pad.add_argument("buttons",type=lambda s:int(s,0))
    pad.add_argument("--axes",nargs=4,type=int,default=(2048,2048,2048,2048))
    pad.add_argument("--triggers",nargs=2,type=int,default=(0,0))
    pad.add_argument("--hold-ms",type=int,default=100)
    a=p.parse_args()
    if a.cmd=="gamepad" and not 0<=a.hold_ms<=10000:p.error("hold-ms must be 0..10000")
    key=a.key.read_bytes()
    if len(key)!=32:raise ValueError("expected 32-byte key")
    import usb.core,usb.util
    try:
        import libusb_package
        backend=libusb_package.get_libusb1_backend()
    except ImportError:backend=None
    devices=list(usb.core.find(find_all=True,idVendor=a.vid,idProduct=a.pid,backend=backend))
    if len(devices)!=1:raise RuntimeError("expected exactly one device")
    dev=devices[0];intf=select_interface(dev.get_active_configuration())
    usb.util.claim_interface(dev,intf.bInterfaceNumber)
    gen=secrets.randbelow(0xffffffff)+1
    def exchange(raw,seq):
        if dev.write(1,raw,timeout=5000)!=SLOT:raise IOError("short write")
        return reply(bytes(dev.read(0x81,SLOT,timeout=15000)),gen,seq)
    expected_disconnect=False;c=None
    try:
        c=Client(exchange,key,gen);c.open()
        if a.cmd=="probe":c.request(words(0x207));print("Authenticated management PASS")
        elif a.cmd=="info":
            rev,route,samples,can_power=c.info()
            print(f"Revision={rev} Route={route} PointerSamples={samples} PowerAllowed={can_power}")
        elif a.cmd=="telemetry-snapshot":
            import json
            print(json.dumps(c.telemetry_snapshot(),sort_keys=True))
        elif a.cmd=="ld16-reservations":
            import json
            print(json.dumps(c.ld16_reservations(observation=a.observation),sort_keys=True))
        elif a.cmd=="ld16-release":
            import json
            print(json.dumps(c.ld16_release(),sort_keys=True))
        elif a.cmd=="ld16-sd-test":
            import json
            print(json.dumps(c.ld16_sd_test(a.sequence,verify_inputs=a.verify_inputs),sort_keys=True))
        elif a.cmd=="ld16-sd-status":
            import json
            print(json.dumps(c.ld16_sd_status(verify_inputs=a.verify_inputs),sort_keys=True))
        elif a.cmd=="ld16-sd-ready":
            import json
            print(json.dumps(c.ld16_sd_ready(),sort_keys=True))
        elif a.cmd=="ld16-ui-status":
            import json
            print(json.dumps(c.ld16_ui_status(),sort_keys=True))
        elif a.cmd=="ld16-sio-status":
            import json
            print(json.dumps(c.ld16_sio_status(),sort_keys=True))
        elif a.cmd=="ld16-window":
            import json
            print(json.dumps(c.ld16_window(),sort_keys=True))
        elif a.cmd=="ld16-hold":
            import json
            print(json.dumps(c.ld16_hold(),sort_keys=True))
        elif a.cmd=="ld16-boundary":
            import json
            print(json.dumps(c.ld16_boundary(a.sequence,handoff=a.handoff),sort_keys=True))
        elif a.cmd=="ld16-retained":
            import json
            print(json.dumps(c.ld16_retained(),sort_keys=True))
        elif a.cmd=="ld16-fence":
            import json
            print(json.dumps(c.ld16_fence(),sort_keys=True))
        elif a.cmd=="ld16-origin":
            import json
            print(json.dumps(c.ld16_origin(),sort_keys=True))
        elif a.cmd=="ld16-handoff":
            import json
            print(json.dumps(c.ld16_handoff(),sort_keys=True))
        elif a.cmd=="ld16-platform":
            import json
            print(json.dumps(c.ld16_platform(),sort_keys=True))
        elif a.cmd=="ld16-vector":
            import json
            print(json.dumps(c.ld16_vector(),sort_keys=True))
        elif a.cmd=="ld16-banks":
            import json
            print(json.dumps(c.ld16_banks(),sort_keys=True))
        elif a.cmd=="pcie-evidence":
            import json
            print(json.dumps(c.pcie_evidence(),sort_keys=True))
        elif a.cmd=="pcie-supplies":
            import json
            print(json.dumps(c.pcie_supplies(),sort_keys=True))
        elif a.cmd=="watchdog-evidence":
            import json
            print(json.dumps(c.watchdog_evidence(),sort_keys=True))
        elif a.cmd=="watchdog-status":
            import json
            print(json.dumps(c.watchdog_status(),sort_keys=True))
        elif a.cmd=="ab-status":
            import json
            print(json.dumps(c.ab_status(),sort_keys=True))
        elif a.cmd=="r228-start":
            import json
            result=c.r228_start();expected_disconnect=True
            print(json.dumps(result,sort_keys=True))
        elif a.cmd=="r228-status":
            import json
            print(json.dumps(c.r228_status(),sort_keys=True))
        elif a.cmd=="r228-snapshot":
            import json
            print(json.dumps(c.r228_snapshot(),sort_keys=True))
        elif a.cmd=="profile14-assets-status":
            import json
            names=tuple(LD14_ASSETS) if a.asset=="all" else (a.asset,)
            result={name:c.profile14_asset_status(name) for name in names}
            print(json.dumps(result,sort_keys=True))
        elif a.cmd=="profile14-stage-asset":
            import json
            print(json.dumps(c.profile14_stage_asset(a.asset,a.file),sort_keys=True))
        elif a.cmd=="profile14-assets-abort":
            import json
            print(json.dumps(c.profile14_asset_abort(),sort_keys=True))
        elif a.cmd=="profile14-diagnostic-assets-status":
            import json
            names=(tuple(LD14_DIAGNOSTIC_ASSETS) if a.asset=="all" else
                   (a.asset,))
            result={name:c.profile14_diagnostic_asset_status(name)
                    for name in names}
            print(json.dumps(result,sort_keys=True))
        elif a.cmd=="profile14-stage-diagnostic-asset":
            import json
            print(json.dumps(c.profile14_stage_diagnostic_asset(
                a.asset,a.file),sort_keys=True))
        elif a.cmd=="profile14-diagnostic-assets-abort":
            import json
            print(json.dumps(c.profile14_asset_abort(),sort_keys=True))
        elif a.cmd=="profile14-cache-v3-assets-status":
            import json
            names=(tuple(LD14_CACHE_V3_ASSETS) if a.asset=="all" else
                   (a.asset,))
            result={name:c.profile14_cache_v3_asset_status(name)
                    for name in names}
            print(json.dumps(result,sort_keys=True))
        elif a.cmd=="profile14-stage-cache-v3-asset":
            import json
            print(json.dumps(c.profile14_stage_cache_v3_asset(
                a.asset,a.file),sort_keys=True))
        elif a.cmd=="profile14-cache-v3-assets-abort":
            import json
            print(json.dumps(c.profile14_asset_abort(),sort_keys=True))
        elif a.cmd=="linux-direct14-start":
            import json
            result=c.linux_direct14_start();expected_disconnect=True
            print(json.dumps(result,sort_keys=True))
        elif a.cmd=="linux-direct14-status":
            import json
            print(json.dumps(c.linux_direct14_status(),sort_keys=True))
        elif a.cmd=="linux-direct14-snapshot":
            import json
            print(json.dumps(c.linux_direct14_snapshot(),sort_keys=True))
        elif a.cmd=="linux-direct14-diagnostic-start":
            import json
            result=c.linux_direct14_diagnostic_start();expected_disconnect=True
            print(json.dumps(result,sort_keys=True))
        elif a.cmd=="linux-direct14-diagnostic-status":
            import json
            print(json.dumps(c.linux_direct14_diagnostic_status(),sort_keys=True))
        elif a.cmd=="linux-direct14-diagnostic-snapshot":
            import json
            print(json.dumps(c.linux_direct14_diagnostic_snapshot(),sort_keys=True))
        elif a.cmd=="linux-direct14-cache-v3-start":
            import json
            result=c.linux_direct14_cache_v3_start();expected_disconnect=True
            print(json.dumps(result,sort_keys=True))
        elif a.cmd=="linux-direct14-cache-v3-status":
            import json
            print(json.dumps(c.linux_direct14_cache_v3_status(),sort_keys=True))
        elif a.cmd=="linux-direct14-cache-v3-snapshot":
            import json
            print(json.dumps(c.linux_direct14_cache_v3_snapshot(),sort_keys=True))
        elif a.cmd=="pcie-fps":
            import json
            from pcie_readiness import fps_report
            print(json.dumps(fps_report(c.pcie_fps()),sort_keys=True))
        elif a.cmd=="uphy-clock":
            import json
            print(json.dumps(c.uphy_clock(),sort_keys=True))
        elif a.cmd=="pcie-readiness-fps":
            import json
            print(json.dumps(c.pcie_readiness_full(include_fps=True),sort_keys=True))
        elif a.cmd=="pcie-readiness-full":
            import json
            print(json.dumps(c.pcie_readiness_full(),sort_keys=True))
        elif a.cmd=="pcie-readiness":
            import json
            print(json.dumps(c.pcie_readiness(),sort_keys=True))
        elif a.cmd=="abort":c.request(words(0x207));print("RAM upload aborted")
        elif a.cmd=="stage":print("Staged SHA256:",c.stage(a.image.read_bytes()))
        elif a.cmd=="ab-preflight":
            import json
            print(json.dumps(c.ab_preflight(bytes.fromhex(a.sha256)),sort_keys=True))
        elif a.cmd=="update-preflight":
            slot=c.update_preflight(bytes.fromhex(a.sha256))
            print(f"Read-only preflight passed; backup slot={slot:02d}; not activated")
        elif a.cmd=="activate":
            import json
            print(json.dumps(c.activate(bytes.fromhex(a.sha256)),sort_keys=True))
        elif a.cmd=="click":c.click(a.x,a.y);print("Pointer pulse accepted")
        elif a.cmd=="gamepad":
            deadline=time.monotonic()+a.hold_ms/1000
            try:
                c.gamepad(a.buttons,a.axes,a.triggers)
                while time.monotonic()<deadline:
                    time.sleep(min(0.05,max(0,deadline-time.monotonic())))
                    if time.monotonic()<deadline:c.gamepad(a.buttons,a.axes,a.triggers)
                c.gamepad(0)
                print("Gamepad state and neutral release ACK")
            except BaseException:
                # Do not retry ambiguous commands; target watchdog releases state.
                raise
        else:
            result=c.power({"reload":4,"reboot":5,"poweroff":6}[a.cmd])
            expected_disconnect=result["expected_disconnect"]
            print("Power ACK; verify fresh state after reconnect")
    finally:
        try:usb.util.release_interface(dev,intf.bInterfaceNumber)
        except BaseException:
            if not expected_disconnect and not (c and c.failed):raise
        try:usb.util.dispose_resources(dev)
        except BaseException:
            if not expected_disconnect and not (c and c.failed):raise
if __name__=="__main__":main()
