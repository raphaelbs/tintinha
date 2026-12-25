#!/usr/bin/env python3
"""Measure a video of Settings > Screen & sound > Test screen > Real screens.

    bash test/simulate.sh /tmp/screens pt        # what every screen should look like
    python3 test/panel_video.py video.mp4 /tmp/screens --frame 4
    python3 test/panel_video.py video.mp4 /tmp/screens --corners 210,300 680,305 675,770 205,765 --out /tmp/new
    python3 test/panel_video.py ... --out /tmp/new --against /tmp/old

--frame saves one picture of the video, to read the corners from. They are the
centers of the four black marks: top left, top right, bottom right, bottom left.
Run the simulator in the language of the badge. Needs ffmpeg, NumPy and Pillow.

Ink is how far black areas got, in thirds from left to right. Trace is how much
darker the darkest 1% of the empty paper is than its middle, so camera noise
counts too: compare it with the cards of the same video, not with zero.
"""
import argparse
import io
import json
from pathlib import Path
import subprocess

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

FPS = 10
MARKS = [(11, 11), (189, 11), (189, 189), (11, 189)]


def linear(pixels):
    v = pixels.astype(np.float32) / 255
    return np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)


def homography(corners):
    rows, right = [], []
    for (x, y), (u, v) in zip(MARKS, corners):
        rows += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
        right += [u, v]
    return np.append(np.linalg.solve(np.array(rows, float), right), 1).reshape(3, 3)


def warp(frame, corners):
    """The panel, 200 x 200, averaging four samples in every pixel."""
    at = (np.arange(400) + .5) / 2
    x, y = np.meshgrid(at, at)
    u, v, w = homography(corners) @ np.stack([x.ravel(), y.ravel(), np.ones(x.size)])
    h, wide = frame.shape
    u, v = np.clip(u / w, 0, wide - 1.01), np.clip(v / w, 0, h - 1.01)
    i, j = u.astype(int), v.astype(int)
    f, g = u - i, v - j
    out = (frame[j, i] * (1 - f) + frame[j, i + 1] * f) * (1 - g) + (frame[j + 1, i] * (1 - f) + frame[j + 1, i + 1] * f) * g
    return out.reshape(200, 2, 200, 2).mean((1, 3)).astype(np.float32)


def still(video, seconds):
    png = subprocess.run(["ffmpeg", "-v", "error", "-ss", str(seconds), "-i", video, "-frames:v", "1",
                          "-f", "image2pipe", "-c:v", "png", "-"], capture_output=True, check=True).stdout
    return Image.open(io.BytesIO(png))


def frames(video):
    wide, high = still(video, 0).size
    pipe = subprocess.Popen(["ffmpeg", "-v", "error", "-i", video, "-vf", f"fps={FPS}", "-f", "rawvideo",
                             "-pix_fmt", "gray", "-"], stdout=subprocess.PIPE)
    while len(raw := pipe.stdout.read(wide * high)) == wide * high:
        yield linear(np.frombuffer(raw, np.uint8).reshape(high, wide))


def shape(image):
    v = image - image.mean()
    return (v / (np.linalg.norm(v) + 1e-9)).ravel()


def refine(frame, target, corners):
    """Nudge the corners until the first screen matches best."""
    corners, step = np.array(corners, float), 4.
    best = shape(warp(frame, corners)) @ target
    while step > .1:
        moved = False
        for i in range(8):
            for sign in (-1, 1):
                trial = corners.copy()
                trial[i // 2, i % 2] += sign * step
                score = shape(warp(frame, trial)) @ target
                if score > best:
                    corners, best, moved = trial, score, True
        if not moved:
            step /= 2
    return corners, best


def align(likeness, lengths):
    """Start of each screen: in order, without overlap, each up for most of its time."""
    n, k = likeness.shape
    sums = np.vstack([np.zeros(k), np.cumsum(likeness, 0)])
    best, choice = np.zeros(n + 1), []
    for j, length in enumerate(lengths):
        score, came = np.full(n + 1, -np.inf), np.zeros(n + 1, int)
        for t in range(length, n + 1):
            here = best[t - length] + (sums[t, j] - sums[t - length, j]) / length
            score[t], came[t] = (here, t) if here > score[t - 1] else (score[t - 1], came[t - 1])
        best = score
        choice.append(came)
    if not np.isfinite(best[n]):
        raise SystemExit("The video is shorter than the test.")
    starts, t = [], n
    for came, length in zip(reversed(choice), reversed(lengths)):
        t = came[t] - length
        starts.append(t)
    return starts[::-1]


def grow(mask, radius):
    return np.asarray(Image.fromarray(mask.astype(np.uint8) * 255).filter(ImageFilter.MaxFilter(2 * radius + 1))) > 0


def paper(images, blanks):
    """The light on the panel. The empty parts of the cards show it, with the shadow
    of the case at the rim. A smooth surface fills in where every card has ink.
    That is good enough for black, but traces are only measured where a card was empty."""
    y, x = np.mgrid[-1:1:200j, -1:1:200j]
    terms = np.stack([np.ones_like(x), x, y, x * y, x * x, y * y], -1)
    count = np.sum(blanks, 0)
    seen = count > 0
    level = np.sum(np.where(blanks, images, 0), 0) / np.maximum(count, 1)
    smooth = terms @ np.linalg.lstsq(terms[seen], level[seen], rcond=None)[0]
    # Single pixels of a card have noise of their own, so take a little around them.
    ratio = np.pad(np.where(seen, level / smooth, 1), 1, mode="edge")
    return smooth * sum(ratio[j:j + 200, i:i + 200] for i in range(3) for j in range(3)) / 9, seen


def main():
    args = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    args.add_argument("video")
    args.add_argument("screens", type=Path)
    args.add_argument("--frame", type=float, metavar="SECONDS")
    args.add_argument("--corners", nargs=4, metavar="X,Y")
    args.add_argument("--out", type=Path, default=Path("panel-video"))
    args.add_argument("--against", type=Path, metavar="OUT")
    args = args.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    if args.frame is not None or not args.corners:
        still(args.video, args.frame or 0).save(args.out / "frame.png")
        return print("Read the corners from", args.out / "frame.png")

    names, lengths = [], []
    for line in (args.screens / "tour.txt").read_text().splitlines():
        name, _, ms = line.split()
        names.append(name)
        lengths.append(int(int(ms) / 1000 * FPS * .8))
    names, lengths = names[:-1], lengths[:-1]  # the last one has the times of this badge
    black = [np.asarray(Image.open(args.screens / f"{name}.pbm").convert("L")) == 0 for name in names]
    soft = [Image.fromarray(np.uint8(~b) * 255).filter(ImageFilter.GaussianBlur(1)) for b in black]
    targets = np.stack([shape(np.asarray(s, np.float32)) for s in soft])

    # The corners are only roughly right at first. Find the first screen, then refine them on it.
    corners = np.array([[float(v) for v in c.split(",")] for c in args.corners])
    best = max(((float(shape(warp(f, corners)) @ targets[0]), i, f) for i, f in enumerate(frames(args.video))
                if i < 90 * FPS and i % 3 == 0), key=lambda found: found[0])
    corners, match = refine(best[2], targets[0], corners)
    if match < .8:
        raise SystemExit(f"The first screen does not match ({match:.2f}). Check the corners and the language.")
    film = np.stack([warp(f, corners) for f in frames(args.video)])
    likeness = np.stack([targets @ shape(f) for f in film])
    starts = align(likeness, lengths)
    pictures = [np.median(film[s + n // 2:s + n], 0) for s, n in zip(starts, lengths)]

    inside = np.zeros((200, 200), bool)
    inside[6:194, 6:194] = True  # the picture is never sharp enough at the rim of the panel
    blanks = [~grow(b, 4) & inside for b in black]
    solid = [~grow(~b, 2) for b in black]
    cards = [i for i, b in enumerate(black) if b.mean() < .05 and b[11, 11] and b[189, 189]]
    # A card is compared with the others, which tells how much is noise.
    lights = {i: paper([pictures[k] for k in cards if k != i], [blanks[k] for k in cards if k != i]) for i in [*cards, None]}
    light = lights[None][0]
    dark = np.median((pictures[0] / light)[solid[0]])  # right after a full refresh
    result, sheet = [], []
    for i, name in enumerate(names):
        own, seen = lights.get(i, lights[None])
        blank = blanks[i] & seen
        level = pictures[i] / own
        level = level / np.median(level[blank])
        level = (level - dark) / (1 - dark)
        ink = []
        for part in (slice(0, 67), slice(67, 133), slice(133, 200)):
            # Ink that was already there tells whether an update let it fade.
            mask = solid[i][:, part]
            kept = mask & black[i - 1][:, part] if i else mask
            here = level[:, part][kept if kept.sum() > 40 else mask]
            ink.append(round(float(100 * (1 - here.mean()))) if here.size > 40 else None)
        empty = level[blank]
        trace = 100 * (np.median(empty) - np.sort(empty)[:max(1, empty.size // 100)].mean())
        result.append(dict(screen=name, seconds=round(starts[i] / FPS, 1), match=round(float(likeness[starts[i]:starts[i] + lengths[i], i].mean()), 3),
                           ink=ink, trace=round(float(trace), 1), card=i in cards))
        sheet.append(np.uint8(np.clip(level, 0, 1) ** (1 / 2.2) * 255))
        Image.fromarray(sheet[-1]).save(args.out / f"{name}.png")
    (args.out / "result.json").write_text(json.dumps(result, indent=1))

    old = json.loads((args.against / "result.json").read_text()) if args.against else None
    if old and [r["screen"] for r in old] != names:
        raise SystemExit("The other video is of a different test.")
    columns = 3 if old else 2
    page = Image.new("L", (columns * 210 + 10, len(names) * 226 + 10), 200)
    draw = ImageDraw.Draw(page)
    print("screen     seconds  match  ink left/middle/right  trace" + ("    before: ink, trace" if old else ""))
    for i, r in enumerate(result):
        y = 226 * i + 24
        row = [("simulator", Image.fromarray(np.uint8(~black[i]) * 255))]
        if old:
            row.append((f"before  ink {old[i]['ink']}  trace {old[i]['trace']}", Image.open(args.against / f"{names[i]}.png")))
        row.append((f"video  ink {r['ink']}  trace {r['trace']}", Image.fromarray(sheet[i])))
        for x, (title, picture) in enumerate(row):
            draw.text((210 * x + 10, y - 14), title, fill=0)
            page.paste(picture, (210 * x + 10, y))
        ink = "/".join("-" if v is None else str(v) for v in r["ink"])
        before = f"    {old[i]['ink']}, {old[i]['trace']}" if old else ""
        print(f"{r['screen']:10} {r['seconds']:7} {r['match']:6} {ink:>22} {r['trace']:6}{'  card' if r['card'] else ''}{before}")
    page.save(args.out / "sheet.png")
    print("Pictures in", args.out / "sheet.png")


if __name__ == "__main__":
    main()
