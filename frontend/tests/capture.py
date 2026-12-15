"""Capture unmodified production views with Playwright after building the site."""
import os
from functools import partial
from http.server import ThreadingHTTPServer
from pathlib import Path
from threading import Thread

from playwright.sync_api import expect, sync_playwright

from smoke import Handler, button, navigate


def capture(page, out):
    def shot(name, panel=None, height=960):
        page.set_viewport_size({"width": 1440, "height": height})
        page.mouse.move(0, 0)
        page.evaluate("document.fonts.ready")
        target = page
        if panel:
            target = page.locator("section.panel").filter(
                has=page.get_by_role("heading", name=panel, exact=True))
        else:
            page.evaluate("window.scrollTo(0,0)")
        target.screenshot(path=out / (name + ".png"), animations="disabled")
        print(name)

    page.goto("/")
    cursor = page.get_by_test_id("cursor")
    expect(cursor).to_have_text("267")
    shot("dashboard")
    page.set_viewport_size({"width": 390, "height": 844})
    expect(page.get_by_text("75%", exact=True)).to_be_visible()
    page.screenshot(path=out / "dashboard-mobile.png", animations="disabled")
    page.set_viewport_size({"width": 1440, "height": 960})
    button(page, "Quick guide").click()
    expect(page.locator(".preset")).to_have_count(7)
    shot("scenario-library")
    page.keyboard.press("Escape")
    navigate(page, "Process Explorer")
    button(page, "Inspect P2 renderer").click()
    expect(page.get_by_text("P2 · renderer", exact=True)).to_be_visible()
    shot("process-explorer")
    navigate(page, "Memory Explorer")
    page.get_by_label("Address space").select_option(value="2")
    page.get_by_label("Virtual byte address").fill("552")
    button(page, "Translate").click()
    expect(page.get_by_text("1320", exact=True).first).to_be_visible()
    shot("memory-explorer", height=1250)
    shot("page-table", "Page table")
    shot("tlb-inspector", "Translation cache")
    navigate(page, "Event Inspector")
    page.get_by_label("Event type").select_option(label="MemoryAccess")
    shot("event-inspector")
    navigate(page, "CPU Scheduling")
    shot("gantt-chart", "CPU timeline")
    scenario = page.get_by_label("Scenario", exact=True)
    scenario.select_option(label="Scheduling comparison")
    expect(cursor).to_have_text("0")
    button(page, "Run to completion").click()
    expect(cursor).to_have_text("40")
    button(page, "Compare algorithms").click()
    expect(page.get_by_text("Independent runs · applied jobs")).to_be_visible()
    shot("cpu-scheduling", height=1660)
    scenario.select_option(label="Time travel")
    expect(cursor).to_have_text("0")
    button(page, "Run to completion").click()
    expect(cursor).to_have_text("117")
    navigate(page, "Debugger")
    page.get_by_label("Timestamp").fill("3")
    button(page, "Seek tick").click()
    expect(cursor).to_have_text("42")
    button(page, "Create checkpoint").click()
    expect(button(page, "Restore checkpoint 6")).to_be_visible()
    button(page, "Step forward").click()
    expect(cursor).to_have_text("43")
    button(page, "Compare states").click()
    expect(page.get_by_role("cell", name="CPU owner")).to_be_visible()
    shot("time-travel-debugger", height=1080)


def main():
    root = Path(__file__).resolve().parents[2]
    out = root / "docs/assets/screenshots"
    out.mkdir(exist_ok=True, parents=True)
    handler = partial(Handler, directory=str(root / "frontend/dist"))
    with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server, sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM_PATH"))
        try:
            page = browser.new_page(base_url=f"http://127.0.0.1:{server.server_port}",
                                    viewport={"width": 1440, "height": 960},
                                    reduced_motion="reduce")
            page.set_default_timeout(5000)
            capture(page, out)
        finally:
            browser.close()
            server.shutdown()


if __name__ == "__main__":
    main()
