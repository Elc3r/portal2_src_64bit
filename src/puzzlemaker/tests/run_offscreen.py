"""Build and exercise the Linux NO_STEAM editor using a private test script."""
from pathlib import Path
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
scenarios = parser.add_mutually_exclusive_group()
scenarios.add_argument("--preview", action="store_true", help="Play the stock chamber and check its exit timer (requires FGDs, VMFs and libjpeg development files)")
scenarios.add_argument("--goo-preview", action="store_true", help="Compile a stepped goo pool and drop the player into it")
scenarios.add_argument("--frame-preview", action="store_true", help="Compile glass, check its frame and walk against and around the pane")
scenarios.add_argument("--field-preview", action="store_true", help="Wire a two-row fizzler and check the emitter relays in game")
scenarios.add_argument("--grips", action="store_true", help="Drag platform, glass and field handles in the 3D view (requires libjpeg development files)")
scenarios.add_argument("--laser-grips", action="store_true", help="Drag a laser between its center and edge positions")
scenarios.add_argument("--catapult-preview", action="store_true", help="Compile a vertical faith plate and launch the player")
scenarios.add_argument("--catapult", action="store_true", help="Place a faith plate and move its target")
scenarios.add_argument("--errors", action="store_true", help="Repair a floating button and check icon animation and VMF export")
scenarios.add_argument("--context", action="store_true", help="Check context menus, properties, connections and volume edits (requires libjpeg development files)")
scenarios.add_argument("--keys", action="store_true", help="Check keyboard action cancellation, switching views and undo")
scenarios.add_argument("--cursor", action="store_true", help="Move a wall selection with arrows and Page Up/Down")
scenarios.add_argument("--upgrade", action="store_true", help="Migrate a v9 save through the My Chambers interface")
scenarios.add_argument("--retail-edit", type=Path, metavar="DIR", help="Edit copies of the original base.p2c and glass.p2c captures")
scenarios.add_argument("--reopen", type=Path, metavar="FILE", help="Reopen a v14 P2C, save twice, export and compile")
scenarios.add_argument("--ui", action="store_true", help="Check widescreen menus, co-op and history (requires libjpeg development files)")
edits = parser.add_mutually_exclusive_group()
edits.add_argument("--invert-face", nargs=2, type=int, metavar=("X", "Y"),
                   help="With --reopen, click a tile and invert its portalability before saving")
edits.add_argument("--offset-laser", nargs=6, type=int, metavar=("X", "Y", "GX", "GY", "DX", "DY"),
                   help="With --reopen, click a centered laser, then drag its grip to an edge")
edits.add_argument("--remove-duplicate", nargs=2, type=int, metavar=("X", "Y"),
                   help="With --reopen, delete the overlapping copy and check that all original links survive")
args = parser.parse_args()
edit_coords = args.invert_face or args.offset_laser or args.remove_duplicate
if edit_coords and not args.reopen:
    parser.error("editing a capture requires --reopen")
preview = args.preview or args.catapult_preview or args.field_preview or args.goo_preview or args.frame_preview
tests = Path(__file__).resolve().parent
repo = tests.parents[2]
game = repo / "game"
mod = game / "portal2"
if preview or args.retail_edit or args.reopen:
    for resource in ("bin/portal2.fgd", "sdk_content/maps/instances/p2editor/door_entrance_1.vmf"):
        if not (game / resource).is_file():
            raise SystemExit(f"Preview needs {game / resource}")
artifacts = Path.home() / "puzzlemaker_bins"
artifacts.mkdir(exist_ok=True)
run = Path(tempfile.mkdtemp(prefix="offscreen_", dir=artifacts))
prefix = run.name.lower()
script = mod / "testscripts" / (prefix + ".txt")
script.parent.mkdir(exist_ok=True)
scenario = "peti_preview.txt" if preview else "peti_reconstruct.txt"
width, height = (960, 540) if args.ui else (640, 480)
if args.ui:
    scenario = "peti_ui.txt"
if args.grips:
    scenario = "peti_grips.txt"
if args.laser_grips:
    scenario = "peti_laser_grips.txt"
if args.frame_preview:
    scenario = "peti_frame_preview.txt"
if args.catapult_preview:
    scenario = "peti_catapult_preview.txt"
if args.goo_preview:
    scenario = "peti_goo_preview.txt"
    # Use the sparse v9 format to set up the same stepped basin as goo_test.
    basin = game / "sdk_content/puzzles" / f"{prefix}_basin.p2c"
    basin.parent.mkdir(parents=True, exist_ok=True)
    with basin.open("x") as output:
        output.write('''"portal2_puzzle"
{
    "AppID" "644"
    "Version" "9"
    "ChamberSize" "8 6 6"
    "Voxels"
    {
''')
        for x in range(8):
            for y in range(6):
                for z in range(2):
                    if y in (2, 3, 4) and (x == 4 or (x == 3 and z == 1)):
                        continue
                    output.write(f'        "Voxel" {{ "Position" "{x} {y} {z}" "Solid" "1" }}\n')
        output.write('''    }
    "Items"
    {
        "Item" { "Index" "0" "Type" "ITEM_ENTRY_DOOR" "VoxelPos" "1 0 2" "Angles" "-90 -90 0" "Deletable" "0" }
        "Item" { "Index" "1" "Type" "ITEM_EXIT_DOOR" "VoxelPos" "6 5 2" "Angles" "-90 90 0" "Deletable" "0" }
        "Item" { "Index" "2" "Type" "ITEM_OBSERVATION_ROOM" "VoxelPos" "7 2 5" "Angles" "-90 0 0" "Deletable" "0" }
        "Item" { "Index" "3" "Type" "ITEM_GOO" "VoxelPos" "3 2 1" "Angles" "0 0 0" }
    }
}
''')
    with basin.with_name(f"{prefix}_dry.p2c").open("x") as output:
        output.writelines(line for line in basin.read_text().splitlines(True) if '"ITEM_GOO"' not in line)
if args.field_preview:
    scenario = "peti_field_preview.txt"
if args.catapult:
    scenario = "peti_catapult.txt"
if args.errors:
    scenario = "peti_errors.txt"
    floating = game / "sdk_content/puzzles" / f"{prefix}_floating.p2c"
    floating.parent.mkdir(parents=True, exist_ok=True)
    data = (tests / "legacy.p2c").read_text()
    data = re.sub(r'^\s*"Connection" \{[^}]*\}', "", data, flags=re.MULTILINE)
    with floating.open("x") as output:
        output.write(data.replace('"VoxelPos" "4 3 0"', '"VoxelPos" "4 3 1"'))
if args.context:
    scenario = "peti_context.txt"
if args.keys:
    scenario = "peti_keys.txt"
if args.cursor:
    scenario = "peti_cursor.txt"
if args.retail_edit or args.reopen:
    puzzles = game / "sdk_content/puzzles"
    puzzles.mkdir(parents=True, exist_ok=True)
    if args.reopen:
        scenario = "peti_reopen.txt"
        originals = {"input": args.reopen.read_bytes()}
    else:
        scenario = "peti_retail_edit.txt"
        originals = {name: (args.retail_edit / f"{name}.p2c").read_bytes() for name in ("base", "glass")}
    for name, content in originals.items():
        with (puzzles / f"{prefix}_{name}.p2c").open("xb") as output:
            output.write(content)
if args.upgrade:
    scenario = "peti_upgrade.txt"
    legacy = game / "sdk_content/puzzles" / f"{prefix}_legacy.p2c"
    legacy.parent.mkdir(parents=True, exist_ok=True)
    with legacy.open("xb") as output:
        output.write((tests / "legacy.p2c").read_bytes())
text = (tests / scenario).read_text().replace("peti_reconstruct", prefix)
if edit_coords:
    x, y, *drag = edit_coords
    edit = "Test_PuzzleMakerKey del" if args.remove_duplicate else "Test_PuzzleMakerKey o"
    if drag:
        edit = "Test_PuzzleMakerDrag " + " ".join(map(str, drag))
    save = f"puzzlemaker_save_dev {prefix}_saved"
    text = text.replace(save, f"Test_PuzzleMakerDrag {x} {y} {x} {y}\nTest_RunFrame\n"
                              f"{edit}\nTest_RunFrame\n{save}", 1)
    if args.remove_duplicate:
        text = text.replace(f"{save}\nTest_RunFrame\n",
                            f"{save}\nTest_RunFrame\n"
                            "Test_PuzzleMakerDrag 306 11 306 11\nTest_RunFrame\n"
                            f"puzzlemaker_save_dev {prefix}_undo\nTest_RunFrame\n"
                            "Test_PuzzleMakerDrag 334 11 334 11\nTest_RunFrame\n"
                            f"puzzlemaker_save_dev {prefix}_redo\nTest_RunFrame\n", 1)
log = mod / "console.log"
start = log.stat().st_size if log.exists() else 0
print(f"Results in {run}", flush=True)

with script.open("x") as stream:
    stream.write(text)
try:
    with (run / "build.log").open("w") as out:
        subprocess.run(
            [sys.executable, "src/devtools/build_portal2_linux.py", "--no-steam", "--run",
             "-novid", "-nosound", "-windowed", "-w", str(width), "-h", str(height),
             "-language", os.environ.get("PETI_LANGUAGE", "english"),
             "-dev", "-condebug", "+mat_autoload_glshaders", "0",
             "+map", "puzzlemaker/newchamber", "-testscript", script.name],
            cwd=repo, check=True, stdout=out, stderr=subprocess.STDOUT, timeout=300 if scenario != "peti_reconstruct.txt" else None,
            env=dict(os.environ, TMPDIR=str(run), SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy"),
        )
finally:
    script.unlink()
    if log.exists():
        (run / "console.log").write_bytes(log.read_bytes()[start:])
    folders = [mod / "screenshots", game / "sdk_content/maps", game / "sdk_content/puzzles"]
    if preview:
        folders.extend(game.glob("*/maps/puzzlemaker/0"))
    for folder in folders:
        for result in folder.glob(prefix + "_*"):
            shutil.move(result, run / result.name)


def check(condition, message):
    if not condition:
        raise SystemExit(f"{message}. See {run}")


def check_frames(*states, mode=None):
    shots = [run / f"{prefix}_{state}.jpg" for state in states]
    for shot in shots:
        check(shot.is_file() and shot.read_bytes().startswith(b"\xff\xd8"), f"Missing capture {shot.name}")
    # Link only this screenshot test against the host decoder. The editor uses the engine's image libraries.
    checker = run / "check_ui"
    subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++11", tests / "check_ui.cpp",
                    "-ljpeg", "-o", checker], check=True, env=dict(os.environ, TMPDIR=str(run)))
    subprocess.run([checker, *([mode] if mode else []), *shots], check=True)


def compile_chamber(state):
    if not (game / "bin/portal2.fgd").is_file() or not (game / "sdk_content/maps/instances/p2editor").is_dir():
        return None
    base = run / f"{prefix}_{state}"
    env = dict(os.environ, TMPDIR=str(run), LD_LIBRARY_PATH=str(game / "bin") + ":" + os.getenv("LD_LIBRARY_PATH", ""))
    with base.with_suffix(".log").open("w") as out:
        subprocess.run([game / "bin/vbsp_linux", "-entity_limit", "1750", "-game", mod, base.with_suffix(".vmf")],
                       cwd=game, check=True, stdout=out, stderr=subprocess.STDOUT, env=env, timeout=90)
    check(base.with_suffix(".prt").is_file() and not base.with_suffix(".lin").exists(), "Chamber leak")
    return base.with_suffix(".bsp").read_bytes()


console = (run / "console.log").read_text(errors="replace")


def check_timer_panel(bsp, x):
    offset, length = struct.unpack_from("<ii", bsp, 8)
    entities = bsp[offset:offset+length].split(b"}")
    panels = [e for e in entities if b'"classname" "prop_indicator_panel"' in e]
    check(len(panels) == 1, "Expected a single exit timer")
    panel = panels[0]
    check(b'"IsTimer" "1"' in panel and b'"TimerDuration" "4"' in panel, "Incorrect timer properties")
    check(b'"targetname" "indicator_panel11-indicator_panel"' in panel, "Incorrect panel ID")
    pos = tuple(map(float, re.search(rb'"origin" "([^"]+)"', panel)[1].split()))
    check(len(pos) == 3 and abs(pos[0]-x) < 0.1 and abs(pos[1]-766.9) < 0.1 and abs(pos[2]-112) < 0.1,
          f"Misplaced wall panel {pos}")


def saved_items(name):
    data = (run / f"{prefix}_{name}.p2c").read_text()
    items = [dict(re.findall(r'"([^"]+)"\s+"([^"]*)"', item))
             for item in re.findall(r'"Item"\s*\{([^}]+)\}', data)]
    return data, items


if args.retail_edit or args.reopen:
    def stable(name):
        data = (run / f"{prefix}_{name}.p2c").read_bytes()
        return [line for line in data.splitlines() if not line.lstrip().startswith(b'"Timestamp_Modified"')]

if args.reopen:
    check(originals["input"] == (run / f"{prefix}_input.p2c").read_bytes(), "Input changed")
    for state in ("input", "saved"):
        check(f"Loaded ../sdk_content/puzzles/{prefix}_{state}.p2c" in console, f"Failed to load {state}")
    if edit_coords:
        from compare_retail import puzzle, ignore_modified
        before, after = [puzzle(run / f"{prefix}_{name}.p2c", resave=True) for name in ("input", "saved")]
        ignore_modified(before, after)
    if args.remove_duplicate:
        check(stable("saved") == stable("redo"), "Redo did not restore the repaired chamber")
        subprocess.run([sys.executable, tests / "compare_retail.py", "--resave",
                        run / f"{prefix}_input.p2c", run / f"{prefix}_undo.p2c"], check=True)
        old, new = before.pop("items"), after.pop("items")
        check(before == after, "Deleting the copy changed metadata, voxels or links")
        removed = list((old-new).elements())
        check(len(removed) == 1 and not (new - old), "Expected only the appended duplicate to disappear")
        copy = dict(removed[0][1])
        keys = ("Type", "VoxelPos", "Angles", "LocalPos")
        check(any(all(dict(item)[key] == copy[key] for key in keys) for _, item in new.elements()),
              "Deleted an item without an identical placement")
        print(f"Removed duplicate {copy['Type']} at index {copy['Index']} and preserved all links")
    elif args.offset_laser:
        old, new = before.pop("items"), after.pop("items")
        check(before == after, "Moving the laser changed metadata, voxels or connections")
        removed, added = list((old-new).elements()), list((new-old).elements())
        check(len(removed) == len(added) == 1, "Expected exactly one changed laser")
        a, b = removed[0][1], added[0][1]
        kind = dict(a)["Type"]
        check(re.fullmatch(r"ITEM_LASER_(EMITTER|CATCHER|RELAY)_CENTER", kind) and
              dict(b)["Type"] == kind.replace("_CENTER", "_OFFSET"), "Wrong laser variant")
        def fixed_fields(item):
            return [(k, v) for k, v in item if k not in ("Type", "Angles")]
        check(fixed_fields(a) == fixed_fields(b), "Offset changed laser properties or position")
        print(f"Offset {kind} at {dict(a)['VoxelPos']} to angles {dict(b)['Angles']}")
    elif args.invert_face:
        old, new = before.pop("voxels"), after.pop("voxels")
        check(before == after, "Editing a face changed metadata, items or connections")
        removed, added = list((old-new).elements()), list((new-old).elements())
        check(len(removed) == len(added) == 1, "Expected exactly one changed row")
        a, b = removed[0], added[0]
        check(a[:3] == b[:3] and a[0] in ("Portal0", "Portal1", "Portal2") and len(a[3]) == len(b[3]),
              "Unexpected voxel edit")
        delta = int(a[3], 16) ^ int(b[3], 16)
        check(delta and not delta & (delta-1), "Expected one flipped face")
        print(f"One portalability bit changed in {a[:3]}, mask {delta:x}")
    else:
        subprocess.run([sys.executable, tests / "compare_retail.py", "--resave",
                        run / f"{prefix}_input.p2c", run / f"{prefix}_saved.p2c"], check=True)
    check(stable("saved") == stable("again"), "Second save changed puzzle data")
    check((run / f"{prefix}_saved.vmf").read_bytes() == (run / f"{prefix}_again.vmf").read_bytes(),
          "VMF changed on reload")
    check(compile_chamber("again"), "Failed to compile the reloaded chamber")
    print("P2C preserved across two saves and both VMF exports matched")
    sys.exit(0)

if args.retail_edit:
    for source, edit in (("base", "timed"), ("glass", "grate")):
        check(originals[source] == (run / f"{prefix}_{source}.p2c").read_bytes(), f"Changed input {source}")
        for state in (source, edit):
            check(f"Loaded ../sdk_content/puzzles/{prefix}_{state}.p2c" in console, f"Failed to load {state}")
        check(stable(edit) == stable(edit + "_again"), f"Reload changed {edit}")

    base, before = saved_items("base")
    timed, after = saved_items("timed")
    check(len(before) == 5 and len(after) == 6 and after[5]["Type"] == "ITEM_BUTTON_PEDESTAL"
          and after[5]["ITEM_PROPERTY_TIMER_DELAY"] == "4"
          and after[5]["ITEM_PROPERTY_TIMER_SOUND"] == "1", "Missing timer edit or sound")
    before[2].update(ITEM_PROPERTY_CONNECTION_COUNT="1", ITEM_PROPERTY_START_OPEN="0")
    before[3].update(ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED="1")
    check(before == after[:5], "Unexpected changes to the original doors or observation room")
    check(base.split('"Voxels"')[1].split('"Items"')[0] == timed.split('"Voxels"')[1].split('"Items"')[0],
          "Placing a button changed the room")
    check(re.search(r'"Sender"\s+"5"\s+"Receiver"\s+"2"\s+"Type"\s+"CONNECTION_STANDARD"', timed),
          "Button is not wired to the exit")
    check(stable("glass") == stable("undo"), "Undo failed to restore the original glass chamber")
    expected = [line.replace(b'"0"', b'"1"') if b'"ITEM_PROPERTY_BARRIER_TYPE"' in line else line
                for line in stable("glass")]
    check(expected != stable("glass") and stable("grate") == expected, "Expected only glass to grating change")
    bsp = compile_chamber("timed")
    check_timer_panel(bsp, 752)
    check(b"doorexit2-counter\x1bAdd" in bsp and b"doorexit2-counter\x1bSubtract" in bsp, "Lost timer I/O")
    grate = compile_chamber("grate")
    check(b"metal/metalgrate018" in grate.lower(), "Missing compiled grating")
    print("Both original v14 captures edited, saved, reloaded and compiled with timer wiring and grating intact")
    sys.exit(0)


if args.laser_grips:
    def lasers(state):
        return [(item["Type"], item["VoxelPos"], item["Angles"]) for item in saved_items(state)[1]
                if item["Type"].startswith("ITEM_LASER_")]

    center, offset = "ITEM_LASER_EMITTER_CENTER", "ITEM_LASER_EMITTER_OFFSET"
    for state, kind, yaw in (("center", center, 0), ("edge", offset, 180), ("return", center, 180),
                             ("left", offset, 0), ("near", offset, 90), ("side", offset, -90)):
        check(lasers(state) == [(kind, "4 3 0", f"0 {yaw} 0")], f"Wrong {state} laser {lasers(state)}")
    for state, match in (("undo", "center"), ("redo", "edge"), ("cancel", "edge")):
        check(saved_items(state)[1] == saved_items(match)[1], f"Laser {state} changed items")
    check(lasers("copy") == lasers("side") + [(offset, "6 3 0", "0 -90 0")], "Copy reset laser orientation")
    for kind in ("catcher", "relay"):
        check(lasers(kind) == [(f"ITEM_LASER_{kind.upper()}_OFFSET", "4 3 0", "0 180 0")],
              f"Wrong {kind} position {lasers(kind)}")
    check(lasers("moved") == [("ITEM_LASER_CATCHER_OFFSET", "6 3 0", "0 180 0")], "Drag reset catcher orientation")
    vmf = (run / f"{prefix}_copy.vmf").read_text()
    check(vmf.count("instances/p2editor/laser_emitter_offset.vmf") == 2, "Reload lost laser offsets")
    compile_chamber("copy")
    print("Laser grip center, four offsets, undo, redo, cancel, copy, move and export passed")
    sys.exit(0)

if args.grips:
    check("PuzzleMaker: unable to load texture" not in console and "PuzzleMaker: unable to load model" not in console,
          "Missing extent material or mesh")
    def extent_state(name, kind, expected):
        data, items = saved_items(name)
        owners = [item for item in items if item["Type"] == kind]
        check(len(owners) == 1 and owners[0]["VoxelPos"] == "4 3 0", f"Moved or missing {kind} in {name}")
        handles = {item["Index"]: item["VoxelPos"] for item in items if item["Type"] == kind + "_EXTENT"}
        check(sorted(handles.values()) == sorted(expected), f"Wrong {kind} extents in {name}: {handles}")
        if kind == "ITEM_PISTON_PLATFORM":
            roles = {item["EndHandle"]: item["VoxelPos"] for item in items if item["Index"] in handles}
            check(roles == {"0": expected[0], "1": expected[1]}, f"Wrong piston roles in {name}: {roles}")
        links = re.findall(r'"Sender"\s+"(\d+)"\s+"Receiver"\s+"(\d+)"\s+'
                           r'"Type"\s+"CONNECTION_BARRIER_ANCHOR_TO_EXTENT"', data)
        targets = [dst for src, dst in links if src == owners[0]["Index"]]
        check(sorted(targets) == sorted(handles), f"Broken handles in {name}")
        return owners[0]

    base = "4 3 0"
    piston = extent_state("piston", "ITEM_PISTON_PLATFORM", ["4 3 1", "4 3 2"])
    check(piston["ITEM_PROPERTY_PISTON_LIFT_BOTTOM_LEVEL"] == "1" and
          piston["ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL"] == "3", "Piston levels disagree with endpoints")
    extent_state("piston_undo", "ITEM_PISTON_PLATFORM", [base, "4 3 2"])
    check(saved_items("piston")[1] == saved_items("piston_redo")[1], "Redo lost piston data")
    rail = extent_state("track", "ITEM_RAIL_PLATFORM", [base, base, base, "6 3 0"])
    check(rail["ITEM_PROPERTY_RAIL_TRAVEL_DISTANCE"] == "256", "Wrong travel distance")
    extent_state("glass", "ITEM_BARRIER", [base, "4 3 2", "4 4 0"])
    extent_state("field", "ITEM_BARRIER_HAZARD", [base, "4 4 0"])
    check(saved_items("field")[1] == saved_items("field_cancel")[1], "Escape committed the preview")
    check_frames("piston_base", "piston", "track_base", "track", "glass_base", "glass",
                 "field_base", "field", "field_cancel")
    for name, part, count in (("piston", "$top_level 3", 1), ("track", "$travel_distance 256", 1),
                              ("glass", "glass_128x128.vmf", 6), ("field", "barrier_hazard_model.vmf", 4)):
        vmf = (run / f"{prefix}_{name}.vmf").read_text()
        check(vmf.count(part) == count, f"Wrong export after reloading {name}")
        compile_chamber(name)
    print("Piston, track, glass and field grip drags, undo/redo, cancel, P2C and VMF passed")
    sys.exit(0)
if args.catapult:
    def plate_pair(name):
        data, items = saved_items(name)
        pair = {item["Type"]: item for item in items if item["Type"].startswith("ITEM_CATAPULT")}
        check(len(pair) == 2 and "CONNECTION_CATAPULT_TARGET" in data, "Plate or target missing")
        plate = pair["ITEM_CATAPULT"]
        check(plate["VoxelPos"] == "4 3 0", "Plate moved while aiming")
        return plate, pair["ITEM_CATAPULT_TARGET"]

    for name, pos, vertical in (("initial", "4 3 0", "0"), ("aimed", "1 5 0", "0"), ("vertical_data", "4 3 3", "1")):
        plate, target = plate_pair(name)
        check(target["VoxelPos"] == pos, f"Wrong target after {name}")
        check(plate["ITEM_PROPERTY_VERTICAL_ALIGNMENT"] == target["ITEM_PROPERTY_VERTICAL_ALIGNMENT"] == vertical,
              f"Alignment mismatch after {name}")
    check_frames("plate", "trajectory", "lowered", "straightshot")
    original, destination = plate_pair("aimed")
    lowered, after_drag = plate_pair("adjusted")
    check(destination == after_drag and float(original["CatapultHeight"]) == 3, "Height drag moved an endpoint")
    check(1.65 < float(lowered["CatapultHeight"]) < 1.75, "Grip missed the new height")
    check(270 < float(lowered["ITEM_PROPERTY_CATAPULT_SPEED"]) < 272, "Launch speed did not follow height")
    check(plate_pair("reverted") == (original, destination), "Undo did not restore both height and speed")
    for state, position in (("targetcopy", "6 3 0"), ("plateplaced", "3 1 0")):
        data, items = saved_items(state)
        check(items[:-2] == saved_items("aimed")[1], f"Original pair changed in {state}")
        target, plate = items[-2:]
        check(target["Type"] == "ITEM_CATAPULT_TARGET" and target["VoxelPos"] == "6 3 0" and
              plate["Type"] == "ITEM_CATAPULT" and plate["VoxelPos"] == position,
              f"Wrong endpoint moved in {state}")
        links = re.findall(r'"Sender"\s+"(\d+)"\s+"Receiver"\s+"(\d+)"\s+"Type"\s+"CONNECTION_CATAPULT_TARGET"', data)
        check(links == [(original["Index"], destination["Index"]), (plate["Index"], target["Index"])],
              f"Broken launch links in {state}")
    check((run / f"{prefix}_plateplaced.vmf").read_text().count('"classname" "trigger_catapult"') == 2,
          "Reload lost copied plate triggers")
    for name, motion, physics, player in (("aimed", "angled", 203.961, 200.36),
                                          ("straight", "straightup", 678.8225, 480.0)):
        vmf = (run / f"{prefix}_{name}.vmf").read_text()
        check(f"instance:animate_{motion}_relay" in vmf, f"Wrong launch relay in {name}")
        bsp = compile_chamber(name)
        straight = motion == "straightup"
        count = 2 if straight else 1
        check(vmf.count('"classname" "trigger_catapult"') == count, f"Wrong trigger count in {name}")
        speeds = {}
        for key, expected in (("physicsSpeed", physics), ("playerSpeed", player)):
            values = re.findall(rf'"{key}"\s+"([^"]+)"', vmf)
            check(len(values) == count and all(abs(float(v)-expected) < 0.001 for v in values),
                  f"Wrong {key} in {name}")
            speeds[key] = values[0]
        if bsp is None:
            continue
        # The three pictograms share two strips of wall around the plate.
        # Check both the source side lists and the resolved BSP faces.
        strips = re.findall(r'"material" "signage/signage_overlay_(?:catapult[12]|arrow)"'
                            r'[^{}]*?"BasisNormal" "0 0 1"[^{}]*?"sides" "([0-9 ]+)"', vmf)
        check(len(strips) == 3 and len(set(strips)) == 1 and len(set(strips[0].split())) == 2,
              f"Missing plate strip in {name}")
        offset, length = struct.unpack_from("<ii", bsp, 8 + 16 * 45)  # LUMP_OVERLAYS
        _, face_bytes = struct.unpack_from("<ii", bsp, 8 + 16 * 7)  # LUMP_FACES
        plate_faces = {}
        for base in range(offset, offset + length, 352):
            x, y, z = struct.unpack_from("<3f", bsp, base + 328)
            if z != 0:
                continue
            face_count = struct.unpack_from("<H", bsp, base + 6)[0] & 0x3fff
            check(face_count == 2, f"Wrong plate face count in {name}")
            faces = set(struct.unpack_from("<2I", bsp, base + 8))
            check(len(faces) == 2 and max(faces) < face_bytes // 56, f"Invalid BSP face in {name}")
            plate_faces[x, y] = faces
        check(set(plate_faces) == {(528, 400), (624, 400), (624, 496)} and
              len(set.union(*plate_faces.values())) == 2, f"Incorrect plate faces in {name}")
        offset, length = struct.unpack_from("<ii", bsp, 8)  # LUMP_ENTITIES
        entities = bsp[offset:offset+length].decode("latin1").split("}")
        triggers = [e for e in entities if '"classname" "trigger_catapult"' in e]
        check(len(triggers) == count, f"Wrong compiled trigger count in {name}")
        models, size = struct.unpack_from("<ii", bsp, 8 + 16 * 14)  # LUMP_MODELS, dmodel_t
        for trigger in triggers:
            index = int(re.search(r'"model" "\*(\d+)"', trigger)[1])
            check(0 < index < size // 48, "Missing catapult brush model")
            bounds = struct.unpack_from("<6f", bsp, models + index * 48)
            check(bounds == (-24, -8, -4, 24, 8, 4), f"Wrong catapult brush bounds {bounds}")
            for key, value in speeds.items():
                check(f'"{key}" "{value}"' in trigger, f"Lost {key} in compiled chamber {name}")
        primary = next(e for e in triggers if '"targetname" "catapult5-trigger"' in e)
        check('"origin" "576 448 4"' in primary and '"StartDisabled" "0"' in primary, "Wrong launch plane")
        if straight:
            helper = next(e for e in triggers if '"targetname" "catapult5-helperTrigger"' in e)
            check('"origin" "576 448 56"' in helper and '"StartDisabled" "1"' in helper, "Wrong helper plane")
            check('"launchTarget" "catapult5-helperTrigger"' in primary and
                  '"launchDirection" "-90 180 0"' in helper, "Wrong vertical launch direction")
            for entity, action in ((primary, "Enable"), (helper, "Disable")):
                check(f'"OnCatapulted" "catapult5-helperTrigger\x1b{action}\x1b\x1b0\x1b-1"' in entity,
                      f"Missing helper {action} output")
        else:
            check('"launchTarget" "catapult5-target"' in primary and
                  any('"targetname" "catapult5-target"' in e and '"origin" "192 704 0"' in e for e in entities),
                  "Angled launch missed the target plane")
    print("Faith plate targeting, height drag, undo, vertical snap, P2C reload and trigger speeds passed")
    if bsp is not None:
        print("Compiled faith plate target planes, helper trigger and Enable/Disable outputs passed")
    sys.exit(0)
if args.errors:
    check("[PuzzleMaker] Cannot load ErrorState" not in console, "Missing error icon")
    check("Export failed" in console and not (run / f"{prefix}_blocked.vmf").exists(), "Exported invalid chamber")
    check((run / f"{prefix}_fixed.vmf").is_file(), "Cannot export corrected chamber")
    check_frames("error", "clear", "again")
    check('"1 5 0"' in (run / f"{prefix}_repaired.p2c").read_text(), "Button did not reach the floor")
    print("Error state, blocked export, repair and undo passed")
    sys.exit(0)
if args.ui:
    check_frames("idle", "toolbar", "palette", "hover", "file")
    check_frames("properties", mode="--properties")
    props = (run / f"{prefix}_properties.p2c").read_text()
    check(re.search(r'"ITEM_PROPERTY_TIMER_DELAY"\s+"4"', props), "Timer increment missed the visible +")
    for action, mode in (("checked", 1), ("unchecked", 0), ("redone", 1)):
        data = (run / f"{prefix}_{action}.p2c").read_text()
        check(re.search(rf'"Coop"\s+"{mode}"', data), f"Incorrect co-op state after {action}")
    check("[PuzzleMaker] Cannot load" not in console, "Missing toolbar texture")
    print("Editor chrome, palette, File menu, co-op switch, toolbar undo and redo passed")
    sys.exit(0)
if args.upgrade:
    for version in range(9, 15):
        suffix = f"_{version}" if version < 14 else ""
        path = run / (legacy.name + suffix)
        check(path.is_file(), f"Missing {path.name}")
        data = path.read_text()
        check(re.search(rf'"Version"\s+"{version}"', data), f"Wrong version in {path.name}")
        check(('"ITEM_BUTTON_WEIGHTED"' if version == 9 else '"ITEM_BUTTON_FLOOR"') in data,
              f"Wrong button conversion in {path.name}")
        check(('"UGCHandle"' in data) == (version < 11) and "0xfedcba9876543210" in data.lower(),
              f"Wrong Workshop metadata in {path.name}")
        check(('"Portal0"\n' in data) == (version >= 13), f"Wrong voxel format in {path.name}")
        check(data.count('"CONNECTION_BARRIER_ANCHOR_TO_EXTENT"') == (2 if version == 14 else 0),
              f"Wrong door links in {path.name}")
    check(f"Loaded ../sdk_content/puzzles/{legacy.name}" in console and "Puzzle upgrade failed" not in console,
          "Could not reload the upgraded chamber")
    saved, items = saved_items("converted")
    check('"ITEM_BUTTON_FLOOR"' in saved and "0xfedcba9876543210" in saved.lower()
          and "0x0000000100000001" in saved.lower(), "Converted chamber lost metadata or button")
    vmf = (run / f"{prefix}_converted.vmf").read_text()
    check("floor_button_" in vmf and "doorexit1\x1binstance:counter;Add" in vmf, "Lost button or wire in VMF")
    for kind, stem, count in (("ENTRY", "entrance", 7), ("EXIT", "exit", 4)):
        door = next(item for item in items if item["Type"] == f"ITEM_{kind}_DOOR")
        selector = re.fullmatch(r'(\d+)\.000000', door.get("DoorInstanceID", ""))
        check(selector and int(selector[1]) < count, f"Invalid upgraded {kind} corridor")
        check(f"door_{stem}_{int(selector[1])+1}.vmf" in vmf, f"Wrong upgraded {kind} instance")
    check(f"Loaded ../sdk_content/puzzles/{prefix}_converted.p2c" in console, "Converted v14 reload failed")
    resaved = (run / f"{prefix}_resaved.p2c").read_text()
    def stable_lines(data):
        return [line for line in data.splitlines() if not line.lstrip().startswith('"Timestamp_Modified"')]

    check(stable_lines(saved) == stable_lines(resaved), "Reload changed converted v14 data")
    check(vmf == (run / f"{prefix}_resaved.vmf").read_text(), "Reload changed converted VMF")
    print("P2C v9–14 backups, metadata, button wiring and stable v14 corridor re-export passed")
    sys.exit(0)
def row(data, layer, z, y):
    section = data.split(f'"{layer}"', 1)[1].split(f'"Z{z}"', 1)[1].split("}", 1)[0]
    return re.search(rf'"Y{y}"\s+"(f[01]+)"', section)[1]


if args.context:
    def saved(name):
        return (run / f"{prefix}_{name}.p2c").read_text()

    def colors(data):
        return data.split('"Portal0"', 1)[1].split('"Items"', 1)[0]

    check("[PuzzleMaker] Cannot load ConnectionHeartSolid" not in console, "Missing connection animation")
    check_frames("link_normal", "link_highlight", "link_leave", "heart_success", "heart_done",
                 "heart_hidden", "heart_break", "heart_broken")
    for state in ("wall", "button", "wired", "links", "background", "volume", "orbit", "visibility", "signs",
                  "disabled", "cube_menu"):
        check((run / f"{prefix}_{state}.jpg").read_bytes().startswith(b"\xff\xd8"), f"Missing {state} menu test")
    check(colors(saved("base")) != colors(saved("surface")), "Portalable checkbox did not change the wall")
    check('"ChamberSize"\t\t"8 7 4"' in saved("carved"), "Carve did not move the wall")
    for state, seconds in (("off", 0), ("three", 3), ("limit", 30), ("below", 29)):
        check(re.search(rf'"ITEM_PROPERTY_TIMER_DELAY"\s+"{seconds}"', saved(state)), f"Timer failed at {state}")
    check("$timer_delay 0" in (run / f"{prefix}_off.vmf").read_text(), "Disabled timer did not export")
    check(re.findall(r'"ITEM_PROPERTY_CUBE_TYPE"\s+"(\d+)"', saved("sphere")) == ["3", "3"],
          "Flyout choice did not update both cube and dropper")
    check("$cube_type 3" in (run / f"{prefix}_sphere.vmf").read_text(), "Sphere type lost on reload or export")
    check(not re.search(r'"ConnectionVisiblity"\s+"[12]"', saved("hover")), "Hover committed visibility")
    for action, expected in (("timer", 0), ("connected", 1), ("unlinked", 0), ("restored", 1)):
        data = saved(action)
        check(re.search(r'"ITEM_PROPERTY_TIMER_DELAY"\s+"4"', data), f"Incorrect timer in {action}")
        check(data.count('"CONNECTION_STANDARD"') == expected, f"Incorrect wiring in {action}")
        check(data.count('"CONNECTION_BARRIER_ANCHOR_TO_EXTENT"') == 2, f"Lost door pairs in {action}")
    for state, visibility in (("signage", 1), ("hidden", 2)):
        check(re.search(rf'"ConnectionVisiblity"\s+"{visibility}"', saved(state)), "Visibility did not persist")
        vmf = (run / f"{prefix}_{state}.vmf").read_text()
        check("doorexit2\x1binstance:counter;Add" in vmf, f"Missing exit I/O in {state}")
        check(vmf.count("indicator_toggle.vmf") == 1 and "signage/indicator_lights/" not in vmf,
              f"Wrong toggle or unexpected dots in {state}")
        check(vmf.count("signage/shape05") == (2 if visibility == 1 else 0), f"Wrong sign count in {state}")
        check("ITEM_INDICATOR_" not in saved(state), "Generated indicator leaked into save")
        # EmbeddingHull replaces the wall brush around the exit. Check
        # that VBSP resolves a real side for each sign in the compiled map.
        bsp = compile_chamber(state)
        if bsp is not None:
            check(b"doorexit2-counter" in bsp, "Missing compiled exit logic")
            if visibility == 1:
                check_timer_panel(bsp, 912)
                check(bsp.count(b'"targetname" "@button5_indicator"') == 2, "Unwired shape overlays")
            else:
                check(b"prop_indicator_panel" not in bsp, "Hidden link exported a panel")
            offset, length = struct.unpack_from("<ii", bsp, 8 + 16 * 45)  # LUMP_OVERLAYS, doverlay_t
            check(length == 352 * (4 if visibility == 1 else 2), f"Incorrect BSP overlays for {state}")
            for start in range(offset, offset + length, 352):
                check(struct.unpack_from("<H", bsp, start + 6)[0] & 0x3fff, "Overlay has no supporting face")
    black = saved("black")
    for layer in ("Portal0", "Portal1", "Portal2"):
        for z in range(4):
            for y in range(6):
                check(row(black, layer, z, y)[1:9] == "00000000", f"Volume toggle missed {layer} {z} {y}")
    check("Unsaved chamber" not in console, "Context test left unsaved changes")
    print("Context menus, flyouts, volume edits, timer limits, wiring, undo, visibility and VMF export passed")
    sys.exit(0)

if args.cursor:
    moved, air, returned = [(run / f"{prefix}_{name}.p2c").read_text() for name in ("moved", "air", "returned")]

    check(row(moved, "Solid", 1, 6) == "f110111111" and row(moved, "Portal1", 1, 7) == "f110111111",
          "Right and down did not select the expected wall tile")
    check(moved.split('"Solid"')[1].split('"Portal0"')[0] == air.split('"Solid"')[1].split('"Portal0"')[0]
          and console.count("[PuzzleMaker] Check wall selection") == 1, "Edited a tile while the cursor was in air")
    check(row(returned, "Solid", 1, 6) == "f111111111" and row(returned, "Portal1", 1, 6) == "f110110000",
          "Page Up did not restore the editable surface")
    check((run / f"{prefix}_cursor.jpg").read_bytes().startswith(b"\xff\xd8"), "Missing 3D cursor screenshot")
    check(f"Loaded ../sdk_content/puzzles/{prefix}_returned.p2c" in console, "Failed to reload cursor edits")
    print("Arrow movement, wall edits, Page Down into air and Page Up back to the wall passed")
    sys.exit(0)
if args.keys:
    check("[PuzzleMaker] F11 export is unavailable" in console and "[PuzzleMaker] Exported" not in console
          and "Valve Software - vbsp.exe" not in console, "F11 did not cancel without exporting")
    views = re.findall(r"\[PuzzleMaker\] Editor (visible|hidden)", console)
    check(views[:4] == ["visible", "hidden", "visible", "hidden"], f"Wrong view changes {views}")
    # Clicking the exit toggles its wire only if a connection is pending.
    for action, expected in (("f11", 0), ("digits", 1), ("tab", 1), ("undo", 0)):
        data = (run / f"{prefix}_after_{action}.p2c").read_text()
        check(data.count('"ITEM_BUTTON_PEDESTAL"') == 1, f"Lost or duplicated the button after {action}")
        check(data.count('"CONNECTION_STANDARD"') == expected, f"Wrong exit wiring after {action}")
    check(f"Loaded ../sdk_content/puzzles/{prefix}_after_tab.p2c" in console and "Unsaved chamber" not in console,
          "Could not reload after returning to the editor")
    for action, wired in (("removed", 0), ("undo_all", 1), ("redo_all", 0), ("cancel_all", 1)):
        data = (run / f"{prefix}_{action}.p2c").read_text()
        for item in ("ENTRY_DOOR", "EXIT_DOOR", "COOP_ENTRY_DOOR", "COOP_EXIT_DOOR", "OBSERVATION_ROOM"):
            check(data.count(f'"ITEM_{item}"') == 1, f"Lost or duplicated {item} after {action}")
        check(data.count('"CONNECTION_BARRIER_ANCHOR_TO_EXTENT"') == 2, f"Lost door links after {action}")
        check(data.count('"ITEM_BUTTON_PEDESTAL"') == wired and data.count('"CONNECTION_STANDARD"') == wired,
              f"Wrong button or wiring after {action}")
    # SavePuzzle_Dev updates the modification time on every snapshot.
    def snapshot(action):
        lines = (run / f"{prefix}_{action}.p2c").read_bytes().splitlines()
        return [line for line in lines if not line.lstrip().startswith(b'"Timestamp_Modified"')]

    check(snapshot("after_tab") == snapshot("undo_all") == snapshot("cancel_all"), "Undo or Esc changed the chamber")
    check(snapshot("removed") == snapshot("redo_all"), "Redo changed the deletion result")
    for state in ("edit", "all", "help_menu"):
        check((run / f"{prefix}_{state}.jpg").read_bytes().startswith(b"\xff\xd8"), f"Missing {state} screenshot")
    check("[PuzzleMaker] Steam Overlay is unavailable" in console, "Help did not report missing overlay")
    print("F11, digits, Tab, Edit selection, volume deletion, undo, redo and Help passed")
    sys.exit(0)
if preview:
    name = prefix + "_preview"
    bsp = (run / (name + ".bsp")).read_bytes()
    check(bsp[:4] == b"VBSP", "Missing compiled map")
    check((run / (name + ".prt")).is_file() and not (run / (name + ".lin")).exists(), "Leaking chamber")
    check(f"Host_NewGame on map puzzlemaker/0/{name}" in console, "Client never loaded the preview")
    for stage in ("vbsp", "vvis", "vrad"):
        check(f"Valve Software - {stage}.exe" in console, f"Missing {stage} output")
    play = console.split(f"Host_NewGame on map puzzlemaker/0/{name}", 1)[1]
    positions = re.findall(r"^setpos ([-.\d]+) ([-.\d]+) ([-.\d]+);setang ", play, re.MULTILINE)
    if args.frame_preview:
        vmf = run / f"{name}.vmf"
        check(f"Loaded ../sdk_content/puzzles/{name}.p2c" in console, "Failed to reload glass")
        check(vmf.read_text().count("glass_frame_") == 20, "Expected ten framed edges of a 2 by 3 pane")
        subprocess.run([sys.executable, tests / "check_frame_props.py", vmf, run / f"{name}.bsp"], check=True)
        # A player with a 16-unit hull stops at the near side of the
        # playerclip at X=512. The next lane must stay traversable.
        def lane(y):
            return [float(px) for px, py, _ in positions if abs(float(py)-y) < 1]

        blocked, clear = lane(448), lane(320)
        check(len(blocked) >= 10 and min(blocked) < 420 and all(495 < x <= 496.1 for x in blocked[-3:]),
              f"Wrong glass collision boundary {blocked}")
        check(len(clear) >= 10 and min(clear) < 420 and clear[-1] > 600, f"Blocked beside the pane {clear}")
        print(f"Glass stopped the player at X={blocked[-1]:.2f}, clear lane reached X={clear[-1]:.2f}")
        sys.exit(0)
    if args.goo_preview:
        for state in ("dry", "basin", "preview"):
            check(f"Loaded ../sdk_content/puzzles/{prefix}_{state}.p2c" in console, f"Failed to load {state}")
        check(b"toxicslime_a2_bridge_intro" in bsp.lower(), "Missing liquid material")
        check_frames("dry", "flooded", mode="--goo")
        items = {item["Type"]: item["VoxelPos"] for item in saved_items("preview")[1]}
        check(items.get("ITEM_CUBE") == "4 3 2" and items.get("ITEM_DROPPER_CUBE") == "4 3 5",
              "Cube was not placed on the liquid surface")
        # Model bounds in the BSP are relative to the first cell's center.
        offset, length = struct.unpack_from("<ii", bsp, 8)
        models, size = struct.unpack_from("<ii", bsp, 8 + 16 * 14)
        spans = []
        for entity in bsp[offset:offset+length].decode("latin1").split("}"):
            hurt = '"classname" "trigger_hurt"' in entity
            if not hurt:
                if '"classname" "trigger_multiple"' not in entity or "\x1bSilentDissolve\x1b" not in entity:
                    continue
                for action in ("SilentDissolve\x1b\x1b0", "Kill\x1b\x1b0.1"):
                    check(f'"OnStartTouch" "!activator\x1b{action}\x1b-1"' in entity,
                          "Incorrect dissolve or kill output")
            origin = re.search(r'"origin" "([^"]+)"', entity)[1]
            index = int(re.search(r'"model" "\*(\d+)"', entity)[1])
            check(0 < index < size // 48, "Missing goo trigger brush")
            bounds = struct.unpack_from("<6f", bsp, models + index * 48)
            check(bounds == (-64, -64, -64, 64, 320, 13 if hurt else -38), f"Invalid goo bounds {bounds}")
            spans.append((origin, hurt))
        check(sorted(spans) == [(f"{x} 320 192", hurt) for x in (448, 576) for hurt in (False, True)],
              "Incorrect damage or dissolve trigger coverage")
        check("trigger_hurt.AddOutput(targetname goo_hit)" in play, "Missing OnHurtPlayer event")
        heights = [float(z) for x, y, z in positions if abs(float(x)-576) < 2 and abs(float(y)-320) < 2]
        check(heights and heights[0] > 300 and heights[-1] < 32, "Player did not fall through the pool")
        dissolved = re.search(r"input : (cubedropper\d+)-cube_dropper_box\.SilentDissolve\(\)", play)
        check(dissolved, "Cube missed dissolve trigger")
        check(f"input : {dissolved[1]}-cube_dropper_autorespawn_relay.Trigger()" in play[dissolved.end():],
              "Dissolved cube did not retrigger the dispenser")
        print("Goo preview, cube placement, trigger geometry, damage and dissolve passed")
        sys.exit(0)
    if args.field_preview:
        # Inspect the final texinfo, including VBSP's conversion to brush
        # model coordinates. A full 1024 texels must cover each 64-unit
        # end and the 384-unit center, with 128 units across each row.
        def lump(index):
            start, size = struct.unpack_from("<ii", bsp, 8 + 16*index)
            return bsp[start:start+size]

        texinfo, texdata, names, table = map(lump, (6, 2, 43, 44))
        rows = {"L": set(), "CENTER": set(), "R": set()}
        for ux, uy, uz, us, vx, vy, vz, vs, texture in struct.iter_unpack("<8f36xi", texinfo):
            name_id, = struct.unpack_from("<i", texdata, 32*texture+12)
            start, = struct.unpack_from("<i", table, 4*name_id)
            name = names[start:names.index(b"\0", start)].decode("latin1").upper()
            if not name.startswith("EFFECTS/FIZZLER_") or ux != 0:
                continue  # Thin seam faces retain world projection.
            part = name[len("EFFECTS/FIZZLER_"):]
            check(part in rows and (uy, vx, vy, vz) == (0, 0, -8, 0), f"Wrong field axes for {name}")
            length = 384 if part == "CENTER" else 64
            check(abs(uz*length + 1024) < 0.01, f"Wrong field UV scale for {name}")
            check(abs(us - (-512 if part == "CENTER" else -4096)) < 0.01, f"Misaligned {name}")
            rows[part].add(vs)
        check(all(shifts == {-3584, -4608} for shifts in rows.values()), f"Missing field UVs {rows}")

        # VBSP resolves the shared proxies for both rows. Check both pairs
        # of physical emitters as well as the actual inputs at runtime.
        offset, length = struct.unpack_from("<ii", bsp, 8)
        entities = bsp[offset:offset+length].decode("latin1").split("}")
        models = ["barrierhazard5_model" + side + "5-hazard_model" for side in ("Start", "End")]
        for target in models + ["barrierhazard5_brush"]:
            check(sum(f'"targetname" "{target}"' in ent for ent in entities) == 2,
                  f"Wrong compiled row count for {target}")
        events = re.findall(r"^\(([\d.]+)\) input [^\n]*?: ([^\r\n]+)", play, re.MULTILINE)
        times = []
        for command, state, sequence in (("Add", "Disable", "Close"), ("Subtract", "Enable", "Open")):
            action = f"barrierhazard5-counter.{command}(1)"
            time = next((t for t, event in events if event == action), None)
            check(time, f"Missing button event {action}")
            times.append(float(time))
            inputs = [event.lower() for t, event in events if t == time]
            check(inputs.count(f"barrierhazard5_brush.{state}()".lower()) == 2, f"Missing field {state}")
            for model in models:
                check(inputs.count(f"{model}.SetAnimation({sequence})".lower()) >= 2,
                      f"Missing {sequence} on {model}")
        check(3.9 <= times[1]-times[0] <= 4.5, f"Unexpected field toggle times {times}")
        check_frames("field", "disabled", "laser", "active", "inactive", "restored")
        print("Two-row fizzler, timed disable, emitter retraction and reopening passed")
        sys.exit(0)
    if args.catapult_preview:
        check(len(positions) >= 12, "Missing player flight samples")
        heights = [float(z) for x, y, z in positions]
        # The first camera samples interpolate from the entrance after setpos.
        check(all(abs(float(x)-576) < 2 and abs(float(y)-448) < 2 for x, y, z in positions[2:]),
              "Player drifted off the launch axis")
        # LaunchByDirection boosts a vertical launch to 1.5 * 480 u/s.
        # With gravity 600 this raises the view by about 432 units.
        check(480 < max(heights) < 512 and heights[0] < 200 and heights[-1] < max(heights)-10,
              f"Unexpected flight arc {heights}")
        check("catapult5-catapult_arm.SetAnimation(straightup)" in play, "Missing launch animation")
        enabled = play.find("catapult5-helperTrigger.Enable()")
        disabled = play.find("catapult5-helperTrigger.Disable()")
        check(0 <= enabled < disabled, "Helper did not activate and reset during flight")
        print(f"Vertical launch, helper activation and reset passed. Peak view height {max(heights):.2f}")
        sys.exit(0)
    remaining = console
    for stage in ("VBSP", "VVIS", "VRAD"):
        attempt, cancel, remaining = remaining.partition(f"[PuzzleMaker] Canceled {stage}")
        check(cancel and f"{name}.vmf" in attempt, f"Did not cancel {stage} for the same chamber")
        if stage != "VBSP":
            check(f"Valve Software - {stage.lower()}.exe" in attempt, f"No live {stage} output before Escape")
            check(f"[PuzzleMaker] Running {stage} at " in attempt, f"Missed {stage} midpoint")
        check("Host_NewGame on map puzzlemaker/0/" not in attempt, "Loaded a canceled preview")
    check(f"{name}.vmf" in remaining and f"Host_NewGame on map puzzlemaker/0/{name}" in remaining,
          "Did not retry and load the chamber after canceling VRAD")
    for stage in ("vbsp", "vvis", "vrad"):
        check(f"Valve Software - {stage}.exe" in remaining, f"Retry skipped {stage}")
    # Check the compiled overlay accessors. The toggle can fire successfully
    # even when VBSP drops an overlay or it has a different target name.
    offset, length = struct.unpack_from("<ii", bsp, 8)  # LUMP_ENTITIES
    lights = [entity for entity in bsp[offset:offset + length].split(b"}")
              if b'"classname" "info_overlay_accessor"' in entity and
              b'"targetname" "@button5_indicator"' in entity]
    for suffix, count in (("floor", 4), ("corner_floor", 3)):
        material = f'"material" "signage/indicator_lights/indicator_lights_{suffix}"'.encode()
        check(sum(material in light for light in lights) == count, f"Wrong compiled {suffix} indicator count")
    # Check the real geometry too. VBSP can merge adjacent brush faces,
    # so the compiled face count need not match the VMF sides list.
    offset, length = struct.unpack_from("<ii", bsp, 8 + 16 * 45)  # LUMP_OVERLAYS
    strips = {}
    for light in lights:
        index = int(re.search(rb'"OverlayID" "(\d+)"', light)[1])
        check(352 * (index + 1) <= length, "Indicator outside overlay lump")
        base = offset + 352 * index  # doverlay_t
        faces = struct.unpack_from("<H", bsp, base + 6)[0] & 0x3fff
        uv = struct.unpack_from("<4f", bsp, base + 264)
        origin = struct.unpack_from("<3f", bsp, base + 328)
        check(0 < faces <= 64 and uv == (0, 1 if b"corner_floor" in light else 0.25, uv[2], 0),
              f"Invalid compiled indicator at {origin}")
        strips[origin] = uv[2]
    check(strips == {(504, 488, 0): 1, (480, 488, 0): 2, (456, 488, 0): 1,
                     (456, 632, 0): 17, (456, 768, 48): 6, (456, 768, 104): 1,
                     (616, 768, 104): 19}, f"Unexpected indicator path {strips}")
    check(len(positions) == 2, "Missing entrance positions")
    # getpos reports the view origin, 64 units above the floor.
    x, y, z = map(float, positions[0])
    check(abs(x - 192) < 2 and abs(y + 96) < 2 and abs(z - 64) < 2, f"Wrong spawn {positions[0]}")
    check(float(positions[1][1]) > 64, f"Could not walk through the entrance {positions[1]}")
    check_timer_panel(bsp, 752)
    events = ("doorexit2-counter.Add(1)", "indicator_toggle10-texture_toggle.SetTextureIndex(1)",
              "indicator_panel11-indicator_panel.Start()", "@exit_door.Open()", "doorexit2-counter.Subtract(1)",
              "indicator_toggle10-texture_toggle.SetTextureIndex(0)", "@exit_door.Close()")
    times = []
    for event in events:
        match = re.search(r"^\(([\d.]+)\) input [^\n]*: " + re.escape(event), play, re.MULTILINE)
        check(match, f"Missing button, indicator or door event {event}")
        times.append(float(match[1]))
        play = play[match.end():]
    check(times[2] == times[3] and 3.9 <= times[-1] - times[3] <= 4.5, f"Unexpected four-second door cycle {times}")
    check((run / f"{prefix}_spawn.jpg").read_bytes().startswith(b"\xff\xd8"), "Missing spawn screenshot")
    check_frames("closed", "opened", "timeout", mode="--exit-panel")
    print("Editor, VBSP/VVIS/VRAD cancellation and retry, entrance walk, button, indicators and timed door cycle passed")
    sys.exit(0)

for event in ("Editor visible", "Saved ../sdk_content/puzzles/", "Loaded ../sdk_content/puzzles/",
              "Exported ../sdk_content/maps/", "Editor hidden"):
    check("[PuzzleMaker] " + event in console, f"Missing event {event}")
for name, delay in (("undo", 3), ("test", 4)):
    data = (run / f"{prefix}_{name}.p2c").read_text()
    check(re.search(rf'"ITEM_PROPERTY_TIMER_DELAY"\s+"{delay}"', data), f"Incorrect {name} timer")
vmf = (run / f"{prefix}_test.vmf").read_text()
check(vmf.count("$no_player_start 1") == 3 and "$no_player_start 0" not in vmf, "Wrong developer export spawn")
check("$timer_delay 4" in vmf and "doorexit2\x1binstance:counter;Add" in vmf, "Missing timer or exit wire")
check("indicator_toggle.vmf" in vmf and "@button5_indicator" in vmf and
      "signage/indicator_lights/indicator_lights_floor" in vmf and
      "signage/indicator_lights/indicator_lights_corner_floor" in vmf, "Missing indicator lights")
for name, mode, target in (("solo", 0, 2), ("coop", 1, 3)):
    save = (run / f"{prefix}_{name}.p2c").read_text()
    check(re.search(rf'"Coop"\s+"{mode}"', save) and
          re.search(rf'"Sender"\s+"5"\s+"Receiver"\s+"{target}"', save), f"Incorrect {name} mode or wiring")
coop = (run / f"{prefix}_coop.vmf").read_text()
check("$start_open 0" in vmf and "$start_locked 1" in coop and "doorexit3\x1binstance:counter;Add" in coop
      and "door_entrance_coop_1.vmf" in coop and re.search(r"door_exit_coop_[1-4]\.vmf", coop), "Incorrect exit logic")
check(coop.count("$no_player_start 1") == 1 and coop.count("instances/p2editor/door_frame_") == 1
      and "exitdoor_stickman" not in coop and "exitdoor_arrow" not in coop, "Incorrect co-op door export")
cube = (run / f"{prefix}_cube.p2c").read_text()
check(len(re.findall(r'"ITEM_PROPERTY_DROPPER_ENABLED"\s+"0"', cube)) == 2 and
      "CONNECTION_BOX_DROPPER" in cube, "Disabled dropper pair lost")
export = (run / f"{prefix}_cube.vmf").read_text()
check("cube_standard.vmf" in export and "item_dropper.vmf" not in export, "Wrong cube instance")
wall = (run / f"{prefix}_wall.p2c").read_text()
check(re.search(r'"ChamberSize"\s+"8 7 4"', wall), "Wall did not move out")
check((run / f"{prefix}_wall.vmf").is_file(), "Missing expanded chamber export")
restored = (run / f"{prefix}_restored.p2c").read_text()
check(re.search(r'"ChamberSize"\s+"8 6 4"', restored), "Undo did not restore chamber dimensions")
# The drag selects three columns on two adjacent rows. Undo removes
# only the extrusion and keeps the previous portalability edit.
solid = wall.split('"Portal0"')[0]
portals = wall.split('"Portal1"')[1].split('"Portal2"')[0]
check(len(re.findall(r'"Y6"\s+"f100011111"', solid)) == 2, "Wrong wall cutout")
check(len(re.findall(r'"Y7"\s+"f100011111"', portals)) == 2, "Wall portalability lost")
check(row(restored, "Portal1", 1, 6) == "f100010000" and row(restored, "Portal1", 2, 6) == "f100011111",
      "Undo lost the portal edit or changed the exit wall")
check(f"Loaded ../sdk_content/puzzles/{prefix}_restored.p2c" in console and
      "Unsaved chamber" not in console, "Unclean editor shutdown")
platforms = (run / f"{prefix}_platforms.vmf").read_text()
for expected in ("lift_track_bottom.vmf", "lift_track_top.vmf", "$travel_distance 384",
                 "$starting_position 0.333333", "$top_level 2", "$start_up 1",
                 "$animation ramp_30_deg_open", "SetParentAttachmentMaintainOffset"):
    check(expected in platforms, f"Missing platform value {expected}")
check(platforms.count("lift_track_middle.vmf") == 2, "Wrong rail length")
for name, material in (("glass", "glass/glasswindow007a_less_shiny"), ("grate", "metal/metalgrate018")):
    panes = (run / f"{prefix}_{name}.vmf").read_text()
    check(panes.count("glass_128x128.vmf") == 4 and panes.count(material) == 8,
          f"Incorrect {name} dimensions or material")
for name, trigger in (("fizzler", "trigger_portal_cleanser"), ("laser", "trigger_hurt")):
    field = (run / f"{prefix}_{name}.vmf").read_text()
    check(field.count("barrier_hazard_model.vmf") == 6 and field.count(trigger) == 3,
          f"Incorrect {name} row count")
    check(field.count("barrier_hazard_base.vmf") == 1 and field.count("instance:hazard_model_close_rl;Trigger") == 2,
          f"Incorrect {name} relay count")
nozzle = {item["Type"]: item for item in saved_items("nozzle")[1]}
gel = {item["Type"]: item for item in saved_items("gel")[1]}
# Moving from the ceiling to the back wall preserves the tangent -X forward axis.
dropper = nozzle["ITEM_DROPPER_PAINT"]
check(dropper["VoxelPos"] == "3 5 2" and dropper["LocalPos"] == "0 0 0" and
      dropper["Angles"] == "0 180 -90", "Incorrect wall mounting transform")
check(nozzle["ITEM_PAINT_SPLAT"]["VoxelPos"] != gel["ITEM_PAINT_SPLAT"]["VoxelPos"] and
      gel["ITEM_PAINT_SPLAT"]["VoxelPos"] == "3 2 0" and gel["ITEM_DROPPER_PAINT"] == dropper,
      "Moving the splat did not preserve the wall dispenser")
spray = (run / f"{prefix}_gel.vmf").read_text()
check("paint_dropper.vmf" in spray and "$paint_type 2" in spray and "$max_blob_speed 387.298" in spray,
      "Incorrect speed gel trajectory after reload")
for name in ("selection", "frame", "center", "pointer", "return", "camera", "shadows", "coop", "cube", "wall", "platforms", "glass", "grate", "gel",
             "fizzler", "laser"):
    shots = list(run.glob(f"{prefix}_{name}*.jpg"))
    check(len(shots) == 1 and shots[0].read_bytes().startswith(b"\xff\xd8"), f"Missing {name} JPEG")
print("Editor input, undo/redo, save, load, VMF wiring, co-op, disabled dropper, wall editing, platforms, barriers, gel and screenshots passed")
