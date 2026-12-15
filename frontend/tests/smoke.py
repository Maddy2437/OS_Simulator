"""Exercise the production app with a real module worker and compiled simulator."""
import os
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread

from playwright.sync_api import expect, sync_playwright


def button(page, name):
    return page.get_by_role("button", name=name, exact=True)


def navigate(page, name):
    if page.viewport_size["width"] <= 900:
        button(page, "Open navigation").click()
    page.get_by_role("navigation").get_by_text(name, exact=True).click()
    expect(page.locator("h1")).to_be_visible()
    assert page.evaluate("document.body.scrollWidth <= window.innerWidth"), name


def check_workspace(page, width):
    errors, modules = [], []
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.on("response", lambda r: modules.append(r.status) if r.url.endswith(".wasm") else None)
    page.goto("/")
    cursor = page.get_by_test_id("cursor")
    time = page.get_by_test_id("time")
    scenario = page.get_by_label("Scenario", exact=True)
    expect(cursor).to_have_text("267")
    expect(time).to_have_text("24")
    expect(page.get_by_text("75%", exact=True)).to_be_visible()
    assert page.evaluate("document.body.scrollWidth <= window.innerWidth")
    if width > 900:
        toggle = button(page, "Toggle sidebar")
        toggle.click()
        expect(toggle).to_have_attribute("aria-expanded", "false")
        toggle.click()
        button(page, "Quick guide").click()
        page.keyboard.press("Escape")

    scenario.select_option(label="Time travel")
    expect(cursor).to_have_text("0")
    button(page, "Play").click()
    expect(time).not_to_have_text("0")
    button(page, "Pause").click()
    expect(button(page, "Play")).to_be_enabled()
    button(page, "Run to completion").click()
    expect(cursor).to_have_text("117")
    expect(time).to_have_text("17")

    navigate(page, "Process Explorer")
    button(page, "Inspect P2 worker").click()
    expect(page.get_by_text("P2 · worker", exact=True)).to_be_visible()
    navigate(page, "CPU Scheduling")
    expect(button(page, "P1 · [0, 2) · 2 ticks")).to_be_visible()
    button(page, "Compare algorithms").click()
    expect(page.get_by_text("Independent runs · applied jobs")).to_be_visible()

    navigate(page, "Event Inspector")
    page.get_by_label("Event type").select_option(label="DirtyPageWriteBack")
    page.get_by_label("Process ID").fill("P1")
    expect(page.locator("tbody tr")).to_have_count(1)
    button(page, "Open in debugger").click()
    expect(page.get_by_text("Historical", exact=True)).to_be_visible()
    page.get_by_label("Timestamp").fill("3")
    button(page, "Seek tick").click()
    expect(cursor).to_have_text("42")
    button(page, "Create checkpoint").click()
    expect(page.locator("span").filter(has_text="#6 · Manual · event 42")).to_be_visible()
    button(page, "Step forward").click()
    expect(time).to_have_text("4")
    expect(cursor).to_have_text("43")
    expect(page.locator("main dt").filter(has_text="Write-backs").locator("..").locator("dd")).to_have_text("1")
    button(page, "Step backward").click()
    expect(cursor).to_have_text("42")
    expect(page.locator("main dt").filter(has_text="Write-backs").locator("..").locator("dd")).to_have_text("0")
    button(page, "Compare states").click()
    expect(page.get_by_role("cell", name="CPU owner")).to_be_visible()

    navigate(page, "Memory Explorer")
    expect(button(page, "Frame 0 · P1 · VPN 0 · dirty · accessed")).to_be_visible()
    page.get_by_label("Address space").select_option(value="1")
    button(page, "Translate").click()
    expect(page.get_by_text("Cached · Success")).to_be_visible()
    page.get_by_label("Operation").select_option(label="Execute")
    button(page, "Translate").click()
    expect(page.get_by_text("Cached · PermissionDenied")).to_be_visible()
    button(page, "Compare Belady trace").click()
    expect(button(page, "FIFO · 3 frames · 9 faults")).to_be_visible()
    expect(button(page, "FIFO · 4 frames · 10 faults")).to_be_visible()

    navigate(page, "Debugger")
    button(page, "Restore checkpoint 6").click()
    button(page, "Run to completion").click()
    expect(cursor).to_have_text("117")
    button(page, "Restore checkpoint 6").click()
    expect(cursor).to_have_text("42")
    button(page, "Fork with job").click()
    expect(page.get_by_label("Active branch")).to_have_value("2")
    button(page, "Run to completion").click()
    expect(cursor).to_have_text("134")
    expect(time).to_have_text("23")
    page.get_by_label("Active branch").select_option(value="1")
    expect(cursor).to_have_text("117")

    button(page, "Reset").click()
    expect(time).to_have_text("0")
    expect(cursor).to_have_text("0")
    expect(page.get_by_label("Active branch").locator("option")).to_have_count(1)
    navigate(page, "Event Inspector")
    expect(page.get_by_text("No events recorded yet.")).to_be_visible()

    navigate(page, "CPU Scheduling")
    scenario.select_option(label="Scheduling comparison")
    expect(page.get_by_label("Scheduling algorithm")).to_have_value("sjf")
    page.get_by_label("Scheduling algorithm").select_option(value="rr")
    page.get_by_label("Quantum").fill("0")
    expect(button(page, "Apply workload")).to_be_disabled()
    page.get_by_label("Quantum").fill("1")
    page.get_by_label("burst P1", exact=True).fill("6")
    button(page, "Apply workload").click()
    expect(scenario).to_have_value("Custom workload")
    button(page, "Run to completion").click()
    expect(time).to_have_text("19")
    navigate(page, "Dashboard")
    expect(page.get_by_text("Completed", exact=True)).to_be_visible()
    assert modules == [200], modules
    assert not errors, errors


def check_synchronization(page):
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    # Hold an actual binary request until the loading screen has been checked.
    def check_loading(route):
        expect(page.get_by_text("Loading simulation…")).to_be_visible()
        expect(button(page, "Play")).to_be_disabled()
        route.continue_()

    page.route("**/*.wasm", check_loading, times=1)
    page.goto("/")
    cursor = page.get_by_test_id("cursor")
    expect(cursor).to_have_text("267")
    scenario = page.get_by_label("Scenario", exact=True)
    page.keyboard.press("Tab")
    expect(button(page, "Skip to simulation")).to_be_focused()
    page.keyboard.press("Enter")
    expect(page.get_by_role("main")).to_be_focused()
    button(page, "Quick guide").click()
    guide = page.get_by_role("dialog", name="Inside the operating system")
    expect(guide.locator(".preset")).to_have_count(7)
    guide.get_by_role("button", name="Time travel 2 jobs").press("Enter")
    expect(guide).not_to_be_visible()
    expect(cursor).to_have_text("0")
    for name in ("Dashboard", "Process Explorer", "CPU Scheduling", "Memory Explorer",
                 "Event Inspector", "Debugger"):
        navigate(page, name)
        title = {"Dashboard": "System overview", "CPU Scheduling": "CPU scheduling", "Debugger": "Time-travel debugger"}.get(name, name.capitalize())
        expect(page.locator("h1")).to_have_text(title)
        button(page, "Step forward").click()
        expect(cursor).to_have_text("1")
        button(page, "Reset").click()
        expect(cursor).to_have_text("0")
        expect(button(page, "Step backward")).to_be_disabled()
        expect(scenario).to_have_value("Time travel")
    # No task can finish in this JS turn. Only the first step is admitted.
    page.evaluate("""() => {
        const step = document.querySelector('[aria-label="Step forward"]')
        for (let i=0; i<20; i++) step.click()
    }""")
    expect(cursor).to_have_text("1")
    button(page, "Play").click()
    navigate(page, "Process Explorer")
    expect(page.locator(".title .badge")).to_have_text("Playing")
    button(page, "Pause").click()
    expect(button(page, "Play")).to_be_enabled()
    button(page, "Play").click()
    # Replace an active session, then drain its successor and inspect isolation.
    scenario.select_option(label="Page faults")
    expect(cursor).to_have_text("0")
    button(page, "Run to completion").click()
    expect(page.locator(".title .badge")).to_have_text("Completed")
    expect(page.get_by_test_id("time")).to_have_text("9")
    expect(button(page, "Inspect P1 reader")).to_be_visible()
    expect(button(page, "Inspect P2 worker")).to_have_count(0)
    page.reload()
    expect(cursor).to_have_text("267")
    expect(scenario).to_have_value("Mixed workload")
    expect(button(page, "Inspect P2 renderer")).to_be_visible()
    assert not errors, errors


class Handler(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def main():
    dist = Path(__file__).resolve().parents[1] / "dist"
    if not (dist / "engine/kernelx.wasm").is_file():
        raise SystemExit("Run npm run build in frontend first.")
    handler = partial(Handler, directory=str(dist))
    with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server, sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM_PATH"))
        try:
            base = f"http://127.0.0.1:{server.server_port}"
            for width, height in [(1440, 960), (1024, 768), (390, 844), (320, 690)]:
                page = browser.new_page(base_url=base, viewport={"width": width, "height": height})
                page.set_default_timeout(5000)
                check_workspace(page, width)
                page.close()
                print(f"{width} x {height} passed")
            page = browser.new_page(base_url=base)
            check_synchronization(page)
            print("Loading, six resets, burst clicks, live navigation, pause/resume, switch and reload passed")
            page.close()
            page = browser.new_page(base_url=base)
            page.route("**/*.wasm", lambda route: route.abort())
            page.goto("/")
            expect(page.get_by_role("alert")).to_be_visible()
            expect(button(page, "Play")).to_be_disabled()
            print("Missing WASM handled")
        finally:
            browser.close()
            server.shutdown()


if __name__ == "__main__":
    main()
