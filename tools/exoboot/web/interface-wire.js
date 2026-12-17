/* SPDX-License-Identifier: GPL-2.0-only
 * Read-only browser adapter for exoboot/interface/{wire,theme}.h, ABI/schema 1.
 * No owner, defaults, persistence or mutation implementation lives here.
 */
"use strict";
(() => {
  const ABI=1, OPCODE=0x21e, MAGIC=0x49555845, COUNT=30, ALL=(1n<<30n)-1n;
  const PROBE=1, SNAPSHOT=2, EVENTS=3;
  class OwnerError extends Error {
    constructor(result) { super("Console interface result "+result); this.result=result; }
  }
  const validValue=(i,v)=>{
    if(i<14 || i===25 || i===26 || i===27) return v<=0xffffff;
    if(i===14 || i===15 || i===24) return v===0;
    if(i===16) return v<=255;
    if(i===17) return v>=50 && v<=200;
    if(i===18) return v<=64;
    if(i===19) return v>=24 && v<=128;
    if(i===20) return v<=24;
    if(i===21) return v>=1 && v<=8;
    if(i===22) return v<=1000;
    if(i===23 || i===29) return v<=1;
    return i===28 && v<=359;
  };
  function view(buffer,command) {
    if(!(buffer instanceof ArrayBuffer) || buffer.byteLength<16 || buffer.byteLength>480)
      throw Error("Invalid interface reply length");
    const v=new DataView(buffer), result=v.getUint32(12,true);
    if(v.getUint32(0,true)!==MAGIC || v.getUint32(4,true)!==ABI ||
       v.getUint32(8,true)!==command || result>14) throw Error("Invalid interface reply envelope");
    if(result) {
      if(buffer.byteLength!==16) throw Error("Invalid interface error length");
      throw new OwnerError(result);
    }
    return v;
  }
  function mask(value) {
    if(value<0n || (value&~ALL)!==0n) throw Error("Unsupported theme fields");
    return Number(value);
  }
  function values(v,offset,bits,base) {
    const next=base?base.slice():Array(COUNT).fill(0);
    for(let i=0;i<COUNT;i++) if(bits & (1<<i)) {
      if(offset+4>v.byteLength) throw Error("Truncated theme values");
      const n=v.getUint32(offset,true);offset+=4;
      if(!validValue(i,n)) throw Error("Invalid theme value");
      next[i]=n;
    }
    return {next,offset};
  }
  function request(command,after=null) {
    if(![PROBE,SNAPSHOT,EVENTS].includes(command)) throw Error("Browser theme adapter is read-only");
    if(command===EVENTS && (!after || !after.epoch || !after.revision)) throw Error("Missing observed theme version");
    const body=new ArrayBuffer(command===EVENTS?28:12), v=new DataView(body);
    v.setUint32(0,OPCODE,true);v.setUint32(4,command,true);v.setUint32(8,ABI,true);
    if(command===EVENTS) { v.setBigUint64(12,after.epoch,true);v.setBigUint64(20,after.revision,true); }
    return body;
  }
  function probe(buffer) {
    const v=view(buffer,PROBE);
    if(v.byteLength!==40 || v.getUint32(16,true)!==1 || v.getUint32(20,true)!==COUNT ||
       v.getUint32(24,true)!==ABI || (v.getUint32(28,true)&2)===0)
      throw Error("Unsupported shared theme capability/schema");
    const supported=mask(v.getBigUint64(32,true));
    if(!supported) throw Error("No supported theme fields");
    return Object.freeze({supported});
  }
  function snapshot(buffer,capabilities,previous=null) {
    const v=view(buffer,SNAPSHOT);
    if(v.byteLength!==64+4*COUNT) throw Error("Invalid theme snapshot length");
    const epoch=v.getBigUint64(16,true), revision=v.getBigUint64(24,true), saved=v.getBigUint64(32,true);
    const supported=mask(v.getBigUint64(40,true)), origin=v.getBigUint64(48,true), transaction=v.getBigUint64(56,true);
    if(!epoch || !revision || !saved || saved>revision || !supported || supported!==capabilities.supported ||
       ((origin===0n)!==(transaction===0n))) throw Error("Invalid theme snapshot evidence");
    if(previous && previous.epoch===epoch && revision<previous.revision) throw Error("Theme snapshot moved backwards");
    const decoded=values(v,64,Number(ALL));
    if(previous && previous.epoch===epoch && revision===previous.revision &&
       (saved!==previous.saved || supported!==previous.supported || origin!==previous.origin ||
        transaction!==previous.transaction || decoded.next.some((value,i)=>value!==previous.values[i])))
      throw Error("Same-version theme snapshot changed");
    return Object.freeze({epoch,revision,saved,supported,origin,transaction,values:Object.freeze(decoded.next)});
  }
  function events(buffer,observed) {
    const v=view(buffer,EVENTS);
    if(!observed || v.byteLength<20) throw Error("Missing theme replica");
    const count=v.getUint32(16,true);
    if(count>2) throw Error("Unbounded theme event count");
    let next=observed, offset=20;
    for(let index=0;index<count;index++) {
      if(offset+60>v.byteLength) throw Error("Truncated theme event");
      const epoch=v.getBigUint64(offset,true), revision=v.getBigUint64(offset+8,true);
      const origin=v.getBigUint64(offset+16,true), requestId=v.getBigUint64(offset+24,true);
      const transaction=v.getBigUint64(offset+32,true), changed=mask(v.getBigUint64(offset+40,true));
      const saved=v.getBigUint64(offset+48,true), operation=v.getUint32(offset+56,true);
      if(epoch!==next.epoch || revision!==next.revision+1n || !origin || !requestId || !transaction ||
         !saved || saved<next.saved || saved>revision || operation<1 || operation>4 ||
         (changed & ~next.supported)!==0) throw Error("Theme event requires resynchronization");
      if(next.origin && (origin!==next.origin || transaction!==next.transaction))
        throw Error("Theme event changed editor ownership");
      if(((operation===2 || operation===3) && !next.origin) || (operation===4 && next.origin))
        throw Error("Invalid theme editor transition");
      if((operation===2 || operation===4)?saved!==revision:saved!==next.saved)
        throw Error("Invalid theme persistence transition");
      if(operation===2 && changed) throw Error("Save event changed preview values");
      const decoded=values(v,offset+60,changed,next.values);offset=decoded.offset;
      let actual=0;
      for(let i=0;i<COUNT;i++) if(decoded.next[i]!==next.values[i])actual|=1<<i;
      if(actual!==changed) throw Error("Theme changed mask does not describe actual values");
      next=Object.freeze({epoch,revision,saved,supported:next.supported,
        origin:operation===1?origin:0n,transaction:operation===1?transaction:0n,values:Object.freeze(decoded.next)});
    }
    if(offset!==v.byteLength) throw Error("Unexpected theme event bytes");
    return next;
  }
  window.ExobootInterfaceWire=Object.freeze({PROBE,SNAPSHOT,EVENTS,OwnerError,request,probe,snapshot,events});
})();
