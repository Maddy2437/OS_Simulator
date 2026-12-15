# Contributing to KERNELX

Start with a reproducible issue. Include a minimal workload, policy, expected result derived independently and the first event position that diverges. For a browser issue add viewport, browser version and whether it occurs using the production build. Remove credentials, private paths and unrelated session data.

Read the [license](LICENSE) before copying or adapting source. The repository currently reserves rights. For proposed code contributions, agree on permission and terms with the owner first.

## Development checks

1. Follow [development setup](docs/DEVELOPMENT_SETUP.md). Keep generated binaries and build trees out of main.
2. Add a failing case to [engine tests](engine/tests) or [browser tests](frontend/tests) before a behavioral fix. Assert exact outcomes and include a replay check for stateful changes.
3. Keep allocation and scheduling decisions in the C++ engine. When changing a reply update the TypeScript types, [protocol](docs/ENGINE_INTERFACE.md) and real-module test together.
4. Run `bash scripts/ci.sh` and `python frontend/tests/site.py`. Record tested platforms and skipped steps. For UI changes use `python frontend/tests/capture.py` to reproduce screenshots and review the diff.
5. Open a focused pull request with user-visible impact, tests and limitations. Avoid unrelated formatting churn. Never commit environment files, access tokens or generated dependencies.
