#!/usr/bin/env python3
"""Rebuild gotinha.3mf, the Bambu Studio project with every printed part.

    python3 docs/case/make_3mf.py            # after changing any STL file here
    python3 docs/case/make_3mf.py --check    # fails if the project is out of date

The STL files are the source. The black drops of the buttons are the grooves in
their STL, filled up to the face. a1-mini.json has the settings, named after the
official presets, so Bambu Studio applies its own values. Rebuilding needs
NumPy, trimesh, shapely and manifold3d. Checking needs only Python.
"""
import hashlib
import json
from pathlib import Path
import sys
import zipfile

HERE = Path(__file__).resolve().parent
OUT = HERE / "gotinha.3mf"
ORANGE, BLACK, TPU = 1, 2, 3  # the filaments in a1-mini.json
BED, STEP, GAP = 180, 216, 10  # Bambu Studio leaves a fifth of the bed between plates
DATE = (2026, 1, 1, 0, 0, 0)  # the same input gives the same file

# Each plate: its name, then rows of (file, name, filament). Buttons get a second color.
PLATES = [
    ("Black", [[("stl/01-front-shell.stl", "01 Front shell", BLACK)],
               [("stl/02-back-cover.stl", "02 Back cover", BLACK), ("stl/03-pocket-clip.stl", "03 Pocket clip", BLACK)]]),
    ("Orange", [[("stl/04-scarf.stl", "04 Scarf", ORANGE), ("stl/05-Plic.stl", "05 Plic", (ORANGE, BLACK)),
                 ("stl/06-Ploc.stl", "06 Ploc", (ORANGE, BLACK))]]),
    ("Black TPU", [[("stl/07-USB-C-plug-TPU.stl", "07 USB-C plug", TPU), ("stl/08-microSD-plug-TPU.stl", "08 microSD plug", TPU)]]),
    ("Option: other backs", [[("optional/02B-screw-on-cover.stl", "02B Screw-on cover", BLACK),
                              ("optional/02C-snap-fit-cover.stl", "02C Snap-fit cover", BLACK)],
                             [("optional/03-plain-clip.stl", "03 Plain clip", BLACK)]]),
    ("Option: snug buttons", [[("optional/05-Plic-snug.stl", "05 Plic, snug", (ORANGE, BLACK)),
                               ("optional/06-Ploc-snug.stl", "06 Ploc, snug", (ORANGE, BLACK))]]),
    ("Option: fit tests", [[("fit-test/front-shell-sample.stl", "Front shell sample", BLACK),
                            ("fit-test/back-cover-sample.stl", "Back cover sample", BLACK)],
                           [("fit-test/USB-C-port-sample.stl", "USB-C port sample", BLACK)]]),
]
GROOVE = .6


def sources():
    """What the project was made from, stored inside it."""
    used = {file for _, rows in PLATES for row in rows for file, *_ in row} | {"a1-mini.json", Path(__file__).name}
    lines = []
    for name in sorted(used):
        data = (HERE / name).read_bytes()
        if not name.endswith(".stl"):
            data = data.replace(b"\r\n", b"\n")  # Windows checkouts
        lines.append(f"{hashlib.sha256(data).hexdigest()}  {name}\n")
    return "".join(lines)


def drop(body):
    """Fills the grooves in the face on the bed."""
    import manifold3d
    import numpy as np
    from shapely.geometry import Polygon
    loops = sorted((np.array(loop)[:, :2] for loop in body.section([0, 0, 1], [0, 0, GROOVE / 2]).discrete),
                   key=lambda loop: -Polygon(loop).area)
    grooves = [loop[:-1] if Polygon(loop).exterior.is_ccw else loop[:-1][::-1] for loop in loops[1:]]
    assert grooves, "a button without a symbol"
    solid = manifold3d.CrossSection(grooves).extrude(GROOVE).to_mesh()
    import trimesh
    return trimesh.Trimesh(solid.vert_properties[:, :3], solid.tri_verts)


def build():
    import numpy as np
    import trimesh

    def load(file, name, filament):
        body = trimesh.load_mesh(HERE / file)
        parts = [(body, filament, name)]
        if isinstance(filament, tuple):
            parts = [(body, filament[0], name), (drop(body), filament[1], name + ", black drop")]
        for mesh, _, title in parts:
            mesh.merge_vertices()
            assert mesh.is_volume, title + " is not a closed solid"
        assert abs(body.bounds[0][2]) < 1e-3, name + " is not on the bed"
        return name, parts, body.bounds

    def number(v):
        return f"{v:.6f}".rstrip("0").rstrip(".") if abs(v) > 5e-7 else "0"

    def meta(key, value):
        return f'<metadata key="{key}" value="{value}"/>'

    columns = int(round(len(PLATES) ** .5))
    columns += len(PLATES) ** .5 > columns  # as Bambu Studio lays out its plates
    objects, items, parts_config, plates_config, last = [], [], [], [], 0
    for index, (plate, rows) in enumerate(PLATES):
        origin = np.array([index % columns * STEP, -(index // columns) * STEP, 0.])
        rows = [[load(*part) for part in row] for row in rows]
        deep = [max(hi[1] - lo[1] for _, _, (lo, hi) in row) for row in rows]
        y, here = (BED + sum(deep) + GAP * (len(rows) - 1)) / 2, []
        assert y < BED - 8, plate + " is too deep"
        for row, depth in zip(rows, deep):
            wide = sum(hi[0] - lo[0] for _, _, (lo, hi) in row) + GAP * (len(row) - 1)
            assert wide < BED - 16, plate + " is too wide"
            x = (BED - wide) / 2
            for name, parts, (lo, hi) in row:
                size, middle, ids = hi - lo, (hi + lo) / 2, []
                for mesh, filament, title in parts:
                    last += 1
                    ids.append((last, filament, title))
                    objects.append(f'<object id="{last}" type="model"><mesh><vertices>'
                                   + "".join('<vertex x="%s" y="%s" z="%s"/>' % tuple(map(number, v)) for v in mesh.vertices - middle)
                                   + "</vertices><triangles>" + "".join('<triangle v1="%d" v2="%d" v3="%d"/>' % tuple(f) for f in mesh.faces)
                                   + "</triangles></mesh></object>")
                last += 1
                objects.append(f'<object id="{last}" type="model"><components>'
                               + "".join(f'<component objectid="{i}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>' for i, *_ in ids) + "</components></object>")
                at = origin + [x + size[0] / 2, y - depth / 2, size[2] / 2]
                items.append(f'<item objectid="{last}" transform="1 0 0 0 1 0 0 0 1 {" ".join(map(number, at))}" printable="1"/>')
                parts_config.append(f'<object id="{last}">' + meta("name", name) + meta("extruder", ids[0][1]) + "".join(
                    f'<part id="{i}" subtype="normal_part">' + meta("name", title) + meta("matrix", "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1")
                    + meta("extruder", filament) + "</part>" for i, filament, title in ids) + "</object>")
                here.append(last)
                x += size[0] + GAP
            y -= depth + GAP
        plates_config.append("<plate>" + meta("plater_id", index + 1) + meta("plater_name", plate) + meta("locked", "false") + "".join(
            "<model_instance>" + meta("object_id", i) + meta("instance_id", 0) + meta("identify_id", 100 + i) + "</model_instance>" for i in here) + "</plate>")

    settings = json.loads((HERE / "a1-mini.json").read_text())
    for key in ("wipe_tower_x", "wipe_tower_y"):
        settings[key] = settings[key][:1] * len(PLATES)
    xml = '<?xml version="1.0" encoding="UTF-8"?>\n'
    package = "http://schemas.openxmlformats.org/package/2006/"
    model = "http://schemas.microsoft.com/3dmanufacturing/"
    files = {
        "[Content_Types].xml": f'{xml}<Types xmlns="{package}content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                               '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/><Default Extension="config" ContentType="application/xml"/><Default Extension="txt" ContentType="text/plain"/></Types>',
        "_rels/.rels": f'{xml}<Relationships xmlns="{package}relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="{model}2013/01/3dmodel"/></Relationships>',
        "3D/3dmodel.model": f'{xml}<model unit="millimeter" xml:lang="en-US" xmlns="{model}core/2015/02" xmlns:BambuStudio="http://schemas.bambulab.com/package/2021">'
                            f'<metadata name="Application">BambuStudio-{settings["version"]}</metadata><metadata name="BambuStudio:3mfVersion">1</metadata><metadata name="Title">Gotinha Direta</metadata>'
                            f'<resources>{"".join(objects)}</resources><build>{"".join(items)}</build></model>',
        "Metadata/model_settings.config": f'{xml}<config>{"".join(parts_config)}{"".join(plates_config)}</config>',
        "Metadata/project_settings.config": json.dumps(settings, indent=4, sort_keys=True),
        "Metadata/sources.txt": sources(),
    }
    with zipfile.ZipFile(OUT, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, text in files.items():
            info = zipfile.ZipInfo(name, DATE)
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, text)
    print(f"{OUT.name}: {len(items)} parts on {len(PLATES)} plates, {OUT.stat().st_size / 1e6:.1f} MB")


def check():
    listed = {file for _, rows in PLATES for row in rows for file, *_ in row}
    missing = [str(p.relative_to(HERE)) for p in sorted(HERE.glob("*/*.stl")) if p.relative_to(HERE).as_posix() not in listed]
    if missing:
        raise SystemExit("Not on any plate: " + ", ".join(missing))
    with zipfile.ZipFile(OUT) as archive:
        made = archive.read("Metadata/sources.txt").decode() if "Metadata/sources.txt" in archive.namelist() else ""
    old = set(sources().splitlines()) - set(made.splitlines())
    if old:
        raise SystemExit("gotinha.3mf is out of date. Run make_3mf.py. Changed: " + ", ".join(sorted(line.split()[1] for line in old)))
    print("gotinha.3mf matches its parts")


if __name__ == "__main__":
    if sys.argv[1:] == ["--check"]:
        check()
    elif sys.argv[1:]:
        raise SystemExit(__doc__)
    else:
        build()
        check()
