# Day 9 release decision

**CONDITIONALLY READY** for a bounded, single-tab Chromium demonstration of the C++ simulator. The evidence covers the native engine, compiled module and production worker, including replay and error recovery. No known P0 or P1 remains in that scope. Scale, browser coverage and operational limits below prevent a broader release claim. No deployment or release tag was made.

## Remaining issues

| Priority | Outstanding issue | Mitigation or decision |
| --- | --- | --- |
| P0 · critical | None known after the dispatch and expiry regressions were fixed. | Keep both tests in CI. |
| P1 · high | None known within the documented product scope. | Keep the malformed-input and synchronization regressions. |
| P2 · capacity | History, branches and checkpoints remain in memory. Rendering an entire Gantt and projecting full tables can stall under load. | Use editor bounds, inspect shorter intervals, reset between demonstrations and use native benchmarks for large runs. |
| P2 · portability | Only Chromium was exercised. No full accessibility audit, production host verification or sustained memory soak. | Use the verified Chromium setup. Check the target deployment and keyboard flow before distribution. |
| P2 · lifecycle | Reset and refresh lose the session. No persistent archive. | Record scenario inputs and reproduce from a fresh load. |
| P3 · tooling | SDK action runtime migration and npm script warning. Formatting covers the two new native QA files. Biome omits style, accessibility and positional key rules. | Track SDK action upgrades and expand repository-wide formatting separately. |
| P3 · event lookup | Structured filters and PID search only. | Use the event type, process and tick controls. |

## Evidence and gates

- [QA cases](QA_REPORT.md), [inventory](PROJECT_HEALTH_AUDIT.md), [integration checks](INTEGRATION_TESTS.md), [WASM validation](WASM_VALIDATION.md) and [frontend QA](FRONTEND_QA.md).
- [Baseline](PERFORMANCE_BASELINE.md) and [candidate measurements](PERFORMANCE_BENCHMARKS.md). The debugger reduced DOM work. Kernel speed at 1M events varied and the candidate median was lower.
- [First hosted pass](https://github.com/Maddy2437/OS_Simulator/actions/runs/49453423838) and [workflow including sanitizers](https://github.com/Maddy2437/OS_Simulator/actions/runs/49453859307). The hosted leak-enabled job passed all 205 tests with ASan and UBSan. Local LeakSanitizer could not complete teardown under tracing. Verify the exact final commit in [Actions](https://github.com/Maddy2437/OS_Simulator/actions/workflows/qa.yml) before tagging.

## Day 10 checklist at handoff · historical

For the subsequent public deployment, CI results and release decision see the [final report](FINAL_PROJECT_REPORT.md) and [project status](../PROJECT_STATUS.md).

- [ ] Polish the final README and link the verified QA evidence.
- [ ] Reconcile architecture and event-flow diagrams with the implemented worker and engine.
- [ ] Capture desktop and narrow-screen screenshots.
- [ ] Rehearse the scheduling, Belady and dirty-eviction rewind demonstrations.
- [ ] Verify the installation instructions on a fresh environment.
- [ ] Check deployment paths, WASM MIME type, worker loading and refresh on the actual host.
- [ ] Verify required CI jobs on the intended release SHA.
- [ ] Review GitHub description, topics, repository presentation and links.
- [ ] Prepare release notes and a release tag after the release checks.
- [ ] Complete the final documentation and limitations review.
