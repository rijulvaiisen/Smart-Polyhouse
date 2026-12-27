"""Run from repository root: python tests/browser_smoke.py
Requires playwright and a Chromium installation. No network is used."""
from pathlib import Path
from playwright.sync_api import sync_playwright
import json, tempfile
ROOT=Path(__file__).resolve().parents[1]
with sync_playwright() as p:
    browser=p.chromium.launch()
    page=browser.new_page(viewport={"width":1280,"height":800},device_scale_factor=1)
    errors=[]; network=[]
    page.on("pageerror",lambda e: errors.append(str(e)))
    page.on("request",lambda r: network.append(r.url) if r.url.startswith(("http://","https://")) else None)
    page.goto((ROOT/"dashboard/index.html").as_uri())
    page.wait_for_function("document.getElementById('valTemp').textContent === '25.7'")
    assert page.locator("#connText").inner_text()=="Demo • synthetic"
    assert page.locator("#valSoil").inner_text()=="67"
    assert page.locator("#rawSoil").inner_text()=="Raw ADC: 1432"
    assert page.locator("#statPredicted").inner_text()=="16.9 L"
    assert page.locator("#stressBadge").inner_text()=="Medium estimated stress"
    page.locator("#switchFan").click()
    assert page.locator("#switchFan").get_attribute("aria-pressed")=="true"
    page.locator("#connectBtn").click()
    assert page.locator("#switchFan").get_attribute("aria-pressed")=="false"
    page.screenshot(path=str(ROOT/"docs/dashboard-demo.png"),full_page=True,animations="disabled")
    page.locator("#snapshotInput").set_input_files(ROOT/"examples/synthetic-snapshot.json")
    page.wait_for_function("document.getElementById('connText').textContent.includes('Snapshot')")
    assert page.locator("#switchPump").is_disabled()
    with tempfile.NamedTemporaryFile(suffix=".json",mode="w",delete=False) as f:
        json.dump({"sensorData":{"soilMoisture":1234}},f)
        name=f.name
    try:
        page.locator("#snapshotInput").set_input_files(name)
        page.wait_for_function("document.getElementById('rawSoil').textContent.includes('1234')")
        assert page.locator("#stressBadge").inner_text()=="Insufficient calibrated data"
        assert page.locator("#valSoil").inner_text()=="—"
    finally:
        Path(name).unlink(missing_ok=True)
    page.locator("#connectBtn").click()
    page.set_viewport_size({"width":390,"height":844})
    page.wait_for_timeout(200)
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")
    assert not errors,errors
    assert not network,network
    browser.close()
print("PASS: desktop demo, relay simulation, snapshot import, calibration guard, mobile layout, no network.")
