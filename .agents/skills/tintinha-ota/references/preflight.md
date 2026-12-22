# Build and simulate

## Determine what would ship

Check the [changed paths and simulator workflow](pages.md) before determining a release number. Host tests and browser changes can ship independently. When the ESP32 source also changes, test the same native captures against the WebAssembly build using the planned version.

From a checkout with full history and tags, use `git describe --tags --abbrev=0 --match 'v[0-9]*'` and inspect `git log --format='%s%n%b' <tag>..HEAD`. Include planned commit messages. The workflow scans **every subject and body** in that range, including commits that were individually skipped by path filters.

| First matching rule | Result |
| --- | --- |
| The commit that will run in Actions already has a numeric release tag | Skip release |
| No reachable release tag in a complete history | 1.0.0 |
| `^[a-z]+(\([^)]*\))?!:` or `BREAKING CHANGE` | Next major |
| `^feat(\([^)]*\))?:` | Next minor |
| Anything else | Next patch |

Use `FW_VERSION` without a leading `v` in a release build. [tools/version.py](../../../../tools/version.py) generates the ignored `include/fw_version.h`. A local `+dev` build compares equal to its base release in `otaIsNewer`.

## Test an exact snapshot

On Linux use Bash, PlatformIO, GCC, G++, Python 3 and GNU coreutils. Set `VERSION` to the expected number, for example `VERSION=1.6.1`. Run from the repository root. The default source is the index. Review `git diff --cached` and check for omitted changes first. To check a committed snapshot without staging anything, set `SOURCE=HEAD` or a trusted tag.

```bash
(
  set -euo pipefail
  [[ ${VERSION:?Set VERSION without v} =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
  tmp=$(mktemp -d)
  trap 'rm -r -- "$tmp"' EXIT
  mkdir "$tmp/source"
  if [[ -n ${SOURCE:-} ]]; then
    tree=$(git rev-parse --verify "${SOURCE}^{tree}")
  else
    tree=$(git write-tree)
  fi
  echo "Testing tree $tree"
  git archive "$tree" | tar -x -C "$tmp/source"
  cd "$tmp/source"
  test ! -e include/secrets.h
  export PLATFORMIO_BUILD_DIR="$tmp/build"
  export PLATFORMIO_LIBDEPS_DIR="${PLATFORMIO_LIBDEPS_DIR:-$tmp/libdeps}"
  FW_VERSION="$VERSION" pio run -e epaper154
  grep -Fx "#define FW_VERSION \"$VERSION\"" include/fw_version.h
  bin="$PLATFORMIO_BUILD_DIR/epaper154/firmware.bin"
  size=$(stat -c %s "$bin")
  echo "$size bytes"
  (( size > 0 && size <= 0x330000 ))
  bash test/simulate.sh "$tmp/pt"
  bash test/simulate.sh "$tmp/en" en
)
```

On success compare the printed tree with `git rev-parse 'HEAD^{tree}'` once committed. The temporary captures are deleted. For visual inspection keep separate capture directories as in [Testing before a push](../../../../SETUP.md#testing-before-a-push). Both simulations need the same dependency path used for the build. If reusing an existing `PLATFORMIO_LIBDEPS_DIR`, use an absolute path. The slot limit comes from `default_8MB.csv` for `epaper154`. Recheck the partition layout if the platform changes.

## Preserve existing badges

- Check `loadSettings` in `src/main.cpp` against `Settings` in `include/app.h`. It reads the saved byte prefix over defaults. Preserve offsets, enum IDs and the version byte when appending compatible fields. An older binary may reject a longer blob on rollback. Exercise short, malformed and current settings, save and reboot.
- For the v1.8 transition, keep the 26-byte settings blob and store `InactiveHours` in the separate `inactive` key. Verify custom work hours convert to their complement, the old default becomes 23:00–07:00, equal times disable the pause and offline alarms still run. The retained status timestamp uses three former padding bytes before `State::ev`. Compare `st` and `hist` addresses in the new and old ESP32 ELFs.
- Keep `State` and the saved battery history layout compatible. Investigate a size assertion before changing it.
- Include the binary PBMs in `art/quintal` in the snapshot. Both builds generate `quintal_data.h` in their own build directories. Check `motionUpgrade` for legacy IDs, animation preferences and hidden titles. Keep bytes 12 and 23 compatible with older releases.
- In `test/sim/scenarios.cpp` use `menuAndUpgrade`, `tones` and `batterySettings` for earlier settings. `weatherTest::schedule` in `test/sim/weather_cases.h` checks the v1.5.0 prefix and weather opt-in. `otaRename` covers the old path, a failed download and rollback bookkeeping. `menuUpdate` drives the main menu to a simulated restart. Check `test/sim/update_cases.h` for the BOOT dialog, cancellation, rollback, alert precedence and the automatic path.

The host uses fake peripherals. It cannot prove a real flash write, rollback, panel cleanup or speaker volume.
