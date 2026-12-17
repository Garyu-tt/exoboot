from pathlib import Path
import sys,time,os
from playwright.sync_api import sync_playwright
r=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(r/"tests"))
from test_meapi_browser_control import setup
from meapi_http import start_gateway,stop_gateway
from meapi_kvm_pad import report,NEUTRAL
s,view=setup()
server,thread=start_gateway(0,view)
def until(page,predicate):
    for _ in range(60):
        if predicate():return
        page.wait_for_timeout(50)
    raise AssertionError("browser state did not converge")
try:
    with sync_playwright() as pw:
        browser=pw.chromium.launch(executable_path=os.environ.get("MEAPI_EDGE",r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"),headless=True)
        page=browser.new_page(viewport={"width":1100,"height":850})
        page.goto("http://"+server.authority+"/")
        page.locator('[data-root="EXO_ROOT_CONNECTIONS"]').focus()
        page.locator('[data-route="EXO_PAGE_MANAGEMENT"]').click()
        page.locator("#frame").wait_for(state="visible")
        page.get_by_role("button",name="Take control").click()
        until(page,lambda:page.locator("#control-state").inner_text()=="Controlling")
        page.keyboard.down("w")
        until(page,lambda:s.pad.snapshot()==report({"w"}))
        page.keyboard.up("w")
        until(page,lambda:s.pad.snapshot()==NEUTRAL)
        image=page.locator("#frame");image.click(position={"x":100,"y":100})
        until(page,lambda:not s.commands.empty())
        x,y=s.commands.get_nowait();assert 0<=x<1280 and 0<=y<720
        page.keyboard.down("j")
        until(page,lambda:s.pad.snapshot()==report({"j"}))
        page.get_by_role("button",name="Release control").click()
        until(page,lambda:s.browser_owner is None and s.pad.snapshot()==NEUTRAL)
        page.keyboard.up("j")
        page.get_by_role("button",name="Take control").click()
        until(page,lambda:page.locator("#control-state").inner_text()=="Controlling")
        page.keyboard.down("w")
        until(page,lambda:s.pad.snapshot()==report({"w"}))
        page.close()
        for _ in range(60):
            if s.browser_owner is None:break
            time.sleep(.05)
        assert s.browser_owner is None and s.pad.snapshot()==NEUTRAL
        browser.close()
    print("Edge R56: browser pointer, key press/release, explicit lease release, tab close PASS")
finally:
    stop_gateway(server,thread)
