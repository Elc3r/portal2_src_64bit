"""Compare a retail developer export with a native replay of the same P2C."""
import argparse
from collections import Counter
import math
from pathlib import Path
import re
import struct


# Keep repeated keys (including outputs) and repeated blocks. Generated VMFs
# contain bare block names and quoted key/value pairs, one per line.
def parse(path):
    stack = [[]]
    pending = None
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        if pending is not None and line == "{":
            child = []
            stack[-1].append((pending, child))
            stack.append(child)
            pending = None
        elif pending is None and line == "}" and len(stack) > 1:
            stack.pop()
        elif pending is None and (pair := re.fullmatch(r'"([^"]+)"\s+"(.*)"', line)):
            stack[-1].append(pair.groups())
        elif pending is None and re.fullmatch(r'\w+|"\w+"', line):
            pending = line.strip('"')
        else:
            raise ValueError(f"{path}: unexpected line {line!r}")
    if len(stack) != 1 or pending is not None or not stack[0]:
        raise ValueError(f"{path}: incomplete file")
    return stack[0]


def numbers(text):
    return tuple(float(n) for n in re.sub(r'[()\[\]]', ' ', text).split())


def plane(text):
    # Compare oriented half-spaces, independent of the three defining points.
    x, y, z, a, b, c, d, e, f = numbers(text)
    a, b, c, d, e, f = a-x, b-y, c-z, d-x, e-y, f-z
    normal = b*f-c*e, c*d-a*f, a*e-b*d
    length = math.hypot(*normal)
    return tuple(round(v/length, 6) for v in (*normal, sum(i*j for i, j in zip((x,y,z), normal))))


def normalize(key, value):
    if key == "plane":
        return plane(value)
    if key in ("material", "file"):
        return value.replace("\\", "/").lower()
    if key == "angles":
        return tuple(v % 360 for v in numbers(value))
    if key in ("origin", "basisorigin", "basisu", "basisv", "basisnormal",
               "uaxis", "vaxis", "uv0", "uv1", "uv2", "uv3", "rotation",
               "startu", "startv", "endu", "endv", "lightmapscale"):
        return numbers(value)
    return value


def vmf(path):
    tree = parse(path)
    if sum(k == "world" for k, _ in tree) != 1:
        raise ValueError(f"{path}: expected a single world")
    faces = {}
    groups = {k: Counter() for k in ("world", "solids", "faces", "entities")}

    def canonical(node):
        result = []
        for key, value in node:
            key = key.lower()
            if key in ("editor", "id"):
                continue
            if isinstance(value, list):
                value = canonical(value)
            elif key == "sides":
                # Preserve actual overlay attachments across changes in face IDs.
                value = tuple(sorted(faces[i] for i in value.split()))
            else:
                value = normalize(key, value)
            result.append((key, value))
        return tuple(sorted(result))

    for name, block in tree:
        if name not in ("world", "entity"):
            continue
        for key, solid in block:
            if key != "solid":
                continue
            sides = [dict(side) for k, side in solid if k == "side"]
            shape = tuple(sorted(plane(side["plane"]) for side in sides))
            groups["solids"][shape] += 1
            for side in sides:
                ident = side["id"]
                if ident in faces:
                    raise ValueError(f"{path}: duplicate face {ident}")
                faces[ident] = shape, plane(side["plane"])
                groups["faces"][(shape, canonical(side.items()))] += 1
    for name, block in tree:
        if name == "world":
            groups["world"][canonical([(k,v) for k,v in block if k != "solid"])] += 1
        elif name == "entity":
            groups["entities"][canonical(block)] += 1
    return groups


def puzzle(path, resave=False):
    tree = parse(path)
    if len(tree) != 1 or tree[0][0] != "portal2_puzzle":
        raise ValueError(f"{path}: expected a Portal 2 puzzle")

    def fields(block):
        pairs = []
        for key, value in block:
            if isinstance(value, list):
                value = fields(value)
            elif resave and key == "ITEM_PROPERTY_CATAPULT_SPEED":
                # The retail autosave expands %g through KeyValues' float
                # conversion. Compare the bits, without an epsilon.
                value = struct.pack("<f", float(value))
            elif key in ("ChamberSize", "LocalPos", "VoxelPos", "Angles", "Facing",
                         "CompileTime", "CatapultHeight"):
                value = numbers(value)
            pairs.append((key, value))
        return tuple(sorted(pairs))

    # Keep indices, link endpoints and repeated entries. Compare each slice
    # separately so a flipped portalability bit can be traced to its row.
    groups = {k: Counter() for k in ("metadata", "voxels", "items", "connections")}
    for key, value in tree[0][1]:
        if key == "Voxels":
            for channel, slices in value:
                for z, rows in slices:
                    for y, row in rows:
                        groups["voxels"][(channel, z, y, row)] += 1
        elif key in ("Items", "Connections"):
            groups[key.lower()].update(fields(value))
        else:
            groups["metadata"].update(fields([(key, value)]))
    return groups


def expect_timer_edit(expected, index, before, after, sound):
    """Apply just the requested edit to the baseline. Keep every other field."""
    if before == after:
        raise ValueError("the timer must change")
    items = expected["items"]
    matches = [item for name, item in items.elements()
               if name == "Item" and ("Index", str(index)) in item]
    if len(matches) != 1:
        raise ValueError(f"expected a unique item at index {index}")
    item = matches[0]
    fields = {k: [v for key, v in item if key == k]
              for k in ("Index", "Type", "ITEM_PROPERTY_TIMER_DELAY", "ITEM_PROPERTY_TIMER_SOUND")}
    if (fields["Index"] != [str(index)] or fields["Type"] != ["ITEM_BUTTON_PEDESTAL"]
            or fields["ITEM_PROPERTY_TIMER_DELAY"] != [str(before)]):
        raise ValueError(f"expected a pedestal with a {before}s timer at index {index}")
    if fields["ITEM_PROPERTY_TIMER_SOUND"] not in (["0"], ["1"]) or sound not in (0, 1):
        raise ValueError("expected a binary timer sound state")
    changes = {"ITEM_PROPERTY_TIMER_DELAY": str(after), "ITEM_PROPERTY_TIMER_SOUND": str(sound)}
    changed = tuple((k, changes.get(k, v)) for k, v in item)
    del items["Item", item]
    items["Item", changed] += 1


def ignore_modified(expected, actual):
    # An editor save can change mtime. Require both records to remain present
    # and well formed, and still check creation time, file ID, title and flags.
    for data in (expected, actual):
        metadata = data["metadata"]
        stamps = [v for k, v in metadata.elements() if k == "Timestamp_Modified"]
        if len(stamps) != 1 or not re.fullmatch(r"0x[0-9a-fA-F]{16}", stamps[0]):
            raise ValueError("expected one 64-bit Timestamp_Modified")
        del metadata["Timestamp_Modified", stamps[0]]


def compare(reference, replay, timer_edit=None, resave=False):
    if reference.suffix == replay.suffix == ".p2c":
        expected, actual = puzzle(reference, resave), puzzle(replay, resave)
    elif timer_edit is not None or resave:
        raise ValueError("editor comparisons require two P2C inputs")
    else:
        expected, actual = vmf(reference), vmf(replay)
    if timer_edit is not None:
        expect_timer_edit(expected, *timer_edit)
    if timer_edit is not None or resave:
        ignore_modified(expected, actual)
    success = True
    for name, entries in expected.items():
        missing, extra = entries - actual[name], actual[name] - entries
        print(f"{name}: {sum((entries & actual[name]).values())} matched, "
              f"{sum(missing.values())} missing, {sum(extra.values())} extra")
        for label, diff in (("reference", missing), ("replay", extra)):
            if diff:
                success = False
                sample = next(iter(diff))
                print(f"  {label} example: {str(sample[1] if name == 'faces' else sample)[:650]}")
    return success


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--resave", action="store_true",
                      help="allow modification time and equivalent float32 catapult speed spelling")
    mode.add_argument("--timer-edit", type=int, nargs=4, metavar=("INDEX", "BEFORE", "AFTER", "SOUND"),
                        help="expect a pedestal timer edit, resulting sound flag and new modification timestamp")
    parser.add_argument("reference", type=Path)
    parser.add_argument("replay", type=Path)
    args = parser.parse_args()
    try:
        raise SystemExit(0 if compare(args.reference, args.replay, args.timer_edit, args.resave) else 1)
    except (ValueError, OverflowError) as exc:
        parser.error(str(exc))
