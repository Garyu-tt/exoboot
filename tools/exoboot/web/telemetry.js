"use strict";
(() => {
  const $ = id => document.getElementById(id);
  const grid = $("telemetry-grid"), status = $("telemetry-state");
  const interval = $("telemetry-interval"), exportButton = $("telemetry-export");
  if (!grid || !status || !interval || !exportButton) return;
  let schema = null, epoch = null, rows = new Map(), timer, active = null, generation = 0;
  const runtimeGrid=$("runtime-grid"), runtimeState=$("runtime-state");
  const runtimeFields={calls:"Runner calls",retired:"Guest instructions",native_blocks:"Native blocks",
    cache_hits:"Successful cache hits",hit_attempts:"Hit attempts",miss_attempts:"Miss attempts",
    emitted_blocks:"Emitted blocks",emitted_bytes:"Emitted bytes",replaced_slots:"Replaced slots",
    full_syncs:"Full cache syncs",short_syncs:"Short ISB syncs",occupied_slots:"Occupied slots",
    resident_code_bytes:"Resident code bytes",peak_slots:"Peak occupied slots",peak_code_bytes:"Peak code bytes"};
  const historyGrid=$("runtime-history-grid"),historyState=$("runtime-history-state");
  const timingGrid=$("runtime-timing-grid"),timingState=$("runtime-timing-state");
  function clearRuntime(message){
    if(timingGrid&&timingState){timingGrid.replaceChildren();timingState.textContent="No verified stage timing"}
    if(historyGrid&&historyState){historyGrid.replaceChildren();historyState.textContent="No retained history"}
    if(runtimeGrid&&runtimeState){runtimeGrid.replaceChildren();runtimeState.textContent=message}
  }
  function renderRuntime(data){
    clearRuntime(data.runtime_profile_enabled?"No verified terminal receipt":"Diagnostic polling disabled");
    if(!runtimeGrid||!runtimeState)return;
    const p=data.runtime_profile;
    if(!data.runtime_profile_enabled||!p||p.source!=="authenticated-meapi-terminal-receipt"||
      p.run_id!==1||!["bfb110761c61edf4eecc09a7b470040e9e8704d3c3967026eb0de6009142e493","1d6529f6ab67fa009cf55bf983806748eee04e61ff5a29a63809a91f0e39c530","ec7f392411fddfecade3e280ab75f665ffefd5aad5cb470e05c3f2c9406cd62c"].includes(p.runtime_sha256)||
      !/^[0-9a-f]{64}$/.test(p.extension_sha256)||!p.counters)return;
    for(const k of Object.keys(runtimeFields)){
      const v=p.counters[k];
      if(typeof v!=="string"||! /^(0|[1-9][0-9]{0,19})$/.test(v)||BigInt(v)>18446744073709551615n)return;
    }
    const percent=p.hit_attempt_percent;
    if(percent!==null&&(!Number.isFinite(percent)||percent<0||percent>100))return;
    runtimeState.textContent="Completed job "+p.run_id+" · verified receipt · not live";
    function item(name,value){
      const card=document.createElement("article"),title=document.createElement("h3"),val=document.createElement("strong");
      card.className="telemetry-card";title.textContent=name;val.textContent=value;card.append(title,val);runtimeGrid.append(card);
    }
    item("Hit attempt ratio",percent===null?"N/A":percent.toFixed(2)+"%");
    for(const [k,name] of Object.entries(runtimeFields))item(name,BigInt(p.counters[k]).toLocaleString());
    if(p.runtime_sha256==="1d6529f6ab67fa009cf55bf983806748eee04e61ff5a29a63809a91f0e39c530")renderHistory(p.history);
    if(p.runtime_sha256==="ec7f392411fddfecade3e280ab75f665ffefd5aad5cb470e05c3f2c9406cd62c")renderTiming(p.timing);
  }
  function renderTiming(t){
    if(!timingGrid||!timingState||!t||t.source!=="device-reported-terminal-stage-timing"||
       t.calibrated!==false||!Array.isArray(t.stages)||t.stages.length!==4)return;
    const names=["Lift x86 to IR","Emit ARM64","Cache sync","Execute ARM64"];
    const expected=["lift","emit","sync","execute"];
    for(let i=0;i<4;i++){
      const s=t.stages[i];
      if(!s||s.stage!==expected[i]||typeof s.ticks!=="string"||typeof s.samples!=="string"||
         !/^(0|[1-9][0-9]{0,19})$/.test(s.ticks)||!/^(0|[1-9][0-9]{0,19})$/.test(s.samples)||
         BigInt(s.ticks)>18446744073709551615n||BigInt(s.samples)>18446744073709551615n||
         !Number.isFinite(s.elapsed_us)||s.elapsed_us<0||
         (s.mean_us!==null&&(!Number.isFinite(s.mean_us)||s.mean_us<0))||
         (s.measured_share_percent!==null&&(!Number.isFinite(s.measured_share_percent)||s.measured_share_percent<0||s.measured_share_percent>100)))return;
    }
    timingState.textContent="Completed job · shares of measured stages only · timer overhead not calibrated";
    for(let i=0;i<4;i++){
      const s=t.stages[i],card=document.createElement("article"),title=document.createElement("h3"),
        bar=document.createElement("progress"),note=document.createElement("small");
      card.className="telemetry-card";title.textContent=names[i];bar.max=100;
      if(s.measured_share_percent!==null)bar.value=s.measured_share_percent;
      else bar.hidden=true;
      bar.setAttribute("aria-label",names[i]+" measured share");
      note.textContent=(s.measured_share_percent===null?"N/A":s.measured_share_percent.toFixed(2)+"%")+" · "+
        s.elapsed_us.toLocaleString()+" us · "+BigInt(s.samples).toLocaleString()+" samples";
      card.append(title,bar,note);timingGrid.append(card);
    }
  }
  function renderHistory(h){
    if(!historyGrid||!historyState||!h||h.source!=="device-reported-post-job-history"||
       !Array.isArray(h.samples)||h.samples.length<1||h.samples.length>32)return;
    const rows=h.samples;
    for(let i=0;i<rows.length;i++){
      const p=rows[i];
      if(!p||!Number.isFinite(p.elapsed_seconds)||p.elapsed_seconds<0||
         (i&&p.elapsed_seconds<rows[i-1].elapsed_seconds)||
         !Number.isSafeInteger(p.sequence)||p.sequence<2||(i&&p.sequence<=rows[i-1].sequence)||
         !Number.isInteger(p.occupied_slots)||p.occupied_slots<0||p.occupied_slots>128||
         !Number.isInteger(p.resident_code_bytes)||p.resident_code_bytes<0||p.resident_code_bytes>8388608||
         (p.guest_ips!==null&&(!Number.isFinite(p.guest_ips)||p.guest_ips<0))||
         (p.hit_attempt_percent!==null&&(!Number.isFinite(p.hit_attempt_percent)||p.hit_attempt_percent<0||p.hit_attempt_percent>100)))return;
    }
    historyState.textContent=rows.length+" retained snapshots · post-job history · not live";
    for(const [key,name,fixedMax] of [["guest_ips","Guest instructions/s",0],["hit_attempt_percent","Cache hit attempts (%)",100],["occupied_slots","Occupied slots / 128",128],["resident_code_bytes","Resident bytes / 8 MiB",8388608]]){
      const card=document.createElement("article"),title=document.createElement("h3"),c=document.createElement("canvas"),note=document.createElement("small");
      card.className="telemetry-card";title.textContent=name;c.width=300;c.height=100;c.setAttribute("aria-label",name+" versus elapsed seconds");
      const valid=rows.filter(p=>p[key]!==null),max=fixedMax||Math.max(1,...valid.map(p=>p[key]));
      const duration=rows[rows.length-1].elapsed_seconds,span=Math.max(duration,0.000001);
      const ctx=c.getContext("2d");
      if(ctx){
        ctx.strokeStyle="#34414b";ctx.beginPath();ctx.moveTo(4,4);ctx.lineTo(4,95);ctx.lineTo(296,95);ctx.stroke();
        ctx.strokeStyle="#72d6ce";ctx.fillStyle="#72d6ce";ctx.lineWidth=2;
        let previous=null;
        for(const p of rows){
          if(p[key]===null){previous=null;continue}
          const x=4+292*p.elapsed_seconds/span,y=95-90*p[key]/max;
          if(previous){ctx.beginPath();ctx.moveTo(...previous);ctx.lineTo(x,y);ctx.stroke()}
          ctx.beginPath();ctx.arc(x,y,2.5,0,Math.PI*2);ctx.fill();previous=[x,y];
        }
      }
      note.textContent=valid.length? "0–"+max.toLocaleString()+" · "+duration.toFixed(3)+" s":"No interval available";
      card.append(title,c,note);historyGrid.append(card);
    }
  }
  const names = ["SoC temperature","Battery voltage","Battery current","Battery net power",
    "Last UI work","PCB temperature","CPU clock","System clock","EMC clock",
    "Fan command","Fan tachometer","Firmware heap used","Firmware heap span","Configured DRAM","VPR",
    "SD capacity","eMMC user capacity","SD logical read","SD logical write","eMMC logical read","eMMC logical write",
    "Passive USB RX","Passive USB TX","USB bulk poll failures","Sampler last elapsed","Sampler peak elapsed","Sampler budget overruns",
    "ACTMON CPU weighted count","ACTMON MC weighted count","Status task elapsed share","ACTMON BPMP weighted count"];
  const units = ["°C","mV","mA","W","ms","°C","MHz","MHz","MHz",
    "%","RPM","KiB","KiB","MiB","MiB","MiB","MiB","KiB/s","KiB/s","KiB/s","KiB/s","B/s","B/s","count","ms","ms","count","count","count","%","count"];
  function clear(message) {
    epoch=null; schema=null; rows.clear(); grid.replaceChildren(); status.textContent=message;
    exportButton.disabled=true;
    clearRuntime(message);
  }
  function graph(row) {
    const c=row.canvas, ctx=c.getContext("2d"); if(!ctx)return;
    const w=c.width,h=c.height; ctx.clearRect(0,0,w,h);
    const samples=row.history, finite=samples.filter(s=>Number.isFinite(s.value));
    if(!finite.length)return;
    const min=Math.min(...finite.map(s=>s.value)),max=Math.max(...finite.map(s=>s.value));
    const span=Math.max(max-min,Math.abs(max)*0.02,0.01), low=min-(span-(max-min))/2;
    ctx.strokeStyle="#34414b";ctx.lineWidth=1;ctx.beginPath();
    for(let i=1;i<4;i++){const y=i*h/4;ctx.moveTo(0,y);ctx.lineTo(w,y)}ctx.stroke();
    ctx.strokeStyle="#72d6ce";ctx.fillStyle="#72d6ce";ctx.lineWidth=2;
    ctx.beginPath();let previous=false;
    for(let i=0;i<samples.length;i++){
      const s=samples[i],x=4+i*(w-8)/Math.max(1,samples.length-1);
      if(!Number.isFinite(s.value)){previous=false;continue}
      const y=h-5-(s.value-low)*(h-10)/span;
      if(previous)ctx.lineTo(x,y);else ctx.moveTo(x,y);
      previous=true;
    }
    ctx.stroke();
    const last=samples[samples.length-1];
    if(Number.isFinite(last.value)){
      const x=4+(samples.length-1)*(w-8)/Math.max(1,samples.length-1);
      const y=h-5-(last.value-low)*(h-10)/span;
      ctx.beginPath();ctx.arc(x,y,3,0,Math.PI*2);ctx.fill();
    }
  }
  function create(id) {
    const card=document.createElement("article"), title=document.createElement("h3");
    const value=document.createElement("strong"), state=document.createElement("small"), canvas=document.createElement("canvas");
    card.className="telemetry-card"; title.textContent=names[id]; value.textContent="N/A";
    state.className="muted";canvas.width=300;canvas.height=90;
    canvas.setAttribute("aria-label",names[id]+" recent observations");
    card.append(title,value,state,canvas);grid.append(card);
    const row={value,state,canvas,history:[]};rows.set(id,row);return row;
  }
  function validate(data) {
    if(!data || data.api_version!==1 || !Number.isSafeInteger(data.epoch) || data.epoch<0 ||
      typeof data.available!=="boolean")throw Error("Invalid telemetry response");
    if(!data.available)return null;
    const s=data.snapshot;
    if(!s || ![1,2,3,4].includes(s.version) || !Number.isInteger(s.device_ms) || s.device_ms<0 || s.device_ms>0xffffffff ||
      !Array.isArray(s.metrics) || s.metrics.length!==(s.version===1?9:s.version===2?27:s.version===3?30:names.length))throw Error("Invalid telemetry schema");
    for(let i=0;i<s.metrics.length;i++){
      const m=s.metrics[i];
      if(!m || m.id!==i || !["unobserved","valid","failed","stale"].includes(m.state) ||
        !Number.isInteger(m.at_ms) || m.at_ms<0 || m.at_ms>0xffffffff ||
        (m.state==="valid"?!Number.isFinite(m.value):m.value!==null))throw Error("Invalid metric");
    }
    return s;
  }
  function render(data,s) {
    if(epoch!==data.epoch || (s && schema!==s.version)){clear("New device session or schema");epoch=data.epoch;schema=s?.version??null}
    renderRuntime(data);
    if(!s){status.textContent="Telemetry unavailable or expired";exportButton.disabled=true;
      for(const row of rows.values()){row.value.textContent="N/A";row.state.textContent="No current sample"}return}
    status.textContent="Device telemetry · cached "+Math.max(0,Math.round(data.age_ms/1000))+" s ago";
    for(const m of s.metrics){
      const row=rows.get(m.id)||create(m.id);
      row.value.textContent=m.state==="valid"?m.value.toLocaleString(undefined,{maximumFractionDigits:2})+" "+units[m.id]:"N/A";
      row.state.textContent=m.state;
      const prev=row.history[row.history.length-1];
      if(m.state!=="unobserved"&&(!prev||prev.at!==m.at_ms||prev.state!==m.state)){
        row.history.push({at:m.at_ms,state:m.state,value:m.value});
        if(row.history.length>60)row.history.shift();
      }
      graph(row);
    }
    exportButton.disabled=![...rows.values()].some(row=>row.history.length);
  }
  function connected(){return $("connection")?.dataset.online==="true"}
  async function poll(run){
    if(run!==generation)return;
    if(!connected()){clear("Waiting for device telemetry");}
    else{
      const ctl=new AbortController();active=ctl;
      const deadline=setTimeout(()=>ctl.abort(),4000);
      try{
        const r=await fetch("/api/v1/telemetry",{cache:"no-store",credentials:"omit",redirect:"error",signal:ctl.signal});
        if(!r.ok)throw Error("Telemetry unavailable");
        const data=await r.json(), s=validate(data);
        if(run===generation&&connected())render(data,s);
      }catch(_){if(run===generation){clear("Telemetry unavailable")}}
      finally{clearTimeout(deadline);if(active===ctl)active=null}
    }
    if(run===generation)timer=setTimeout(()=>poll(run),Number(interval.value)*1000);
  }
  function restart(){generation++;clearTimeout(timer);if(active)active.abort();poll(generation)}
  interval.addEventListener("change",restart);
  exportButton.addEventListener("click",()=>{
    if(epoch===null||!connected())return;
    const lines=["epoch,metric_id,metric,device_ms,state,value,unit"];
    for(const [id,row] of rows)for(const s of row.history)
      lines.push([epoch,id,names[id],s.at,s.state,s.value??"",units[id]].join(","));
    const url=URL.createObjectURL(new Blob([lines.join("\n")+"\n"],{type:"text/csv;charset=utf-8"}));
    const a=document.createElement("a");a.href=url;a.download="exoboot-telemetry.csv";a.click();
    setTimeout(()=>URL.revokeObjectURL(url),1000);
  });
  $("disconnect").addEventListener("click",()=>{clear("Disconnected");restart()});
  window.addEventListener("pagehide",()=>{generation++;clearTimeout(timer);if(active)active.abort();clear("Disconnected")});
  window.addEventListener("pageshow",e=>{if(e.persisted)restart()});
  restart();
})();
