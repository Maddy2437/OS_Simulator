"""Optional Day 1 smoke test. Serve a completed build to Chromium on a free local port."""
import os
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread

from playwright.sync_api import expect, sync_playwright


def check_workspace(page, width):
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.goto("/")
    expect(page.locator("h1")).to_have_text("System overview")
    expect(page.get_by_text("Engine disconnected", exact=True)).to_be_visible()
    assert page.evaluate("document.body.scrollWidth <= window.innerWidth")

    page.get_by_role("button", name="Native setup guide").click()
    page.get_by_role("button", name="Copy commands").click()
    expect(page.get_by_text("Copied", exact=True)).to_be_visible()
    assert "OS_Simulator" in page.evaluate("navigator.clipboard.readText()")
    page.keyboard.press("Escape")

    if width > 900:
        toggle = page.get_by_role("button", name="Toggle sidebar")
        toggle.click()
        expect(toggle).to_have_attribute("aria-expanded", "false")
        toggle.click()

    for title in ["Process Explorer", "CPU Scheduling", "Memory Explorer", "Execution Debugger"]:
        page.locator("main").get_by_role("link", name=title).click()
        expect(page.locator("h1")).to_have_text(title)
        assert page.evaluate("document.body.scrollWidth <= window.innerWidth")
        expect(page.get_by_text("Planned module")).to_be_visible()
        page.get_by_text("Back to overview").click()

    page.get_by_text("View log").click()
    expect(page.locator("h1")).to_have_text("Event Log")
    page.reload()
    expect(page.get_by_text("No events yet")).to_be_visible()
    if width <= 900:
        page.get_by_role("button", name="Open navigation").click()
    page.get_by_role("navigation").get_by_text("Overview").click()
    expect(page.locator("h1")).to_have_text("System overview")
    assert not errors, errors


def main():
    dist = Path(__file__).resolve().parents[1] / "dist"
    if not (dist / "index.html").is_file():
        raise SystemExit("Run npm run build in frontend first.")
    handler = partial(SimpleHTTPRequestHandler, directory=str(dist))
    with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server, sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM_PATH"))
        try:
            for width, height in [(1440, 960), (1024, 768), (390, 844), (320, 690)]:
                page = browser.new_page(
                    base_url=f"http://127.0.0.1:{server.server_port}",
                    viewport={"width": width, "height": height},
                    permissions=["clipboard-write", "clipboard-read"],
                )
                check_workspace(page, width)
                page.close()
                print(f"{width} x {height} passed")
        finally:
            browser.close()
            server.shutdown()


if __name__ == "__main__":
    main()
