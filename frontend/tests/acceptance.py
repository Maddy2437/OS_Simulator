"""One continuous production UI run, with hand calculations and a second real WASM session."""
import json
import os
import subprocess
import sys
from functools import partial
from http.server import ThreadingHTTPServer
from pathlib import Path
from threading import Thread

from playwright.sync_api import expect, sync_playwright

from smoke import Handler, button, navigate

ROOT = Path(__file__).resolve().parents[2]


def rows(scope):
    return scope.locator("tbody tr").evaluate_all(
        "rs => rs.map(r => Array.from(r.cells, c => c.innerText.trim()))")


def panel(page, name):
    return page.locator("section.panel").filter(has=page.get_by_role("heading", name=name, exact=True))


def stat(page, name, value):
    expect(page.locator("main dt").get_by_text(name, exact=True).locator("../dd")).to_have_text(value)


def verify_chart(page):
    navigate(page, "CPU Scheduling")
    expect(page.locator(".algorithm")).to_have_text("Round Robin · q=2")
    chart = page.locator(".track .segment")
    # Compute intervals from the two CPU demands (7 and 6), I/O at 2 and one-tick handoffs.
    owners = ["P1", "Switch P1 → P2", "P2", "P2", "Switch P2 → P1", "P1",
              "Switch P1 → P2", "P2", "Switch P2 → P1", "P1", "P1"]
    edges = [0, 2, 3, 5, 7, 8, 10, 11, 13, 14, 16, 17]
    labels = [f"{pid} · [{a}, {b}) · {b-a} ticks" for pid, a, b in zip(owners, edges, edges[1:])]
    assert chart.evaluate_all("bars => bars.map(bar => bar.title)") == labels
    button(page, "Zoom in").click()
    button(page, "Zoom out").click()
    for key, value in [("CPU utilization", "76.5%"), ("Throughput", "0.118"), ("Switches", "4"),
                       ("Mean wait", "6.50"), ("Mean response", "1.50")]:
        stat(page, key, value)
    assert rows(panel(page, "Scheduling metrics")) == [
        ["P1", "7", "4", "17", "17", "6", "0"], ["P2", "6", "0", "13", "13", "7", "3"]]


def verify_events(page, engine):
    navigate(page, "Event Inspector")
    expect(page.get_by_role("heading", name="Event history · 117")).to_be_visible()
    while button(page, "Previous page").is_enabled():
        button(page, "Previous page").click()
    history = []
    for i in range(6):
        if i:
            button(page, "Next page").click()
        expect(page.locator("tbody tr").first.locator("td").first).to_have_text(str(i * 20 + 1))
        history.extend(rows(page))
    assert len(history) == len(engine) == 117
    assert [r[:4] for r in history] == [
        [str(e["position"]), str(e["sequence"]), str(e["time"]), e["type"]] for e in engine]
    page.get_by_label("Event type").select_option(label="DirtyPageWriteBack")
    page.get_by_label("Process ID").fill("P1")
    expect(page.locator("tbody tr")).to_have_count(1)
    button(page, "DirtyPageWriteBack").click()
    page.get_by_text("Full event record", exact=True).click()
    assert json.loads(page.locator("pre").inner_text()) == engine[46]
    assert engine[46]["time"] == 4
    button(page, "Open in debugger").click()
    expect(page.get_by_test_id("cursor")).to_have_text("47")


def journey(page, url, engine):
    errors = []
    page.on("pageerror", lambda err: errors.append(str(err)))
    page.on("console", lambda msg: errors.append(msg.text) if msg.type == "error" else None)
    page.on("response", lambda r: errors.append(r.url) if r.status >= 400 else None)
    with page.expect_response(lambda r: r.url.endswith("/engine/kernelx.wasm")) as binary:
        assert page.goto(url).ok
    assert binary.value.ok and binary.value.headers["content-type"].startswith("application/wasm")
    cursor = page.get_by_test_id("cursor")
    expect(cursor).to_have_text("267")
    button(page, "Quick guide").click()
    button(page, "Time travel 2 jobs").click()
    expect(cursor).to_have_text("0")
    navigate(page, "Process Explorer")
    expect(button(page, "Inspect P2 worker")).to_be_visible()
    assert [r[2:4] for r in rows(panel(page, "Process table"))] == [["New", "0"], ["New", "0"]]
    button(page, "Run to completion").click()
    expect(cursor).to_have_text("117")
    final_pcb = rows(panel(page, "Process table"))
    assert [r[2] for r in final_pcb] == ["Terminated", "Terminated"]
    assert [r[:3] for r in rows(panel(page, "State transitions"))][:4] == [
        ["0", "New", "Ready"], ["0", "Ready", "Running"], ["2", "Running", "Blocked"],
        ["6", "Blocked", "Ready"]]
    verify_chart(page)
    verify_events(page, engine)
    for tick, position, ready, running in [(0, 14, "P2", "P1"), (6, 80, "P1", "P2"), (3, 42, "—", "P2")]:
        page.get_by_label("Timestamp").fill(str(tick))
        button(page, "Seek tick").click()
        expect(cursor).to_have_text(str(position))
        stat(page, "Ready", ready)
        stat(page, "Running", running)
    button(page, "Create checkpoint").click()
    saved = button(page, "Restore checkpoint 6")
    expect(saved).to_be_visible()
    navigate(page, "Process Explorer")
    assert [r[2] for r in rows(panel(page, "Process table"))] == ["Blocked", "Running"]
    navigate(page, "Memory Explorer")
    expect(button(page, "Frame 0 · P1 · VPN 0 · dirty · accessed")).to_be_visible()
    stat(page, "Hits", "1")
    stat(page, "Misses", "2")
    for pid, frame, physical in [("1", "0", "42"), ("2", "1", "298")]:
        page.get_by_label("Address space").select_option(value=pid)
        assert rows(panel(page, "Page table"))[0][:3] == ["0", frame, "1"]
        button(page, "Translate").click()
        expect(page.get_by_text("Cached · Success")).to_be_visible()
        for name, value in [("VPN", "0"), ("Offset", "42"), ("PFN", frame), ("Physical address", physical)]:
            stat(page, name, value)
    page.get_by_label("Operation").select_option(label="Execute")
    button(page, "Translate").click()
    expect(page.get_by_text("Cached · PermissionDenied")).to_be_visible()
    stat(page, "Physical address", "—")
    stat(page, "Hits", "1")
    cache = rows(panel(page, "Translation cache"))
    button(page, "Step forward").click()
    expect(cursor).to_have_text("43")
    stat(page, "Invalidations", "1")
    assert [r[:3] for r in rows(panel(page, "Translation cache"))] == [["P2", "0", "1"], ["P2", "1", "0"]]
    navigate(page, "Debugger")
    stat(page, "Write-backs", "1")
    stat(page, "Faults", "3")
    saved.click()
    expect(cursor).to_have_text("42")
    stat(page, "Write-backs", "0")
    navigate(page, "Memory Explorer")
    expect(panel(page, "Translation cache").locator("tbody tr")).to_have_count(2)
    assert rows(panel(page, "Translation cache")) == cache
    button(page, "Run to completion").click()
    expect(cursor).to_have_text("117")
    assert rows(panel(page, "Translation cache")) == []
    navigate(page, "Process Explorer")
    expect(panel(page, "Process table").locator("tbody tr")).to_have_count(2)
    assert rows(panel(page, "Process table")) == final_pcb
    verify_chart(page)
    verify_events(page, engine)
    button(page, "Reset").click()
    expect(cursor).to_have_text("0")
    expect(saved).to_have_count(0)
    page.get_by_label("Scenario", exact=True).select_option(label="Round Robin")
    navigate(page, "Event Inspector")
    expect(page.get_by_text("No events recorded yet.")).to_be_visible()
    button(page, "Run to completion").click()
    expect(cursor).to_have_text("72")
    navigate(page, "Process Explorer")
    expect(button(page, "Inspect P1 shell")).to_be_visible()
    expect(button(page, "Inspect P1 reader")).to_have_count(0)
    page.reload()
    expect(cursor).to_have_text("267")
    expect(button(page, "Inspect P2 renderer")).to_be_visible()
    assert not errors, errors
    print("PASS: library, PCBs, RR, memory, 117 ordered events, restore, replay, reset and refresh", url)


def verify(url):
    engine = json.loads(subprocess.check_output(["node", "scenarios/verify.mjs", "--events"], cwd=ROOT))
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM_PATH"))
        try:
            expect.set_options(timeout=15000)
            journey(browser.new_page(viewport={"width": 1440, "height": 960}), url, engine)
        finally:
            browser.close()


if __name__ == "__main__":
    if len(sys.argv) > 1:
        verify(sys.argv[1])
    else:
        handler = partial(Handler, directory=str(ROOT / "frontend/dist"))
        with ThreadingHTTPServer(("127.0.0.1", 0), handler) as server:
            Thread(target=server.serve_forever, daemon=True).start()
            try:
                verify(f"http://127.0.0.1:{server.server_port}/")
            finally:
                server.shutdown()
