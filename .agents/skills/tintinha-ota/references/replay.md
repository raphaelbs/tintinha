# Replay an installed OTA client

From the repository root on Linux (glibc, Git, Bash, G++), set `FROM_VERSION` to a trusted local release tag's number and `VERSION` to the advertised version, both without `v`. For example, use `FROM_VERSION=1.5.0` and `VERSION=1.6.0`. The default fixture is a direct 302. To replay [the live first hop](verify.md), set both `HEAD_STATUS` and `HEAD_LOCATION` to the observed values. Use an empty string for a missing Location.

```bash
(
  set -euo pipefail
  number='^[0-9]+\.[0-9]+\.[0-9]+$'
  [[ ${FROM_VERSION:?} =~ $number && ${VERSION:?} =~ $number ]]
  [[ ${HEAD_STATUS+x} == "${HEAD_LOCATION+x}" && ${HEAD_STATUS-302} =~ ^[0-9]{3}$ ]]
  tmp=$(mktemp -d)
  trap 'rm -r -- "$tmp"' EXIT
  git archive "refs/tags/v$FROM_VERSION" include src/ota.cpp | tar -x -C "$tmp"
  printf '#define FW_VERSION "%s"\n' "$FROM_VERSION" > "$tmp/include/fw_version.h"
  for header in Preferences esp_https_ota esp_crt_bundle esp_ota_ops; do
    echo '#include "ota.h"' > "$tmp/$header.h"
  done
  cat > "$tmp/check.cpp" <<'CPP'
#include "app.h"
#include "ota.h"
int main(int, char **args) {
  const String base = args[1], target = args[2];
  const String lookup = base + "/latest";
  sim::ota.replies[lookup] = {atoi(args[3]), args[4]};
  char found[16] = {};
  const bool ok = otaLatest(found, sizeof found);
  for (const auto &url : sim::ota.requests) printf("HEAD %s\n", url.c_str());
  if (!ok || found != target || sim::ota.requests != std::vector<String>{lookup}) {
    fprintf(stderr, "Discovery failed or unexpected release '%s'\n", found);
    return 1;
  }
  const bool upgrade = strverscmp(found, fwVersion()) > 0;
  assert(otaIsNewer(found) == upgrade);
  if (upgrade) {
    assert(!otaIsBad(found));
    try {
      otaInstall(found, nullptr);
      return 2;  // installation returned without a restart
    } catch (const sim::Restart &) {}
    assert(sim::ota.download == base + "/download/v" + target + "/firmware.bin");
    assert(Preferences().getString("pending", "") == target);
  } else {
    assert(sim::ota.download.empty() && !sim::board.flash.count("pending"));
  }
  printf("PASS  %s -> %s (%s)\n", fwVersion(), found,
         upgrade ? "simulated restart" : "no update");
}
CPP
  g++ -std=gnu++17 -I"$tmp" -Itest/sim -I"$tmp/include" \
    "$tmp/src/ota.cpp" "$tmp/check.cpp" -o "$tmp/check"
  base=https://github.com/raphaelbs/tintinha/releases
  "$tmp/check" "$base" "$VERSION" "${HEAD_STATUS-302}" "${HEAD_LOCATION-$base/tag/v$VERSION}"
)
```

Repeat with an equal and an older target. Both should report `no update`. The host exercises tagged OTA code with the current [transport and flash stubs](../../../../test/sim/ota.h). It makes no network requests and never touches a device.

The first request should reach `raphaelbs/tintinha` directly. Starting with v1.2.1, only a 404 triggers a fallback to `raphaelbs/meeting-badge`. Earlier clients query the old name first and cannot follow the extra redirect after the rename. Use `otaRename` in the host suite to check the two-request fallback separately.
