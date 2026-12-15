# Production deployment

**Live** · [KERNELX on GitHub Pages](https://maddy2437.github.io/OS_Simulator/)

The current deployment and public journey are recorded in [production verification](PRODUCTION_VERIFICATION.md).

## Original rc.1 deployment

The [Pages deployment](https://github.com/Maddy2437/OS_Simulator/actions/runs/49492270724) published [0bed728](https://github.com/Maddy2437/OS_Simulator/commit/0bed72893f335d89fe973f5f79621dc9403fd17d) from the root of the existing repository's `gh-pages` branch. Its files are a static build, with a `.nojekyll` marker. The source and tests remain on main. The site uses no runtime keys, paid services, API server or environment variables.

[Hosted Playwright verification](https://github.com/Maddy2437/OS_Simulator/actions/runs/49492492260/job/152362319215) loaded the public URL in Chromium, checked the application/wasm response, inspected P2, ran Time travel to 117 events, checked CPU scheduling, rewound to 42, found P1's dirty frame and reloaded the Memory Explorer route. No page or console error was observed. Local direct access returned ERR_EMPTY_RESPONSE in the restricted workspace. The hosted runner supplied the independent public check.

## Build and preview

Activate the [SDK](DEVELOPMENT_SETUP.md) and run from the source root

```bash
(cd frontend && npm ci && npm run build)
python3 frontend/tests/site.py
python3 -m http.server 8000 --directory frontend/dist
```

Vite uses relative asset URLs. `frontend/dist` must contain index.html, NOTICE.txt, hashed JS, worker, CSS, fonts and the adjacent engine/kernelx.mjs and engine/kernelx.wasm files. The local project-path check mounts the site at /OS_Simulator/. Fragment routes keep the document URL unchanged on the server. A fallback that returns HTML for a missing engine file breaks initialization. Serve JavaScript modules as JavaScript and WASM as application/wasm.

## Publish an update

The release workflow packages a tested ZIP. It does not change the live branch. With repository write access, run the following from a clean checkout after the checks above. Verify the branch diff before committing. This uses a temporary worktree of the same repository.

```bash
git fetch origin gh-pages
site=$(mktemp -d)
git worktree add --detach "$site" origin/gh-pages
git -C "$site" rm -r --ignore-unmatch assets engine
cp -R frontend/dist/. "$site/"
touch "$site/.nojekyll"
git -C "$site" add --all
git -C "$site" diff --cached --stat
git -C "$site" commit -m "deploy: update verified static site"
git -C "$site" push origin HEAD:gh-pages
git worktree remove "$site"
```

Keep **Settings → Pages → Deploy from a branch → gh-pages → /(root)**. Wait for the Pages run to finish and repeat the public check. For rollback revert the deployment change with a new commit on that branch. Never force-push. GitHub Pages controls cache headers. On a host with custom headers cache hashed assets long term and revalidate index.html and the two unversioned engine files together.

```bash
python3 frontend/tests/site.py https://maddy2437.github.io/OS_Simulator/
```

A release ZIP can also be extracted into an empty directory and served over HTTP. Verify its checksum first. Avoid running the app from a file URL.
