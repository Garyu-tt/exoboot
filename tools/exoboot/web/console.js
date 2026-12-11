"use strict";
(() => {
  const $ = id => document.getElementById(id);
  let token = "", generation = 0, timer = null, controller = null;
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
    generation++; token = ""; paused = false;
    clearTimeout(timer); timer = null;
    if (controller) controller.abort(); controller = null;
    $("token").value = ""; $("connect").disabled = false;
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
  async function request(path, signal) {
    return fetch(path,{headers:{Authorization:"Bearer "+token},cache:"no-store",credentials:"omit",redirect:"error",signal});
  }
  async function poll(run) {
    if (run !== generation || !token) return;
    const active = new AbortController(); controller = active;
    const deadline = setTimeout(() => active.abort(), 5000);
    try {
      const res = await request("/api/v1/status",active.signal);
      if (run !== generation) return;
      if (res.status === 401 || res.status === 403) { end("Access rejected. Enter a new local token."); return; }
      if (!res.ok) throw Error("Status unavailable");
      const s=await res.json();
      if (run !== generation) return;
      if (!validStatus(s)) throw Error("Unsupported status");
      render(s);
      set("notice",s.source==="demo" ? "Demonstration data вЂ” no physical console." : "Authenticated local observer.");
      if (!paused && s.connected && s.frame_available && frameId !== s.frame_id) {
        const image=await request("/api/v1/frame.png",active.signal);
        if (run !== generation) return;
        if (image.status===401 || image.status===403) { end("Access rejected. Enter a new local token.");return; }
        if (image.status===503) { clearFrame("Waiting for new session"); return; }
        if (!image.ok || image.headers.get("Content-Type") !== "image/png") throw Error("Snapshot unavailable");
        const e=image.headers.get("X-MEAPI-Epoch"), n=image.headers.get("X-MEAPI-Frame");
        if (e !== String(s.epoch) || n === null || !/^[0-9]+$/.test(n) || !Number.isSafeInteger(Number(n)) || Number(n)<s.frame_id) {
          clearFrame("Session changed; waiting for current frame"); return;
        }
        const blob=await image.blob();
        if (run !== generation || paused) return;
        if (!blob.size || blob.size>4*1024*1024) throw Error("Invalid image size");
        const next=URL.createObjectURL(blob);
        if (objectURL) URL.revokeObjectURL(objectURL);
        objectURL=next;frameId=Number(n);
        $("frame").src=next;$("frame").hidden=false;$("placeholder").hidden=true;
        set("frame-state","Displayed frame "+frameId);
      }
    } catch (_) {
      if (run===generation) {clearStatus("Gateway unavailable");set("notice","Gateway unavailable. Retrying locally.");}
    } finally {
      clearTimeout(deadline);
      if (run===generation && token) {controller=null;timer=setTimeout(()=>poll(run),paused?1000:500);}
    }
  }
  $("login").addEventListener("submit",e=>{
    e.preventDefault();const next=$("token").value.trim();
    if (next.length<32 || next.length>128) return;
    end("ConnectingвЂ¦");token=next;$("connect").disabled=true;$("disconnect").disabled=false;$("pause").disabled=false;
    poll(generation);
  });
  $("disconnect").addEventListener("click",()=>end("Disconnected locally."));
  $("pause").addEventListener("click",()=>{paused=!paused;set("pause",paused?"Resume":"Pause");if(paused)set("frame-state","Paused");});
  $("frame").addEventListener("error",()=>clearFrame("Invalid image"));
  window.addEventListener("pagehide",()=>end("Disconnected locally."));
})();
