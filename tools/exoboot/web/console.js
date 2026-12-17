"use strict";
(() => {
  const $ = id => document.getElementById(id);
  const t = text => window.ExobootText?.t(text) ?? text;
  const renderedText = new Map();
  const publish = detail => {
    if(typeof CustomEvent!=="undefined") {
      window.dispatchEvent?.(new CustomEvent("exoboot:status",{detail}));
      window.dispatchEvent?.(new CustomEvent("exoboot-session",{detail:{
        running,connected:detail?.connected===true,epoch:detail?.epoch??null,
        interfaceAvailable:detail?.capabilities?.interface===true,source:detail?.source??null
      }}));
    }
  };
  let running = false, generation = 0, timer = null, controller = null;
  let socket = null, streamTried = false, streamDeadline = null;
  let paused = false, epoch = null, frameId = null, objectURL = null;
  let controlWanted=false, controlActive=false, controlAvailable=false, claim=false, point=null, intent=0;
  const powerActions={4:"Reload Exoboot",5:"Restart console",6:"Power off"};
  let powerReady=false,powerPending=null,powerSent=false;
  function powerUI(){
    for(const action of Object.keys(powerActions))
      $("power-"+action).disabled=!powerReady||!socket||paused||frameId===null||powerPending!==null||powerSent;
  }
  function cancelPower(){
    if(powerPending!==null)set("power-receipt","Request cancelled before transmission.");
    if(powerSent)set("power-receipt","Request outcome unknown. No automatic retry.");
    powerPending=null;powerSent=false;powerReady=false;powerUI();
  }
  const keys=new Set(), allowedKeys=new Set("j k u i q e z c Return BackSpace Up Down Left Right a d w s f h t g".split(" "));
  function controlUI(){
    $("control").disabled=!controlAvailable||paused||frameId===null;
    set("control",controlWanted?"Release control":"Take control");
    set("control-state",controlActive?"Controlling":controlWanted?"Requesting control":"Observer");
  }
  function releaseControl(){
    intent++;controlWanted=false;controlActive=false;claim=false;keys.clear();point=null;controlUI();
  }
  const fields = ["epoch", "frame-id", "age", "capture", "payload","worker-state"];
  const value = (v, unit = "") => Number.isFinite(v) ? v.toLocaleString() + unit : "—";
  const set = (id, text) => { renderedText.set(id,text);$(id).textContent = t(text); };
  window.addEventListener("exoboot:languagechange",()=>{for(const [id,text] of renderedText)$(id).textContent=t(text);});
  function clearFrame(message) {
    $("frame").hidden = true; $("frame").removeAttribute("src");
    if (objectURL) URL.revokeObjectURL(objectURL);
    objectURL = null; frameId = null;releaseControl();cancelPower();
    $("placeholder").hidden = false; set("placeholder", message); set("frame-state", "No frame");
  }
  function clearStatus(message) {
    epoch = null; clearFrame(message);
    for (const id of fields) set(id, "—");
    set("source", "No session"); set("connection", "Offline");
    $("connection").dataset.online = "false";
    $("capabilities").replaceChildren(); publish(null);
  }
  function end(message) {
    generation++; running = false; paused = false;
    clearTimeout(timer); timer = null;
    if (controller) controller.abort(); controller = null;
    clearTimeout(streamDeadline); streamDeadline=null;
    if(socket){const old=socket;socket=null;old.close();}
    $("connect").disabled = false;
    $("disconnect").disabled = true; $("pause").disabled = true; set("pause", "Pause");
    controlAvailable=false;clearStatus(message); set("notice", message);
  }
  function validStatus(s) {
    return s && s.api_version === 1 && typeof s.connected === "boolean" &&
      typeof s.frame_available === "boolean" && Number.isSafeInteger(s.epoch) && s.epoch >= 0 &&
      Number.isSafeInteger(s.frame_id) && s.frame_id >= 0 &&
      s.width === 1280 && s.height === 720 && ["demo","desktop-session","headless-session"].includes(s.source);
  }
  function render(s) {
    publish(s);
    if (epoch !== s.epoch || !s.connected || !s.frame_available) clearFrame(s.connected ? "Waiting for frame" : "Device disconnected");
    epoch = s.epoch;
    set("connection", s.connected ? "Connected" : "USB offline"); $("connection").dataset.online = String(s.connected);
    set("source", s.source === "demo" ? "DEMO / synthetic" : s.source==="headless-session" ? "HEADLESS SERVICE" : "DESKTOP SESSION");
    set("worker-state",typeof s.message==="string"?s.message:"—");
    powerReady=s.connected&&s.capabilities?.power===true&&s.power_state==="ready";
    set("power-state",typeof s.power_message==="string"?s.power_message:"Power unavailable");
    powerUI();
    set("epoch", value(s.epoch)); set("frame-id", s.frame_available ? value(s.frame_id) : "—");
    set("age", value(s.frame_age_ms," ms")); set("capture",value(s.capture_ms," ms")); set("payload",value(s.wire_bytes," B"));
    const rows = [];
    for (const [key,label] of [["status","Status"],["snapshot","Screen"],["input","Input"],["power","Power"],["update","Update"],["websocket","WebSocket"]]) {
      const row=document.createElement("div"), dt=document.createElement("dt"), dd=document.createElement("dd");
      dt.textContent=t(label);dd.textContent=t(s.capabilities?.[key] === true ? "Available" : "Unavailable");
      row.append(dt,dd);rows.push(row);
    }
    $("capabilities").replaceChildren(...rows);
    if (s.frame_available && frameId !== null) set("frame-state", (paused ? "Paused · " : "") + "Displayed frame " + frameId + (s.frame_age_ms > 3000 ? " · stale source" : ""));
  }
  function displayBlob(blob,n) {
    if (!blob.size || blob.size>4*1024*1024) throw Error("Invalid image size");
    const next=URL.createObjectURL(blob);
    if (objectURL) URL.revokeObjectURL(objectURL);
    objectURL=next;frameId=n;
    $("frame").src=next;$("frame").hidden=false;$("placeholder").hidden=true;
    set("frame-state","Displayed frame "+frameId);controlUI();powerUI();
  }
  function stream(run) {
    if (streamTried || typeof WebSocket==="undefined") return false;
    streamTried=true;
    const ws=new WebSocket("ws://"+window.location.host+"/api/v1/stream");
    socket=ws;ws.binaryType="arraybuffer";
    const current=()=>socket===ws && run===generation && running;
    const fallback=()=>{
      if(!current())return;
      socket=null;controlAvailable=false;releaseControl();clearTimeout(streamDeadline);streamDeadline=null;ws.close();
      clearStatus("Stream unavailable");set("notice","WebSocket unavailable; using HTTP.");
      timer=setTimeout(()=>poll(run),250);
    };
    let sentIntent=-1;
    function credit(){
      if(!current())return;
      clearTimeout(streamDeadline);
      streamDeadline=setTimeout(fallback,5000);
      if(powerPending!==null){
        const job=powerPending;powerPending=null;
        if(job.epoch===epoch&&!paused&&Date.now()-job.at<2000&&powerReady){
          powerSent=true;sentIntent=-1;powerUI();ws.send(JSON.stringify({mode:"power",epoch:job.epoch,action:job.action}));return;
        }
        set("power-receipt","Request expired or session changed; not sent.");powerUI();
      }
      if(controlWanted && controlAvailable && !paused && epoch!==null && frameId!==null){
        sentIntent=intent;
        ws.send(JSON.stringify({mode:"next",epoch,claim,keys:claim?[]:[...keys],point:claim?null:point}));
        claim=false;point=null;
      }else {sentIntent=-1;ws.send(paused?"status":"next");}
    }
    ws.onopen=()=>{if(current())credit()};
    ws.onerror=fallback;ws.onclose=fallback;
    streamDeadline=setTimeout(fallback,5000);
    ws.onmessage=async e=>{
      if(!current())return;
      try {
        if(!(e.data instanceof ArrayBuffer)||e.data.byteLength<8||e.data.byteLength>4*1024*1024+4104)throw Error("stream bounds");
        const view=new DataView(e.data),n=view.getUint32(4);
        if(view.getUint32(0)!==0x4d454631||!n||n>4096||8+n>e.data.byteLength)throw Error("stream header");
        const s=JSON.parse(new TextDecoder("utf-8",{fatal:true}).decode(new Uint8Array(e.data,8,n)));
        if(!validStatus(s))throw Error("stream status");
        const hasImage=e.data.byteLength>8+n;
        if(hasImage&&(!s.connected||!s.frame_available))throw Error("unexpected image");
        if(powerSent){
          powerSent=false;
          set("power-receipt",s.power_request==="queued"?"Accepted by gateway; device completion not verified.":
             s.power_request==="busy"?"Another controller owns the session. Not sent.":
             s.power_request==="unavailable"?"Power request rejected. Not sent.":"Request outcome unknown. No automatic retry.");
        }
        render(s);
        controlAvailable=s.connected&&s.capabilities?.input===true;
        if(controlWanted && sentIntent===intent){
          if(s.control==="active"||s.control==="queue-full")controlActive=true;
          else releaseControl();
        }
        controlUI();
        if(s.control==="busy"&&sentIntent!==-1)set("control-state","Another controller owns the session");
        set("notice",s.source==="demo"?"Demonstration data - WebSocket":"Local USB observer - WebSocket");
        if(hasImage&&!paused){
          const png=new Uint8Array(e.data,8+n);
          if(png.length<8||png[0]!==137||png[1]!==80||png[2]!==78||png[3]!==71)throw Error("stream PNG");
          displayBlob(new Blob([png],{type:"image/png"}),s.frame_id);
          if(typeof $("frame").decode==="function")await $("frame").decode();
          if(!current())return;
        }
        credit();
      }catch(_){fallback()}
    };
    return true;
  }
  async function request(path, signal) {
    return fetch(path,{cache:"no-store",credentials:"omit",redirect:"error",signal});
  }
  async function poll(run) {
    if (run !== generation || !running) return;
    const active = new AbortController(); controller = active;
    const deadline = setTimeout(() => active.abort(), 5000);
    try {
      const res = await request("/api/v1/status",active.signal);
      if (run !== generation) return;
      if (res.status === 401 || res.status === 403) { end("Access denied by the local gateway."); return; }
      if (!res.ok) throw Error("Status unavailable");
      const s=await res.json();
      if (run !== generation) return;
      if (!validStatus(s)) throw Error("Unsupported status");
      render(s);
      if(s.capabilities?.websocket===true && stream(run))return;
      set("notice",s.source==="demo" ? "Demonstration data — no physical console." : "Local USB observer.");
      if (!paused && s.connected && s.frame_available && frameId !== s.frame_id) {
        const image=await request("/api/v1/frame.png",active.signal);
        if (run !== generation) return;
        if (image.status===401 || image.status===403) { end("Access denied by the local gateway.");return; }
        if (image.status===503) { clearFrame("Waiting for new session"); return; }
        if (!image.ok || image.headers.get("Content-Type") !== "image/png") throw Error("Snapshot unavailable");
        const e=image.headers.get("X-MEAPI-Epoch"), n=image.headers.get("X-MEAPI-Frame");
        if (e !== String(s.epoch) || n === null || !/^[0-9]+$/.test(n) || !Number.isSafeInteger(Number(n)) || Number(n)<s.frame_id) {
          clearFrame("Session changed; waiting for current frame"); return;
        }
        const blob=await image.blob();
        if (run !== generation || paused) return;
        displayBlob(blob,Number(n));
      }
    } catch (_) {
      if (run===generation) {clearStatus("Gateway unavailable");set("notice","Gateway unavailable. Retrying locally.");}
    } finally {
      clearTimeout(deadline);
      if (run===generation && running) {controller=null;if(!socket)timer=setTimeout(()=>poll(run),paused?1000:500);}
    }
  }
  function start() {
    if (running) return;
    end("Connecting...");
    running=true; streamTried=false; $("connect").disabled=true; $("disconnect").disabled=false; $("pause").disabled=false;
    poll(generation);
  }
  $("connect").addEventListener("click",start);
  $("disconnect").addEventListener("click",()=>end("Disconnected locally."));
  $("pause").addEventListener("click",()=>{paused=!paused;set("pause",paused?"Resume":"Pause");if(paused){releaseControl();cancelPower();set("frame-state","Paused");}else if(socket){const old=socket;socket=null;clearTimeout(streamDeadline);old.close();streamTried=false;stream(generation);}});
  for(const action of Object.keys(powerActions)){
    $("power-"+action).addEventListener("click",async()=>{
      if(!powerReady||!socket||paused||frameId===null||powerPending!==null||powerSent)return;
      const captured=epoch,capturedGeneration=generation,capturedSocket=socket;
      const accepted=window.ExobootUI?.confirmPower
        ? await window.ExobootUI.confirmPower(powerActions[action])
        : window.confirm(powerActions[action]+"? The console may disconnect.");
      if(!accepted)return;
      if(!powerReady||!socket||socket!==capturedSocket||generation!==capturedGeneration||paused||epoch!==captured||frameId===null||powerPending!==null||powerSent)return;
      releaseControl();powerPending={epoch:captured,action:Number(action),at:Date.now()};
      set("power-receipt","Waiting to submit confirmed request.");powerUI();
    });
  }
  $("control").addEventListener("click",()=>{
    if(controlWanted){releaseControl();return;}
    if(!controlAvailable||paused||frameId===null)return;
    intent++;controlWanted=true;claim=true;controlUI();$("frame").focus();
  });
  $("frame").addEventListener("click",e=>{
    if(!controlActive||paused)return;
    const r=$("frame").getBoundingClientRect();
    if(r.width<=0||r.height<=0||e.clientX<r.left||e.clientX>=r.right||e.clientY<r.top||e.clientY>=r.bottom)return;
    point=[Math.min(1279,Math.floor((e.clientX-r.left)*1280/r.width)),Math.min(719,Math.floor((e.clientY-r.top)*720/r.height))];
    $("frame").focus();
  });
  function keyEvent(e,down){
    if(!controlActive||paused)return;
    const aliases={Enter:"Return",Backspace:"BackSpace",ArrowUp:"Up",ArrowDown:"Down",ArrowLeft:"Left",ArrowRight:"Right"};
    const key=aliases[e.key]|| (e.key.length===1?e.key.toLowerCase():e.key);
    if(!allowedKeys.has(key))return;
    e.preventDefault();if(down)keys.add(key);else keys.delete(key);
  }
  $("frame").addEventListener("keydown",e=>keyEvent(e,true));
  $("frame").addEventListener("keyup",e=>keyEvent(e,false));
  $("frame").addEventListener("blur",e=>{
    if(e.relatedTarget===$("control")){keys.clear();point=null;return;}
    releaseControl();
  });
  document.addEventListener?.("visibilitychange",()=>{if(document.hidden)releaseControl()});
  window.addEventListener("blur",releaseControl);
  // Changing views or opening a dialog never keeps hidden KVM input active.
  window.addEventListener("exoboot:contextchange",releaseControl);
  $("frame").addEventListener("error",()=>clearFrame("Invalid image"));
  window.addEventListener("pagehide",()=>end("Disconnected locally."));
  window.addEventListener("pageshow",e=>{if(e.persisted)start()});
  start();
})();
