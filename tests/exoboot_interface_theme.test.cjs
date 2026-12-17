/* SPDX-License-Identifier: GPL-2.0-only
 * Offline contract tests: no browser, USB, console or persisted settings. */
const test=require("node:test"), assert=require("node:assert/strict");
const fs=require("node:fs"), path=require("node:path"), vm=require("node:vm");
const web=path.join(__dirname,"../tools/exoboot/web");
const source=fs.readFileSync(path.join(web,"interface-wire.js"),"utf8");
const themeSource=fs.readFileSync(path.join(web,"interface-theme.js"),"utf8");
const ALL=(1<<30)-1, ACCENT=1<<5;
function context(extra={}) {
  const c=vm.createContext({ArrayBuffer,DataView,window:{},...extra});
  vm.runInContext(source,c,{filename:"interface-wire.js"});return c;
}
const wire=context().window.ExobootInterfaceWire;
function baseValues() {
  const a=Array(30).fill(0);a[16]=255;a[17]=100;a[18]=12;a[19]=44;
  a[21]=3;a[22]=120;a[25]=0x65cfff;a[26]=0x153d50;a[27]=0x0a0e15;a[29]=1;
  return a;
}
function envelope(command,size,result=0) {
  const bytes=new ArrayBuffer(size),v=new DataView(bytes);
  [0x49555845,1,command,result].forEach((x,i)=>v.setUint32(i*4,x,true));return v;
}
function probe() {
  const v=envelope(1,40);[1,30,1,3].forEach((x,i)=>v.setUint32(16+4*i,x,true));
  v.setBigUint64(32,BigInt(ALL),true);return v.buffer;
}
function snapshot({epoch=7n,revision=1n,saved=1n,origin=0n,transaction=0n,values=baseValues()}={}) {
  const v=envelope(2,184);
  [epoch,revision,saved,BigInt(ALL),origin,transaction].forEach((x,i)=>v.setBigUint64(16+8*i,x,true));
  values.forEach((x,i)=>v.setUint32(64+4*i,x,true));return v.buffer;
}
function events(items=[]) {
  const size=20+items.reduce((n,e)=>n+60+4*Object.keys(e.values??{}).length,0);
  const v=envelope(3,size);v.setUint32(16,items.length,true);let offset=20;
  for(const e of items) {
    const entries=Object.entries(e.values??{}).map(([k,x])=>[Number(k),x]).sort((a,b)=>a[0]-b[0]);
    const changed=e.changed??entries.reduce((mask,[i])=>mask|(1<<i),0);
    [e.epoch??7n,e.revision??2n,e.origin??20n,e.request??21n,e.transaction??30n,BigInt(changed),e.saved??1n]
      .forEach((x,i)=>v.setBigUint64(offset+8*i,x,true));
    v.setUint32(offset+56,e.operation??1,true);offset+=60;
    for(const [,value]of entries){v.setUint32(offset,value,true);offset+=4;}
  }
  return v.buffer;
}
const initial=()=>wire.snapshot(snapshot(),wire.probe(probe()));
test("browser codec can request only bounded read operations",()=>{
  assert.equal(wire.request(1).byteLength,12);assert.equal(wire.request(2).byteLength,12);
  assert.equal(wire.request(3,initial()).byteLength,28);
  for(const command of [0,4,5,6,0x206])assert.throws(()=>wire.request(command));
  assert.throws(()=>wire.request(3));assert.equal(wire.MUTATE,undefined);
});
test("snapshot evidence is immutable at the same owner version",()=>{
  const previous=initial();assert.ok(Object.isFrozen(previous));assert.ok(Object.isFrozen(previous.values));
  assert.equal(wire.snapshot(snapshot(),wire.probe(probe()),previous).revision,1n);
  const values=baseValues();values[5]=0x123456;
  assert.throws(()=>wire.snapshot(snapshot({values}),wire.probe(probe()),previous));
  assert.throws(()=>wire.snapshot(snapshot({origin:20n,transaction:30n}),wire.probe(probe()),previous));
  const newer=wire.snapshot(snapshot({revision:3n,saved:3n}),wire.probe(probe()),previous);
  assert.throws(()=>wire.snapshot(snapshot({revision:2n}),wire.probe(probe()),newer));
  assert.equal(wire.snapshot(snapshot({epoch:8n}),wire.probe(probe()),newer).epoch,8n);
});
test("invalid lengths, fields and resource IDs are rejected",()=>{
  assert.throws(()=>wire.snapshot(snapshot().slice(0,180),wire.probe(probe())));
  const values=baseValues();values[14]=1;
  assert.throws(()=>wire.snapshot(snapshot({values}),wire.probe(probe())));
  const bad=probe();new DataView(bad).setBigUint64(32,1n<<31n,true);
  assert.throws(()=>wire.probe(bad));
  for(const capabilities of [0,1]) {
    const missingTheme=probe();new DataView(missingTheme).setUint32(28,capabilities,true);
    assert.throws(()=>wire.probe(missingTheme));
  }
  const error=envelope(2,16,13).buffer;
  assert.throws(()=>wire.snapshot(error,wire.probe(probe())),e=>e instanceof wire.OwnerError&&e.result===13);
});
test("preview with no changed pixels is valid; actual mask must be exact",()=>{
  const zero=wire.events(events([{}]),initial());assert.equal(zero.origin,20n);assert.equal(zero.revision,2n);
  const changed=wire.events(events([{values:{5:0x123456}}]),initial());assert.equal(changed.values[5],0x123456);
  assert.throws(()=>wire.events(events([{values:{5:0}}]),initial()));
  assert.throws(()=>wire.events(events([{changed:ACCENT}]),initial()));
});
test("editor ownership and save/cancel/restore transitions match the owner",()=>{
  const edited=wire.events(events([{values:{5:0x123456}}]),initial());
  assert.throws(()=>wire.events(events([{revision:3n,origin:99n,values:{5:0x555555}}]),edited));
  assert.throws(()=>wire.events(events([{operation:2,saved:2n}]),initial()));
  assert.throws(()=>wire.events(events([{operation:3}]),initial()));
  assert.throws(()=>wire.events(events([{revision:3n,operation:4,saved:3n}]),edited));
  assert.throws(()=>wire.events(events([{revision:3n,operation:2,saved:2n}]),edited));
  assert.throws(()=>wire.events(events([{revision:3n,operation:2,saved:3n,values:{5:0x888888}}]),edited));
  assert.throws(()=>wire.events(events([{revision:3n,operation:3,saved:3n}]),edited));
  const saved=wire.events(events([{revision:3n,operation:2,saved:3n}]),edited);
  assert.equal(saved.origin,0n);assert.equal(saved.saved,3n);assert.equal(saved.values[5],0x123456);
  const cancelled=wire.events(events([{revision:3n,operation:3,values:{5:0}}]),edited);
  assert.equal(cancelled.origin,0n);assert.equal(cancelled.saved,1n);assert.equal(cancelled.values[5],0);
  const restored=wire.events(events([{revision:4n,operation:4,saved:4n,values:{5:0}}]),saved);
  assert.equal(restored.saved,4n);assert.equal(restored.values[5],0);
});
test("events reject gaps, replay, mismatched owner epoch and trailing bytes",()=>{
  for(const e of [{revision:3n},{revision:1n},{epoch:8n}])assert.throws(()=>wire.events(events([e]),initial()));
  assert.throws(()=>wire.events(events([{},{}]),initial()));
  assert.throws(()=>wire.events(events([{}, {}, {}]),initial()));
  const trailing=new Uint8Array(21);trailing.set(new Uint8Array(events()));
  assert.throws(()=>wire.events(trailing.buffer,initial()));
  assert.equal(wire.events(events(),initial()).revision,1n);
});

function browserHarness({stored="1",language="en"}={}) {
  const listeners=new Map(),timers=new Map(),requests=[],css=new Map(),writes=[];
  const storage=new Map([["exoboot.theme-follow",stored]]);let timerId=0,paints=0;
  function on(type,fn){if(!listeners.has(type))listeners.set(type,[]);listeners.get(type).push(fn);}
  function emit(event){for(const fn of listeners.get(event.type)??[])fn(event);}
  const elements=new Map(["theme-state","home-theme","shade-theme"].map(id=>[id,{textContent:""}]));
  const follow={checked:false,addEventListener:(type,fn)=>on("follow:"+type,fn)};
  elements.set("follow-console-theme",follow);
  const root={dataset:{},style:{getPropertyValue:k=>css.get(k)??"",
    setProperty:(k,v)=>{css.set(k,v);writes.push([k,v]);},removeProperty:k=>css.delete(k)}};
  const media=new Map();
  const window={ExobootText:{language},localStorage:{getItem:k=>storage.get(k)??null,setItem:(k,v)=>storage.set(k,v)},
    matchMedia:query=>{const m={matches:false,addEventListener:(type,fn)=>on(query+":"+type,fn)};media.set(query,m);return m;},
    addEventListener:on,dispatchEvent:e=>{if(e.type==="exoboot:themechange")paints++;emit(e);}};
  const document={documentElement:root,getElementById:id=>elements.get(id),hidden:false,addEventListener:on};
  const c=context({window,document,Uint8Array,AbortController,Event:class{constructor(type){this.type=type;}},
    setTimeout:(fn,ms)=>{const id=++timerId;timers.set(id,{fn,ms});return id;},clearTimeout:id=>timers.delete(id),
    fetch:(url,options)=>new Promise(resolve=>requests.push({url,options,resolve,cancelled:0}))});
  vm.runInContext(themeSource,c,{filename:"interface-theme.js"});
  const session=(epoch,extra={})=>window.dispatchEvent({type:"exoboot-session",detail:{running:true,connected:true,interfaceAvailable:true,epoch,...extra}});
  const finish=(request,bytes,epoch,{chunks=[new Uint8Array(bytes)],headers={},ok=true}={})=>{
    let index=0;
    request.resolve({ok,headers:{get:name=>({"Content-Type":"application/octet-stream",
      "Content-Length":String(bytes.byteLength),"X-Exoboot-Gateway-Epoch":String(epoch),...headers})[name]??null},
      body:{getReader:()=>({read:async()=>index<chunks.length?{done:false,value:chunks[index++]}:{done:true},
        cancel:async()=>{request.cancelled++;},releaseLock:()=>{}})}});
  };
  const poll=(ms=20)=>{const entry=[...timers.entries()].find(([,v])=>v.ms===ms);assert.ok(entry,"scheduled poll "+ms);timers.delete(entry[0]);entry[1].fn();};
  const setFollow=value=>{follow.checked=value;emit({type:"follow:change"});};
  const setMedia=(query,value)=>{media.get(query).matches=value;emit({type:query+":change"});};
  return {window,document,requests,css,writes,storage,root,follow,status:elements.get("theme-state"),elements,
    session,finish,poll,setFollow,setMedia,paints:()=>paints};
}
const flush=()=>new Promise(resolve=>setImmediate(resolve));
async function ready(b,options={}){
  b.session(11);b.finish(b.requests[0],probe(),11);await flush();
  b.finish(b.requests[1],snapshot(options),11);await flush();
}
const commands=b=>b.requests.map(r=>new DataView(r.options.body).getUint32(4,true));
test("browser applies semantic owner properties and only changed delta pixels",async()=>{
  const b=browserHarness();await ready(b);assert.equal(b.root.dataset.consoleTheme,"observed");
  assert.equal(b.css.get("--base"),"#000000");assert.equal(b.css.get("--graph-line"),"#65cfff");
  assert.equal(b.css.get("--graph-fill"),"#153d50");assert.equal(b.css.get("--fast"),"120ms");
  assert.equal(b.css.get("color-scheme"),"dark");const before=b.writes.length,paints=b.paints();
  b.poll();b.finish(b.requests[2],events([{values:{5:0x654321}}]),11);await flush();
  assert.equal(b.css.get("--accent"),"#654321");assert.equal(b.writes.length-before,1);assert.equal(b.paints(),paints+1);
  assert.match(b.status.textContent,/preview/);assert.deepEqual(commands(b),[1,2,3]);
  assert.ok(b.requests.every(r=>r.url==="/api/interface"&&r.options.credentials==="omit"&&r.options.redirect==="error"));
  assert.ok(b.requests.every(r=>r.options.headers["X-Exoboot-Gateway-Epoch"]==="11"));
  const unchanged=b.paints();b.poll();b.finish(b.requests[3],events(),11);await flush();assert.equal(b.paints(),unchanged);
});
test("late snapshot from an old gateway cannot paint the new session",async()=>{
  const b=browserHarness();b.session(11);b.finish(b.requests[0],probe(),11);await flush();
  const old=b.requests[1];b.session(12);assert.equal(old.options.signal.aborted,true);
  const values=baseValues();values[5]=0xff0000;b.finish(old,snapshot({values}),11);await flush();
  assert.equal(b.root.dataset.consoleTheme,undefined);assert.equal(b.css.has("--accent"),false);
  assert.equal(b.requests[2].options.headers["X-Exoboot-Gateway-Epoch"],"12");
  b.finish(b.requests[2],probe(),12);await flush();b.finish(b.requests[3],snapshot({epoch:8n}),12);await flush();
  assert.equal(b.css.get("--accent"),"#000000");
  b.session(12,{running:false,connected:false});assert.equal(b.root.dataset.consoleTheme,undefined);assert.equal(b.css.size,0);
});
test("repeat status and visibility events do not overlap active exchanges",async()=>{
  const b=browserHarness();b.session(11);
  for(let i=0;i<10;i++){b.session(11);b.window.dispatchEvent({type:"visibilitychange"});}
  assert.equal(b.requests.length,1);b.finish(b.requests[0],probe(),11);await flush();
  assert.equal(b.requests.length,2);b.session(11);assert.equal(b.requests.length,2);
});
test("opt-out cancels current read, stores only preference, and never writes owner state",async()=>{
  const b=browserHarness();await ready(b);b.poll();const active=b.requests[2];b.setFollow(false);
  assert.equal(active.options.signal.aborted,true);assert.equal(b.css.size,0);assert.equal(b.root.dataset.themeState,"local");
  b.finish(active,events([{values:{5:0xff0000}}]),11);await flush();assert.equal(b.css.size,0);
  assert.deepEqual([...b.storage],[['exoboot.theme-follow','0']]);assert.deepEqual(commands(b),[1,2,3]);
  b.setFollow(true);assert.equal(commands(b).at(-1),1); // re-negotiate; never restore stale local values
});
test("local appearance opt-out leaves navigation responsible for one repaint",async()=>{
  const b=browserHarness();await ready(b);const before=b.paints();
  b.window.dispatchEvent({type:"exoboot:localthemechange"});assert.equal(b.paints(),before);
  assert.equal(b.css.size,0);assert.equal(b.follow.checked,false);assert.equal(b.root.dataset.themeState,"local");
});
test("unsupported and disconnected sessions perform no interface request",()=>{
  const b=browserHarness();b.session(11,{interfaceAvailable:false});assert.equal(b.root.dataset.themeState,"unsupported");
  assert.equal(b.requests.length,0);b.session(12,{connected:false});assert.equal(b.root.dataset.themeState,"disconnected");
  b.session(Number.MAX_SAFE_INTEGER+1);assert.equal(b.requests.length,0);
  const off=browserHarness({stored:"0"});off.session(1);assert.equal(off.requests.length,0);assert.equal(off.follow.checked,false);
});
test("bounded stream rejects an oversized chunk and truncated body",async()=>{
  for(const chunks of [[new Uint8Array(481)],[new Uint8Array(8)]]){
    const b=browserHarness();b.session(11);b.finish(b.requests[0],probe(),11,{chunks});await flush();
    assert.equal(b.root.dataset.themeState,"unavailable");assert.equal(b.css.size,0);
    assert.equal(b.requests[0].options.signal.aborted,true);assert.equal(b.requests.length,1);
    if(chunks[0].length===481)assert.equal(b.requests[0].cancelled,1);
  }
});
test("noncanonical length, encoded replies and wrong gateway epoch never apply",async()=>{
  for(const headers of [{"Content-Length":"040"},{"Content-Length":"481"},{"Content-Length":null},
    {"Content-Encoding":"gzip"},{"X-Exoboot-Gateway-Epoch":"12"}]){
    const b=browserHarness();b.session(11);b.finish(b.requests[0],probe(),11,{headers});await flush();
    assert.equal(b.root.dataset.themeState,"unavailable");assert.equal(b.requests[0].options.signal.aborted,true);assert.equal(b.css.size,0);
  }
});
test("system reduced motion and forced colors win without a new owner request",async()=>{
  const b=browserHarness();await ready(b);const count=b.requests.length;
  b.setMedia("(prefers-reduced-motion: reduce)",true);assert.equal(b.css.get("--fast"),"0ms");
  b.setMedia("(forced-colors: active)",true);assert.equal(b.css.size,0);assert.equal(b.root.dataset.themeState,"contrast");
  b.setMedia("(forced-colors: active)",false);assert.equal(b.css.get("--accent"),"#000000");assert.equal(b.css.get("--fast"),"0ms");
  b.setMedia("(prefers-reduced-motion: reduce)",false);assert.equal(b.css.get("--fast"),"120ms");assert.equal(b.requests.length,count);
});
test("localized owner status and synthetic labels do not reset observed version",async()=>{
  const b=browserHarness();await ready(b);b.window.ExobootText.language="ru";
  b.window.dispatchEvent({type:"exoboot:languagechange"});assert.match(b.status.textContent,/синхронизирована/);
  for(const id of ["home-theme","shade-theme"])assert.equal(b.elements.get(id).textContent,b.status.textContent);
  b.session(11,{source:"demo"});b.poll();b.finish(b.requests[2],events([{values:{5:0x112233}}]),11);await flush();
  assert.equal(b.root.dataset.themeState,"demo");assert.match(b.status.textContent,/Демонстрационная/);
  assert.equal(b.css.get("--accent"),"#112233");
});
test("event gap rereads authoritative snapshot, never sends a stale mutation",async()=>{
  const b=browserHarness();await ready(b);b.poll();b.finish(b.requests[2],envelope(3,16,13).buffer,11);await flush();
  assert.equal(b.css.size,0);b.poll();assert.deepEqual(commands(b),[1,2,3,2]);
  const values=baseValues();values[5]=0x246810;
  b.finish(b.requests[3],snapshot({revision:4n,saved:4n,values}),11);await flush();
  assert.equal(b.css.get("--accent"),"#246810");assert.equal(b.root.dataset.themeState,"synced");
});
test("media changes cannot revive stale theme while fresh owner state is pending",async()=>{
  const b=browserHarness();await ready(b);b.poll();b.finish(b.requests[2],events(),11,{ok:false});await flush();
  assert.equal(b.root.dataset.themeState,"unavailable");assert.equal(b.css.size,0);
  b.setMedia("(prefers-reduced-motion: reduce)",true);b.setMedia("(forced-colors: active)",true);
  assert.equal(b.root.dataset.themeState,"unavailable");assert.equal(b.css.size,0);
  b.setMedia("(forced-colors: active)",false);b.poll(500);
  assert.equal(commands(b).at(-1),2);b.finish(b.requests[3],snapshot(),11);await flush();
  assert.equal(b.root.dataset.themeState,"synced");assert.equal(b.css.get("--fast"),"0ms");
});
test("theme owner versions above the JavaScript safe integer remain exact",()=>{
  const revision=9007199254740995n;
  const previous=wire.snapshot(snapshot({revision,saved:revision}),wire.probe(probe()));
  const next=wire.events(events([{revision:revision+1n,saved:revision,values:{5:0x123456}}]),previous);
  assert.equal(next.revision,revision+1n);assert.equal(next.saved,revision);
  assert.equal(new DataView(wire.request(3,next)).getBigUint64(20,true),revision+1n);
});

