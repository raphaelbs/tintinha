# Writes include/fw_version.h with the firmware version.
#   CI (GitHub Actions): FW_VERSION from the release workflow, e.g. 1.4.0
#   Local builds: the latest v* tag + "+dev", e.g. 1.4.0+dev (never auto-updates to the same version)
# The header is only rewritten when the version changes, so other files don't recompile.
Import("env")
import os, subprocess

version = os.environ.get("FW_VERSION")
if not version:
    try:
        tag = subprocess.check_output(
            ["git", "describe", "--tags", "--abbrev=0", "--match", "v[0-9]*"],
            cwd=env.subst("$PROJECT_DIR"), stderr=subprocess.DEVNULL).decode().strip()
        version = tag.lstrip("v") + "+dev"
    except Exception:
        version = "0.0.0+dev"

path = os.path.join(env.subst("$PROJECT_DIR"), "include", "fw_version.h")
text = '#pragma once\n#define FW_VERSION "%s"\n' % version
old = open(path).read() if os.path.exists(path) else ""
if old != text:
    with open(path, "w") as f:
        f.write(text)
print("Firmware version", version)

# Public write-only key for the opt-in reports. Only the official release workflow
# sets it, so local builds and forks have no way to send anything.
key = os.environ.get("TELEMETRY_KEY")
if key:
    env.Append(CPPDEFINES=[("TELEMETRY_KEY", env.StringifyMacro(key))])
