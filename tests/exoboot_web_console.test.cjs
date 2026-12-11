const {test}=require("node:test");
const assert=require("node:assert/strict");
const fs=require("node:fs"),vm=require("node:vm"),path=require("node:path");
const source=fs.readFileSync(path.join(__dirname,"../tools/exoboot/web/console.js"),"utf8");
function harness(){
  const elements=new Map(),timers=new Map(),calls=[],responses=[],revoked=[];
  let nextTimer=0,nextURL=0;
  function element(){
    return {textContent:"",value:"",hidden:false,disabled:false,dataset:{},events:{},
      addEventListener(name,fn){this.events[name]=fn},
      removeAttribute(name){delete this[name]},
      replaceChildren(...children){this.children=children},
      append(...children){this.children=children}};
  }
  const $=id=>{if(!elements.has(id))elements.set(id,element());return elements.get(id)};
  const ctx={document:{getElementById:$,createElement:element},window:element(),
    URL:{createObjectURL(){return "blob:test-"+(++nextURL)},revokeObjectURL(u){revoked.push(u)}},
    AbortController, setTimeout(fn,ms){const n=++nextTimer;timers.set(n,{fn,ms});return n},
    clearTimeout(n){timers.delete(n)},
    fetch:async(p,opts)=>{calls.push([p,opts]);assert.ok(responses.length,"unexpected fetch");return responses.shift()}};
  vm.runInNewContext(source,ctx);
  const status=(epoch=1,id=1,connected=true)=>({status:200,ok:true,json:async()=>({
    api_version:1,source:"demo",connected,frame_available:connected,epoch,frame_id:id,
    width:1280,height:720,frame_age_ms:12,wire_bytes:76,capture_ms:20,capabilities:{status:true,snapshot:true}})});
  const image=(epoch=1,id=1)=>({status:200,ok:true,headers:{get:k=>({"Content-Type":"image/png","X-MEAPI-Epoch":String(epoch),"X-MEAPI-Frame":String(id)})[k]??null},blob:async()=>({size:100})});
  const settle=()=>new Promise(resolve=>setImmediate(resolve));
  const start=async()=>{$("token").value="x".repeat(40);$("login").events.submit({preventDefault(){}});await settle()};
  const tick=async()=>{const [n,t]=[...timers].find(([,t])=>t.ms<5000);timers.delete(n);await t.fn();await settle()};
  return {$,calls,responses,revoked,status,image,start,tick,settle,timers};
}
test("login, authenticated fetch, pause, disconnect and revoke",async()=>{
  const h=harness();h.responses.push(h.status(),h.image());await h.start();
  assert.equal(h.$("token").value,"");assert.equal(h.$("connection").textContent,"Connected");
  assert.equal(h.$("frame").hidden,false);
  assert.equal(h.calls[0][1].headers.Authorization,"Bearer "+"x".repeat(40));
  assert.equal(h.calls[0][1].credentials,"omit");assert.equal(h.calls[0][1].redirect,"error");
  h.$("pause").events.click();h.responses.push(h.status(1,2));await h.tick();
  assert.equal(h.calls.length,3);assert.match(h.$("frame-state").textContent,/Paused/);
  h.$("pause").events.click();h.responses.push(h.status(1,2),h.image(1,2));await h.tick();
  assert.equal(h.revoked.length,1);h.$("disconnect").events.click();
  assert.equal(h.revoked.length,2);assert.equal(h.$("frame").hidden,true);assert.equal(h.timers.size,0);
});
test("reject cross-epoch response and clear disconnected frame",async()=>{
  const h=harness();h.responses.push(h.status(),h.image());await h.start();
  h.responses.push(h.status(2,1),h.image(1,2));await h.tick();
  assert.equal(h.$("frame").hidden,true);assert.equal(h.revoked.length,1);
  h.responses.push(h.status(2,1),h.image(2,1));await h.tick();
  assert.equal(h.$("frame").hidden,false);
  h.responses.push(h.status(3,0,false));await h.tick();
  assert.equal(h.$("frame").hidden,true);assert.equal(h.$("connection").textContent,"USB offline");
});
test("401 stops polling and disconnect ignores in-flight response",async()=>{
  const h=harness();h.responses.push({status:401,ok:false});await h.start();
  assert.equal(h.timers.size,0);assert.equal(h.$("connect").disabled,false);
  let resolve;
  const pending=new Promise(r=>{resolve=r});h.responses.push(pending);await h.start();
  h.$("disconnect").events.click();resolve(h.status());await h.settle();
  assert.equal(h.$("connection").textContent,"Offline");assert.equal(h.timers.size,0);
  assert.equal(h.calls.length,2);assert.equal(h.calls[1][1].signal.aborted,true);
});
