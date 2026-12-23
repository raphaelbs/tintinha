"""Pack Tintinha's native monochrome art for PlatformIO and the host simulator."""
from pathlib import Path
import re
import sys


def pack(project, output):
    lines = [
        "// Generated from art/quintal. Edit the PBMs instead.",
        "#pragma once",
        "#include <stdint.h>",
        "namespace quintal {",
        "// `sync` is the same scene with Tintinha holding her calendar.",
        "struct Sprite { const uint8_t *bits; uint8_t width, height; const Sprite *sync; };",
    ]
    sizes = {}
    for path in sorted((project / "art" / "quintal").glob("*.pbm")):
        # Adafruit GFX and binary PBM use the same MSB-first, byte-padded rows.
        # Split exactly twice, as a pixel byte may itself be a newline.
        magic, size, data = path.read_bytes().split(b"\n", 2)
        width, height = map(int, size.split())
        if not re.fullmatch(r"[a-z][a-z_]*", path.stem) or magic != b"P4":
            raise ValueError(f"{path}: expected a lowercase name and a binary PBM")
        if not (0 < width <= 118 and 0 < height <= 116):
            raise ValueError(f"{path}: artwork exceeds the 118 x 116 drawing area")
        if len(data) != ((width + 7) // 8) * height:
            raise ValueError(f"{path}: wrong number of bytes for {width} x {height}")
        sizes[path.stem] = width, height
        lines.append(f"constexpr uint8_t {path.stem}_bits[] = {{")
        for start in range(0, len(data), 20):
            lines.append("  " + "".join(f"0x{b:02x}," for b in data[start:start + 20]))
        lines.append("};")
    scenes = [name for name in sizes if not name.startswith("sync_")]
    if extra := sizes.keys() - set(scenes) - {f"sync_{name}" for name in scenes}:
        raise ValueError(f"art/quintal: no original for {', '.join(sorted(extra))}")
    for name in scenes:
        # The first calendar drawing predates this rule and has its own margins.
        if name != "sleep_night_cloudy" and sizes.get(f"sync_{name}") != sizes[name]:
            raise ValueError(f"art/quintal: {name}.pbm needs a sync_{name}.pbm of the same size")
        for sprite, twin in ((f"sync_{name}", "nullptr"), (name, f"&sync_{name}")):
            width, height = sizes[sprite]
            lines.append(f"constexpr Sprite {sprite} = {{{sprite}_bits, {width}, {height}, {twin}}};")
    lines.append("}  // namespace quintal\n")
    contents = "\n".join(lines).encode("ascii")
    if not output.exists() or output.read_bytes() != contents:
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(contents)


if "Import" in globals():  # PlatformIO pre-build script
    Import("env")
    directory = Path(env.subst("$BUILD_DIR")) / "generated"
    pack(Path(env.subst("$PROJECT_DIR")), directory / "quintal_data.h")
    env.Append(CPPPATH=[str(directory)])
elif __name__ == "__main__":
    pack(Path(__file__).resolve().parents[1], Path(sys.argv[1]))
