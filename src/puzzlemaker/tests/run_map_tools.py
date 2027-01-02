#!/usr/bin/env python3
"""Compile a solo Puzzle Maker VMF with the editor flags, or check a finished BSP."""
import argparse
import io
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zipfile

from check_peti_entrance import verify


def compile_map(game, source, output):
    mac = sys.platform == "darwin"
    suffix = "osx" if mac else "linux"
    binary = game / "bin"
    # Use the same library layout as portal2.sh or the development launcher.
    libs = binary / "osx64" if mac and (binary / "osx64/materialsystem.dylib").is_file() else binary
    env = os.environ.copy()
    variable = "DYLD_LIBRARY_PATH" if mac else "LD_LIBRARY_PATH"
    env[variable] = str(libs) + (os.pathsep + env[variable] if env.get(variable) else "")
    output.mkdir(parents=True, exist_ok=False)
    vmf = output / "chamber.vmf"
    shutil.copyfile(source, vmf)
    stages = (("vbsp", "-entity_limit", "1750"), ("vvis",),
              ("vrad", "-final", "-staticproppolys", "-staticproplighting", "-textureshadows", "-hdr"))
    for tool, *flags in stages:
        log = output / f"{tool}.log"
        print(f"Running {tool} (log in {log})", flush=True)
        with log.open("wb") as stream:
            subprocess.run([binary / f"{tool}_{suffix}", *flags, "-game", game / "portal2", vmf],
                           cwd=game, env=env, stdout=stream, stderr=subprocess.STDOUT, check=True)
        if vmf.with_suffix(".lin").exists():
            raise ValueError(f"{vmf} leaked")
        if tool == "vbsp" and any(line.lower().startswith(b"qhull ") and b"error:" in line.lower()
                                  for line in log.read_bytes().splitlines()):
            raise ValueError(f"Qhull reported a collision error, see {log}")
    return vmf.with_suffix(".bsp")


def check_prop_lighting(pak):
    # hardwareverts.h stores 32-bit file offsets, even for an arm64 VRAD.
    with zipfile.ZipFile(io.BytesIO(pak)) as archive:
        props = [name for name in archive.namelist() if name.startswith("sp_hdr_") and name.endswith(".vhv")]
        if not props:
            raise ValueError("missing HDR static prop lighting")
        for name in props:
            data = archive.read(name)
            version, _, _, stride, vertices, meshes = struct.unpack_from("<6I", data)
            pos = (40 + 28 * meshes + 511) & ~511
            if version != 2 or not stride or pos > len(data):
                raise ValueError(f"{name} invalid VHV header")
            for i in range(meshes):
                _, count, offset = struct.unpack_from("<3I", data, 40 + i * 28)
                if offset != pos:
                    raise ValueError(f"{name} invalid vertex offset for mesh {i}")
                pos += count * stride
                vertices -= count
            if vertices or (pos + 511) & ~511 != len(data):
                raise ValueError(f"{name} invalid VHV size or vertex count")
    return len(props)


def check_collision(data):
    # VBSP writes dphysmodel_t, length-prefixed solids and a KeyValues block
    # per model, followed by a single sentinel (utils/vbsp/ivp.cpp).
    pos = models = solids = 0
    previous = -1
    while pos + 16 <= len(data):
        index, size, keys, count = struct.unpack_from("<4i", data, pos)
        pos += 16
        if (index, size, keys, count) == (-1, -1, 0, 0):
            if pos != len(data) or not solids:
                raise ValueError("unexpected end of physics data")
            return models, solids
        end = pos + size
        if index <= previous or count < 0 or size < 4 * count or keys < 0 or end + keys > len(data):
            raise ValueError(f"invalid physics header for model {index}")
        for _ in range(count):
            if pos + 4 > end:
                raise ValueError(f"missing solid in model {index}")
            length, = struct.unpack_from("<i", data, pos)
            pos += 4 + length
            if length <= 0 or pos > end:
                raise ValueError(f"invalid solid size in model {index}")
        if pos != end:
            raise ValueError(f"unaccounted physics data in model {index}")
        pos += keys
        previous = index
        models += 1
        solids += count
    raise ValueError("missing physics terminator")


def check(path):
    data = path.read_bytes()
    if len(data) < 1036 or struct.unpack_from("<4si", data) != (b"VBSP", 21):
        raise ValueError(f"{path} expected a Portal 2 v21 BSP")

    def lump(index):
        offset, size, _, compressed = struct.unpack_from("<4i", data, 8 + 16 * index)
        if compressed or offset < 1036 or size <= 0 or offset + size > len(data):
            raise ValueError(f"{path} missing or invalid uncompressed lump {index}")
        return data[offset:offset + size]

    # dvis_t in public/bspfile.h has two offsets per cluster (PVS and PAS).
    vis = lump(4)
    clusters, = struct.unpack_from("<i", vis)
    start = 4 + 8 * clusters
    if clusters <= 0 or start >= len(vis) or any(
            not start <= offset < len(vis) for offset, in struct.iter_unpack("<i", vis[4:start])):
        raise ValueError(f"{path} invalid VVIS cluster table")
    light = lump(53)
    if len(light) % 4 or not any(light):
        raise ValueError(f"{path} invalid HDR light samples")
    props = check_prop_lighting(lump(40))
    models, solids = check_collision(lump(29))
    verify(path)
    print(f"{path.name} has {models} physics models with {solids} collision solids")
    print(f"{path.name} has {clusters} visibility clusters, {len(light) // 4} HDR samples and {props} VHV files")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("map", type=Path, help="solo .vmf to compile or .bsp to validate")
    parser.add_argument("--game", type=Path, help="game root containing bin/ and portal2/")
    parser.add_argument("--output", type=Path, help="new directory for map files and logs")
    args = parser.parse_args()
    if args.map.suffix.lower() == ".vmf" and args.game and args.output:
        check(compile_map(args.game.resolve(), args.map, args.output.resolve()))
    elif args.map.suffix.lower() == ".bsp" and not args.game and not args.output:
        check(args.map)
    else:
        parser.error("pass a VMF with --game and --output, or a BSP alone")
