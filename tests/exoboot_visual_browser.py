#!/usr/bin/env python3
"""Isolated Chromium against the real Web UI + synthetic gateway; no USB.

Requires websocket-client in the QA environment only. The browser and its
temporary profile are owned by this process, never an existing user session.
"""
import argparse
import base64
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request

import websocket

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools/exoboot'))
from meapi_http import start_gateway,stop_gateway
from test_meapi_browser_control import setup
from test_meapi_browser_power import Fake
from meapi_kvm_power import service_power
from test_meapi_ws import raw
from exoboot_theme_fixture import ThemeWorker

def until(fn,seconds=8):
    deadline=time.monotonic()+seconds
    while time.monotonic()<deadline:
        value=fn()
        if value:return value
        time.sleep(.05)
    raise AssertionError('browser condition timed out')

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--browser',required=True);parser.add_argument('--evidence',required=True)
    args=parser.parse_args();out=Path(args.evidence);out.mkdir(parents=True,exist_ok=True)
    results=[];errors=[];proc=None;wire=None;theme_worker=None
    session,view=setup()
    view.publish_telemetry(session.epoch,dict(version=4,device_ms=10,metrics=[dict(id=n,state='valid',value=n+42,at_ms=10) for n in range(31)]))
    server,thread=start_gateway(0,view)
    try:
        with tempfile.TemporaryDirectory(prefix='exoboot-web-r03-') as profile:
            with (out/'browser.stderr.log').open('w') as log:
                proc=subprocess.Popen([args.browser,'--headless=new','--disable-gpu','--no-sandbox',
                    '--disable-dev-shm-usage','--disable-background-networking','--disable-extensions',
                    '--no-first-run','--no-default-browser-check','--remote-debugging-port=0',
                    '--remote-allow-origins=http://localhost','--user-data-dir='+profile,'about:blank'],stdout=log,stderr=log)
                port=until(lambda: (Path(profile)/'DevToolsActivePort').read_text().splitlines()[0] if (Path(profile)/'DevToolsActivePort').exists() else None)
                with urllib.request.urlopen('http://127.0.0.1:'+port+'/json/list') as response:tabs=json.load(response)
                page=next(x for x in tabs if x['type']=='page')
                wire=websocket.create_connection(page['webSocketDebuggerUrl'],origin='http://localhost',timeout=10)
                serial=0
                def call(method,params=None):
                    nonlocal serial
                    serial+=1;expected=serial;wire.send(json.dumps(dict(id=expected,method=method,params=params or {})))
                    while True:
                        message=json.loads(wire.recv())
                        if message.get('method')=='Runtime.exceptionThrown':errors.append(message['params'])
                        if message.get('id')==expected:
                            if message.get('error'):raise AssertionError(message['error'])
                            return message.get('result',{})
                def ev(code):
                    result=call('Runtime.evaluate',dict(expression=code,returnByValue=True,awaitPromise=True))
                    if result.get('exceptionDetails'):raise AssertionError(result['exceptionDetails'])
                    return result.get('result',{}).get('value')
                def check(name,code):
                    value=ev(code)
                    if not value:raise AssertionError(name+': '+str(value))
                    results.append(dict(name=name,pass_=True))
                def shot(name):
                    ev('Promise.all(document.getAnimations().map(a=>a.finished.catch(()=>{})))')
                    data=call('Page.captureScreenshot',dict(format='png',captureBeyondViewport=False))['data']
                    (out/(name+'.png')).write_bytes(base64.b64decode(data))
                def route(root,row=None):
                    ev(f'document.querySelectorAll(".root-tab")[{root}].focus()')
                    if row is None:ev(f'document.querySelectorAll(".root-tab")[{root}].click()')
                    if row:
                        if not ev(f'!!document.querySelector(\'[data-route="{row}"]\')'):
                            raise AssertionError(dict(route=row,dom=ev('document.getElementById("route-list").innerHTML'),errors=errors))
                        ev(f'document.querySelector(\'[data-route="{row}"]\').click()')
                call('Runtime.enable');call('Page.enable')
                call('Page.bringToFront')
                call('Emulation.setFocusEmulationEnabled',dict(enabled=True))
                call('Emulation.setDeviceMetricsOverride',dict(width=1280,height=720,deviceScaleFactor=1,mobile=False))
                call('Page.navigate',dict(url='http://'+server.authority+'/'))
                until(lambda:ev('document.readyState==="complete" && document.querySelectorAll(".root-tab").length===5'))
                until(lambda:ev('document.getElementById("connection").dataset.online==="true"'))
                check('SVG symbols cannot shadow live controls','(()=>{const ids=[...document.querySelectorAll("[id]")].map(n=>n.id);return ids.length===new Set(ids).size && document.getElementById("language").tagName==="SELECT" && document.getElementById("disconnect").tagName==="BUTTON" && document.getElementById("pause").tagName==="BUTTON"})()')
                check('five equally sized full-height tabs','(()=>{const r=[...document.querySelectorAll(".root-tab")].map(x=>x.getBoundingClientRect());return r.length===5 && r[0].top===48 && Math.abs(r[4].bottom-innerHeight)<1 && Math.max(...r.map(x=>x.height))-Math.min(...r.map(x=>x.height))<1})()')
                check('branding belongs to Home','!document.querySelector(".statusbar .home-brand") && !!document.querySelector("[data-pane=home] .home-brand")')
                check('no fabricated firmware version','document.getElementById("home-version").textContent.includes("—")')
                shot('web-home-1280')
                route(1,'EXO_PAGE_VIRTUAL')
                check('unavailable owner is explained','!document.querySelector("[data-pane=unavailable]").hidden && document.getElementById("unavailable-reason").textContent.length>30')
                route(4,'EXO_PAGE_SETUP')
                ev('document.getElementById("language").value="ru";document.getElementById("language").dispatchEvent(new Event("change"))')
                check('locale changes roots and restores selection','document.documentElement.lang==="ru" && document.querySelectorAll(".root-tab")[4].textContent==="Настройки" && location.hash.includes("setup")')
                check('unsupported owner is explicit; follow remains a local preference','document.documentElement.dataset.themeState==="unsupported" && !document.getElementById("follow-console-theme").disabled && !document.documentElement.dataset.consoleTheme')
                ev('document.getElementById("appearance").value="daylight";document.getElementById("appearance").dispatchEvent(new Event("change"))')
                check('local daylight applies','document.documentElement.dataset.theme==="daylight"')
                shot('web-settings-daylight-1280')
                ev('document.getElementById("appearance").value="obsidian";document.getElementById("appearance").dispatchEvent(new Event("change"));document.getElementById("shade-open").focus();document.getElementById("shade-open").click()')
                check('four-section drawer preserves shell','!document.getElementById("shade-layer").hidden && document.getElementById("shell").inert && document.querySelectorAll("[data-shade]").length===4')
                shot('web-zephyr-drawer-1280')
                ev('document.dispatchEvent(new KeyboardEvent("keydown",{key:"ArrowRight",bubbles:true}))')
                check('controller semantic movement inside drawer','document.activeElement.hasAttribute("data-shade")')
                ev('document.dispatchEvent(new KeyboardEvent("keydown",{key:"Escape",bubbles:true}))')
                check('drawer restores focus and canonical route','document.getElementById("shade-layer").hidden && !document.getElementById("shell").inert && document.activeElement.id==="shade-open" && location.hash.includes("setup")')
                ev('window.__answer="pending";window.ExobootUI.confirmPower("Power off").then(x=>window.__answer=x);void 0')
                check('custom confirmation defaults to cancel','document.getElementById("confirm-dialog").open && document.activeElement.id==="confirm-cancel"')
                shot('web-confirmation-1280')
                ev('document.getElementById("confirm-cancel").click()')
                until(lambda:ev('window.__answer===false'))
                results.append(dict(name='explicit cancel resolves false',pass_=True))
                # A held through KVM focus must never become an activation when
                # the interface regains ownership. This is a synthetic gamepad.
                route(3,'EXO_PAGE_MANAGEMENT')
                until(lambda:ev('document.getElementById("frame").naturalWidth===1280'))
                shot('web-ipmi-1280')
                ev('window.__pad={index:0,id:"r02-fixture",mapping:"standard",buttons:Array.from({length:17},()=>({pressed:false}))};Object.defineProperty(navigator,"getGamepads",{value:()=>[window.__pad],configurable:true});document.getElementById("frame").focus();window.__pad.buttons[0].pressed=true')
                time.sleep(.16);ev('document.getElementById("shade-open").focus()');time.sleep(.16)
                check('held gamepad A cannot cross focus ownership','document.getElementById("shade-layer").hidden')
                ev('window.__pad.buttons[0].pressed=false');time.sleep(.16);ev('window.__pad.buttons[0].pressed=true');time.sleep(.16)
                check('fresh gamepad A opens explicitly','!document.getElementById("shade-layer").hidden')
                ev('window.__pad.buttons[0].pressed=false;Object.defineProperty(navigator,"getGamepads",{value:()=>[],configurable:true});document.getElementById("shade-close").click()')
                call('Emulation.setDeviceMetricsOverride',dict(width=390,height=844,deviceScaleFactor=2,mobile=True))
                route(3);time.sleep(.15)
                check('390px hierarchy has no horizontal overflow','document.documentElement.scrollWidth<=innerWidth && document.querySelector(".hierarchy").getClientRects().length>0')
                check('narrow Russian root labels remain inside their tabs','[...document.querySelectorAll(".root-tab span")].every(s=>{const r=document.createRange();r.selectNodeContents(s);const b=s.parentElement.getBoundingClientRect();return r.getClientRects().length===1 && [...r.getClientRects()].every(t=>t.left>=b.left && t.right<=b.right && t.bottom<=b.bottom)})')
                shot('web-mobile-list-390')
                ev('document.querySelector(\'[data-route="EXO_PAGE_MANAGEMENT"]\').click()');time.sleep(.15)
                check('390px context replaces middle column','document.getElementById("inspector").getClientRects().length>0 && document.querySelector(".hierarchy").getClientRects().length===0 && document.documentElement.scrollWidth<=innerWidth')
                shot('web-mobile-detail-390')
                ev('document.getElementById("nav-back").click()')
                check('mobile Back restores selected hierarchy row','document.querySelector(".hierarchy").getClientRects().length>0 && document.activeElement.dataset.route==="EXO_PAGE_MANAGEMENT" && location.hash.includes("management")')
                call('Emulation.setDeviceMetricsOverride',dict(width=1280,height=720,deviceScaleFactor=1,mobile=False))
                route(2,'EXO_PAGE_DIAGNOSTICS');time.sleep(.2)
                until(lambda:ev('document.querySelectorAll(".telemetry-card").length===31'))
                check('31 cached metrics with destination-sized graphs','document.querySelectorAll(".telemetry-card").length===31 && [...document.querySelectorAll(".telemetry-card canvas")].every(c=>c.width===Math.round(c.getBoundingClientRect().width))')
                shot('web-telemetry-1280')
                # A synthetic owner attaches to the existing broker. No USB,
                # firmware write or second production source of state is involved.
                theme_worker=ThemeWorker(session,view);theme_worker.start()
                route(4,'EXO_PAGE_SETUP')
                ev('document.getElementById("follow-console-theme").checked=true;document.getElementById("follow-console-theme").dispatchEvent(new Event("change"))')
                until(lambda:ev('document.documentElement.dataset.themeState==="demo"'))
                check('shared theme uses existing semantic colors and explicit synthetic label','getComputedStyle(document.documentElement).getPropertyValue("--accent").trim()==="#65cfff" && document.getElementById("theme-state").textContent.includes("Демонстрационная")')
                shot('web-theme-follow-1280')
                route(3,'EXO_PAGE_MANAGEMENT')
                until(lambda:ev('document.getElementById("frame").naturalWidth===1280'))
                ev('window.__themeFrame=document.getElementById("frame");window.__themeRoute=location.hash;document.getElementById("pause").focus();window.__themeFocus=document.activeElement;window.__themeFrameId=document.getElementById("frame-id").textContent')
                started=time.monotonic();theme_worker.owner.preview({5:0xBDA8F9,25:0xBDA8F9,26:0x342847})
                session.publish((raw((4,5,6)),77,.1))
                until(lambda:ev('getComputedStyle(document.documentElement).getPropertyValue("--accent").trim()==="#bda8f9" && document.getElementById("frame-id").textContent!==window.__themeFrameId'))
                synthetic_ms=round((time.monotonic()-started)*1000,2)
                check('delta keeps KVM DOM, focus, route and a progressing frame','document.getElementById("frame")===window.__themeFrame && document.activeElement===window.__themeFocus && location.hash===window.__themeRoute && !window.__themeFrame.hidden')
                check('graph tokens follow the same owner delta','getComputedStyle(document.documentElement).getPropertyValue("--graph-line").trim()==="#bda8f9" && getComputedStyle(document.documentElement).getPropertyValue("--graph-fill").trim()==="#342847"')
                call('Emulation.setEmulatedMedia',dict(features=[dict(name='prefers-reduced-motion',value='reduce')]))
                until(lambda:ev('getComputedStyle(document.documentElement).getPropertyValue("--fast").trim()==="0ms"'))
                results.append(dict(name='system reduced motion overrides owner animation',pass_=True))
                call('Emulation.setEmulatedMedia',dict(features=[dict(name='forced-colors',value='active')]))
                until(lambda:ev('document.documentElement.dataset.themeState==="contrast"'))
                check('system forced colors release inline owner colors','!document.documentElement.style.getPropertyValue("--accent")')
                call('Emulation.setEmulatedMedia',dict(features=[]))
                until(lambda:ev('document.documentElement.dataset.themeState==="demo"'))
                check('leaving high contrast restores only the current observed theme','document.documentElement.style.getPropertyValue("--accent")==="#bda8f9"')
                route(2,'EXO_PAGE_DIAGNOSTICS')
                # Add two finite runs separated by an unavailable sample, using
                # the real telemetry poll; graphs must not bridge the gap.
                for tick in range(2,7):
                    view.publish_telemetry(session.epoch,dict(version=4,device_ms=tick*10,metrics=[dict(id=n,state='failed' if tick==4 else 'valid',value=None if tick==4 else n+40+tick,at_ms=tick*10) for n in range(31)]))
                    ev('document.getElementById("telemetry-interval").dispatchEvent(new Event("change"))')
                    until(lambda:ev('document.querySelector(".telemetry-card strong").textContent==="—"') if tick==4 else ev('document.querySelector(".telemetry-card strong").textContent.startsWith("'+str(40+tick)+'")'))
                shot('web-telemetry-shared-theme-1280')
                route(4,'EXO_PAGE_SETUP')
                ev('document.getElementById("follow-console-theme").click()')
                check('follow off releases owner overrides and shows local state','document.documentElement.dataset.themeState==="local" && !document.documentElement.style.getPropertyValue("--accent")')
                theme_worker.owner.preview({5:0xF0C79F})
                ev('document.getElementById("follow-console-theme").click()')
                until(lambda:ev('document.documentElement.style.getPropertyValue("--accent")==="#f0c79f"'))
                check('follow on receives fresh owner snapshot','document.documentElement.dataset.themeState==="demo"')
                assert set(theme_worker.owner.calls)<={1,2,3},theme_worker.owner.calls
                results.append(dict(name='browser sent only PROBE/SNAPSHOT/EVENTS through real broker',pass_=True))
                route(2,'EXO_PAGE_POWER');until(lambda:ev('!document.getElementById("power-5").disabled'))
                ev('document.getElementById("power-5").click();document.getElementById("confirm-cancel").click()');time.sleep(.25)
                assert session.power.pending is None
                results.append(dict(name='power cancellation sends no fixture command',pass_=True))
                ev('document.getElementById("power-5").click();document.getElementById("confirm-accept").click()')
                until(lambda:session.power.status()[0]=='queued')
                fake=Fake();assert service_power(session.power,fake,threading.Event(),lambda:None)
                assert fake.calls==[5] and not service_power(session.power,fake,threading.Event(),lambda:None)
                results.append(dict(name='explicit power confirmation queues once; fake ACK is not completion',pass_=True))
                ev('document.getElementById("disconnect").click()')
                check('visible disconnect control clears the actual session view','document.getElementById("frame").hidden && document.getElementById("connection").dataset.online==="false"')
                if errors:raise AssertionError('Runtime errors: '+json.dumps(errors))
                browser_version=call('Browser.getVersion')
                (out/'result.json').write_text(json.dumps(dict(kind='synthetic gateway; real renderer; headless focus emulation; no USB',browser=browser_version,checks=results,runtime_errors=errors,synthetic_delta_and_frame_ms=synthetic_ms,physical_latency_claim=False),indent=2)+'\n')
                print(json.dumps(dict(passed=len(results),runtime_errors=len(errors),browser=browser_version.get('product'),physical_device=False)))
                proc.terminate();proc.wait(timeout=5);proc=None
    finally:
        try:
            if theme_worker:theme_worker.close()
        finally:
            try:
                if wire:wire.close()
            finally:
                try:
                    if proc:
                        proc.terminate()
                        try:proc.wait(timeout=5)
                        except subprocess.TimeoutExpired:proc.kill();proc.wait()
                finally:
                    stop_gateway(server,thread)

if __name__=='__main__':main()
