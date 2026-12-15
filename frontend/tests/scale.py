"""Profile a real production build. Optional argument selects an earlier dist."""
import os
import sys
from functools import partial
from hashlib import sha256
from http.server import ThreadingHTTPServer
from pathlib import Path
from threading import Thread

from smoke import Handler, button, expect, navigate, sync_playwright


def run(page, dist):
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    with page.expect_response("**/kernelx.wasm") as module:
        page.goto("/")
    cursor = page.get_by_test_id("cursor")
    expect(cursor).to_have_text("267")
    assert sha256(module.value.body()).digest() == sha256((dist / "engine/kernelx.wasm").read_bytes()).digest()
    print("startup through first view (ms)", page.evaluate("performance.now()"))
    scenario = page.get_by_label("Scenario", exact=True)
    scenario.select_option(label="Round Robin")
    expect(cursor).to_have_text("0")
    navigate(page, "CPU Scheduling")
    for _ in range(9):
        button(page, "Add process").click()
    for i in range(1, 13):
        page.get_by_label(f"burst P{i}", exact=True).fill("100")
    page.get_by_label("Quantum").fill("1")
    page.get_by_label("Switch cost").fill("1")
    button(page, "Apply workload").click()
    expect(scenario).to_have_value("Custom workload")
    navigate(page, "Event Inspector")
    page.evaluate("""() => {
        window.startRun = performance.now()
        window.gap = 0
        let last = startRun
        requestAnimationFrame(function tick(now) {
            gap = Math.max(gap, now-last)
            last = now
            if (!window.done) requestAnimationFrame(tick)
        })
    }""")
    button(page, "Run to completion").click()
    expect(page.get_by_test_id("time")).to_have_text("2399", timeout=30000)
    expect(page.locator(".badge")).to_have_text("Completed")
    print("events", cursor.text_content(), "run ms, max RAF gap ms",
          page.evaluate("window.done=true; [performance.now()-startRun, gap]"))
    assert int(cursor.text_content()) == 8436
    assert page.locator("tbody tr").count() == 20
    for _ in range(3):
        elapsed = page.evaluate("""async () => {
            const start = performance.now()
            location.hash = 'debugger'
            const frame = () => new Promise(resolve => requestAnimationFrame(resolve))
            while (!document.querySelector('.rail svg')) await frame()
            await frame()
            return performance.now() - start
        }""")
        print("debugger navigation ms", round(elapsed, 2), "paths", page.locator(".rail path").count())
        page.evaluate("location.hash='events'")
        expect(page.locator(".rail")).to_have_count(0)
    navigate(page, "CPU Scheduling")
    expect(page.locator('.track .segment')).to_have_count(2399)
    button(page, "Reset").click()
    expect(cursor).to_have_text("0")
    expect(page.get_by_test_id("time")).to_have_text("0")
    assert not errors, errors


if __name__ == "__main__":
    dist = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "dist"
    with ThreadingHTTPServer(("127.0.0.1", 0), partial(Handler, directory=str(dist))) as server, sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM_PATH"))
        try:
            run(browser.new_page(base_url=f"http://127.0.0.1:{server.server_port}"), dist)
        finally:
            browser.close()
            server.shutdown()
