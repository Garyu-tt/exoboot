# Real browser against a synthetic session only; no USB or hardware access.
import sys,os,threading
from pathlib import Path
from playwright.sync_api import sync_playwright
sys.path.insert(0,str(Path(__file__).resolve().parent))
from test_meapi_browser_control import setup
from test_meapi_browser_power import Fake
from meapi_http import start_gateway,stop_gateway
from meapi_kvm_power import service_power
s,v=setup();server,thread=start_gateway(0,v)
def until(page,predicate):
    for _ in range(80):
        if predicate():return
        page.wait_for_timeout(50)
    raise AssertionError("browser state did not converge")
try:
    with sync_playwright() as pw:
        browser=pw.chromium.launch(executable_path=os.environ.get("MEAPI_EDGE",r"C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe"),headless=True)
        page=browser.new_page()
        page.goto("http://"+server.authority+"/")
        page.locator('[data-root="EXO_ROOT_DEVICE"]').focus()
        page.locator('[data-route="EXO_PAGE_POWER"]').click()
        button=page.locator("#power-5")
        until(page,lambda:button.is_enabled())
        button.click();page.locator("#confirm-cancel").click()
        page.wait_for_timeout(650);assert s.power.pending is None
        button.click();page.locator("#confirm-accept").click()
        until(page,lambda:s.power.status()[0]=="queued")
        until(page,lambda:"Accepted by gateway" in page.locator("#power-receipt").inner_text())
        assert button.is_disabled()
        c=Fake();assert service_power(s.power,c,threading.Event(),lambda:None)
        until(page,lambda:"completion not verified" in page.locator("#power-state").inner_text())
        assert c.calls==[5] and button.is_disabled()
        browser.close()
    print("Edge R58: confirmation cancel, one-shot queue, ACK vs completion PASS")
finally:
    stop_gateway(server,thread)
