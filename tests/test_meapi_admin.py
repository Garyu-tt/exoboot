import sys,unittest,hashlib,hmac,struct,re,tempfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
import meapi_admin as ma
from meapi_admin import (Client,sign,words,verify_r228_profile7,
    R228_RUNTIME_SHA,R228_LOADER_SHA,R228_SNAPSHOT_SHA,R228_TRANSCRIPT,
    R228_VERSION,R228_TIMEOUT_MS,R228_MAX_ELAPSED_MS)
from meapi_usb import HEADER,HELLO

def r228_expected_words():
    header=(Path(__file__).resolve().parents[1]/"exoboot/remote/r228_profile7.h").read_text()
    block=header.split("r228_profile7_expected[R228_PROFILE7_MAILBOX_WORDS]",1)[1].split("};",1)[0]
    result=tuple(int(value,16) for value in re.findall(r"UINT32_C\(0x([0-9a-fA-F]{8})\)",block))
    if len(result)!=320:raise AssertionError(f"R228 fixture has {len(result)} words")
    return result

class Admin(unittest.TestCase):
    def test_ld16_reservations(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        base=0x80000000
        for mib in (4096,8192):
            end=base+(mib<<20)
            # Include adjacent, overlapping, disabled and high physical ranges.
            spans=[(base,base+(4095<<20)),(base,base+(1<<20)),(0,0),
                   (end-(1<<17),end),(base+(1<<17),base+(2<<17)),
                   (base,base+(4095<<17)),(0,0),(0,0)]
            data=words(1,2,0xffffffff,mib,8,0)+b"".join(
                struct.pack("<QQ",*span) for span in spans)
            client.request=Mock(return_value=(0,1,152,data))
            result=json.loads(json.dumps(client.ld16_reservations()))
            client.request.assert_called_once_with(words(0x226))
            names=("VPR","SEC","MTS","GEN1","GEN2","GEN3","GEN4","GEN5")
            self.assertEqual(result,dict(version=1,chip=2,device_ms=0xffffffff,
                dram_mib=mib,slots=8,flags=0,reservations=[
                    dict(name=n,begin=b,end=e) for n,(b,e) in zip(names,spans)]))

    def test_ld16_reservations_reject_invalid_reply(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        data=words(1,2,0,4096,8,0)+bytes(128)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_reservations()
            client.request.assert_called_once_with(words(0x226))
        for reply in ((1,1,152,data),(0,2,152,data),(0,1,148,data),
                      (0,1,152,data[:-1]),(0,1,152,data+b"\0")):
            reject(reply)
        for index,value in ((0,2),(1,1),(3,6144),(4,7),(5,1)):
            reject((0,1,152,data[:4*index]+words(value)+data[4*index+4:]))
        base,limit=0x80000000,0x180000000
        for i in range(8):
            unit=1<<20 if i<3 else 1<<17
            for begin,end in ((0,base),(base,0),(base,base),(base+unit,base),
                              (base-unit,base),(limit,limit+unit),(base+1,base+unit),
                              (base,base+unit-1),(base,base+4096*unit)):
                with self.subTest(slot=i,begin=begin,end=end):
                    bad=bytearray(data)
                    struct.pack_into("<QQ",bad,24+16*i,begin,end)
                    reject((0,1,152,bytes(bad)))
        client.request=Mock(side_effect=ma.CommandRejected(0x226,(2,0,0,b"")))
        with self.assertRaises(ma.CommandRejected):
            client.ld16_reservations()
        client.request.assert_called_once_with(words(0x226))

    def test_ld16_reservations_observation(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        names=("VPR","SEC","MTS","GEN1","GEN2","GEN3","GEN4","GEN5")
        busy_names=("ram_disk_active","sd_not_quiesced","emmc_not_quiesced",
                    "ums_active","usb_dma_not_quiesced")
        for i in range(8):
            # A disabled slot can retain a nonzero base register.
            base_mask=(1<<i)|(1<<((i+1)%8))
            busy_mask=1<<(i%5)
            end=0x180000000
            spans=[(0,0)]*8
            spans[i]=(end-(1<<20 if i<3 else 1<<17),end)
            data=words(2,2,123,4096,8,0)+b"".join(
                struct.pack("<QQ",*span) for span in spans)+words(base_mask,busy_mask)
            client.request=Mock(return_value=(0,2,160,data))
            result=json.loads(json.dumps(client.ld16_reservations(observation=True)))
            client.request.assert_called_once_with(words(0x226,2))
            self.assertEqual(result,dict(version=2,chip=2,device_ms=123,dram_mib=4096,
                slots=8,flags=0,reservations=[
                    dict(name=n,begin=b,end=e) for n,(b,e) in zip(names,spans)],
                base_nonzero_mask=base_mask,busy_mask=busy_mask,
                base_nonzero={n:n in (names[i],names[(i+1)%8]) for n in names},
                busy={n:n==busy_names[i%5] for n in busy_names},
                memory_ownership_verified=False,launch_authorized=False))
        for base_mask,busy_mask in ((0,0),(0xff,0x1f)):
            data=words(2,2,0,8192,8,0)+bytes(128)+words(base_mask,busy_mask)
            client.request=Mock(return_value=(0,2,160,data))
            result=client.ld16_reservations(observation=True)
            self.assertEqual(set(result["base_nonzero"].values()),{bool(base_mask)})
            self.assertEqual(set(result["busy"].values()),{bool(busy_mask)})
            self.assertIs(result["memory_ownership_verified"],False)
            self.assertIs(result["launch_authorized"],False)

    def test_ld16_reservations_observation_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        data=words(2,2,0,4096,8,0)+bytes(136)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_reservations(observation=True)
            client.request.assert_called_once_with(words(0x226,2))
        for reply in ((1,2,160,data),(0,1,160,data),(0,2,152,data),
                      (0,1,152,words(1)+data[4:152]),(0,2,160,data[:-1]),
                      (0,2,160,data+b"\0")):
            reject(reply)
        for index,value in ((0,1),(1,1),(3,2048),(4,7),(5,1),
                            (38,0x100),(38,0x80000000),(39,0x20),(39,0x80000000)):
            reject((0,2,160,data[:4*index]+words(value)+data[4*index+4:]))
        for i in range(8):
            with self.subTest(slot=i):
                bad=bytearray(data)
                struct.pack_into("<QQ",bad,24+16*i,0x80000000,0x80100000)
                struct.pack_into("<I",bad,152,0xff^(1<<i))
                reject((0,2,160,bytes(bad)))
                struct.pack_into("<I",bad,152,0xff)
                struct.pack_into("<QQ",bad,24+16*i,0x80000001,0x80100000)
                reject((0,2,160,bytes(bad)))
        client.request=Mock(side_effect=ma.CommandRejected(0x226,(2,0,0,b"")))
        with self.assertRaises(ma.CommandRejected):
            client.ld16_reservations(observation=True)
        client.request.assert_called_once_with(words(0x226,2))

    def test_ld16_release(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for busy in range(32):
            for flags in range(8):
                with self.subTest(busy=busy,flags=flags):
                    data=struct.pack("<9I",3,2,0xffffffff,0xfffffffe,0,busy,busy,flags,flags)
                    client.request=Mock(return_value=(0,3,36,data))
                    result=json.loads(json.dumps(client.ld16_release()))
                    client.request.assert_called_once_with(words(0x226,3))
                    self.assertEqual(result,dict(version=3,chip=2,current_session=0xffffffff,
                        released_session=0xfffffffe,release_ms=0,busy_before=busy,busy_after=busy,
                        flags_before=flags,flags_after=flags,
                        usb_released=flags in (3,7) and busy<8,
                        handoff_observed_idle=flags==7 and busy==0,
                        memory_ownership_verified=False,launch_authorized=False))
                    self.assertIs(result["memory_ownership_verified"],False)
                    self.assertIs(result["launch_authorized"],False)

    def test_ld16_release_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        data=words(3,2,2,1,0xffffffff,2,2,7,7)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_release()
            client.request.assert_called_once_with(words(0x226,3))
        for reply in ((1,3,36,data),(0,2,36,data),(0,3,32,data),
                      (0,3,36,b""),(0,3,36,None),(0,3,36,data[:-1]),(0,3,36,data+b"\0"),
                      (0,3,0,b""),(0,2,160,bytes(160))):
            reject(reply)
        for index,value in ((0,2),(1,1),(5,0),(6,0),(7,3),(8,3)):
            reject((0,3,36,data[:4*index]+words(value)+data[4*index+4:]))
        for current,previous in ((1,0),(0,0xffffffff),(1,0xffffffff),(1,2),(2,2),(3,1)):
            reject((0,3,36,data[:8]+words(current,previous)+data[16:]))
        for start,first_bit in ((20,5),(28,3)):
            for bit in range(first_bit,32):
                reject((0,3,36,data[:start]+words(1<<bit,1<<bit)+data[start+8:]))
        # A previous good read must never mask an unavailable snapshot.
        client.request=Mock(side_effect=[(0,3,36,data),ma.CommandRejected(0x226,(2,0,0,b""))])
        result=client.ld16_release()
        self.assertEqual(result["release_ms"],0xffffffff)
        self.assertIs(result["usb_released"],True)
        self.assertIs(result["handoff_observed_idle"],False)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_release()
        self.assertEqual(client.request.call_count,2)
        client.request.assert_called_with(words(0x226,3))

    def test_ld16_sd_test(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        client.request=Mock()
        for sequence in (-1,0,0xfffffffe,0xffffffff,1<<32,True,1.0,"1",None):
            with self.assertRaises(ValueError):
                client.ld16_sd_test(sequence)
        client.request.assert_not_called()
        for sequence in (1,0xfffffffd):
            client.request=Mock(return_value=(0,1,sequence,b""))
            self.assertEqual(client.ld16_sd_test(sequence),dict(accepted=True,sequence=sequence))
            client.request.assert_called_once_with(words(0x227,1,sequence))
        for reply in ((1,1,17,b""),(0,2,17,b""),(0,1,16,b""),(0,1,17,b"x"),(0,1,17,None)):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_sd_test(17)
            client.request.assert_called_once_with(words(0x227,1,17))
        for error in (ma.CommandRejected(0x227,(2,0,0,b"")),TimeoutError()):
            client.request=Mock(side_effect=error)
            with self.assertRaises(type(error)):
                client.ld16_sd_test(17)
            client.request.assert_called_once_with(words(0x227,1,17))

    def test_ld16_sd_status(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for code,b0,b1,f0,f1,s0,s1 in ((1,2,0,7,7,0x1c1,0x100),
                                      (2,31,31,0,0,0x1ff,0x1ff),
                                      (3,2,2,7,3,0x1c1,0x101),(3,2,0,7,7,0x1c1,0x100)):
            data=words(1,0xfffffffd,0xfffffffe,code,0xffffffff,0,b0,b1,f0,f1,s0,s1)
            client.request=Mock(return_value=(0,1,48,data))
            result=client.ld16_sd_status()
            client.request.assert_called_once_with(words(0x228))
            self.assertEqual(result,dict(version=1,sequence=0xfffffffd,released_session=0xfffffffe,
                result=code,start_ms=0xffffffff,end_ms=0,busy_before=b0,busy_after=b1,
                flags_before=f0,flags_after=f1,sd_before=s0,sd_after=s1,
                sd_retired=code==1,memory_ownership_verified=False,launch_authorized=False))
            self.assertIs(result["sd_retired"],code==1)
            self.assertIs(result["memory_ownership_verified"],False)
            self.assertIs(result["launch_authorized"],False)

    def test_ld16_sd_status_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[1,1,1,1,100,101,2,0,7,7,0x1c1,0x100]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_sd_status()
            client.request.assert_called_once_with(words(0x228))
        for reply in ((1,1,48,data),(0,2,48,data),(0,1,44,data),(0,1,48,None),
                      (0,1,48,b""),(0,1,48,data[:-1]),(0,1,48,data+b"\0")):
            reject(reply)
        for i,value in ((0,2),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,0xffffffff),
                        (3,0),(3,4),(6,0),(7,2),(8,3),(9,3),(10,0x1c3),(11,0)):
            changed=fields.copy()
            changed[i]=value
            reject((0,1,48,words(*changed)))
        for code in (2,3):
            for i,bit in enumerate((5,5,3,3,9,9),6):
                changed=fields.copy()
                changed[3]=code
                changed[i]|=1<<bit
                reject((0,1,48,words(*changed)))
        client.request=Mock(side_effect=[(0,1,48,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertIs(client.ld16_sd_status()["sd_retired"],True)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_sd_status()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_sd_inputs_ack(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        client.request=Mock(return_value=(0,2,66,b""))
        self.assertEqual(client.ld16_sd_test(66,verify_inputs=True),dict(accepted=True,sequence=66))
        client.request.assert_called_once_with(words(0x227,2,66))
        for reply in ((0,1,66,b""),(0,2,65,b""),(0,2,66,b"x"),(1,2,66,b"")):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_sd_test(66,verify_inputs=True)
            client.request.assert_called_once_with(words(0x227,2,66))
        client.request=Mock(side_effect=TimeoutError())
        with self.assertRaises(TimeoutError):
            client.ld16_sd_test(66,verify_inputs=True)
        client.request.assert_called_once_with(words(0x227,2,66))
        client.request=Mock()
        for flag in (None,0,1,"false"):
            with self.assertRaises(ValueError):
                client.ld16_sd_test(66,verify_inputs=flag)
            with self.assertRaises(ValueError):
                client.ld16_sd_status(verify_inputs=flag)
        client.request.assert_not_called()

    def test_ld16_sd_inputs_status(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        kernel=(15128968,bytes.fromhex("fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be"))
        initrd=(209,bytes.fromhex("b16de6eb52651e62bd363383c1e5f6d7bc33f9386ee83050fe31d886b6eec85d"))
        zero=bytes(32)
        other=bytes(range(32))
        def record(code,spec):
            length,digest=spec
            size,sha=((0,zero),spec,(0,zero),(length-1,zero),(length,other))[code]
            return words(code,size)+sha,dict(code=code,size=size,sha256=sha.hex())
        for k,i in [(0,0)]+[(k,i) for k in range(1,5) for i in range(1,5)]:
            with self.subTest(kernel=k,initramfs=i):
                result=1 if k else 2
                head=words(2,66,1,result,100,115,2,0 if k else 2,7,7,0x1c1,0x100 if k else 0x1c1)
                kr,expected_k=record(k,kernel)
                ir,expected_i=record(i,initrd)
                client.request=Mock(return_value=(0,2,128,head+kr+ir))
                reply=client.ld16_sd_status(verify_inputs=True)
                client.request.assert_called_once_with(words(0x228,2))
                self.assertEqual(reply["version"],2)
                self.assertEqual(reply["sequence"],66)
                self.assertEqual(reply["released_session"],1)
                self.assertEqual(reply["kernel"],expected_k)
                self.assertEqual(reply["initramfs"],expected_i)
                self.assertIs(reply["inputs_verified"],k==i==1)
                self.assertIs(reply["sd_retired"],result==1)
                self.assertIs(reply["memory_ownership_verified"],False)
                self.assertIs(reply["launch_authorized"],False)

    def test_ld16_sd_inputs_reject_false_proofs(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        header=words(2,66,1,1,100,115,2,0,7,7,0x1c1,0x100)
        records=[words(1,size)+digest for _,size,digest in ma.LD16_SD_INPUTS]
        data=header+b"".join(records)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_sd_status(verify_inputs=True)
            client.request.assert_called_once_with(words(0x228,2))
        for reply in ((1,2,128,data),(0,1,128,data),(0,2,48,data),(0,1,48,words(1)+data[4:48]),
                      (0,2,128,None),(0,2,128,data[:-1]),(0,2,128,data+b"\0")):
            reject(reply)
        for index,value in ((0,1),(1,0),(2,0),(3,0),(3,2),(3,3),(3,4),(6,0),(7,2),(8,3),(11,0)):
            offset=index*4
            reject((0,2,128,data[:offset]+words(value)+data[offset+4:]))
        reject((0,2,128,header+records[1]+records[0]))
        for index,(_,size,digest) in enumerate(ma.LD16_SD_INPUTS):
            for code,length,sha in ((0,0,bytes(32)),(1,size+1,digest),(1,size,bytes(32)),
                                    (1,size,bytes(range(32))),(2,1,bytes(32)),(2,0,digest),
                                    (3,size,bytes(32)),(3,size-1,digest),(4,size,digest),
                                    (4,size,bytes(32)),(4,size+1,bytes(range(32))),(5,0,bytes(32))):
                bad=records.copy()
                bad[index]=words(code,length)+sha
                reject((0,2,128,header+b"".join(bad)))
            refused=header[:12]+words(2)+header[16:]
            for bad in (words(0,1)+bytes(32),words(0,0)+digest,words(2,0)+bytes(32),records[index]):
                pair=[bytes(40),bytes(40)]
                pair[index]=bad
                reject((0,2,128,refused+b"".join(pair)))

    def test_ld16_sd_ready(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        def check(fields,ready):
            client.request=Mock(return_value=(0,4,32,words(*fields)))
            result=client.ld16_sd_ready()
            client.request.assert_called_once_with(words(0x228,4))
            self.assertEqual(result,dict(version=4,sequence=fields[1],session=fields[2],
                flags=fields[3],card=fields[4],busy=fields[5],controller_ready=fields[6],
                unused=fields[7],ready=ready,launch_authorized=False))
            self.assertIs(result["ready"],ready)
            self.assertIs(result["launch_authorized"],False)
        base=[4,74,1,255,449,18,1,1]
        check(base,True)
        check([4,0xfffffffd,0xfffffffe,255,449,18,1,1],True)
        check([4,0,1,0,0,0,0,0],False)
        check([4,0,1,255,449,18,1,1],False)
        for index,width in ((3,8),(4,9),(5,5),(6,1),(7,1)):
            for bit in range(width):
                fields=base.copy()
                fields[index]^=1<<bit
                check(fields,False)

    def test_ld16_sd_ready_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[4,74,1,255,449,18,1,1]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_sd_ready()
            client.request.assert_called_once_with(words(0x228,4))
        for reply in ((1,4,32,data),(0,3,32,data),(0,4,28,data),(0,3,80,bytes(80)),
                      (0,4,32,None),(0,4,32,data[:-1]),(0,4,32,data+b"\0")):
            reject(reply)
        for index,value in ((0,3),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,0xffffffff),
                            (3,256),(4,512),(5,32),(6,2),(7,2)):
            bad=fields.copy()
            bad[index]=value
            reject((0,4,32,words(*bad)))
        client.request=Mock(side_effect=[(0,4,32,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertIs(client.ld16_sd_ready()["ready"],True)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_sd_ready()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_ui_status(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        def check(seq,session,passed,activity,age):
            data=words(5,seq,session,passed,activity,age)
            client.request=Mock(return_value=(0,5,24,data))
            result=client.ld16_ui_status()
            client.request.assert_called_once_with(words(0x228,5))
            self.assertEqual(result,dict(version=5,sequence=seq,session=session,passed=passed,
                activity=activity,age_ms=age,ui_eligible=passed==255,launch_authorized=False))
            self.assertIs(result["ui_eligible"],passed==255)
            self.assertIs(result["launch_authorized"],False)
        check(0,1,0,31,0)
        check(0xfffffffd,0xfffffffe,255,0,0xffffffff)
        check(78,1,255,2,250)
        for bit in range(8):
            check(78,1,255^(1<<bit),0,249 if bit==7 else 250)
        for activity in range(32):
            check(78,1,127,activity,249)

    def test_ld16_ui_status_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[5,78,1,255,2,250]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_ui_status()
            client.request.assert_called_once_with(words(0x228,5))
        for reply in ((1,5,24,data),(0,4,24,data),(0,5,20,data),(0,4,32,bytes(32)),
                      (0,5,24,None),(0,5,24,data[:-1]),(0,5,24,data+b"\0")):
            reject(reply)
        for index,value in ((0,4),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,0xffffffff),
                            (3,0x1ff),(4,32),(3,127),(5,249)):
            bad=fields.copy()
            bad[index]=value
            reject((0,5,24,words(*bad)))
        client.request=Mock(side_effect=[(0,5,24,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertIs(client.ld16_ui_status()["ui_eligible"],True)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_ui_status()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_sio_status(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        def check(sequence,session,reports,age_ms,raw,effective,flags):
            data=words(6,sequence,session,reports,age_ms,raw,effective,flags)
            client.request=Mock(return_value=(0,6,32,data))
            result=client.ld16_sio_status()
            client.request.assert_called_once_with(words(0x228,6))
            self.assertEqual(result,dict(version=6,sequence=sequence,session=session,
                reports=reports,age_ms=age_ms,raw=raw,effective=effective,flags=flags,
                launch_authorized=False))
            self.assertIs(result["launch_authorized"],False)
        check(1,1,1,0,0,0,1)
        check(0xfffffffd,0xfffffffe,0xffffffff,0xffffffff,0xffffff,0xffffff,15)
        # A disconnected controller or mismatched cache is a valid observation.
        for flags in range(1,16,2):
            for raw in (0,0x1000,0x30c030,0xffffff):
                effective=(raw & ~0x1000) | (0x1000 if flags&4 else 0)
                check(86,1,123,7,raw,effective,flags)

    def test_ld16_sio_status_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[6,86,1,32,13,0,0,11]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_sio_status()
            client.request.assert_called_once_with(words(0x228,6))
        for reply in ((1,6,32,data),(0,4,32,data),(0,6,28,data),(0,5,24,bytes(24)),
                      (0,6,32,None),(0,6,32,data[:-1]),(0,6,32,data+b"\0")):
            reject(reply)
        for index,value in ((0,5),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),
                            (2,0xffffffff),(3,0),(6,0x1000),(7,15),(7,10),(7,17)):
            bad=fields.copy()
            bad[index]=value
            reject((0,6,32,words(*bad)))
        for bit in range(32):
            if bit==12:
                continue
            for raw,effective in ((1<<bit,0),(0,1<<bit)):
                reject((0,6,32,words(*fields[:5],raw,effective,11)))
            if bit>=24:
                reject((0,6,32,words(*fields[:5],1<<bit,1<<bit,11)))
        client.request=Mock(side_effect=[(0,6,32,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertEqual(client.ld16_sio_status()["reports"],32)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_sio_status()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_window(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for sequence,session,dram,mask in ((1,1,4096,0),(0xfffffffd,0xfffffffe,8192,255)):
            data=words(3,sequence,session,dram,2,7,1,0,0,1,1,mask,
                       0,7,0x10000000,12288,1,0,1,mask)
            client.request=Mock(return_value=(0,3,80,data))
            result=json.loads(json.dumps(client.ld16_window()))
            client.request.assert_called_once_with(words(0x228,3))
            self.assertEqual(result,dict(version=3,sequence=sequence,released_session=session,
                dram_mib=dram,memory_ownership_verified=False,launch_authorized=False,all_dma_verified=False,
                before=dict(busy=2,flags=7,heap_span_bytes=1,smmu_pages=0,smmu_local_enabled=0,
                            se_write_pending=1,ram_guard_held=1,high_overlap_mask=mask),
                after=dict(busy=0,flags=7,heap_span_bytes=0x10000000,smmu_pages=12288,smmu_local_enabled=1,
                           se_write_pending=0,ram_guard_held=1,high_overlap_mask=mask)))
            for name in ("memory_ownership_verified","launch_authorized","all_dma_verified"):
                self.assertIs(result[name],False)

    def test_ld16_window_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[3,42,17,4096,2,7,4096,1,0,0,1,5,0,7,4096,1,0,0,1,5]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_window()
            client.request.assert_called_once_with(words(0x228,3))
        for reply in ((1,3,80,data),(0,2,80,data),(0,3,76,data),(0,2,128,bytes(128)),
                      (0,3,80,None),(0,3,80,data[:-1]),(0,3,80,data+b"\0")):
            reject(reply)
        for index,value in ((0,2),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,0xffffffff),
                            (3,0),(3,6144),(4,0),(12,2)):
            bad=fields.copy()
            bad[index]=value
            reject((0,3,80,words(*bad)))
        for start in (4,12):
            for index,value in ((0,32),(1,3),(1,15),(2,0),(2,0x10000001),(3,12289),
                                (4,2),(5,2),(6,0),(6,2),(7,4)):
                bad=fields.copy()
                bad[start+index]=value
                reject((0,3,80,words(*bad)))
        bad=fields.copy()
        bad[11]=bad[19]=0x100
        reject((0,3,80,words(*bad)))
        client.request=Mock(side_effect=[(0,3,80,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertEqual(client.ld16_window()["sequence"],42)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_window()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_hold(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for seq,session,start,elapsed,mask,pending,local,pages in (
                (1,1,0,63000,0,0,0,0),
                (42,17,1042,65120,0x81,1,0,52),
                (42,17,0xfffffff0,63000,0x10,0,1,1024),
                (0xfffffffd,0xfffffffe,0xffffffff,500000,0xff,1,1,12288)):
            end=(start+elapsed)&0xffffffff
            data=words(7,seq,session,64,start,end,7,0,mask,pending,local,pages)
            client.request=Mock(return_value=(0,7,48,data))
            result=json.loads(json.dumps(client.ld16_hold()))
            client.request.assert_called_once_with(words(0x228,7))
            self.assertEqual(result,dict(version=7,sequence=seq,released_session=session,
                samples=64,start_us=start,end_us=end,elapsed_us=elapsed,flags=7,busy=0,
                high_overlap_mask=mask,se_write_pending=pending,smmu_local_enabled=local,
                smmu_pages=pages,driver_hold_verified=True,all_dma_verified=False,
                memory_ownership_verified=False,launch_authorized=False))
            self.assertIs(result["driver_hold_verified"],True)
            for name in ("memory_ownership_verified","launch_authorized","all_dma_verified"):
                self.assertIs(result[name],False)

    def test_ld16_hold_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[7,42,17,64,100,64100,7,0,0,0,0,0]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_hold()
            client.request.assert_called_once_with(words(0x228,7))
        for reply in ((1,7,48,data),(0,3,48,data),(0,7,44,data),(0,3,80,bytes(80)),
                      (0,7,48,None),(0,7,48,data[:-1]),(0,7,48,data+b"\0")):
            reject(reply)
        for index,value in ((0,6),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,0xffffffff),
                            (3,0),(3,63),(3,65),(6,6),(6,15),(7,1),(7,0x80000000),
                            (8,256),(9,2),(10,2),(11,12289)):
            bad=fields.copy()
            bad[index]=value
            reject((0,7,48,words(*bad)))
        for start in (100,0xfffffff0):
            for elapsed in (0,62999,500001,0xffffffff):
                bad=fields.copy()
                bad[4:6]=[start,(start+elapsed)&0xffffffff]
                reject((0,7,48,words(*bad)))
        client.request=Mock(side_effect=[(0,7,48,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertTrue(client.ld16_hold()["driver_hold_verified"])
        with self.assertRaises(ma.CommandRejected):
            client.ld16_hold()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_boundary(self):
        from unittest.mock import Mock, call
        client=Client.__new__(Client)
        def sample(ms,busy=16,mask=7):
            return words(2,2,ms,4096,8,0)+bytes(128)+words(mask,busy)
        blobs=[sample(130),words(3,2,2,1,0xfffffff0,2,2,7,7),
               words(2,98,1,1,0xfffffff2,105,2,0,7,7,449,256)+
               b"".join(words(1,n)+h for _,n,h in ma.LD16_SD_INPUTS),
               words(7,98,1,64,0,64000,7,0,0,0,0,0),
               words(8,98,1,64,64000,15128968,209)+b"".join(h for _,_,h in ma.LD16_SD_INPUTS),
               sample(131)]
        def run(data,seq=98,**opts):
            client.request=Mock(side_effect=[(0,d[0],len(d),d) for d in data])
            return client.ld16_boundary(seq,**opts)
        result=run(blobs)
        self.assertEqual(client.request.call_args_list,[call(words(op,v)) for op,v in
            ((0x226,2),(0x226,3),(0x228,2),(0x228,7),(0x228,8),(0x226,2))])
        self.assertEqual(result["before"]["busy_mask"],16)
        self.assertEqual(result["after"]["device_ms"],131)
        for flag in ("launch_authorized","memory_ownership_verified","all_dma_verified"):
            self.assertIs(result[flag],False)
        for i,d in ((0,sample(130,18)),(5,sample(129)),(5,sample(131,18)),
                    (5,sample(131,16,3)),(0,words(1)+blobs[0][4:-8]),
                    (4,words(8,98,2)+blobs[4][12:]),(4,words(8,98,1,64,65000)+blobs[4][20:]),
                    (3,words(7,97)+blobs[3][8:]),(1,words(3,2,2,1,0xfffffff0,0,0,7,7))):
            with self.assertRaises(ValueError):run(blobs[:i]+[d]+blobs[i+1:])
        with self.assertRaises(ValueError):run(blobs,97)
        with self.assertRaises(ValueError):run(blobs,0)
        client.request.assert_not_called()
        fence=words(9,98,1,8,7030,13,13,50,50,2,2,8)
        hand=words(11,98,1,2,2,2,13,50,2,2,8,7030,255,255,255)
        paired=blobs[:-1]+[fence,hand,blobs[-1]]
        got=run(paired,handoff=True)
        self.assertEqual(client.request.call_args_list[-3:],[
            call(words(0x228,9)),call(words(0x228,11)),call(words(0x226,2))])
        self.assertEqual(got["fence"]["sequence"],got["handoff"]["sequence"])
        self.assertEqual(got["handoff"]["vic_guard_mask"],255)
        for i,offset,value in ((5,1,99),(5,2,2),(6,1,99),(6,6,15),
                               (6,7,51),(6,8,3),(6,9,0),(6,11,7031)):
            changed=paired[:]
            d=paired[i]
            changed[i]=d[:offset*4]+words(value)+d[offset*4+4:]
            with self.assertRaises(ValueError):run(changed,handoff=True)
        # Both internally consistent, but from a different trial.
        with self.assertRaises(ValueError):
            run(blobs[:-1]+[words(9,99)+fence[8:],words(11,99)+hand[8:],blobs[-1]],handoff=True)
        with self.assertRaises(ValueError):run(paired[:-1]+[sample(131,18)],handoff=True)

    def test_ld16_retained(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        kernel="fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be"
        initramfs="b16de6eb52651e62bd363383c1e5f6d7bc33f9386ee83050fe31d886b6eec85d"
        for seq,session,elapsed in ((1,1,63000),(42,17,65120),(0xfffffffd,0xfffffffe,500000)):
            data=words(8,seq,session,64,elapsed,15128968,209)+bytes.fromhex(kernel+initramfs)
            client.request=Mock(return_value=(0,8,92,data))
            result=json.loads(json.dumps(client.ld16_retained()))
            client.request.assert_called_once_with(words(0x228,8))
            self.assertEqual(result,dict(version=8,sequence=seq,released_session=session,
                samples=64,elapsed_us=elapsed,kernel_size=15128968,initramfs_size=209,
                kernel_sha256=kernel,initramfs_sha256=initramfs,retained_verified=True,
                buffers_released=True,memory_ownership_verified=False,all_dma_verified=False,
                launch_authorized=False))
            for name in ("retained_verified","buffers_released"):
                self.assertIs(result[name],True)
            for name in ("memory_ownership_verified","launch_authorized","all_dma_verified"):
                self.assertIs(result[name],False)

    def test_ld16_retained_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        (_,ks,kernel),(_,rs,initramfs)=ma.LD16_SD_INPUTS
        fields=[8,42,17,64,64000,ks,rs]
        data=words(*fields)+kernel+initramfs
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_retained()
            client.request.assert_called_once_with(words(0x228,8))
        for reply in ((1,8,92,data),(0,7,92,data),(0,8,88,data),(0,7,48,bytes(48)),
                      (0,8,92,None),(0,8,92,data[:-1]),(0,8,92,data+b"\0")):
            reject(reply)
        for index,value in ((0,7),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,0xffffffff),
                            (3,0),(3,63),(3,65),(4,62999),(4,500001),(4,0xffffffff),
                            (5,0),(5,ks+1),(6,0),(6,rs-1)):
            bad=fields.copy()
            bad[index]=value
            reject((0,8,92,words(*bad)+kernel+initramfs))
        reject((0,8,92,words(*fields)+initramfs+kernel))
        for offset in range(28,92):
            bad=bytearray(data)
            bad[offset]^=1
            reject((0,8,92,bytes(bad)))
        client.request=Mock(side_effect=[(0,8,92,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertTrue(client.ld16_retained()["retained_verified"])
        with self.assertRaises(ma.CommandRejected):
            client.ld16_retained()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_fence(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for seq,session,elapsed,ca,cl,ra,rl,pa,pl in (
                (1,1,7000,0,0,0,0,0,0),
                (42,17,7013,0x45,0x41,0x3a,0x02,0x5,0x4),
                (0xfffffffd,0xfffffffe,500000,127,127,127,127,7,7)):
            data=words(9,seq,session,8,elapsed,ca,cl,ra,rl,pa,pl,8)
            client.request=Mock(return_value=(0,9,48,data))
            result=json.loads(json.dumps(client.ld16_fence()))
            client.request.assert_called_once_with(words(0x228,9))
            self.assertEqual(result,dict(version=9,sequence=seq,released_session=session,
                samples=8,elapsed_us=elapsed,clocks_any=ca,clocks_all=cl,reset_any=ra,
                reset_all=rl,cpu_rails_any=pa,cpu_rails_all=pl,se_idle_samples=8,
                se_fence_verified=True,memory_ownership_verified=False,cpu_stop_verified=False,
                all_dma_verified=False,launch_authorized=False))
            self.assertIs(result["se_fence_verified"],True)
            for name in ("memory_ownership_verified","cpu_stop_verified","all_dma_verified",
                         "launch_authorized"):
                self.assertIs(result[name],False)

    def test_ld16_fence_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[9,42,17,8,7510,0,0,0,0,0,0,8]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_fence()
            client.request.assert_called_once_with(words(0x228,9))
        for reply in ((1,9,48,data),(0,7,48,data),(0,9,44,data),(0,8,92,bytes(92)),
                      (0,9,48,None),(0,9,48,data[:-1]),(0,9,48,data+b"\0")):
            reject(reply)
        for index,value in ((0,7),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,0xffffffff),
                            (3,7),(3,9),(4,6999),(4,500001),(11,0),(11,7),(11,9)):
            bad=fields.copy()
            bad[index]=value
            reject((0,9,48,words(*bad)))
        for index,width in ((5,7),(7,7),(9,3)):
            for bit in range(width):
                bad=fields.copy()
                # An ALL bit missing from ANY is invalid even when ALL is numerically smaller.
                bad[index]=(1<<width)-1-(1<<bit)
                bad[index+1]=1<<bit
                reject((0,9,48,words(*bad)))
            for any_mask,all_mask in ((1<<width,0),(1<<width,1<<width)):
                bad=fields.copy()
                bad[index:index+2]=[any_mask,all_mask]
                reject((0,9,48,words(*bad)))
        client.request=Mock(side_effect=[(0,9,48,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertTrue(client.ld16_fence()["se_fence_verified"])
        with self.assertRaises(ma.CommandRejected):
            client.ld16_fence()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_origin(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for sequence in (1,0xfffffffd):
            data=words(10,sequence,1,0,0,0,0x41,0x20,5,127,127,7)
            client.request=Mock(return_value=(0,10,48,data))
            result=json.loads(json.dumps(client.ld16_origin()))
            client.request.assert_called_once_with(words(0x228,10))
            self.assertEqual(result,dict(version=10,sequence=sequence,session=1,
                entry=dict(clocks=0,resets=0,rails=0),
                resources=dict(clocks=0x41,resets=0x20,rails=5),
                live=dict(clocks=127,resets=127,rails=7),
                cpu_stop_verified=False,launch_authorized=False,
                memory_ownership_verified=False,all_dma_verified=False))
            for name in ("cpu_stop_verified","launch_authorized","memory_ownership_verified",
                         "all_dma_verified"):
                self.assertIs(result[name],False)

    def test_ld16_origin_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[10,42,1,0,0,0,0,0,0,0,0,0]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_origin()
            client.request.assert_called_once_with(words(0x228,10))
        for reply in ((1,10,48,data),(0,9,48,data),(0,10,44,data),(0,10,48,None),
                      (0,10,48,data[:-1]),(0,10,48,data+b"\0")):
            reject(reply)
        for index,value in ((0,9),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,2),(2,0xffffffff)):
            bad=fields.copy()
            bad[index]=value
            reject((0,10,48,words(*bad)))
        for start in (3,6,9):
            for offset,value in enumerate((128,128,8)):
                bad=fields.copy()
                bad[start+offset]=value
                reject((0,10,48,words(*bad)))
        client.request=Mock(side_effect=[(0,10,48,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertEqual(client.ld16_origin()["sequence"],42)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_origin()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_handoff(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for seq,elapsed,vector,entry,resources,clocks,reset,rails,common,readable,idle in (
                (1,7000,0,0,0,0,0,0,0,0,0),
                (42,7300,1,2,4,0x41,0x7f,5,4,0xa1,0x81),
                (43,7100,0,1,7,8,0,6,2,0xff,0),
                (0xfffffffd,500000,7,7,7,0x7f,0x77,7,7,0xff,0xff)):
            data=words(11,seq,1,vector,entry,resources,clocks,reset,rails,common,
                       8,elapsed,readable,idle,0xff)
            client.request=Mock(return_value=(0,11,60,data))
            result=json.loads(json.dumps(client.ld16_handoff()))
            client.request.assert_called_once_with(words(0x228,11))
            self.assertEqual(result,dict(version=11,sequence=seq,released_session=1,
                vector_rails=vector,entry_rails=entry,resources_rails=resources,
                clocks_all=clocks,reset_any=reset,cpu_rails_any=rails,cpu_rails_all=common,
                samples=8,elapsed_us=elapsed,vic_readable_mask=readable,vic_idle_mask=idle,
                vic_guard_mask=255,cpu_stop_verified=False,launch_authorized=False,
                memory_ownership_verified=False,all_dma_verified=False))
            for name in ("cpu_stop_verified","launch_authorized","memory_ownership_verified",
                         "all_dma_verified"):
                self.assertIs(result[name],False)

    def test_ld16_handoff_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[11,42,1,1,2,4,8,0,7,2,8,7010,255,0,255]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_handoff()
            client.request.assert_called_once_with(words(0x228,11))
        for reply in ((1,11,60,data),(0,10,60,data),(0,11,56,data),(0,10,48,bytes(48)),
                      (0,11,60,None),(0,11,60,data[:-1]),(0,11,60,data+b"\0")):
            reject(reply)
        for index,value in ((0,10),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,2),
                            (3,8),(4,8),(5,8),(6,0x88),(6,0x77),(7,128),(7,8),
                            (8,8),(8,5),(9,8),(10,7),(10,9),(11,6999),(11,500001),
                            (12,256),(13,256),(14,0x1ff)):
            bad=fields.copy()
            bad[index]=value
            reject((0,11,60,words(*bad)))
        for bit in range(8):
            missing=0xff^(1<<bit)
            for masks in ((missing,1<<bit,255),(missing,0,missing),(255,0,missing)):
                reject((0,11,60,words(*fields[:12],*masks)))
        client.request=Mock(side_effect=[(0,11,60,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertEqual(client.ld16_handoff()["sequence"],42)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_handoff()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_platform(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for seq,elapsed,vector,ipl,entry,cpu,dc in (
                (1,7000,0,None,None,(0,0,0),(0,0,0)),
                (42,7012,4,[0,1,2,7],None,(0x81,0x42,2),(0,0,0)),
                (43,7200,2,None,0,(0,0,0),(0x55,0x1001,1)),
                (0xfffffffd,500000,7,[7]*4,127,(255,127,127),(255,8191,8191))):
            samples=ipl if ipl is not None else [0xffffffff]*4
            data=words(12,seq,1,8,elapsed,vector,int(ipl is not None),*samples,
                       entry if entry is not None else 0xffffffff,*cpu,*dc)
            client.request=Mock(return_value=(0,12,72,data))
            result=json.loads(json.dumps(client.ld16_platform()))
            client.request.assert_called_once_with(words(0x228,12))
            self.assertEqual(result,dict(version=12,sequence=seq,released_session=1,
                samples=8,elapsed_us=elapsed,vector_rails=vector,ipl_valid=ipl is not None,
                ipl_rails=ipl,cpu_entry=entry,cpu_readable_mask=cpu[0],cpu_any=cpu[1],
                cpu_all=cpu[2],dc_readable_mask=dc[0],dc_any=dc[1],dc_all=dc[2],
                cpu_stop_verified=False,launch_authorized=False,
                memory_ownership_verified=False,all_dma_verified=False))
            self.assertIs(result["ipl_valid"],ipl is not None)
            for name in ("cpu_stop_verified","launch_authorized","memory_ownership_verified",
                         "all_dma_verified"):
                self.assertIs(result[name],False)

    def test_ld16_platform_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[12,42,1,8,7510,3,1,0,1,2,7,48,255,5,1,255,9,8]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_platform()
            client.request.assert_called_once_with(words(0x228,12))
        for reply in ((1,12,72,data),(0,11,72,data),(0,12,68,data),(0,11,60,bytes(60)),
                      (0,12,72,None),(0,12,72,data[:-1]),(0,12,72,data+b"\0")):
            reject(reply)
        for index,value in ((0,11),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,2),
                            (3,7),(3,9),(4,6999),(4,500001),(5,8),(6,0),(6,2),
                            (11,128),(11,0xfffffffe)):
            bad=fields.copy()
            bad[index]=value
            reject((0,12,72,words(*bad)))
        for index in range(7,11):
            for valid,value in ((1,8),(1,0xffffffff),(0,0),(0,0xfffffffe)):
                bad=fields.copy()
                if not valid:
                    bad[6:11]=[0]+[0xffffffff]*4
                bad[index]=value
                reject((0,12,72,words(*bad)))
        for offset,limit in ((12,128),(15,8192)):
            for triple in ((256,0,0),(0,1,0),(0,0,1),(0,1,1),
                           (255,limit,0),(255,limit,limit),(255,5,2)):
                bad=fields.copy()
                bad[offset:offset+3]=triple
                reject((0,12,72,words(*bad)))
        client.request=Mock(side_effect=[(0,12,72,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertEqual(client.ld16_platform()["sequence"],42)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_platform()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_vector(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for sequence,rails,resets,slow,entry,entry_slow,clocks,live_rails,cpu,live_slow,conflict in (
                (1,0,0,0,0,0,0,0,0,0,True),
                (42,7,9,1,66,0,63,0,31,1,False),
                (43,2,0,0,1,1,0,0,63,0,False),
                (0xfffffffd,7,31,1,127,1,127,7,127,1,True)):
            data=words(13,sequence,1,rails,resets,slow,entry,entry_slow,clocks,live_rails,
                       cpu,live_slow,int(conflict))
            client.request=Mock(return_value=(0,13,52,data))
            result=json.loads(json.dumps(client.ld16_vector()))
            client.request.assert_called_once_with(words(0x228,13))
            self.assertEqual(result,dict(version=13,sequence=sequence,session=1,
                vector_rails=rails,vector_resets=resets,vector_slow=slow,
                entry_cpu=entry,entry_slow=entry_slow,live_clocks=clocks,live_rails=live_rails,
                live_cpu=cpu,live_slow=live_slow,live_power_conflict=conflict,
                cpu_stop_verified=False,launch_authorized=False,
                memory_ownership_verified=False,all_dma_verified=False))
            self.assertIs(result["live_power_conflict"],conflict)
            for name in ("cpu_stop_verified","launch_authorized","memory_ownership_verified",
                         "all_dma_verified"):
                self.assertIs(result[name],False)

    def test_ld16_vector_conflict(self):
        client=Client.__new__(Client)
        def request(body):
            self.assertEqual(body,words(0x228,13))
            return 0,13,52,data
        client.request=request
        # Only the current observations contribute. Bit 5 alone is immaterial.
        for cpu in range(128):
            for clocks,rails in ((0,0),(63,0),(64,0),(0,1),(0,2),(0,4)):
                conflict=bool(rails or clocks>=64 or cpu not in (31,63))
                header=words(13,42,1,5,1,0,127,1,clocks,rails,cpu,0)
                data=header+words(int(conflict))
                self.assertIs(client.ld16_vector()["live_power_conflict"],conflict)
                data=header+words(int(not conflict))
                with self.assertRaises(ValueError):
                    client.ld16_vector()

    def test_ld16_vector_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[13,42,1,2,4,1,0,1,0,0,0,0,1]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_vector()
            client.request.assert_called_once_with(words(0x228,13))
        for reply in ((1,13,52,data),(0,12,52,data),(0,13,48,data),(0,13,48,data[:-4]),
                      (0,13,52,None),(0,13,52,data[:-1]),(0,13,52,data+b"\0")):
            reject(reply)
        for index,value in ((0,12),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,2),
                            (3,8),(4,32),(5,2),(6,128),(7,2),(8,128),(9,8),
                            (10,128),(11,2),(12,2)):
            bad=fields.copy()
            bad[index]=value
            reject((0,13,52,words(*bad)))
        client.request=Mock(side_effect=[(0,13,52,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertEqual(client.ld16_vector()["sequence"],42)
        with self.assertRaises(ma.CommandRejected):
            client.ld16_vector()
        self.assertEqual(client.request.call_count,2)

    def test_ld16_banks(self):
        import json
        from unittest.mock import Mock
        client=Client.__new__(Client)
        for seq,elapsed,stable in ((1,7000,0),(42,7521,0x85),(0xfffffffd,500000,255)):
            data=words(14,seq,1,8,elapsed,2048,768,1,255,255,stable,1)
            client.request=Mock(return_value=(0,14,48,data))
            result=json.loads(json.dumps(client.ld16_banks()))
            client.request.assert_called_once_with(words(0x228,14))
            self.assertEqual(result,dict(version=14,sequence=seq,released_session=1,
                samples=8,elapsed_us=elapsed,first_2m_block=2048,blocks=768,bank_count=1,
                held_mask=255,duplicate_refused_mask=255,stable_mask=stable,released=True,
                cpu_stop_verified=False,launch_authorized=False,
                memory_ownership_verified=False,all_dma_verified=False))
            self.assertIs(result["released"],True)
            for name in ("cpu_stop_verified","launch_authorized","memory_ownership_verified",
                         "all_dma_verified"):
                self.assertIs(result[name],False)

    def test_ld16_banks_strict(self):
        from unittest.mock import Mock
        client=Client.__new__(Client)
        fields=[14,42,1,8,7510,2048,768,1,255,255,255,1]
        data=words(*fields)
        def reject(reply):
            client.request=Mock(return_value=reply)
            with self.assertRaises(ValueError):
                client.ld16_banks()
            client.request.assert_called_once_with(words(0x228,14))
        for reply in ((1,14,48,data),(0,10,48,data),(0,14,44,data),(0,13,52,bytes(52)),
                      (0,14,48,None),(0,14,48,data[:-1]),(0,14,48,data+b"\0")):
            reject(reply)
        for index,value in ((0,10),(1,0),(1,0xfffffffe),(1,0xffffffff),(2,0),(2,2),
                            (3,7),(3,9),(4,6999),(4,500001),(5,2047),(5,2049),
                            (6,767),(6,769),(7,0),(7,2),(8,511),(9,511),(10,256),
                            (11,0),(11,2)):
            bad=fields.copy()
            bad[index]=value
            reject((0,14,48,words(*bad)))
        for index in (8,9):
            for bit in range(8):
                bad=fields.copy()
                bad[index]^=1<<bit
                reject((0,14,48,words(*bad)))
        client.request=Mock(side_effect=[(0,14,48,data),ma.CommandRejected(0x228,(2,0,0,b""))])
        self.assertTrue(client.ld16_banks()["released"])
        with self.assertRaises(ma.CommandRejected):
            client.ld16_banks()
        self.assertEqual(client.request.call_count,2)

    def test_telemetry_read_only_pages(self):
        calls=[]
        def request(body):
            calls.append(body)
            offset=0 if len(calls)==1 else 29
            count=min(29,len(ma.METRICS)-offset)
            data=words(4,len(ma.METRICS),offset,count,77,110)
            data+=b"".join(words(i,100,4096 if i==13 else 0,1)
                            for i in range(offset,offset+count))
            return 0,4,len(data),data
        client=Client(None,bytes(32),1)
        client.request=request
        rows=client.telemetry_snapshot()["metrics"]
        self.assertEqual(calls,[words(0x21c,4,0,0),words(0x21c,4,29,77)])
        self.assertEqual(len(rows),len(ma.METRICS))
        self.assertEqual((rows[13]["name"],rows[13]["value"],rows[13]["unit"]),
                         ("Configured DRAM",4096,"MiB"))
        self.assertEqual((rows[14]["name"],rows[14]["state"],rows[14]["raw"]),
                         ("VPR","valid",0))

    def test_tag(self):
        key=bytes(range(32));nonce=bytes(range(32,64));body=b"abcd"
        self.assertEqual(sign(key,nonce,7,9,body),body+hmac.digest(key,nonce+words(7,9)+body,"sha256"))

    def test_r228_exact_checkpoint(self):
        expected=r228_expected_words()
        raw=struct.pack("<320I",*expected)
        self.assertEqual(hashlib.sha256(raw).digest(),R228_SNAPSHOT_SHA)
        self.assertEqual(expected[128],len(R228_TRANSCRIPT))
        self.assertEqual(raw[129*4:129*4+expected[128]],R228_TRANSCRIPT)
        self.assertTrue(verify_r228_profile7(expected))
        for index in range(320):
            changed=list(expected);changed[index]^=1
            self.assertFalse(verify_r228_profile7(changed),index)
        self.assertFalse(verify_r228_profile7(expected[:-1]))
        self.assertFalse(verify_r228_profile7(tuple(expected[:-1])+(1<<32,)))
        self.assertFalse(verify_r228_profile7(tuple(expected[:-1])+(None,)))

    def test_r228_start_and_snapshot(self):
        expected=r228_expected_words()
        raw=struct.pack("<320I",*expected)
        power=words(2,4,0,0,8,1,2,6,1,0,6,2)
        status=(words(R228_VERSION,3,1,1,0,R228_TIMEOUT_MS+1,320,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+
                R228_LOADER_SHA+hashlib.sha256(raw).digest()+power)
        idle=words(R228_VERSION,1,0,0,0,0,0,0)+bytes(144)
        calls=[]
        started=False
        def exchange(packet,seq):
            nonlocal started
            opcode=struct.unpack_from("<I",packet,24)[0]
            calls.append(opcode)
            if opcode==0x211:
                self.assertEqual(struct.unpack_from("<3I",packet,24),
                                 (0x211,R228_VERSION,R228_TIMEOUT_MS))
                started=True
                return 0,R228_VERSION,R228_TIMEOUT_MS,b""
            if opcode==0x212:
                return 0,R228_VERSION,176,status if started else idle
            if opcode==0x213:
                run_id,offset,count=struct.unpack_from("<3I",packet,28)
                self.assertEqual(run_id,1)
                return 0,offset,count,raw[4*offset:4*(offset+count)]
            self.fail(f"unexpected opcode {opcode:x}")
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        start=client.r228_start()
        self.assertTrue(start["expected_disconnect"])
        self.assertEqual(start["preflight_state"],1)
        result=client.r228_snapshot()
        self.assertTrue(result["strict_pass"])
        self.assertFalse(result["linux_boot"])
        self.assertEqual(result["words"],list(expected))
        self.assertEqual(result["transcript"],R228_TRANSCRIPT.decode("ascii"))
        self.assertEqual(calls,[0x212,0x211,0x212,0x213,0x213,0x213,0x212])
        for args in ((0,0,1),(1,-1,1),(1,0,0),(1,0,121),(1,319,2)):
            with self.assertRaises(ValueError):client.r228_read(*args)

    def test_r228_start_rejects_old_firmware_before_mutation(self):
        calls=[]
        old_idle=words(1,1,0,0,0,0,0,0)+bytes(144)
        def exchange(packet,seq):
            opcode=struct.unpack_from("<I",packet,24)[0]
            calls.append(opcode)
            if opcode==0x212:return 0,1,176,old_idle
            self.fail("old firmware must not receive R228_START")
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        with self.assertRaisesRegex(ValueError,"status envelope"):
            client.r228_start()
        self.assertEqual(calls,[0x212])

    def test_r228_rejects_incoherent_evidence(self):
        expected=list(r228_expected_words());expected[17]^=1
        raw=struct.pack("<320I",*expected)
        digest=hashlib.sha256(raw).digest()
        power=words(2,4,0,0,8,1,2,6,1,0,6,2)
        status=words(R228_VERSION,3,1,1,0,R228_TIMEOUT_MS,320,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+R228_LOADER_SHA+digest+power
        def exchange(packet,seq):
            opcode=struct.unpack_from("<I",packet,24)[0]
            if opcode==0x212:return 0,R228_VERSION,176,status
            _,offset,count=struct.unpack_from("<3I",packet,28)
            return 0,offset,count,raw[4*offset:4*(offset+count)]
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        with self.assertRaisesRegex(ValueError,"verdict mismatch"):
            client.r228_snapshot()
        status=words(R228_VERSION,3,1,2,0,R228_TIMEOUT_MS,320,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+R228_LOADER_SHA+digest+power
        different=client.r228_snapshot()
        self.assertFalse(different["strict_pass"])
        self.assertEqual(different["words"],expected)
        uncertain_start=(words(R228_VERSION,4,1,3,10,20,0,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+
            R228_LOADER_SHA+bytes(32)+words(4,7,2,0x100,14,3)+bytes(24))
        client.exchange=lambda packet,seq:(0,R228_VERSION,176,uncertain_start)
        quarantined=client.r228_status()
        self.assertEqual((quarantined["state"],quarantined["error"]),(4,10))
        self.assertTrue(quarantined["quarantined"])
        self.assertEqual((quarantined["start_power"]["result"],
                          quarantined["start_power"]["phase"]),(4,7))
        with self.assertRaisesRegex(ValueError,"not complete"):
            client.r228_snapshot()
        uncertain_stop=(words(R228_VERSION,4,1,3,11,R228_TIMEOUT_MS+10,0,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+
            R228_LOADER_SHA+bytes(32)+words(2,4,0,0,8,1,4,7,1,0x4000,6,2))
        client.exchange=lambda packet,seq:(0,R228_VERSION,176,uncertain_stop)
        quarantined=client.r228_status()
        self.assertEqual((quarantined["stop_power"]["result"],
                          quarantined["stop_power"]["phase"]),(4,7))
        self.assertTrue(quarantined["quarantined"])
        cache_clean=(words(R228_VERSION,4,1,3,13,0,0,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+
            R228_LOADER_SHA+bytes(32)+bytes(48))
        client.exchange=lambda packet,seq:(0,R228_VERSION,176,cache_clean)
        self.assertTrue(client.r228_status()["quarantined"])
        cache_invalid=(words(R228_VERSION,4,1,3,14,R228_TIMEOUT_MS+10,0,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+
            R228_LOADER_SHA+bytes(32)+power)
        client.exchange=lambda packet,seq:(0,R228_VERSION,176,cache_invalid)
        self.assertTrue(client.r228_status()["quarantined"])
        bad_states=[
            words(R228_VERSION,3,1,0,0,R228_TIMEOUT_MS,320,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+R228_LOADER_SHA+digest+power,
            words(R228_VERSION,3,1,1,1,R228_TIMEOUT_MS,320,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+R228_LOADER_SHA+digest+power,
            words(R228_VERSION,4,1,3,0,0,0,R228_TIMEOUT_MS)+bytes(144),
            words(R228_VERSION,1,1,0,0,0,0,0)+bytes(144),
            words(R228_VERSION,3,1,1,0,R228_MAX_ELAPSED_MS+1,320,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+R228_LOADER_SHA+digest+power,
            words(R228_VERSION,3,1,1,0,R228_TIMEOUT_MS,320,R228_TIMEOUT_MS)+R228_RUNTIME_SHA+R228_LOADER_SHA+digest+words(2,4,0,0,7,1,2,6,1,0,6,2),
        ]
        for payload in bad_states:
            client.exchange=lambda packet,seq,payload=payload:(0,R228_VERSION,176,payload)
            with self.assertRaises(ValueError):client.r228_status()
    def test_profile14_fixed_asset_stream(self):
        content=bytes((i*17+3)&255 for i in range(1000))
        spec=(3,len(content),hashlib.sha256(content).digest())
        old=ma.LD14_ASSETS.get("test")
        old_by_id=ma.LD14_ASSET_BY_ID.get(3)
        ma.LD14_ASSETS["test"]=spec
        ma.LD14_ASSET_BY_ID[3]=("test",len(content),spec[2])
        canonical=1;received=0;data=bytearray();calls=[]
        def status_payload():
            actual=spec[2] if canonical==2 else bytes(32)
            return words(1,3,canonical,0,0,0,len(content),3 if canonical==2 else 1)+spec[2]+actual
        def exchange(raw,seq):
            nonlocal canonical,received
            op=struct.unpack_from("<I",raw,24)[0];calls.append(op)
            if op==0x214:return 0,1,96,status_payload()
            if op==0x215:return 0,1,len(content),b""
            if op==0x216:
                offset=struct.unpack_from("<I",raw,28)[0]
                body_len=HEADER.unpack_from(raw)[4]-32
                chunk=raw[32:24+body_len]
                self.assertEqual(offset,received);self.assertLessEqual(len(chunk),472)
                data.extend(chunk);received+=len(chunk)
                return 0,received,len(content),b""
            if op==0x217:
                self.assertEqual(bytes(data),content);canonical=2
                return 0,2,len(content),b""
            self.fail(f"unexpected opcode {op:x}")
        try:
            with tempfile.TemporaryDirectory() as d:
                path=Path(d)/"asset.bin";path.write_bytes(content)
                c=Client(exchange,b"k"*32,7);c.nonce=b"n"*32
                result=c.profile14_stage_asset("test",path)
            self.assertTrue(result["uploaded"])
            self.assertFalse(result["idempotent"])
            self.assertEqual(received,len(content))
            self.assertEqual(calls,[0x214,0x215,0x216,0x216,0x216,0x217,0x214])
        finally:
            if old is None:ma.LD14_ASSETS.pop("test",None)
            else:ma.LD14_ASSETS["test"]=old
            if old_by_id is None:ma.LD14_ASSET_BY_ID.pop(3,None)
            else:ma.LD14_ASSET_BY_ID[3]=old_by_id

    def test_profile14_uncertain_receipt_poisoning(self):
        c=Client(lambda raw,seq:(2,ma.LD14_ASSET_RESULT_UNCERTAIN,0,b""),
                 b"k"*32,7);c.nonce=b"n"*32
        with self.assertRaises(Exception):c.profile14_asset_abort()
        self.assertTrue(c.failed)
        with self.assertRaisesRegex(RuntimeError,"session unusable"):
            c.profile14_asset_status("runtime")

    def test_profile14_incoherent_success_poisoning(self):
        c=Client(lambda raw,seq:(0,99,0,b""),b"k"*32,7);c.nonce=b"n"*32
        with self.assertRaisesRegex(ValueError,"abort receipt"):
            c.profile14_asset_abort()
        self.assertTrue(c.failed)
        with self.assertRaisesRegex(RuntimeError,"session unusable"):
            c.profile14_asset_status("runtime")

    def test_profile14_status_rejects_incoherence(self):
        asset_id,size,digest=ma.LD14_ASSETS["runtime"]
        payload=words(1,asset_id,2,0,0,0,size,3)+digest+digest
        c=Client(lambda raw,seq:(0,1,96,payload),b"k"*32,7)
        c.nonce=b"n"*32
        self.assertTrue(c.profile14_asset_status("runtime")["all_assets_ready"])
        for bad in (
            words(1,asset_id,2,0,0,1,size,3)+digest+digest,
            words(1,asset_id,2,1,0,0,size,1)+digest+digest,
            words(1,asset_id,2,0,0,0,size,2)+digest+digest,
            words(1,asset_id,2,0,0,0,size,1)+bytes(32)+digest,
            words(1,asset_id,1,0,0,0,size,1)+digest+digest,
        ):
            payload=bad
            with self.assertRaises(ValueError):c.profile14_asset_status("runtime")
    def test_activation_diagnostics(self):
        candidate=b"c"*32;confirmed=b"b"*32
        before=words(27,1,2,0,1,3,2,0)+candidate+confirmed
        def rejected(code):
            def exchange(raw,seq):
                opcode=struct.unpack_from("<I",raw,24)[0]
                if opcode==0x20f:return 0,1,96,before
                if opcode==0x20b:return 0,0,0,b""
                self.assertEqual(opcode,0x205)
                return 2,code,0,b""
            client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
            return client
        c=rejected(7)
        with self.assertRaisesRegex(RuntimeError,"HASH_MISMATCH"):
            c.activate(candidate)
        self.assertTrue(c.failed)
        c=rejected(0)
        with self.assertRaisesRegex(RuntimeError,"rejected"):
            c.activate(candidate)
        self.assertTrue(c.failed)

    def test_activation_receipt_and_post_state(self):
        candidate=b"c"*32;confirmed=b"b"*32;activated=False;calls=[]
        before=words(27,1,2,0,1,3,2,0)+candidate+confirmed
        after=words(28,1,0,2,1,3,3,1)+candidate+confirmed
        def exchange(raw,seq):
            nonlocal activated
            opcode=struct.unpack_from("<I",raw,24)[0];calls.append(opcode)
            if opcode==0x20f:return 0,1,96,after if activated else before
            if opcode==0x20b:return 0,0,0,b""
            self.assertEqual(opcode,0x205);activated=True
            return 0,0,0,b""
        c=Client(exchange,b"k"*32,7);c.nonce=b"n"*32
        result=c.activate(candidate)
        self.assertEqual((result["activated"],result["previous_sequence"],
                          result["sequence"],result["trial_slot"],
                          result["attempts_remaining"]),(True,27,28,"A",2))
        self.assertEqual(calls,[0x20f,0x20b,0x20f,0x205,0x20f])

        # A coherent mutation receipt without the exact durable transition is
        # ambiguous; poison this generation and require a fresh status read.
        activated=False
        def stale_after(raw,seq):
            nonlocal activated
            opcode=struct.unpack_from("<I",raw,24)[0]
            if opcode==0x20f:return 0,1,96,before
            if opcode==0x20b:return 0,0,0,b""
            activated=True;return 0,0,0,b""
        c=Client(stale_after,b"k"*32,8);c.nonce=b"n"*32
        with self.assertRaisesRegex(ValueError,"state not proven"):
            c.activate(candidate)
        self.assertTrue(c.failed and activated)

    def test_power_receipt_marks_expected_disconnect(self):
        c=Client(lambda raw,seq:(0,4,0,b""),b"k"*32,7);c.nonce=b"n"*32
        self.assertEqual(c.power(4),dict(action=4,expected_disconnect=True))
        with self.assertRaisesRegex(ValueError,"invalid power action"):c.power(3)
        c=Client(lambda raw,seq:(0,99,0,b""),b"k"*32,8);c.nonce=b"n"*32
        with self.assertRaisesRegex(ValueError,"power receipt"):c.power(4)
        self.assertTrue(c.failed)
    def test_gamepad(self):
        calls=[]
        key=b"k"*32;nonce=b"n"*32
        def exchange(raw,seq):
            magic,ch,gen,s,n,crc=HEADER.unpack_from(raw)
            if magic==HELLO:return 0,512,4,b""
            payload=raw[24:24+n]
            if seq==1:return 0,1,480,nonce
            body=payload[:-32]
            self.assertEqual(payload,sign(key,nonce,gen,seq,body))
            calls.append(struct.unpack("<8I",body))
            return 0,0,0,b""
        c=Client(exchange,key,7);c.open()
        c.gamepad(8,(0,4095,2048,1234),(0,255))
        c.gamepad(0)
        self.assertEqual(calls,[(0x209,8,0,4095,2048,1234,0,255),(0x209,0,2048,2048,2048,2048,0,0)])
        for args in [(1<<14,),(-1,),(0,(0,4096,0,0)),(0,(0,0,0,0),(256,0))]:
            with self.assertRaises(ValueError):c.gamepad(*args)
        self.assertEqual(len(calls),2)
    def test_pcie_evidence(self):
        key=b"k"*32;nonce=b"n"*32
        response=(0,1,32,words(1,63,1,0,1<<31,1<<11,1<<24,1))
        def exchange(raw,seq):
            self.assertEqual(raw[24:60],sign(key,nonce,7,seq,words(0x20a)))
            return response
        c=Client(exchange,key,7);c.nonce=nonce
        self.assertEqual(c.pcie_evidence()["flags"],63)
        for board in (2,3,4):
            response=(0,1,32,words(2,7,board,0,0,0,0,0))
            self.assertEqual(c.pcie_evidence()["board"],board)
        for response in ((0,2,32,words(*range(8))),
                         (0,1,31,words(*range(8))),
                         (0,1,32,b"x"),
                         (0,1,32,words(2,7,1,0,0,0,0,0)),
                         (0,1,32,words(1,256,1,0,0,0,0,1)),
                         (0,1,32,words(1,7,1,0xffffffff,0,0,0,1)),
                         (0,1,32,words(2,7,2,0,0,0,0,1))):
            with self.assertRaises(ValueError):c.pcie_evidence()
    def test_pcie_supplies(self):
        response=(0,1,32,words(2,185,3,96,48,0,202,8))
        def exchange(raw,seq):
            self.assertEqual(raw[24:60],sign(b"k"*32,b"n"*32,7,seq,words(0x20c)))
            return response
        c=Client(exchange,b"k"*32,7);c.nonce=b"n"*32
        got=c.pcie_supplies()
        self.assertEqual((got["sd3_mode"],got["ldo1_mode"],got["sd3_pok"],got["ldo1_pok"]),(3,3,1,1))
        for response in ((0,2,32,words(*range(8))), (0,1,32,b"x"),
                         (0,1,32,words(1,185,1,0,0,0,0,0)),
                         (0,1,32,words(2,185,3,256,0,0,0,0))):
            with self.assertRaises(ValueError):c.pcie_supplies()
    def test_pcie_readiness_live_shape(self):
        calls=[]
        response=(3,0,0,b"")
        def exchange(raw,seq):
            op=struct.unpack_from("<I",raw,24)[0]
            calls.append(op)
            if op==0x208:return 0,48,4,words(0,1)
            if op==0x20a:return 0,1,32,words(2,185,3,19969,234913026,25088,100671600,0)
            if op==0x20c:return response
            self.fail("unexpected command")
        c=Client(exchange,b"k"*32,7);c.nonce=b"n"*32
        got=c.pcie_readiness()
        self.assertEqual(calls,[0x208,0x20a,0x20c])
        self.assertEqual(got["supply_status"],{"state":"rejected","status":3,"protocol_status":"bad_request"})
        self.assertEqual(got["readiness"]["link_state"],"not_observed")
        self.assertEqual(got["readiness"]["authorization"],"none")
        response=(0,1,32,words(2,185,3,96,48,0,200,8))
        self.assertEqual(c.pcie_readiness()["supply_status"]["state"],"received")
        response=(2,0,0,b"")
        self.assertEqual(c.pcie_readiness()["supply_status"],
                         {"state":"rejected","status":2,"protocol_status":"denied"})
        response=(1,0,0,b"")
        with self.assertRaises(RuntimeError):c.pcie_readiness()
        response=(3,0,0,b"x")
        with self.assertRaises(RuntimeError):c.pcie_readiness()
        response=(0,1,32,b"x")
        with self.assertRaises(ValueError):c.pcie_readiness()

    def test_full_readiness(self):
        calls=[]; changed=False; clock=(0,1,16,words(2,185,3,0))
        def exchange(raw,seq):
            op=struct.unpack_from("<I",raw,24)[0]
            calls.append(op)
            if op==0x208:return 0,48,0,words(0,1)
            if op==0x20a:return 0,1,32,words(2,185,3,19969,234913026,25088,100671600+int(changed and len(calls)==5),0)
            if op==0x20c:return 0,1,32,words(2,185,3,96,64,7,10,195)
            if op==0x20d:return clock
            self.fail("unexpected opcode")
        c=Client(exchange,b"k"*32,7);c.nonce=b"n"*32
        r=c.pcie_readiness_full()
        self.assertEqual(calls,[0x208,0x20a,0x20c,0x20d,0x20a])
        self.assertFalse(r["readiness"]["management_clock"]["gate_enabled"])
        self.assertEqual(r["readiness"]["authorization"],"none")
        calls.clear();changed=True
        with self.assertRaises(ValueError):c.pcie_readiness_full()
        calls.clear();changed=False;clock=(3,0,0,b"")
        self.assertEqual(c.pcie_readiness_full()["clock_status"],{"state":"rejected","status":3})
        calls.clear();clock=(1,0,0,b"")
        with self.assertRaises(RuntimeError):c.pcie_readiness_full()

    def test_combined_fps(self):
        calls=[]; fps=(0,1,32,words(2,185,3,20,192,40,42,40))
        def exchange(raw,seq):
            op=struct.unpack_from("<I",raw,24)[0];calls.append(op)
            if op==0x208:return 0,48,0,words(0,1)
            if op==0x20a:return 0,1,32,words(2,185,3,19969,234913026,25088,100671600,0)
            if op==0x20c:return 0,1,32,words(2,185,3,96,64,7,10,195)
            if op==0x20d:return 0,1,16,words(2,185,3,0)
            if op==0x20e:return fps
            self.fail("unexpected opcode")
        c=Client(exchange,b"k"*32,7);c.nonce=b"n"*32
        r=c.pcie_readiness_full(include_fps=True)
        self.assertEqual(calls,[0x208,0x20a,0x20c,0x20d,0x20e,0x20a])
        self.assertEqual(r["readiness"]["supplies"]["sd3"]["control"],"fps")
        fps=(3,0,0,b"")
        self.assertEqual(c.pcie_readiness_full(include_fps=True)["fps_status"],{"state":"rejected","status":3})
        fps=(2,0,0,b"x")
        with self.assertRaises(RuntimeError):c.pcie_readiness_full(include_fps=True)

    def test_ab_preflight(self):
        calls=[];payload=words(6,0,2,0,0,3,3,1)+b"a"*32+b"b"*32
        target=1;changed=False
        def exchange(raw,seq):
            op=struct.unpack_from("<I",raw,24)[0];calls.append(op)
            if op==0x20f:
                data=payload
                if changed and len(calls)==3:data=words(7)+data[4:]
                return 0,1,96,data
            if op==0x20b:return 0,0,target,b""
            self.fail("unexpected opcode")
        c=Client(exchange,b"k"*32,7);c.nonce=b"n"*32
        self.assertEqual(c.ab_preflight(b"b"*32),
            dict(confirmed_slot="A",target_slot="B",sequence=6,
                 sha256=(b"b"*32).hex(),activated=False))
        self.assertEqual(calls,[0x20f,0x20b,0x20f])
        calls.clear()
        with self.assertRaises(ValueError):c.ab_preflight(b"c"*32)
        self.assertEqual(calls,[0x20f])
        calls.clear();target=0
        with self.assertRaises(ValueError):c.ab_preflight(b"b"*32)
        calls.clear();target=1;changed=True
        with self.assertRaises(ValueError):c.ab_preflight(b"b"*32)
        changed=False
        for vals in ((6,0,1,1,0,3,3,1),(6,0,2,0,1,3,3,1),
                     (6,0,2,0,0,3,2,1)):
            payload=words(*vals)+b"a"*32+b"b"*32;calls.clear()
            with self.assertRaises(ValueError):c.ab_preflight(b"b"*32)
            self.assertEqual(calls,[0x20f])
        # New candidate can legitimately differ from old inactive journal digest.
        payload=words(6,0,2,0,0,3,1,1)+b"a"*32+b"b"*32
        self.assertEqual(c.ab_preflight(b"b"*32)["target_slot"],"B")

    def test_watchdog_evidence(self):
        payload=words(0xc0000020,0x8019)
        c=Client(lambda raw,seq:(0,2,8,payload),b"k"*32,7);c.nonce=b"n"*32
        r=c.watchdog_evidence()
        self.assertEqual((r["timer_enable_bit"],r["periodic_bit"],
                          r["timer_count_programmed"],r["source"],r["periods"],
                          r["pmc_reset_configured"]),(True,True,32,9,1,True))
        self.assertFalse(r["timer_ownership_verified"])
        self.assertFalse(r["hardware_recovery_verified"])
        for vals in ((0xffffffff,0),(0,0xffffffff)):
            payload=words(*vals)
            with self.assertRaises(ValueError):c.watchdog_evidence()
        payload=words(0,0)
        self.assertFalse(c.watchdog_evidence()["timer_enable_bit"])
        payload=b"x"
        with self.assertRaises(ValueError):c.watchdog_evidence()

    def test_watchdog_status(self):
        payload=words(250,2,5001)
        c=Client(lambda raw,seq:(0,1,12,payload),b"k"*32,7);c.nonce=b"n"*32
        self.assertEqual(c.watchdog_status(),dict(completed_polls=250,overruns=2,
            max_poll_ms=5001,threshold_ms=5000,hardware_recovery_verified=False))
        for vals in ((0,0,0),(10,0,4999),(0xffffffff,0xffffffff,6000)):
            payload=words(*vals);c.watchdog_status()
        for vals in ((0,0,1),(3,4,5000),(3,0,5000),(3,1,4999)):
            payload=words(*vals)
            with self.assertRaises(ValueError):c.watchdog_status()
        payload=b"x"
        with self.assertRaises(ValueError):c.watchdog_status()

    def test_ab_status(self):
        payload=words(3,1,2,0,1,3,3,0)+b"a"*32+b"b"*32
        c=Client(lambda raw,seq:(0,1,96,payload),b"k"*32,7);c.nonce=b"n"*32
        r=c.ab_status()
        self.assertEqual((r["confirmed_slot"],r["running_slot"],r["trial_slot"]),("B","B",None))
        self.assertTrue(r["slots"]["A"]["matches_journal"])
        for vals in ((0,1,2,0,1,3,3,0),(3,2,2,0,1,3,3,0),
                     (3,1,1,2,1,3,3,0),(3,1,2,1,1,3,3,0),
                     (3,1,2,0,3,3,3,0),(3,1,2,0,1,1,3,0),
                     (3,1,2,0,1,1,1,0),(3,1,2,0,1,3,3,2)):
            payload=words(*vals)+b"a"*32+b"b"*32
            with self.assertRaises(ValueError):c.ab_status()
        payload=words(4,1,0,2,1,3,2,1)+b"a"*32+b"b"*32
        self.assertEqual(c.ab_status()["trial_slot"],"A")
        self.assertFalse(c.ab_status()["slots"]["A"]["matches_journal"])

    def test_pcie_fps(self):
        c=Client(lambda raw,seq:(0,1,32,words(2,185,3,27,248,56,58,56)),b"k"*32,7)
        c.nonce=b"n"*32
        self.assertEqual(c.pcie_fps()["sd3"],27)
        for payload in (words(1,185,3,27,248,56,58,56),words(2,185,3,256,248,56,58,56),b"x"):
            c.exchange=lambda raw,seq:(0,1,32,payload)
            with self.assertRaises(ValueError):c.pcie_fps()

    def test_uphy_clock(self):
        c=Client(lambda raw,seq:(0,1,16,words(2,185,3,0x103)),b"k"*32,7)
        c.nonce=b"n"*32
        got=c.uphy_clock()
        self.assertTrue(got["gate_enabled"])
        self.assertEqual(got["divider_raw"],3)
        self.assertIsNone(got["physical_frequency_hz"])
        for payload in (words(1,185,3,0),words(2,256,3,0),words(2,185,1,0),words(2,185,3,0xffffffff),b"x"):
            c.exchange=lambda raw,seq:(0,1,16,payload)
            with self.assertRaises(ValueError):c.uphy_clock()

    def test_update_preflight(self):
        key=b"k"*32;nonce=b"n"*32;digest=bytes(range(32))
        response=(0,0,42,b"")
        def exchange(raw,seq):
            self.assertEqual(raw[24:92],sign(key,nonce,7,seq,words(0x20b)+digest))
            return response
        c=Client(exchange,key,7);c.nonce=nonce
        self.assertEqual(c.update_preflight(digest),42)
        for response in ((0,0,100,b""),(0,1,0,b""),(0,0,0,b"x")):
            with self.assertRaises(ValueError):c.update_preflight(digest)
        response=(2,9,5,b"")
        with self.assertRaisesRegex(RuntimeError,"BACKUP_PATH"):c.update_preflight(digest)
        with self.assertRaises(ValueError):c.update_preflight(b"bad")
    def test_stage(self):
        key=b"k"*32;nonce=b"n"*32;data=bytearray();expected=0
        def exchange(raw,seq):
            nonlocal expected
            magic,ch,gen,s,n,crc=HEADER.unpack_from(raw)
            self.assertEqual((gen,s,ch),(7,seq,0))
            if magic==HELLO:return 0,512,4,b""
            p=raw[24:24+n];op=struct.unpack_from("<I",p)[0]
            if op==0x200:return 0,1,480,nonce
            body=p[:-32];self.assertEqual(p,sign(key,nonce,gen,seq,body))
            if op==0x202:
                expected=struct.unpack_from("<I",body,4)[0];return 0,472,expected,b""
            if op==0x203:
                self.assertEqual(struct.unpack_from("<I",body,4)[0],len(data))
                data.extend(body[8:]);return 0,len(data),expected,b""
            if op==0x204:
                self.assertEqual(body[4:],hashlib.sha256(data).digest());return 0,len(data),0,b""
            if op==0x208:return 0,37,2,words(5,1)
            return 0,0,0,b""
        image=bytearray(3000);image[0x98:0x9c]=b"GCTC"
        c=Client(exchange,key,7);c.open()
        self.assertEqual(c.stage(image),hashlib.sha256(image).hexdigest())
        self.assertEqual(data,image)
        self.assertEqual(c.info(),(37,2,5,1))
        with self.assertRaises(ValueError):c.stage(b"x"*1000)
        with self.assertRaises(ValueError):c.click(1280,0)
if __name__=="__main__":unittest.main()
