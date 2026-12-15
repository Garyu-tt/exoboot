/* SPDX-License-Identifier: GPL-2.0-only */
import {wizardSnapshot,emcSnapshot} from '../../tools/asmodeus/legacy_evidence.mjs';
function runTests(){
  let checks=0;
  const check=(x)=>{if(!x)throw Error("failed at "+checks);checks++};
  const rejects=(f)=>{let rejected=false;try{f()}catch{rejected=true}check(rejected)};
  const w="\uFEFF; note\r\n[Meta]\r\nrevision=mariko\r\nkipver=27\r\nextra=foo\r\n[Fields]\r\n1=auto\r\n2=0\r\n3=\r\n";
  const a=wizardSnapshot(w);
  check(a.document.original===w);check(a.revision==="mariko");check(a.layout==="27");check(a.fields.get("1")==="auto");check(a.fields.get("2")==="0");check(a.fields.get("3")==="");check(!a.fields.has("4"));check(a.document.sections.get("Meta").get("extra")==="foo");check(!a.applicable);
  for(const revision of ["erista","mariko"])for(const layout of ["27","imported","unknown"]){
    const x=wizardSnapshot(`[Meta]\nrevision=${revision}\nkipver=${layout}\n[Fields]\nopaque=x=y\n`);
    check(x.revision===revision);check(x.layout===layout);check(x.fields.get("opaque")==="x=y");check(!x.applicable);
  }
  for(const input of ["","[Meta]\nrevision=bad\nkipver=27\n[Fields]","[Meta]\nrevision=mariko\n[Fields]","[Meta]\nrevision=mariko\nkipver=27","[x]\na=1\na=2","[x]\n[x]","[x","foo","=x","a=\0","x".repeat(1048577)])rejects(()=>wizardSnapshot(input));
  const e="[1600CL8]\neVDQ=0\nRP=auto\n[1331CL12]\neVD2=123\n[future]\nunknown=1\n[900CL9]\nX=Y\n";
  const b=emcSnapshot(e);
  check(b.document.original===e);check(b.profiles.length===2);check(b.profiles[0].name==="1600CL8");check(b.profiles[0].mhzLabel===1600);check(b.profiles[0].balanceLabel===0);check(b.profiles[0].vddq==="0");check(b.profiles[0].vdd2===null);check(b.profiles[0].entries.get("RP")==="auto");check(b.profiles[1].mhzLabel===1331);check(b.profiles[1].balanceLabel===2);check(b.profiles[1].vdd2==="123");check(b.unknown.join(",")==="future,900CL9");check(!b.applicable);
  rejects(()=>emcSnapshot("[1600CL8]\neVDQ=1\neVDQ=2"));
  for(let cl=8;cl<=22;cl+=2){const x=emcSnapshot(`[1600CL${cl}]\neVDQ=auto`);check(x.profiles[0].balanceLabel===(cl-8)/2);check(x.profiles[0].vddq==="auto")}
  return checks;
}
console.log(`ASMODEUS R03: ${runTests()} checks PASS`);
