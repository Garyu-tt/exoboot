/* SPDX-License-Identifier: GPL-2.0-only */
import assert from 'node:assert/strict';
import {buildProfile, encodeProfile, decodeProfile} from '../../tools/asmodeus/profile_v1.mjs';

let checks = 0;
function check(v) { assert.ok(v); checks++; }
function rejects(f) { assert.throws(f); checks++; }
const wizard = '[Meta]\nrevision=mariko\nkipver=imported\n[Fields]\n1=0\n2=auto\n3=\nfuture=x=y\n';
const emc = '[1600CL8]\neVDQ=0\nRP=auto\n[1331CL12]\neVD2=\n[unknown]\nx=y\n';
const p = buildProfile(wizard, emc);
check(p.format === 'asmodeus.profile'); check(p.version === 1);
check(p.status === 'evidence-only' && !p.applicable);
check(p.identity.declaredSoc === 'mariko' && p.identity.dramId === null);
check(p.identity.sourceLayout === 'imported');
check(p.bootFields[0].state === 'opaque' && p.bootFields[0].raw === '0');
check(p.bootFields[1].state === 'auto-label');
check(p.bootFields[2].raw === ''); check(p.bootFields[3].raw === 'x=y');
check(p.memory.length === 2); check(p.memory[0].rateKHz === null);
check(p.memory[0].vddq.raw === '0'); check(p.memory[0].vdd2.state === 'missing');
check(p.memory[1].vdd2.raw === ''); check(p.memory[1].balanceLabel === 2);
check(p.unknownEmcSections[0] === 'unknown');
check(p.issues.includes('source-pair-unverified'));
check(p.issues.includes('unrecognized-emc-section'));
check(p.sources.wizard === wizard && p.sources.emc === emc);
for (const revision of ['erista','mariko']) {
  for (const layout of ['27','imported','future']) {
    for (const source of [null,'',emc,'[1600CL8]\nx=1\n[01600CL08]\nx=2']) {
      const x = buildProfile(wizard.replace('mariko',revision).replace('imported',layout),source);
      const wire = encodeProfile(x);
      check(encodeProfile(decodeProfile(wire)) === wire);
      check(!x.applicable && x.identity.dramId === null);
      check(x.identity.declaredSoc === revision && x.identity.sourceLayout === layout);
      check(x.issues.includes('emc-source-missing') === (source === null));
      check(x.issues.includes('emc-label-conflict') === (source?.includes('01600') === true));
    }
  }
}
const wire = encodeProfile(p);
for (const mutate of [x=>x.version++, x=>x.applicable=true, x=>x.identity.dramId=0,
  x=>x.memory[0].rateKHz=1600000, x=>x.bootFields.pop(), x=>x.extra=1,
  x=>x.sources.wizard='', x=>x.issues=[], x=>x.memory[0].vddq.raw='1',
  x=>delete x.sources.emc]) {
  const x = JSON.parse(wire); mutate(x); rejects(()=>decodeProfile(JSON.stringify(x)));
}
rejects(()=>decodeProfile(' '+wire)); rejects(()=>decodeProfile(wire.replace('"version":1','"version":1,"version":1')));
rejects(()=>decodeProfile('null')); rejects(()=>decodeProfile('{'));
rejects(()=>buildProfile(wizard,'[1600CL8]\na=1\na=2'));
rejects(()=>buildProfile(wizard,'x'.repeat(1048577)));
rejects(()=>decodeProfile('x'.repeat(24*1024*1024+1)));
console.log(`ASMODEUS R04: ${checks} checks PASS`);
