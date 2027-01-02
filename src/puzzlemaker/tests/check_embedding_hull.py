"""Compare an empty editor export with the shipping Portal 2 chamber BSP."""
import argparse
from collections import Counter
from pathlib import Path
import re
import struct


STOCK = Path(__file__).resolve().parents[3] / "game/portal2_dlc2/maps/puzzlemaker/newchamber.bsp"
# The shell and embedding hull precede the brushes added by p2editor instances.
BRUSH_COUNT = 188 + 180


def stock_details(lump, planes, texinfo):
    # Instance revisions differ between the shipped BSP and the SDK. Compare
    # the placements controlled by the editor without depending on Hammer IDs.
    result = Counter()
    for block in re.findall(rb"^\{\n(.*?)^\}", lump(0), re.M | re.S):
        fields = dict(re.findall(rb'^"([^"]+)" "([^"]*)"', block, re.M))
        kind = fields.get(b"classname")
        if kind not in (b"info_player_start", b"prop_testchamber_door", b"light"):
            continue
        origin = tuple(round(float(x), 3) for x in fields[b"origin"].split())
        if kind == b"light":
            # Only the point lights placed in the 8 x 6 x 4 room itself.
            if all(0 <= x < bound for x, bound in zip(origin, (1024, 768, 512))):
                result[kind, origin, fields[b"_light"], fields[b"_constant_attn"]] += 1
        else:
            angles = tuple(round(float(a), 3) % 360 for a in fields[b"angles"].split())
            result[kind, fields.get(b"targetname"), origin, angles] += 1

    # doverlay_t stores the U axis in the Z components of the UV points.
    # Compare all 22 floats and the physical attachment, not face indices.
    faces = lump(7) or lump(58)
    for _, texture, flags, *values in struct.iter_unpack("<ihH64i22f", lump(45)):
        count = flags & 0x3fff
        if not 1 <= count <= 64:
            raise ValueError(f"Invalid overlay attachment count {count}")
        attached = []
        for face in values[:count]:
            plane, side, material = struct.unpack_from("<HB7xh", faces, face * 56)
            attached.append((planes[plane], side, texinfo[material]))
        result[b"overlay", texinfo[texture], flags >> 14, tuple(values[64:]), tuple(sorted(attached))] += 1
    return result


def read_brushes(path, samples=None, instances=False):
    data = path.read_bytes()
    if struct.unpack_from("<4si", data) != (b"VBSP", 21):
        raise ValueError(f"{path}: expected a Portal 2 v21 BSP")

    def lump(index):
        offset, length, _, compressed = struct.unpack_from("<4i", data, 8 + 16 * index)
        if compressed or offset < 0 or length < 0 or offset + length > len(data):
            raise ValueError(f"{path}: invalid or compressed BSP lump {index}")
        return data[offset:offset + length]

    # Layouts from public/bspfile.h. Keep the oriented plane equation, since
    # reversing it selects the other half-space even at the same distance.
    planes = list(struct.iter_unpack("<4f4x", lump(1)))
    strings = lump(43)
    names = [strings[i:strings.index(b"\0", i)].decode("ascii").lower()
             for i, in struct.iter_unpack("<i", lump(44))]
    texdata = [names[i] for i, in struct.iter_unpack("<12xi16x", lump(2))]
    mappings = list(struct.iter_unpack("<8f36xi", lump(6)))
    texinfo = [texdata[row[-1]] if row[-1] >= 0 else None for row in mappings]
    sides = list(struct.iter_unpack("<Hh2xBx", lump(19)))
    brushes = list(struct.iter_unpack("<ii4x", lump(18)))
    if len(brushes) < BRUSH_COUNT:
        raise ValueError(f"{path}: only {len(brushes)} brushes, expected at least {BRUSH_COUNT}")

    result = Counter()
    reference = samples is None
    if reference:
        samples = set()
    for index, (first, count) in enumerate(brushes[:BRUSH_COUNT]):
        faces = []
        for plane, texture, bevel in sides[first:first + count]:
            # dbrushside_t::thin is separate. All four sloped sides of each
            # embedding brush are thin, but they are authored, not bevels.
            if bevel:
                continue
            if texture < 0 or texinfo[texture] is None:
                raise ValueError(f"{path}: brush {index} has an untextured side")
            faces.append((planes[plane], texinfo[texture], texture))
        if len(faces) != 6:
            raise ValueError(f"{path}: brush {index} has {len(faces)} non-bevel sides, expected 6")
        # VBSP reuses texinfo for unreferenced sides. Compare UVs on
        # the three entrance corner brushes with preserved projections.
        shape = tuple(sorted(plane for plane, _, _ in faces))
        if reference and 188 <= index <= 190:
            samples.add(shape)
        def projection(texture):
            return tuple(round(v, 2) for v in mappings[texture][:8]) if shape in samples else ()
        result[tuple(sorted((p, m, projection(t)) for p, m, t in faces))] += 1
    return result, samples, stock_details(lump, planes, texinfo) if instances else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiled", type=Path, help="empty chamber compiled by VBSP")
    parser.add_argument("--stock", type=Path, default=STOCK, help="reference newchamber.bsp")
    parser.add_argument("--instances", action="store_true", help="also check the stock entrance 6 and exit 1 layout")
    args = parser.parse_args()
    try:
        expected, samples, reference = read_brushes(args.stock, instances=args.instances)
        actual, _, details = read_brushes(args.compiled, samples, args.instances)
    except (OSError, ValueError, IndexError, KeyError, struct.error) as error:
        parser.error(str(error))

    missing, extra = expected - actual, actual - expected
    if missing:
        raise SystemExit(f"{sum(missing.values())} of {BRUSH_COUNT} chamber brushes differ\n"
                         f"First missing brush: {next(iter(missing))}\n"
                         f"First unexpected brush: {next(iter(extra))}")
    print(f"Stock chamber geometry and materials match for {BRUSH_COUNT} brushes")
    if args.instances:
        if details != reference:
            raise SystemExit(f"Missing stock placements {reference - details}\nUnexpected placements {details - reference}")
        print(f"Matched {sum(details.values())} stock door, spawn, light and overlay records")


if __name__ == "__main__":
    main()
