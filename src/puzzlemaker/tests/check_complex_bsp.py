#!/usr/bin/env python3
"""Verify the all-palette chamber after VBSP has expanded its SDK instances."""
import argparse
from collections import Counter, defaultdict
from io import BytesIO
from pathlib import Path
import re
import struct
import zipfile

from check_frame_props import static_props


def check_cubemaps(path, samples, pak):
    # Mod_LoadCubemapSamples uses the installed BSP basename even for maps
    # in subdirectories. Renaming a BSP after VBSP breaks every lookup.
    with zipfile.ZipFile(BytesIO(pak)) as archive:
        textures = {entry.filename.lower() for entry in archive.infolist() if entry.file_size}
    for x, y, z in struct.iter_unpack("<3i4x", samples):
        for suffix in (".vtf", ".hdr.vtf"):
            name = f"materials/maps/{path.stem.lower()}/c{x}_{y}_{z}{suffix}"
            if name not in textures:
                raise ValueError(f"Missing {name}. Keep the VMF basename when deploying the BSP.")


def verify(path):
    data = path.read_bytes()
    # Track props are static. A moving platform in the entity lump can
    # survive VBSP even if it drops all three track models. The stock
    # end caps are offset by 0.1 units, so compare occupied cells.
    rail = "models/anim_wp/arm_interior_192/motionplatform_rail_128.mdl"
    cells = sorted(tuple(int(v // 128) for v in row[:3])
                   for model, row in static_props(data) if model == rail)
    if cells != [(x, 4, 1) for x in range(2, 5)]:
        raise ValueError(f"Expected three distinct rail cells at X=2..4, got {cells}")

    def lump(index):
        start, size, _, compressed = struct.unpack_from("<4i", data, 8 + 16 * index)
        if compressed or start < 0 or size <= 0 or start + size > len(data):
            raise ValueError(f"Invalid or compressed lump {index}")
        return data[start:start + size]

    check_cubemaps(path, lump(42), lump(40))
    classes = defaultdict(list)
    outputs = defaultdict(list)
    for block in re.findall(r"^\{\n(.*?)^\}", lump(0).decode("latin1"), re.M | re.S):
        pairs = re.findall(r'^"([^"]+)" "([^"]*)"', block, re.M)
        entity = dict(pairs)
        classes[entity["classname"]].append(entity)
        # Preserve repeated OnPressed, OnTrigger and other fan-out keys.
        for key, value in pairs:
            if "\x1b" in value and "targetname" in entity:
                outputs[entity["targetname"], key].append(value.split("\x1b"))

    def one(kind, name=None, **fields):
        found = [e for e in classes[kind]
                 if (name is None or re.fullmatch(name, e.get("targetname", "")))
                 and all(e.get(k) == v for k, v in fields.items())]
        if len(found) != 1:
            raise ValueError(f"Expected one {kind} {name or ''} {fields}, got {len(found)}")
        return found[0]

    one("worldspawn", paintinmap="1")
    one("info_player_start")
    one("npc_portal_turret_floor")
    one("prop_dynamic", r"angledClearPanel\d+-model_arms")
    one("prop_dynamic", r"angledPanel\d+-model_arms")
    one("math_counter", r"flipPanel\d+-counter")
    one("func_movelinear", r"raillift\d+-track_lift_movelinear")
    one("func_movelinear", r"pistonlift\d+-lift_platform")
    one("func_door", r"stairs\d+-stair_ramp_door")
    wall = one("env_portal_laser", r"laseremit\d+-laser", origin="-16 832 192")
    ceiling = one("env_portal_laser", r"laseremit\d+-laser", origin="576 832 656")
    one("prop_laser_relay", origin="576 832 129")
    if float(ceiling["angles"].split()[0]) != 90:
        raise ValueError("Ceiling laser must point down at the floor relay")
    lasers = [re.escape(e["targetname"].split("-")[0]) + "-counter" for e in (wall, ceiling)]
    one("prop_wall_projector", r"bridge\d+-bridge")
    one("prop_tractor_beam", r"tbeam\d+-tbeam")
    plate = one("trigger_catapult", r"catapult\d+-trigger")
    one("info_target", re.escape(plate["launchTarget"]), origin="576 448 128")
    # The SDK target instance places a decal 3 units above the landing
    # surface and a separate portal placement helper 8 units above it.
    one("infodecal", texture="signage/mgf_overlay_bullseye_smaller", origin="576 448 131")
    one("info_placement_helper", origin="576 448 136", radius="64")

    # The secondary observation room and ceiling light have unnamed props.
    # Match their positions to exclude the main window and corridor lights.
    one("prop_physics", model="models/props/lab_chair/lab_chair.mdl", origin="810 -77 414")
    one("light", origin="448 448 608", _light="183 204 218 35")
    materials = lump(43).decode("latin1").lower()
    if "glass/glasswindow007a_less_shiny" not in materials or "nature/toxicslime" not in materials:
        raise ValueError("Missing glass pane or goo material")
    for origin in ("1088 576 64", "1216 576 64"):
        one("trigger_hurt", damage="1000", damagetype="262144", origin=origin)
    fizzler = one("trigger_portal_cleanser", r"barrierhazard\d+_brush")["targetname"]
    laserfield = one("trigger_hurt", r"barrierhazard\d+_brush")["targetname"]
    one("func_brush", laserfield)

    # The monster box uses type 6. Gel type 1 is skipped by the stock palette.
    cubes = sorted(e["CubeType"] for e in classes["prop_weighted_cube"])
    gels = sorted(e["PaintType"] for e in classes["info_paint_sprayer"])
    if cubes != ["0", "1", "2", "3", "6"] or gels != ["0", "0", "2", "2", "3", "3", "4", "4"]:
        raise ValueError(f"Unexpected dropper types {cubes}, {gels}")
    cube_models = {"0": "models/props/metal_box.mdl", "1": "models/props/metal_box.mdl",
                   "2": "models/props/reflection_cube.mdl", "3": "models/props_gameplay/mp_ball.mdl",
                   "6": "models/props/metal_box.mdl"}
    for cube in classes["prop_weighted_cube"]:
        if cube.get("model") != cube_models[cube["CubeType"]]:
            raise ValueError(f"Wrong precache model for {cube['targetname']}")
    monsters = classes["prop_monster_box"]
    if len(monsters) != 5 or any(m.get("model") != "models/npcs/monsters/monster_A_box.mdl"
                                 or m.get("StartAsBox") != "1" for m in monsters):
        raise ValueError("Each stock dispenser must precache its boxed Frankenturret template")
    for gel in classes["info_paint_sprayer"]:
        if any(speed.startswith("$") for speed in (gel["min_speed"], gel["max_speed"])):
            raise ValueError(f"Unresolved paint speed in {gel['targetname']}")

    def relay_output(relay, kind, suffix, action, param):
        target = relay.split("-")[0] + "-" + suffix
        one(kind, target)
        if outputs[relay, "OnTrigger"] != [[target, action, param, "0", "-1"]]:
            raise ValueError(f"{relay} does not send {action} {param} to {target}")

    # The four dispensers have independent helpers on their floor splats.
    # They spawn disabled and each enabled branch must address its own relay.
    for x in (960, 1088, 1216, 1344):
        helper = one("info_placement_helper", r"placement_helper\d+-placement_helper",
                     origin=f"{x} 960 128", radius="64", StartDisabled="1",
                     force_placement="0", snap_to_helper_angles="0")
        prefix = helper["targetname"].split("-")[0]
        branch = one("logic_branch", prefix + "-branch_toggle", InitialValue="1")
        relay = one("logic_relay", prefix + "-helper_enable_rl")["targetname"]
        if outputs[branch["targetname"], "OnTrue"] != [[relay, "Trigger", "", "0", "-1"]]:
            raise ValueError(f"Missing paint placement helper activation for {prefix}")
        relay_output(relay, "info_placement_helper", "placement_helper", "Enable", "")

    # Follow the sender and receiver proxy slots selected by VBSP. Slot
    # numbers and instance suffixes can change when more items are added.
    def check(sender, event, active, counters, timer=False):
        expected = Counter()
        for counter in counters:
            target = one("math_counter", counter, max="1")["targetname"]
            expected[target, "Add" if active else "Subtract", "1"] += 1
        if timer and active:
            target = one("logic_relay", r"indicator_panel\d+-indicator_timer_start_rl")["targetname"]
            relay_output(target, "prop_indicator_panel", "indicator_panel", "Start", "")
            expected[target, "Trigger", ""] += 1
        actual = Counter()
        for proxy, slot, param, delay, count in outputs[sender, event]:
            for _ in range(2):
                one("func_instance_io_proxy", re.escape(proxy))
                edges = outputs[proxy, slot]
                if len(edges) != 1 or param or float(delay) != 0 or count != "-1":
                    raise ValueError(f"Invalid proxy connection from {sender} to {proxy} {slot}")
                proxy, slot, param, delay, count = edges[0]
            if float(delay) != 0 or count != "-1":
                raise ValueError(f"Unexpected delay or fire count for {proxy} {slot}")
            actual[proxy, slot, param] += 1
        state = "on" if active else "off"
        relays = [name for name, _, _ in actual
                  if re.fullmatch(rf"indicator_toggle\d+-indicator_{state}_rl", name)]
        if len(relays) != 1:
            raise ValueError(f"{sender} {event} expected one indicator {state} relay, got {relays}")
        toggle = relays[0]
        one("logic_relay", toggle)
        relay_output(toggle, "env_texturetoggle", "texture_toggle", "SetTextureIndex", "1" if active else "0")
        expected[toggle, "Trigger", ""] += 1
        if actual != expected:
            raise ValueError(f"{sender} {event} missing {expected-actual}, extra {actual-expected}")
        return toggle.split("-")[0]

    toggles = set()
    for kind, targets in [
        ("prop_button", [r"doorexit\d+-counter"]),
        ("prop_floor_button", [r"tbeam\d+-counter", r"raillift\d+-counter"]),
        ("prop_floor_cube_button", [r"tbeam\d+-counter_polarity", r"bridge\d+-counter", r"stairs\d+-counter"]),
        ("prop_floor_ball_button", lasers),
        ("prop_laser_relay", [r"pistonlift\d+-counter", laserfield.split("_")[0] + "-counter"]),
        ("prop_laser_catcher", [fizzler.split("_")[0] + "-counter"]),
    ]:
        device = one(kind)
        sender = device["targetname"]
        if kind == "prop_button":
            # Cell (5,7,1), yaw zero. The invisible portal blocker extends
            # eight units above the tile and must not lift the switch.
            if tuple(map(float, device["origin"].split())) != (656, 960, 128):
                raise ValueError(f"Pedestal not seated on the floor: {device['origin']}")
            if device["Delay"] != "4":
                raise ValueError("Expected a four-second pedestal timer")
            pedestal = sender.split("-")[0]
            on = check(pedestal + "-relay_activated", "OnTrigger", True, targets, timer=True)
            off = check(pedestal + "-relay_deactivated", "OnTrigger", False, targets)
        else:
            laser = kind.startswith("prop_laser")
            on = check(sender, "OnPowered" if laser else "OnPressed", True, targets)
            off = check(sender, "OnUnpowered" if laser else "OnUnPressed", False, targets)
        if on != off or on in toggles:
            raise ValueError(f"Miswired indicator for {sender}")
        toggles.add(on)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bsp", type=Path)
    args = parser.parse_args()
    try:
        verify(args.bsp)
    except (OSError, IndexError, KeyError, ValueError, struct.error, zipfile.BadZipFile) as error:
        parser.error(str(error))
    print("Packed cubemaps, compiled palette markers, 11 device connections, 6 indicators and timer passed")
