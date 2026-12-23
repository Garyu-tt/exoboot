/* SPDX-License-Identifier: GPL-2.0-only */
// Offline evidence only; no KIP or hardware access.
function parseLegacy(text) {
  if(typeof text!=="string" || text.length>1048576 || text.includes("\0")) throw Error("invalid input");
  const sections=new Map();
  let section="";
  sections.set(section,new Map());
  for(const original of text.replace(/^\uFEFF/,"").split(/\r\n|\n|\r/)){
    const line=original.trim();
    if(!line || /^[;#]/.test(line)) continue;
    if(line.startsWith("[")){
      const m=/^\[([^\[\]]+)\]$/.exec(line);
      if(!m || !m[1].trim()) throw Error("invalid section");
      section=m[1].trim();
      if(sections.has(section)) throw Error("duplicate section");
      sections.set(section,new Map());
      continue;
    }
    const pos=line.indexOf("=");
    if(pos<1) throw Error("invalid entry");
    const key=line.slice(0,pos).trim(),value=line.slice(pos+1).trim();
    if(!key || sections.get(section).has(key)) throw Error("duplicate or empty key");
    sections.get(section).set(key,value);
  }
  return {original:text,sections};
}

function wizardSnapshot(text) {
  const doc=parseLegacy(text);
  const meta=doc.sections.get("Meta");
  const fields=doc.sections.get("Fields");
  const revision=meta?.get("revision"),layout=meta?.get("kipver");
  if(!["erista","mariko"].includes(revision)||!layout||!fields) throw Error("unidentified wizard snapshot");
  return {kind:"wizard-evidence",revision,layout,fields,document:doc,applicable:false};
}

function emcSnapshot(text) {
  const document=parseLegacy(text),profiles=[],unknown=[];
  for(const [name,entries] of document.sections){
    const match=/^([0-9]{1,9})CL([0-9]{1,9})$/.exec(name);
    if(!match){if(name||entries.size)unknown.push(name);continue;}
    const mhzLabel=Number(match[1]),clLabel=Number(match[2]);
    if(!mhzLabel||clLabel<8||clLabel%2) {unknown.push(name);continue;}
    profiles.push({name,mhzLabel,balanceLabel:(clLabel-8)/2,
      vddq:entries.has("eVDQ")?entries.get("eVDQ"):null,
      vdd2:entries.has("eVD2")?entries.get("eVD2"):null,entries});
  }
  return {kind:"emc-evidence",document,profiles,unknown,applicable:false};
}

export {parseLegacy,wizardSnapshot,emcSnapshot};
