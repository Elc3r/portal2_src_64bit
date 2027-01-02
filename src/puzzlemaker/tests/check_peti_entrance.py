#!/usr/bin/env python3
"""Verify solo PeTI entry templates and the environment trigger after VBSP."""
from pathlib import Path
import re
import struct
import sys


def verify(path):
    data = path.read_bytes()
    offset, size = struct.unpack_from("<II", data, 8)
    text = data[offset:offset+size].decode("latin1")
    entities = []
    outputs = []
    for block in re.findall(r"^\{\n(.*?)^\}", text, re.M | re.S):
        pairs = re.findall(r'^"([^"]+)" "([^"]*)"', block, re.M)
        entity = dict(pairs)
        entities.append(entity)
        for key, value in pairs:
            if "\x1b" in value:
                outputs.append((entity, key, value.split("\x1b")))

    def one(kind, name):
        matches = [e for e in entities if e["classname"] == kind and e.get("targetname") == name]
        if len(matches) != 1:
            raise ValueError(f"{path} expected one {kind} named {name}")
        return matches[0]

    if any(e["classname"] == "playtest_manager" for e in entities) or any(
            fields[0] == "@playtest" for _, _, fields in outputs):
        raise ValueError(f"{path} still uses the development playtest recorder")
    # Keep the second OnTrigger on the same relay when stripping StopRecording.
    one("logic_relay", "@relay_pti_level_end")
    if not any(e.get("targetname") == "@relay_pti_level_end" and key == "OnTrigger" and
               fields[:3] == ["@vote", "RunScriptCode", "callvote()"] for e, key, fields in outputs):
        raise ValueError(f"{path} missing end-of-level vote")

    # The corridor teleport stays live, while the gun comes from ForceSpawn.
    spawn = one("point_template", "@player_start_template")
    if "Template01" in spawn or not re.fullmatch(r"doorentry\d+-player_start_portalgun", spawn["Template02"]):
        raise ValueError(f"{path} invalid entry template {spawn}")
    one("weapon_portalgun", spawn["Template02"])
    one("point_teleport", "@player_start_teleport")
    # The elevator has a different, valid local teleport reference.
    local, = [e for e in entities if e.get("targetname", "").endswith("-player_start_template")]
    one("point_teleport", local["Template01"])
    one("weapon_portalgun", local["Template02"])

    # Resolve the selected relay via its proxy without assuming a slot number.
    proxy, slot, link = next((e, key, fields) for e, key, fields in outputs
                             if e["classname"] == "func_instance_io_proxy" and
                             fields[0].endswith("-global_ents-environment_testchamber") and
                             fields[1] == "Trigger")
    one("logic_relay", link[0])
    triggers = [fields for e, key, fields in outputs if e["classname"] == "logic_auto" and
                key == "OnMapSpawn" and fields[:2] == [proxy["targetname"], slot]]
    if len(triggers) != 1 or float(triggers[0][3]) != 0:
        raise ValueError(f"{path} expected one environment trigger, found {triggers}")
    print(f"{path.name} entry teleport, gun and single environment trigger passed")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("Pass one or more solo chamber BSP files")
    for filename in sys.argv[1:]:
        verify(Path(filename))
