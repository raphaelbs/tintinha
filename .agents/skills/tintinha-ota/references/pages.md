# Separate GitHub Pages from OTA

## Check what will run

Read the candidate [Release](../../../../.github/workflows/release.yml) and [Simulator](../../../../.github/workflows/pages.yml) workflows. Inspect the entire push with `git diff --name-status origin/main HEAD`, the index with `git diff --cached --name-status` and the working tree with `git status --short`.

| Change on main | Expected result |
| --- | --- |
| Only Markdown, `docs/`, `relay/`, `.agents/`, `.impeccable/` or `.gitignore` | No release or simulator deploy |
| Browser code, tests or `.github/workflows/pages.yml` alone | Simulator can deploy with the current release version. No new OTA tag |
| Firmware changes, including changes mixed with browser code | Release builds, tests and tags the firmware. Simulator deploys after that run succeeds |

A mixed push can create two Simulator runs. In the push run, **Match the latest released firmware** skips the build and deployment when the firmware inputs differ from the latest reachable tag. Look for the later `workflow_run` and a successful **deploy** job. A green run with a skipped deployment does not establish that the new site is live.

## Check before and after publication

1. Use the [local build instructions](../../../../web/README.md#build-and-test-locally). For a release candidate, export the intended numeric `FW_VERSION` for PlatformIO, the native captures and Emscripten. Recreate the English captures if the version changes. Compare C++ and WebAssembly with `node web/test.cjs .pio/pages .pio/screens-en`.
2. For an authorized publication, watch both workflows as applicable. Verify the release independently with [the asset and first redirect checks](verify.md). For a simulator-only change, confirm the latest release tag and asset digest stayed unchanged.
3. Inspect `gh run list --repo raphaelbs/tintinha --workflow pages.yml` and the deployment steps. Check `gh api repos/raphaelbs/tintinha/pages` for the public HTTPS address and workflow build type. Inspect the live site under the project path, both the start page and `simulator.html`, including `firmware.wasm` and the worker.
4. With the same Playwright environment, exact release version and English native captures, run `node web/test.cjs https://raphaelbs.github.io/tintinha/ .pio/screens-en`. Check the firmware label, correct WebAssembly MIME type, no unexpected requests, frame parity, audio, mobile and keyboard controls. For the About website field verify `gh api repos/raphaelbs/tintinha --jq .homepage`.
5. A website-only repair belongs in the Simulator workflow or browser code. Diagnose a failed deploy before rerunning it. Keep firmware release decisions separate. The browser never touches a real calendar, downloads an OTA asset or proves that a physical badge installed an update.
