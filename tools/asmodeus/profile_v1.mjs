/* SPDX-License-Identifier: GPL-2.0-only */
import {wizardSnapshot, emcSnapshot} from './legacy_evidence.mjs';

// ASMODEUS v1 evidence envelope. Never an executable hardware profile.
const FORMAT = 'asmodeus.profile';
const VERSION = 1;
const MAX_JSON = 24 * 1024 * 1024;

function value(raw) {
  if (raw === null) return {state:'missing', raw:null};
  if (raw === 'auto') return {state:'auto-label', raw};
  return {state:'opaque', raw};
}

function entries(map) {
  return Array.from(map, ([key, raw]) => ({key, ...value(raw)}));
}

function buildProfile(wizardText, emcText = null) {
  const w = wizardSnapshot(wizardText);
  const e = emcText === null ? null : emcSnapshot(emcText);
  const issues = ['hardware-unverified','layout-unverified','legacy-values-unresolved'];
  if (!e) issues.push('emc-source-missing');
  else issues.push('source-pair-unverified');
  const seen = new Set();
  const memory = (e?.profiles ?? []).map(p => {
    const key = `${p.mhzLabel}:${p.balanceLabel}`;
    if (seen.has(key) && !issues.includes('emc-label-conflict')) issues.push('emc-label-conflict');
    seen.add(key);
    return {sourceSection:p.name, frequencyLabelMHz:p.mhzLabel,
      balanceLabel:p.balanceLabel, rateKHz:null,
      vddq:value(p.vddq), vdd2:value(p.vdd2), entries:entries(p.entries)};
  });
  if (e?.unknown.length) issues.push('unrecognized-emc-section');
  return {format:FORMAT, version:VERSION, status:'evidence-only', applicable:false,
    identity:{declaredSoc:w.revision, dramId:null, sourceLayout:w.layout},
    sources:{wizard:wizardText, emc:emcText},
    bootFields:entries(w.fields), memory, unknownEmcSections:e?.unknown ?? [], issues};
}

function encodeProfile(profile) {
  if (!profile || profile.format !== FORMAT || profile.version !== VERSION ||
      !profile.sources) throw Error('unsupported profile');
  const canonical = buildProfile(profile.sources.wizard, profile.sources.emc);
  if (JSON.stringify(profile) !== JSON.stringify(canonical)) throw Error('noncanonical or inconsistent profile');
  return JSON.stringify(canonical);
}

function decodeProfile(text) {
  if (typeof text !== 'string' || text.length > MAX_JSON) throw Error('invalid envelope');
  const parsed = JSON.parse(text);
  const canonical = encodeProfile(parsed);
  // Canonical wire text prevents duplicate JSON keys and silent normalization.
  if (text !== canonical) throw Error('noncanonical wire format');
  return parsed;
}

export {buildProfile, encodeProfile, decodeProfile};
