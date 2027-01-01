"""Compare an empty editor export with the shipping Portal 2 chamber BSP."""
import argparse
from collections import Counter
from pathlib import Path
import struct


STOCK = Path(__file__).resolve().parents[3] / "game/portal2_dlc2/maps/puzzlemaker/newchamber.bsp"
# The shell and embedding hull precede the brushes added by p2editor instances.
BRUSH_COUNT = 188 + 180


def read_brushes(path, samples=None):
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
    return result, samples


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiled", type=Path, help="empty chamber compiled by VBSP")
    parser.add_argument("--stock", type=Path, default=STOCK, help="reference newchamber.bsp")
    args = parser.parse_args()
    try:
        expected, samples = read_brushes(args.stock)
        actual, _ = read_brushes(args.compiled, samples)
    except (OSError, ValueError, IndexError, struct.error) as error:
        parser.error(str(error))

    missing, extra = expected - actual, actual - expected
    if missing:
        raise SystemExit(f"{sum(missing.values())} of {BRUSH_COUNT} chamber brushes differ\n"
                         f"First missing brush: {next(iter(missing))}\n"
                         f"First unexpected brush: {next(iter(extra))}")
    print(f"Stock chamber geometry and materials match for {BRUSH_COUNT} brushes")


if __name__ == "__main__":
    main()
