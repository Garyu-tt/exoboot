"use strict";
(() => {
  const $ = id => document.getElementById(id);
  let running = false, generation = 0, timer = null, controller = null;
  let socket = null, streamTried = false, streamDeadline = null;
  let paused = false, epoch = null, frameId = null, objectURL = null;
  const fields = ["epoch", "frame-id", "age", "capture", "payload"];
  const value = (v, unit = "") => Number.isFinite(v) ? v.toLocaleString() + unit : "вЂ”";
  const set = (id, text) => { $(id).textContent = text; };
  function clearFrame(message) {
    $("frame").hidden = true; $("frame").removeAttribute("src");
    if (objectURL) URL.revokeObjectURL(objectURL);
    objectURL = null; frameId = null;
    $("placeholder").hidden = false; set("placeholder", message); set("frame-state", "No frame");
  }
  function clearStatus(message) {
    epoch = null; clearFrame(message);
    for (const id of fields) set(id, "вЂ”");
    set("source", "No session"); set("connection", "Offline");
    $("connection").dataset.online = "false";
    $("capabilities").replaceChildren();
  }
  function end(message) {
    generation++; running = false; paused = false;
    clearTimeout(timer); timer = null;
    if (controller) controller.abort(); controller = null;
    clearTimeout(streamDeadline); streamDeadline=null;
    if(socket){const old=socket;socket=null;old.close();}
    $("connect").disabled = false;
    $("disconnect").disabled = true; $("pause").disabled = true; set("pause", "Pause");
    clearStatus(message); set("notice", message);
  }
  function validStatus(s) {
    return s && s.api_version === 1 && typeof s.connected === "boolean" &&
      typeof s.frame_available === "boolean" && Number.isSafeInteger(s.epoch) && s.epoch >= 0 &&
      Number.isSafeInteger(s.frame_id) && s.frame_id >= 0 &&
      s.width === 1280 && s.height === 720 && ["demo","desktop-session"].includes(s.source);
  }
  function render(s) {
    if (epoch !== s.epoch || !s.connected || !s.frame_available) clearFrame(s.connected ? "Waiting for frame" : "Device disconnected");
    epoch = s.epoch;
    set("connection", s.connected ? "Connected" : "USB offline"); $("connection").dataset.online = String(s.connected);
    set("source", s.source === "demo" ? "DEMO / synthetic" : "DESKTOP SESSION");
    set("epoch", value(s.epoch)); set("frame-id", s.frame_available ? value(s.frame_id) : "вЂ”");
    set("age", value(s.frame_age_ms," ms")); set("capture",value(s.capture_ms," ms")); set("payload",value(s.wire_bytes," B"));
    const rows = [];
    for (const [key,label] of [["status","Status"],["snapshot","Screen"],["input","Input"],["power","Power"],["update","Update"],["websocket","WebSocket"]]) {
      const row=document.createElement("div"), dt=document.createElement("dt"), dd=document.createElement("dd");
      dt.textContent=label;dd.textContent=s.capabilities?.[key] === true ? "Available" : "Unavailable";
      row.append(dt,dd);rows.push(row);
    }
    $("capabilities").replaceChildren(...rows);
    if (s.frame_available && frameId !== null) set("frame-state", (paused ? "Paused В· " : "") + "Displayed frame " + frameId + (s.frame_age_ms > 3000 ? " В· stale source" : ""));
  }
  function displayBlob(blob,n) {
    if (!blob.size || blob.size>4*1024*1024) throw Error("Invalid image size");
    const next=URL.createObjectURL(blob);
    if (objectURL) URL.revokeObjectURL(objectURL);
    objectURL=next;frameId=n;
    $("frame").src=next;$("frame").hidden=false;$("placeholder").hidden=true;
    set("frame-state","Displayed frame "+frameId);
  }
  function stream(run) {
    if (streamTried || typeof WebSocket==="undefined") return false;
    streamTried=true;
    const ws=new WebSocket("ws://"+window.location.host+"/api/v1/stream");
    socket=ws;ws.binaryType="arraybuffer";
    const current=()=>socket===ws && run===generation && running;
    const fallback=()=>{
      if(!current())return;
      socket=null;clearTimeout(streamDeadline);streamDeadline=null;ws.close();
      clearStatus("Stream unavailable");set("notice","WebSocket unavailable; using HTTP.");
      timer=setTimeout(()=>poll(run),250);
    };
    function credit(){
      if(!current())return;
      clearTimeout(streamDeadline);
      streamDeadline=setTimeout(fallback,5000);
      ws.send(paused?"status":"next");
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
        render(s);set("notice",s.source==="demo"?"Demonstration data - WebSocket":"Local USB observer - WebSocket");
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
      set("notice",s.source==="demo" ? "Demonstration data вЂ” no physical console." : "Local USB observer.");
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
  $("pause").addEventListener("click",()=>{paused=!paused;set("pause",paused?"Resume":"Pause");if(paused)set("frame-state","Paused");else if(socket){const old=socket;socket=null;clearTimeout(streamDeadline);old.close();streamTried=false;stream(generation);}});
  $("frame").addEventListener("error",()=>clearFrame("Invalid image"));
  window.addEventListener("pagehide",()=>end("Disconnected locally."));
  window.addEventListener("pageshow",e=>{if(e.persisted)start()});
  start();
})();
