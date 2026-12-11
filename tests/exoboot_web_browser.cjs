const {spawn}=require("node:child_process"),fs=require("node:fs"),os=require("node:os"),path=require("node:path"),assert=require("node:assert/strict");
const repo=path.resolve(__dirname,"..");
const profile=fs.mkdtempSync(path.join(os.tmpdir(),"exo-r53-edge-"));
const delay=ms=>new Promise(r=>setTimeout(r,ms));
async function until(fn){for(let i=0;i<100;i++){const v=await fn();if(v)return v;await delay(100)}throw Error("browser check timeout")}
(async()=>{
 let py,edge,ws;
 try{
  py=spawn("python",["-B","tools/exoboot/meapi_http.py","--demo","--port","0"],{cwd:repo,stdio:["ignore","pipe","ignore"]});
  let output="";py.stdout.on("data",d=>output+=d);
  const match=await until(()=>output.match(/Demo console: (http:\/\/127\.0\.0\.1:\d+\/)\r?\nBearer token: ([A-Za-z0-9_-]+)/));
  edge=spawn("C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe",["--headless=new","--disable-gpu","--no-first-run","--no-default-browser-check","--remote-debugging-port=0","--user-data-dir="+profile,"about:blank"],{stdio:"ignore"});
  const port=await until(()=>{try{return fs.readFileSync(path.join(profile,"DevToolsActivePort"),"utf8").split(/\r?\n/)[0]}catch{return null}});
  const tabs=await (await fetch("http://127.0.0.1:"+port+"/json/list")).json();
  const tab=tabs.find(t=>t.type==="page");assert.ok(tab);
  ws=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.addEventListener("open",r,{once:true});ws.addEventListener("error",j,{once:true})});
  let id=0;const pending=new Map();ws.addEventListener("message",e=>{const m=JSON.parse(e.data);if(pending.has(m.id)){const [r,j]=pending.get(m.id);pending.delete(m.id);m.error?j(Error(m.error.message)):r(m.result)}});
  const cdp=(method,params={})=>new Promise((r,j)=>{const n=++id;pending.set(n,[r,j]);ws.send(JSON.stringify({id:n,method,params}))});
  const ev=async expression=>(await cdp("Runtime.evaluate",{expression,returnByValue:true})).result?.value;
  await cdp("Page.navigate",{url:match[1]});
  await until(()=>ev('document.readyState==="complete" && !!document.getElementById("login")'));
  await ev('document.getElementById("token").value='+JSON.stringify(match[2])+'; document.getElementById("login").requestSubmit();');
  const v=await until(()=>ev('(()=>{const i=document.getElementById("frame");return i&&!i.hidden&&i.naturalWidth===1280&&i.naturalHeight===720})()'));
  assert.ok(v);
  assert.equal(await ev('document.getElementById("source").textContent'),"DEMO / synthetic");
  assert.equal(await ev('document.getElementById("token").value'),"");
  await cdp("Emulation.setDeviceMetricsOverride",{width:390,height:844,deviceScaleFactor:1,mobile:true});
  await delay(250);
  assert.ok(await ev('document.documentElement.scrollWidth <= innerWidth'));
  await ev('document.getElementById("disconnect").click()');
  assert.equal(await ev('document.getElementById("frame").hidden'),true);
  console.log("Edge headless: real local login, decoded 1280x720 PNG, 390px layout, disconnect PASS");
 }finally{
  if(ws)ws.close();if(edge)edge.kill();if(py)py.kill();
  await delay(300);
  try{fs.rmSync(profile,{recursive:true,force:true})}catch{}
 }
})().catch(e=>{console.error(e.message);process.exitCode=1});
