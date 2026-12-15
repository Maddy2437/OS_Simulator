# KERNELX · Inside the Operating System

[Launch the simulator](https://maddy2437.github.io/OS_Simulator/) · [Demo guide](https://github.com/Maddy2437/OS_Simulator/blob/v0.9.0-rc.2/docs/DEMO_GUIDE.md) · [Validation report](https://github.com/Maddy2437/OS_Simulator/blob/v0.9.0-rc.2/docs/FINAL_VALIDATION_REPORT.md)

This educational prerelease runs a deterministic C++20 simulation in a WebAssembly worker. React and Zustand present completed event boundaries through six connected views.

- Compare FCFS, SJF, SRTF, Round Robin and both priority modes against the same jobs.
- Inspect ready and blocked processes, CPU slices, page tables, tagged TLB entries and dirty evictions.
- Reproduce FIFO’s 9-to-10 fault anomaly. Compare LRU and offline Optimal.
- Save checkpoints, step backward, inspect differences and fork a job without destroying the original future.

## Corrections in v0.9.0-rc.2

A redirected context switch now identifies the process that received the CPU. The workload editor includes jobs added on the active debugger branch. Comparing same-tick checkpoints now shows executed and pending event counts. The new browser check follows the complete 117-event Time travel scenario on both a local build and the public site.

The earlier v0.9.0-rc.1 remains available for comparison.

## Try the release

Download kernelx-web.zip and its checksum to the same folder. With Linux command-line tools and Python 3 run

```bash
sha256sum -c kernelx-web.zip.sha256
unzip kernelx-web.zip -d kernelx-web
python3 -m http.server 8000 --directory kernelx-web
```

Open http://localhost:8000/ and choose Quick guide → Time travel. For a source build, activate Emscripten 4.0.20 and Node 24, then run

```bash
git clone --branch v0.9.0-rc.2 https://github.com/Maddy2437/OS_Simulator.git
cd OS_Simulator/frontend
npm ci
npm run dev
```

## Verification and limits

205 native tests and 29 frontend tests passed. Independent oracles matched 1,200 schedules and 19,200 paging rows. All seven presets matched after restoration and replay. The production build passed Chromium checks at four widths and the public site passed a hosted simulation and refresh check.

Use Chromium for the verified experience. Reset and refresh discard sessions. The model has one CPU and abstract page contents. The editor caps jobs at 12 and timed references at 100. Cross-browser compatibility, full accessibility and sustained load remain unverified. Project rights remain reserved under the existing LICENSE. Third-party notices accompany the web bundle.
