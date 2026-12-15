"""Check a local project subpath or the exact published site URL passed as an argument."""
import os
import sys
from functools import partial
from http.server import ThreadingHTTPServer
from pathlib import Path
from tempfile import TemporaryDirectory
from threading import Thread

from playwright.sync_api import expect, sync_playwright

from smoke import Handler, button, navigate


def verify(url):
    errors = []
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM_PATH"))
        try:
            page = browser.new_page(viewport={"width": 1440, "height": 960})
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.on("console", lambda msg: errors.append(msg.text) if msg.type == "error" else None)
            expect.set_options(timeout=15000)
            with page.expect_response(lambda r: r.url.endswith("/engine/kernelx.wasm")) as binary:
                response = page.goto(url)
                assert response.ok, response.status
            wasm = binary.value
            assert wasm.ok and wasm.headers["content-type"].split(";")[0] == "application/wasm"
            cursor = page.get_by_test_id("cursor")
            expect(cursor).to_have_text("267")
            navigate(page, "Process Explorer")
            button(page, "Inspect P2 renderer").click()
            expect(page.get_by_text("P2 · renderer", exact=True)).to_be_visible()
            page.get_by_label("Scenario", exact=True).select_option(label="Time travel")
            expect(cursor).to_have_text("0")
            button(page, "Run to completion").click()
            expect(cursor).to_have_text("117")
            navigate(page, "CPU Scheduling")
            expect(button(page, "P1 · [0, 2) · 2 ticks")).to_be_visible()
            navigate(page, "Debugger")
            page.get_by_label("Timestamp").fill("3")
            button(page, "Seek tick").click()
            expect(cursor).to_have_text("42")
            navigate(page, "Memory Explorer")
            expect(button(page, "Frame 0 · P1 · VPN 0 · dirty · accessed")).to_be_visible()
            page.reload()
            expect(cursor).to_have_text("267")
            expect(page.get_by_role("heading", name="Physical frames")).to_be_visible()
            assert not errors, errors
            print("Verified WASM MIME, playback, inspection, rewind, hash reload and console", url)
        finally:
            browser.close()


if __name__ == "__main__":
    if len(sys.argv) > 1:
        verify(sys.argv[1])
    else:
        with TemporaryDirectory() as root:
            (Path(root) / "OS_Simulator").symlink_to(Path(__file__).resolve().parents[1] / "dist")
            with ThreadingHTTPServer(("127.0.0.1", 0), partial(Handler, directory=root)) as http:
                Thread(target=http.serve_forever, daemon=True).start()
                try:
                    verify(f"http://127.0.0.1:{http.server_port}/OS_Simulator/")
                finally:
                    http.shutdown()
