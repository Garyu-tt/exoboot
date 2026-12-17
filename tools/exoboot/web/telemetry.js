"use strict";
(() => {
  const $ = id => document.getElementById(id);
  const t = value => window.ExobootText?.t(value) ?? value;
  const grid = $("telemetry-grid"), status = $("telemetry-state");
  const interval = $("telemetry-interval"), exportButton = $("telemetry-export");
  if (!grid || !status || !interval || !exportButton) return;
  let schema = null, epoch = null, rows = new Map(), timer, active = null, generation = 0;
  const names = ["SoC temperature","Battery voltage","Battery current","Battery net power",
    "Last UI work","PCB temperature","CPU clock","System clock","EMC clock",
    "Fan command","Fan tachometer","Firmware heap used","Firmware heap span","Configured DRAM","VPR",
    "SD capacity","eMMC user capacity","SD logical read","SD logical write","eMMC logical read","eMMC logical write",
    "Passive USB RX","Passive USB TX","USB bulk poll failures","Sampler last elapsed","Sampler peak elapsed","Sampler budget overruns",
    "ACTMON CPU weighted count","ACTMON MC weighted count","Status task elapsed share","ACTMON BPMP weighted count"];
  const units = ["°C","mV","mA","W","ms","°C","MHz","MHz","MHz",
    "%","RPM","KiB","KiB","MiB","MiB","MiB","MiB","KiB/s","KiB/s","KiB/s","KiB/s","B/s","B/s","count","ms","ms","count","count","count","%","count"];
  const namesRu=["Температура SoC","Напряжение батареи","Ток батареи","Мощность батареи",
    "Последняя работа UI","Температура платы","Частота CPU","Частота системы","Частота EMC",
    "Команда вентилятора","Обороты вентилятора","Занято в куче прошивки","Размер кучи прошивки","Настроенная DRAM","VPR",
    "Объём SD","Пользовательский объём eMMC","Чтение SD","Запись SD","Чтение eMMC","Запись eMMC",
    "Пассивный USB RX","Пассивный USB TX","Ошибки опроса USB bulk","Последний опрос","Пиковое время опроса","Превышения бюджета опроса",
    "Взвешенный счётчик ACTMON CPU","Взвешенный счётчик ACTMON MC","Доля задачи состояния","Взвешенный счётчик ACTMON BPMP"];
  const metricName=id=>window.ExobootText?.language==="ru"?namesRu[id]:names[id];
  function statusText(message){status.dataset.english=message;status.textContent=t(message);}
  const resizeObserver=typeof ResizeObserver!=="undefined"?new ResizeObserver(entries=>{
    for(const item of entries)for(const row of rows.values())if(row.canvas===item.target)graph(row);
  }):null;
  function clear(message) {
    resizeObserver?.disconnect();
    epoch=null; schema=null; rows.clear(); grid.replaceChildren(); statusText(message);
    exportButton.disabled=true;
  }
  function graph(row) {
    const c=row.canvas, ctx=c.getContext("2d"); if(!ctx)return;
    const rect=c.getBoundingClientRect(); if(rect.width<=0)return;
    const dpr=Math.min(3,window.devicePixelRatio||1), w=rect.width,h=60;
    const pixelW=Math.max(1,Math.round(w*dpr)),pixelH=Math.round(h*dpr);
    if(c.width!==pixelW||c.height!==pixelH){c.width=pixelW;c.height=pixelH;}
    ctx.setTransform(dpr,0,0,dpr,0,0);ctx.clearRect(0,0,w,h);
    const theme=getComputedStyle(document.documentElement);
    const samples=row.history, finite=samples.filter(s=>Number.isFinite(s.value));
    if(!finite.length)return;
    const min=Math.min(...finite.map(s=>s.value)),max=Math.max(...finite.map(s=>s.value));
    const span=Math.max(max-min,Math.abs(max)*0.02,0.01), low=min-(span-(max-min))/2;
    // Preserve gaps in unavailable samples for both the trace and its fill.
    const segments=[];let segment=[];
    for(let i=0;i<samples.length;i++){
      if(!Number.isFinite(samples[i].value)){if(segment.length)segments.push(segment);segment=[];continue;}
      segment.push([4+i*(w-8)/Math.max(1,samples.length-1),h-5-(samples[i].value-low)*(h-10)/span]);
    }
    if(segment.length)segments.push(segment);
    ctx.fillStyle=theme.getPropertyValue("--graph-fill").trim()||theme.getPropertyValue("--active").trim();
    for(const points of segments){
      if(points.length<2)continue;
      ctx.beginPath();ctx.moveTo(points[0][0],h-5);
      for(const [x,y]of points)ctx.lineTo(x,y);
      ctx.lineTo(points[points.length-1][0],h-5);ctx.closePath();ctx.fill();
    }
    ctx.strokeStyle=theme.getPropertyValue("--border").trim();ctx.lineWidth=1;ctx.beginPath();
    for(let i=1;i<4;i++){const y=i*h/4;ctx.moveTo(0,y);ctx.lineTo(w,y)}ctx.stroke();
    ctx.strokeStyle=theme.getPropertyValue("--graph-line").trim()||theme.getPropertyValue("--mint").trim();
    ctx.fillStyle=ctx.strokeStyle;ctx.lineWidth=2;ctx.beginPath();
    for(const points of segments){
      ctx.moveTo(points[0][0],points[0][1]);
      for(let i=1;i<points.length;i++)ctx.lineTo(points[i][0],points[i][1]);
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
    card.className="telemetry-card"; title.textContent=metricName(id); value.textContent="—";
    state.className="muted";canvas.width=300;canvas.height=90;
    canvas.setAttribute("aria-label",metricName(id));
    card.append(title,value,state,canvas);grid.append(card);
    const row={title,value,state,canvas,rawState:"unobserved",history:[]};rows.set(id,row);if(resizeObserver)resizeObserver.observe(canvas);return row;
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
    if(!s){statusText("Telemetry unavailable or expired");exportButton.disabled=true;
      for(const row of rows.values()){row.value.textContent="—";row.rawState="No current sample";row.state.textContent=t(row.rawState)}return}
    statusText("Device telemetry · cached "+Math.max(0,Math.round(data.age_ms/1000))+" s ago");
    for(const m of s.metrics){
      const row=rows.get(m.id)||create(m.id);
      row.value.textContent=m.state==="valid"?m.value.toLocaleString(undefined,{maximumFractionDigits:2})+" "+units[m.id]:"—";
      row.rawState=m.state;row.state.textContent=t(m.state);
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
  window.addEventListener("exoboot:themechange",()=>{for(const row of rows.values())graph(row)});
  window.addEventListener("exoboot:languagechange",()=>{status.textContent=t(status.dataset.english||"");for(const [id,row] of rows){row.title.textContent=metricName(id);row.canvas.setAttribute("aria-label",metricName(id));row.state.textContent=t(row.rawState);}});
  restart();
})();
