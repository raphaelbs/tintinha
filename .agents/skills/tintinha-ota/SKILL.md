---
name: tintinha-ota
description: Rehearse or verify a Tintinha ESP32-S3 update over Wi-Fi. Use for release readiness, settings migration, the Release and Simulator workflows, publishing the browser simulator independently on GitHub Pages, firmware.bin checks, missed updates or suspected rollback. Applies to preparar deploy, conferir OTA and atualização do crachá.
---

# Tintinha OTA

Identify the requested scope first. A local test, a publication and a check of a live release are separate operations. Keep a local candidate local when asked. Push to `main` only when the user authorizes publishing that work. Other badges can install it automatically.

## Before publication

1. Compare the intended changes with `origin/main`, including unpublished commits, the index and the working tree. Check [Release](../../../.github/workflows/release.yml) and [Simulator](../../../.github/workflows/pages.yml) at the candidate revision. A simulator-only push skips OTA. A mixed push needs both checks. See [how to distinguish the workflows](references/pages.md).
2. Follow [Build and simulate](references/preflight.md) for version selection, saved settings and a release-like build without personal credentials. Run the relevant regression paths before publishing. Avoid USB uploads.
3. For a change to discovery, repository name, version comparison or asset layout, [replay the installed client](references/replay.md). An upgrade starts with the code already on the badge. If a bridge release is needed, confirm it survived a physical reboot before changing the address.

## Publication and diagnosis

- An authorized push uses the normal workflow. Record the commit SHA. Follow its **Release** run through build, simulation and publication. Inspect failed or skipped steps before retrying. Check for an existing tag and asset before considering a rerun.
- [Verify the published update](references/verify.md) against the intended commit, GitHub's first redirect and the actual ESP32-S3 binary. Use the same checks independently for a read-only request.
- [Verify the live simulator](references/pages.md) after its deployment. The fictional v9.9.9 in the browser exercises the confirmation flow only. Use the release asset and the installed-client replay for OTA evidence.
- If a badge cannot find an update, compare the version on **Updates → Version** (under **Settings** through v1.7.0) with the version found by the installed client. Check automatic scheduling, manual lookup and rollback separately.

Report the candidate or published tag, commit and run link when available, tests performed, asset size and digest when verified, and any outstanding hardware check. Only report installation after confirmation on the badge following restart.
