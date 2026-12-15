# Scenario checks

Use Node 24 from the project root after `cd frontend && npm ci && npm run build` in a subshell. Run `node scenarios/verify.mjs`. The harness uses [the application workloads](../frontend/src/pages/scenarios.ts), creates a fresh native Session per preset and releases it on every exit. Expected values are confined to this harness. See [the walkthrough](../docs/DEMO_GUIDE.md) for the controls and observations.
