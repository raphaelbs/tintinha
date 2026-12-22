# Verify the live OTA path

## Match the workflow to the release

Find the Release run for the intended commit. For example, use `gh run list --repo raphaelbs/tintinha --workflow release.yml --commit "$RELEASE_SHA"` and `gh run watch "$RUN_ID" --repo raphaelbs/tintinha --exit-status` for a running job. Inspect the steps. A run can succeed with publication skipped on an already tagged commit. Documentation can move `main` ahead of the released commit.

## Check what a badge sees

For the current latest release, supply the expected `VERSION` without `v`, full `RELEASE_SHA` and `RUN_ID`. Use Bash, Git, authenticated GitHub CLI, curl, Python 3 and esptool v5. Set `ESPTOOL` to the executable path if needed. PlatformIO usually installs it under `$PLATFORMIO_CORE_DIR/packages/tool-esptool/esptool`.

```bash
(
  set -euo pipefail
  [[ ${VERSION:?} =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && ${RELEASE_SHA:?} =~ ^[a-f0-9]{40}$ ]]
  tmp=$(mktemp -d)
  trap 'rm -r -- "$tmp"' EXIT
  repo=raphaelbs/tintinha
  base="https://github.com/$repo/releases"
  tag="refs/tags/v$VERSION"
  sha=$(git ls-remote --exit-code "https://github.com/$repo.git" "$tag" "$tag^{}" | tail -1 | cut -f1)
  test "$sha" = "$RELEASE_SHA"
  gh run view "${RUN_ID:?}" --repo "$repo" --json name,headSha,conclusion,jobs,url > "$tmp/run"
  gh api "repos/$repo/releases/latest" > "$tmp/release"
  code=$(curl -q -fsS --max-time 25 -I -D "$tmp/headers" -o /dev/null -w '%{http_code}' "$base/latest")
  location=$(tr -d '\r' < "$tmp/headers" | awk 'tolower($1)=="location:"{print $2}' | tail -1)
  [[ $code == 3?? && $location == "$base/tag/v$VERSION" ]] || {
    echo "HEAD returned $code without a direct redirect to v$VERSION" >&2
    exit 1
  }
  echo "$code $location"
  url="$base/download/v$VERSION/firmware.bin"
  curl -q -fsSL --proto '=https' --proto-redir '=https' --max-time 120 "$url" -o "$tmp/firmware.bin"
  cd "$tmp"
  python3 -I - "$VERSION" "$RELEASE_SHA" "$url" <<'PY'
import hashlib, json, sys
from pathlib import Path
v, commit, url = sys.argv[1:]
run, rel = (json.loads(Path(f).read_text()) for f in ("run", "release"))
assert run["name"] == "Release" and run["headSha"] == commit and run["conclusion"] == "success"
passed = {s["name"] for j in run["jobs"] for s in j["steps"] if s["conclusion"] == "success"}
assert {"Build", "Simulate badge", "Publish"} <= passed, passed
assert rel["tag_name"] == "v" + v and not (rel["draft"] or rel["prerelease"])
asset, = (a for a in rel["assets"] if a["name"] == "firmware.bin")
assert asset["state"] == "uploaded" and asset["browser_download_url"] == url
data = Path("firmware.bin").read_bytes()
digest = "sha256:" + hashlib.sha256(data).hexdigest()
assert len(data) == asset["size"] <= 0x330000 and data[0] == 0xe9
assert v.encode() + b"\0" in data and digest == asset["digest"]
print(run["url"], rel["html_url"], len(data), digest, sep="\n")
PY
  "${ESPTOOL:-esptool}" --chip esp32s3 image-info firmware.bin > info
  grep -E '^Chip ID:.*ESP32-S3' info
  grep -E '^Checksum:.*\(valid\)' info
  grep -E '^Validation hash:.*\(valid\)' info
)
```

Respect the first hop. `src/ota.cpp` disables automatic redirects for HEAD and parses `/releases/tag/v` from Location. Only the binary GET follows redirects. Avoid printing temporary signed download URLs. The esptool application metadata may show the framework's version. Check the firmware's own version separately.

## If a badge stays on an older release

- Compare **Settings → Updates → Check now** in `src/menu.cpp` with `autoUpdate` in `src/main.cpp`. Manual discovery offers installation. Automatic discovery requires a successful calendar sync, enabled updates and 20 hours since the previous check, if any. A known battery below 30% blocks it unless charging. Active meetings, a current reminder or a reminder due within 60 seconds also defer it.
- Trace `otaInstall`, `otaBootCheck` and `otaMarkGood`. A complete, finished write normally records `pending` in the `ota` namespace before restart. A different running version at that check marks the pending release `bad` and blocks automatic retry. An early reset after that check may leave no pending marker. The new image is marked valid just before deep sleep.
- For redirect or version issues, [replay the installed version](replay.md) with the observed status and Location. A live asset and a simulated restart cannot confirm which slot the real badge booted.
