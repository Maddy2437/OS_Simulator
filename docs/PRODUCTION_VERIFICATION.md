# Public deployment verification

15 December 2026 · [Open KERNELX](https://maddy2437.github.io/OS_Simulator/) · [Deployment and rollback](DEPLOYMENT.md)

The [Pages workflow](https://github.com/Maddy2437/OS_Simulator/actions/runs/49571923537) deployed [6db971a](https://github.com/Maddy2437/OS_Simulator/commit/6db971a5726ac32d08d8042ad682caa8060b4e9d) on the existing gh-pages branch. The branch archive matched the local production build file for file apart from the Pages marker `.nojekyll`. The local engine was 551,753 bytes with SHA-256 `1b2f531b0b360515816c20404bcf06c985099fdd5117df2fc611d2259f2bbd27`. This identifies the checked branch artifact. The public test checks the served module through actual execution.

## What ran against the public URL

The [hosted Chromium job](https://github.com/Maddy2437/OS_Simulator/actions/runs/49571955749/job/152639602879) printed successful results with the full public URL for both scripts. The direct workspace connection was restricted, so these observations come from GitHub's runner. A successful local server check alone would leave public access unverified.

| Check | Public observation |
|---|---|
| Entry point and assets | Loaded the dashboard and WASM with application/wasm. No unexpected asset, console or page errors during the journey. |
| Scenario and processes | Loaded Time travel. Checked arrivals, blocking, wake-up and the ready queue. |
| Execution | Tick 17 at event 117. The eleven CPU intervals and two process rows matched hand calculations. |
| Memory and debugger | Inspected dirty P1, isolated translations and eviction. Restored checkpoint 6 and reproduced the original finish. |
| Routes and reload | Followed inspector links, switched scenarios, reloaded hash routes and returned to the startup preview. |

## Repeat the public check

After building the local reference module as described in [setup](DEVELOPMENT_SETUP.md), run from the root

```bash
url=https://maddy2437.github.io/OS_Simulator/
python3 frontend/tests/site.py "$url"
python3 frontend/tests/acceptance.py "$url"
```

Look for the public URL in **both** success lines. A site unavailable during CI can produce a warning instead of these lines. A release tag alone does not update Pages. Repeat this check after any deployment. See the [full browser record](FINAL_END_TO_END_TEST.md).
