"""Make a self-contained scan replay using only the Python standard library."""
from base64 import b64encode
import json
from pathlib import Path
from struct import pack
import sys
import zlib


def chunk(tag, data):
    return pack(">I", len(data)) + tag + data + pack(">I", zlib.crc32(tag + data))


def sprite(rows, count):
    header = pack(">IIBBBBB", 600, 200 * count, 8, 0, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
    png += chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
    return b64encode(png).decode("ascii")


# GFX pixels run MSB first. The independent pulse model counts LSB first.
pixels = [bytes(255 if b & (128 >> i) else 0 for i in range(8)) for b in range(256)]
palette = bytes(round(255 * i / 8) for i in range(9)).ljust(256, b"\0")


def read_bursts(stream):
    while line := stream.readline():
        count, number, group = line.decode().strip().split(" ", 2)
        rows, errors, moving, targets = bytearray(), [], [], []
        for _ in range(int(count)):
            drawn, target, levels = stream.read(5000), stream.read(5000), stream.read(40000)
            if len(levels) != 40000 or max(levels) > 8:
                raise ValueError("Invalid motion trace")
            errors.append(sum(bin(x ^ y).count("1") for x, y in zip(drawn, target)))
            moving.append(40000 - levels.count(0) - levels.count(8))
            targets.append(target)
            left, center = b"".join(map(pixels.__getitem__, drawn)), b"".join(map(pixels.__getitem__, target))
            right = levels.translate(palette)
            for i in range(0, 40000, 200):
                rows += b"\0" + left[i:i+200] + center[i:i+200]
                rows += b"".join(right[j:j+8][::-1] for j in range(i, i+200, 8))
        landing = targets.index(targets[-1])
        drift = [i >= landing and t != targets[-1] for i, t in enumerate(targets)]
        yield dict(group=group, number=int(number), errors=errors, moving=moving,
                   landing=landing, drift=drift, image=sprite(rows, len(targets)))


if __name__ == "__main__":
    source, destination, language = sys.argv[1:]
    with open(source, "rb") as trace:
        bursts = list(read_bursts(trace))
    page = Path(__file__).with_name("replay.html").read_text(encoding="utf-8")
    page = page.replace("{{lang}}", "en" if language == "en" else "pt-BR")
    Path(destination).write_text(page.replace("{{bursts}}", json.dumps(bursts)), encoding="utf-8")
    print(f"Saved {destination} ({len(bursts)} transitions)" if len(bursts) > 1 else f"Saved {destination}")
