"""Browser interaction checks using simulated device endpoints. No board required."""
import os
from pathlib import Path
from urllib.parse import urlsplit
from playwright.sync_api import sync_playwright, expect

ROOT = Path(__file__).resolve().parents[1]
HTML = (ROOT/'src/web_server.cpp').read_text().split('R"rawliteral(')[1].split(')rawliteral"')[0]

def run(browser, mode, width):
    page = browser.new_page(viewport={"width": width, "height": 850}, timezone_id="UTC")
    errors = []
    calls = []
    page.on("pageerror", lambda err: errors.append(str(err)))
    page.on("dialog", lambda prompt: prompt.accept())
    def mock(route):
        req = route.request
        u = urlsplit(req.url)
        if u.hostname != "memoframe.test":
            errors.append("Unexpected external request")
            return route.abort()
        if u.path == "/":
            return route.fulfill(body=HTML, content_type="text/html; charset=utf-8")
        if u.path in ("/coloris.min.css", "/coloris.min.js"):
            return route.fulfill(path=ROOT/"third_party/coloris"/u.path[1:])
        if u.path == "/material-symbols.ttf":
            return route.fulfill(path=ROOT/"fonts/MaterialSymbolsOutlined-MemoFrame.ttf")
        if req.method == "POST":
            calls.append((u.path, req.post_data_json if req.post_data else {}))
        payload = {
            "/api/sections": {"sections":[{"id":"demo","name":"Practice","item_count":1}],"active_id":"demo"},
            "/api/items": {"items":[{"id":"sample","top":"Hello","bottom":"Merhaba","enabled":True}]},
            "/api/system/status": {"wifi_mode":mode},
            "/api/display-settings": {"brightness":220, "hud_auto_hide":True},
        }
        return route.fulfill(json=payload.get(u.path, {}))
    page.route("**/*", mock)
    page.set_default_timeout(4500)
    page.goto("http://memoframe.test/")
    expect(page.locator("#itemsList")).to_contain_text("Merhaba")
    page.locator('[aria-controls="settingsTab"]').click()
    expect(page.locator("#setBrightness")).to_be_visible()
    assert any(k == "/api/system/time" and d.get("zone") == "UTC" for k,d in calls)
    if mode == 'hotspot':
        page.fill("#wifiName", "Example")
        page.fill("#wifiKey", "test-only")
        page.get_by_text("Save network", exact=True).click()
        expect(page.locator("#networkResult")).to_contain_text("Saved.")
        expect(page.locator("#wifiKey")).to_have_value("")
        page.get_by_text("Forget network", exact=True).click()
        expect(page.locator("#networkResult")).to_contain_text("forgotten")
        ops = [d for k,d in calls if k == "/api/network"]
        assert [x["remove"] for x in ops] == [False, True]
        assert ops[0]["name"] == "Example" and ops[1]["key"] == ""
    else:
        expect(page.locator("#networkEditor")).to_be_hidden()
        assert not any(k == "/api/network" for k,d in calls)
    page.get_by_text("Reset MemoFrame Data", exact=True).click()
    expect(page.locator("#toast")).to_contain_text("Confirm reset on the device")
    assert sum(k == "/api/system/reset" for k,d in calls) == 1
    assert page.evaluate("document.documentElement.scrollWidth <= window.innerWidth")
    assert not errors, errors
    page.close()
    print("PASS", mode, width)

if __name__ == '__main__':
    with sync_playwright() as pw:
        chromium = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM_PATH"))
        for kind in ('hotspot', 'lan'):
            for pixels in (390, 1280):
                run(chromium, kind, pixels)
        chromium.close()
