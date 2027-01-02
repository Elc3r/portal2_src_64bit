#!/usr/bin/env python3
"""Check VBSP's glass frame models, transforms and lighting against their VMF instances."""

import argparse
from collections import Counter
from functools import lru_cache
import math
from pathlib import Path
import re
import struct


INSTANCES = Path(__file__).resolve().parents[3] / "game/sdk_content/maps/instances/p2editor"
FRAME = "models/props_ingame/window_frame_system_"


def entities(path):
    # Both the exported map and the stock frame VMFs put entities at
    # column zero. Only direct keys are needed, not nested editor blocks.
    for block in re.findall(r"^entity\n\{\n(.*?)^\}", path.read_text(), re.M | re.S):
        yield dict(re.findall(r'^\t"([^"]+)"\s+"([^"]*)"', block, re.M))


@lru_cache(None)
def models(filename):
    props = [e for e in entities(INSTANCES / filename) if e["classname"] == "prop_static"]
    if not props:
        raise ValueError(f"No static props in {filename}")
    return props


def rotation(angles):
    # AngleMatrix, represented by rows. Compare bases because VBSP can
    # decompose a rotation into a different but equivalent set of angles.
    pitch, yaw, roll = map(math.radians, angles)
    sp, sy, sr = map(math.sin, (pitch, yaw, roll))
    cp, cy, cr = map(math.cos, (pitch, yaw, roll))
    return ((cp*cy, sr*sp*cy-cr*sy, cr*sp*cy+sr*sy),
            (cp*sy, sr*sp*sy+cr*cy, cr*sp*sy-sr*cy),
            (-sp, sr*cp, cr*cp))


def rotate(matrix, vector):
    return tuple(sum(a*b for a, b in zip(row, vector)) for row in matrix)


def prop(model, origin, axes, lighting):
    # At the far end of the grid the float positions can differ by a few
    # ten-thousandths after the instance rotation and VMF formatting.
    return (model, tuple(round(v, 2) for v in origin),
            tuple(round(v, 4) for axis in axes for v in axis), tuple(round(v, 2) for v in lighting))


def expected_props(path):
    items = list(entities(path))
    lights = {e["targetname"]: e["origin"] for e in items if e["classname"] == "info_lighting"}
    for item in items:
        if item["classname"] != "func_instance":
            continue
        filename = Path(item["file"].replace("\\", "/")).name
        if not filename.startswith("glass_frame_"):
            continue
        matrix = rotation(map(float, item["angles"].split()))
        origin = tuple(map(float, item["origin"].split()))
        for model in models(filename):
            name = item["targetname"] + "-" + model["lightingorigin"]
            if name not in lights:
                raise ValueError(f"{filename} has no matching info_lighting {name}")
            offset = rotate(matrix, tuple(map(float, model["origin"].split())))
            axes = zip(*rotation(map(float, model["angles"].split())))
            yield prop(model["model"], (a+b for a, b in zip(origin, offset)),
                       (rotate(matrix, axis) for axis in axes), map(float, lights[name].split()))


def static_props(data):
    if struct.unpack_from("<4si", data) != (b"VBSP", 21):
        raise ValueError("Expected a Portal 2 v21 BSP")
    # LUMP_GAME_LUMP contains absolute file offsets. 'sprp' is a
    # multicharacter integer stored little endian (public/gamebspfile.h).
    directory, = struct.unpack_from("<i", data, 8 + 16 * 35)
    entries, = struct.unpack_from("<i", data, directory)
    for i in range(entries):
        tag, flags, version, offset, size = struct.unpack_from("<4sHHii", data, directory + 4 + 16*i)
        if tag == b"prps":
            break
    else:
        raise ValueError("Missing static prop game lump")
    if version != 9 or flags or offset < 0 or offset + size > len(data):
        raise ValueError("Expected uncompressed static prop lump v9")
    count, = struct.unpack_from("<i", data, offset)
    start = offset + 4
    names = [name.split(b"\0")[0].decode("ascii").lower().replace("\\", "/")
             for name, in struct.iter_unpack("<128s", data[start:start + 128*count])]
    start += 128 * count
    leaves, = struct.unpack_from("<i", data, start)
    start += 4 + 2 * leaves
    count, = struct.unpack_from("<i", data, start)
    start += 4
    if start + 72 * count != offset + size:
        raise ValueError("Invalid StaticPropLump_t array size")
    for row in struct.iter_unpack("<6fH5xB12x3f16x", data[start:offset + size]):
        yield names[row[6]], row


def compiled_props(path):
    for model, row in static_props(path.read_bytes()):
        if not model.startswith(FRAME):
            continue
        if not row[7] & 2:
            raise ValueError(f"Missing STATIC_PROP_USE_LIGHTING_ORIGIN on {model} at {row[:3]}")
        yield prop(model, row[:3], zip(*rotation(row[3:6])), row[8:])


def check_paired_panes(path):
    """Check the two 3 by 2 panes written by frame_test.cpp in world units."""
    data = path.read_bytes()

    def lump(index):
        offset, size, _, compressed = struct.unpack_from("<4i", data, 8 + 16 * index)
        if compressed or offset < 0 or size < 0 or offset + size > len(data):
            raise ValueError(f"Invalid BSP lump {index}")
        return data[offset:offset+size]

    strings = lump(43)
    names = [strings[i:strings.index(b"\0", i)].decode("ascii").lower()
             for i, in struct.iter_unpack("<i", lump(44))]
    textures = [names[i] for i, in struct.iter_unpack("<12xi16x", lump(2))]
    mapping = list(struct.iter_unpack("<8f36xi", lump(6)))
    planes = list(struct.iter_unpack("<4f4x", lump(1)))
    sides = list(struct.iter_unpack("<Hh2xBx", lump(19)))
    # VBSP converts the grating func_brush to local coordinates. Its
    # six brushes all share an anchor, unlike the world-space glass.
    expected = Counter()
    actual = Counter()
    for x in (385, 641):
        for y in (256, 384, 512):
            for z in (0, 128):
                expected[(x-.25, x+.25, y, y+128, z, z+128)] += 1
    for first, count, _ in struct.iter_unpack("<iii", lump(18)):
        box = {}
        visible = 0
        for plane, tex, bevel in sides[first:first+count]:
            if bevel:
                continue
            nx, ny, nz, dist = planes[plane]
            box[nx, ny, nz] = dist
            if tex < 0:
                continue
            uv = mapping[tex]
            name = textures[uv[-1]]
            if "glass/glasswindow007a_less_shiny" in name:
                shift = (0, 0, 0)
                k = math.sqrt(0.5) / 0.15
                axes = (0, k, k, 0, 0, k, -k, 0)
            elif name == "metal/metalgrate018":
                shift = (826, 320, 64)
                axes = (0, 4, 0, 1280, 0, 0, -4, -256)
            else:
                continue
            if abs(nx) != 1 or any(abs(a-b) > 0.0001 for a, b in zip(axes, uv)):
                raise ValueError(f"Unexpected {name} orientation or texture mapping {uv[:8]}")
            visible += 1
        if visible:
            if visible != 2 or len(box) != 6:
                raise ValueError(f"Malformed pane at brush side {first}")
            bounds = tuple(shift[axis] + sign * box[tuple(sign if j == axis else 0 for j in range(3))]
                           for axis in range(3) for sign in (-1, 1))
            actual[bounds] += 1
    if expected != actual:
        raise ValueError(f"Pane bounds mismatch, missing {expected-actual}, extra {actual-expected}")
    print("Matched 12 pane bounds and 24 texture projections")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vmf", type=Path)
    parser.add_argument("bsp", type=Path)
    parser.add_argument("--paired-panes", action="store_true", help="Also check frame_test's paired pane geometry")
    args = parser.parse_args()
    try:
        expected = Counter(expected_props(args.vmf))
        actual = Counter(compiled_props(args.bsp))
        if args.paired_panes:
            check_paired_panes(args.bsp)
    except (OSError, ValueError, IndexError, KeyError, struct.error) as error:
        parser.error(str(error))
    if not expected:
        parser.error("No glass frame instances in the VMF")
    if expected != actual:
        raise SystemExit(f"First missing frame prop: {next(iter(expected - actual), None)}\n"
                         f"First unexpected frame prop: {next(iter(actual - expected), None)}")
    print(f"Matched {sum(actual.values())} frame prop transforms and lighting origins")


if __name__ == "__main__":
    main()
