/* SPDX-License-Identifier: GPL-2.0-only
 * Read-only presentation of the existing negotiated EXUI theme owner.
 * Reuses the reviewed snapshot/event codec; never persists console values.
 */
"use strict";
(() => {
  const wire = window.ExobootInterfaceWire;
  const status = document.getElementById("theme-state");
  const follow = document.getElementById("follow-console-theme");
  if (!wire || !status || !follow) return;
  const root = document.documentElement;
  const home = document.getElementById("home-theme");
  const shade = document.getElementById("shade-theme");
  // Renderer support is deliberately narrower than the owner's 30-field schema.
  // Resource IDs, density, fonts and geometry are not inferred from these colors.
  const colors = ["--base", "--chrome", "--surface", "--border",
    "--active", "--accent", "--text", "--muted"];
  const properties = [...colors, "--graph-line", "--graph-fill",
    "--fast", "--panel-motion", "color-scheme"];
  const reduced = window.matchMedia?.("(prefers-reduced-motion: reduce)");
  const contrast = window.matchMedia?.("(forced-colors: active)");
  let wanted = true, session = null, gatewayEpoch = null, generation = 0;
  let timer = null, active = null, supported = null, observed = null, resync = true;
  let phase = "disconnected";
  try { wanted = window.localStorage.getItem("exoboot.theme-follow") !== "0"; } catch {}

  const messages = {
    local: ["Local appearance · console theme follow is off", "Локальное оформление · тема консоли отключена"],
    disconnected: ["Waiting for a connected console", "Ожидание подключения консоли"],
    unsupported: ["This firmware session has no negotiated shared theme interface", "В этом сеансе прошивка не предоставляет общий интерфейс темы"],
    reading: ["Reading the current console theme", "Получение актуальной темы консоли"],
    unavailable: ["Console theme unavailable · waiting for fresh owner state", "Тема консоли недоступна · ожидается актуальное состояние владельца"],
    synced: ["Console theme synchronized", "Тема консоли синхронизирована"],
    preview: ["Console theme synchronized · owner preview", "Тема консоли синхронизирована · предпросмотр владельца"],
    contrast: ["Console theme received · system high contrast is active", "Тема консоли получена · используется системный высокий контраст"],
    renderer: ["Theme received · no supported visual properties for this renderer", "Тема получена · для этого вида нет поддерживаемых визуальных свойств"],
    demo: ["Demonstration theme · synthetic owner", "Демонстрационная тема · синтетический владелец"]
  };
  function labels() {
    const text = messages[phase][window.ExobootText?.language === "ru" ? 1 : 0];
    for (const element of [status, home, shade])
      if (element && element.textContent !== text) element.textContent = text;
    follow.checked = wanted;
    root.dataset.themeState = phase;
  }
  function note(value) { phase = value; labels(); }
  function repaint() { window.dispatchEvent(new Event("exoboot:themechange")); }
  function clearVisuals(notify = true) {
    let changed = false;
    for (const name of properties) {
      if (root.style.getPropertyValue(name)) { root.style.removeProperty(name); changed = true; }
    }
    delete root.dataset.consoleTheme;
    if (changed && notify) repaint();
  }
  function stop(value, notify = true) {
    generation++; gatewayEpoch = null; supported = null; observed = null; resync = true;
    clearTimeout(timer); timer = null;
    if (active) active.abort();
    active = null;
    clearVisuals(notify); note(value);
  }
  function apply(snapshot) {
    if (contrast?.matches) { clearVisuals(); note("contrast"); return; }
    let changed = false, applied = false;
    const assign = (name, value) => {
      applied = true;
      if (root.style.getPropertyValue(name) !== value) { root.style.setProperty(name, value); changed = true; }
    };
    const color = value => "#" + value.toString(16).padStart(6, "0");
    for (let i = 0; i < colors.length; i++)
      if (snapshot.supported & (1 << i)) assign(colors[i], color(snapshot.values[i]));
    if (snapshot.supported & (1 << 25)) assign("--graph-line", color(snapshot.values[25]));
    if (snapshot.supported & (1 << 26)) assign("--graph-fill", color(snapshot.values[26]));
    if (snapshot.supported & (1 << 29)) assign("color-scheme", snapshot.values[29] ? "dark" : "light");
    if (snapshot.supported & ((1 << 22) | (1 << 23))) {
      const noMotion = reduced?.matches || ((snapshot.supported & (1 << 23)) && snapshot.values[23]);
      const duration = (snapshot.supported & (1 << 22)) ? snapshot.values[22] : null;
      for (const name of ["--fast", "--panel-motion"]) {
        if (noMotion || duration !== null) assign(name, (noMotion ? 0 : duration) + "ms");
        else if (root.style.getPropertyValue(name)) { root.style.removeProperty(name); changed = true; }
      }
    }
    if (applied) root.dataset.consoleTheme = "observed";
    else delete root.dataset.consoleTheme;
    note(!applied ? "renderer" : session?.source === "demo" ? "demo" : snapshot.origin ? "preview" : "synced");
    // Only changed visual properties repaint graphs. KVM, focus, navigation and
    // the existing control lease keep their objects and state.
    if (changed) repaint();
  }
  async function readBounded(response, length, run) {
    if (!response.body?.getReader) throw Error("Bounded response stream unavailable");
    const reader = response.body.getReader(), bytes = new Uint8Array(length);
    let used = 0, finished = false;
    try {
      for (;;) {
        const chunk = await reader.read();
        if (run !== generation) throw Error("Retired browser session");
        if (chunk.done) { finished = true; break; }
        if (!(chunk.value instanceof Uint8Array) || chunk.value.byteLength > length - used)
          throw Error("Oversized shared interface reply");
        bytes.set(chunk.value, used); used += chunk.value.byteLength;
      }
      if (used !== length) throw Error("Incomplete shared interface reply");
      return bytes.buffer;
    } finally {
      if (!finished) reader.cancel().catch(() => {});
      reader.releaseLock();
    }
  }
  async function exchange(command, run) {
    const controller = new AbortController(); active = controller;
    const deadline = setTimeout(() => controller.abort(), 2400);
    try {
      const response = await fetch("/api/interface", {
        method: "POST", cache: "no-store", credentials: "omit", redirect: "error",
        headers: {"Content-Type": "application/octet-stream", "X-Exoboot-Interface": "1",
          "X-Exoboot-Gateway-Epoch": String(gatewayEpoch)},
        body: wire.request(command, observed), signal: controller.signal
      });
      if (run !== generation) throw Error("Retired browser session");
      if (!response.ok || response.headers.get("Content-Type") !== "application/octet-stream" ||
          response.headers.get("X-Exoboot-Gateway-Epoch") !== String(gatewayEpoch))
        throw Error("Shared interface unavailable");
      const length = response.headers.get("Content-Length");
      const encoding = response.headers.get("Content-Encoding");
      if (!length || !/^[1-9][0-9]{1,2}$/.test(length) || Number(length) < 16 || Number(length) > 480 ||
          (encoding && encoding !== "identity")) throw Error("Unbounded shared interface reply");
      return await readBounded(response, Number(length), run);
    } finally {
      clearTimeout(deadline);
      controller.abort(); // Also release a rejected or unfinished response body.
      if (active === controller) active = null;
    }
  }
  async function poll(run) {
    if (run !== generation || gatewayEpoch === null || active || !wanted) return;
    let retry = 20;
    try {
      if (!supported) {
        const bytes = await exchange(wire.PROBE, run);
        if (run !== generation) return;
        supported = wire.probe(bytes);
      }
      if (resync || !observed) {
        const bytes = await exchange(wire.SNAPSHOT, run);
        if (run !== generation) return;
        observed = wire.snapshot(bytes, supported, observed); resync = false; apply(observed);
      } else {
        const bytes = await exchange(wire.EVENTS, run);
        if (run !== generation) return;
        const next = wire.events(bytes, observed);
        if (next !== observed) { observed = next; apply(observed); }
      }
    } catch (error) {
      if (run !== generation) return;
      resync = true;
      // A gap re-reads one authoritative snapshot. No stale local theme or
      // mutation is ever replayed, including after a reconnect.
      if (!(error instanceof wire.OwnerError && [9, 10, 13].includes(error.result))) retry = 500;
      clearVisuals(); note("unavailable");
    } finally {
      if (run === generation && gatewayEpoch !== null && wanted)
        timer = setTimeout(() => poll(run), document.hidden ? Math.max(retry, 200) : retry);
    }
  }
  function reconcile(notify = true) {
    if (!wanted) { stop("local", notify); return; }
    const valid = session && session.running && session.connected &&
      Number.isSafeInteger(session.epoch) && session.epoch >= 0;
    if (!valid) { stop("disconnected", notify); return; }
    if (!session.interfaceAvailable) { stop("unsupported", notify); return; }
    if (gatewayEpoch === session.epoch) return;
    stop("reading", notify); gatewayEpoch = session.epoch; poll(generation);
  }
  function remember() {
    try { window.localStorage.setItem("exoboot.theme-follow", wanted ? "1" : "0"); } catch {}
  }
  follow.addEventListener("change", () => { wanted = follow.checked; remember(); reconcile(); });
  window.addEventListener("exoboot:localthemechange", () => {
    wanted = false; remember(); stop("local", false); // navigation emits the one repaint after this callback
  });
  window.addEventListener("exoboot-session", event => { session = event.detail; reconcile(); });
  window.addEventListener("exoboot:languagechange", labels);
  for (const query of [reduced, contrast])
    query?.addEventListener?.("change", () => {
      if (wanted && observed && !resync && gatewayEpoch !== null) apply(observed);
    });
  window.addEventListener("pagehide", () => { session = null; stop("disconnected"); });
  document.addEventListener("visibilitychange", () => {
    if (!document.hidden && gatewayEpoch !== null && !active) { clearTimeout(timer); poll(generation); }
  });
  note(wanted ? "disconnected" : "local");
})();
