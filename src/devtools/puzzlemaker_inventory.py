#!/usr/bin/env python3
"""Index the three PeTI reference builds without extracting any object files."""
import argparse
from pathlib import Path
import re
import struct
import subprocess


def run(*args, data=None):
    return subprocess.check_output(args, text=True, input=data, errors="replace")


def mach_symbols(data):
    # i386 LC_SYMTAB contains both nlist and STABS (N_SO and N_FUN).
    assert data[:4] == b"\xce\xfa\xed\xfe"
    pos = 28
    for _ in range(struct.unpack_from("<I", data, 16)[0]):
        command, size = struct.unpack_from("<II", data, pos)
        if command == 2:
            offset, count, strings, length = struct.unpack_from("<4I", data, pos + 8)
            break
        pos += size
    else:
        raise ValueError("Missing LC_SYMTAB")
    records, names = [], []
    for i in range(count):
        index, kind, section, _, address = struct.unpack_from("<IBBHI", data, offset + i * 12)
        if index:
            end = data.index(0, strings + index, strings + length)
            name = data[strings + index:end].decode(errors="replace")
            records.append((kind, section, address))
            names.append(name.removeprefix("_"))
    labels = run("c++filt", data="\n".join(names) + "\n").splitlines()
    assert len(labels) == len(records)
    module = ""
    for (kind, section, address), name in zip(records, labels):
        if kind == 0x64:
            module = name if name.endswith((".cpp", ".c")) else ""
        if name:
            yield address, kind, section, module if kind & 0xe0 else "", name


def word(data, pos):
    return struct.unpack_from("<I", data, pos)[0]


def bindings(path, start, end, base, table, control, shift):
    """Read the 64 KeyBinding_t constructor calls in these i386 builds."""
    data = path.read_bytes()
    assembly = run("objdump", "-b", "binary", "-mi386", "-Mintel", "--no-show-raw-insn",
                   "-D", f"--start-address={start}", f"--stop-address={end}", path)
    addresses, fields = {}, {}
    modifiers = set()
    for line in assembly.splitlines():
        addr = re.search(r"lea\s+(\w+),\[esi([+-]0x\w+)\]", line)
        if addr:
            addresses[addr[1]] = base + int(addr[2], 16)
        read = re.search(r"(?:mov|or)\s+eax,DWORD PTR \[esi\+(0x\w+)\]", line)
        if read:
            offset = int(read[1], 16)
            if offset in (control, shift):
                modifiers.add("Control" if offset == control else "Shift")
        store = re.search(r"mov\s+DWORD PTR \[esi\+(0x\w+)\],(\w+)", line)
        if not store:
            continue
        index, field = divmod(int(store[1], 16) - table, 36)
        if not 0 <= index < 64:
            continue
        if field == 4:
            ptr = addresses[store[2]]
            fields[index, field] = data[ptr:data.index(0, ptr)].decode("ascii")
        elif field == 16:
            assert (store[2] == "eax") == bool(modifiers)
            fields[index, field] = "+".join(sorted(modifiers)) or "-"
            modifiers.clear()
        elif field in (0, 12):
            fields[index, field] = int(store[2], 16)
    return [(fields[i, 0], fields[i, 4], hex(fields[i, 12]), fields[i, 16]) for i in range(64)]


def index(root):
    lib = root / "puzzlemaker_lib.lib"
    so = root / "puzzlemaker_dll.so"
    mac = (root / "puzzlemaker_dll.dylib").read_bytes()
    elf = so.read_bytes()
    modules = [Path(p).name for p in run("ar", "t", lib).splitlines()]
    (root / "objects.txt").write_text("\n".join(modules) + "\n")
    (root / "windows.nm").write_text(run("nm", "-A", "--defined-only", lib))
    (root / "linux.nm").write_text(run("nm", "-aCS", so))
    ranges = re.findall(r"FDE .*pc=([\da-f]+)\.\.([\da-f]+)", run("readelf", "-wf", so))
    (root / "linux-ranges.tsv").write_text("".join(f"{a}\t{b}\n" for a, b in sorted(ranges)))
    names, tables = {}, {}
    with (root / "mac-symbols.tsv").open("w") as out:
        for addr, kind, section, module, name in mach_symbols(mac):
            print(f"{addr:08x}", f"{kind:02x}", section, module, name, sep="\t", file=out)
            if section == 1 and addr:
                names.setdefault(addr, name)
            if name.startswith("vtable for ") and addr:
                tables[name[11:]] = addr + 8
    # Build-specific ranges from readelf -S. An RTTI pointer precedes the
    # vtable address point. Match by type name and slot, never by code offset.
    assert elf[0x1fcf0c:0x1fcf1a] == b"12CPuzzleMaker"
    types = {}
    for off in range(0x285d20, 0x289d60, 4):
        string = word(elf, off + 4)
        if 0x1f5780 <= string < 0x20b514:
            raw = elf[string:elf.index(0, string)]
            if re.fullmatch(rb"[1-9]\d*[A-Za-z_]\w*|N\d+\w+E", raw):
                types[off + 0x1000] = raw.decode()
    classes = run("c++filt", "-t", data="\n".join(types.values()) + "\n").splitlines()
    types = dict(zip(types, classes))
    with (root / "linux-rtti.tsv").open("w") as out:
        for address, name in types.items():
            print(f"{address:08x}", name, sep="\t", file=out)
    slots = 0
    with (root / "linux-vtables.tsv").open("w") as out:
        print("class", "address_point", "slot", "linux", "mac", "mac_candidate", sep="\t", file=out)
        for off in range(0x285d20, 0x289d60, 4):
            name = types.get(word(elf, off))
            if not name:
                continue
            start = off + 4
            i = 0
            while 0x11750 <= word(elf, start + 4 * i) < 0x1f5754:
                target = word(elf, start + 4 * i)
                other = word(mac, tables[name] + 4 * i) if name in tables else 0
                print(name, f"{start+4096:08x}", i, f"{target:08x}", f"{other:08x}",
                      names.get(other, "?"), sep="\t", file=out)
                i += 1
                slots += 1
    print(len(modules), "objects,", len(ranges), "unwind ranges,", len(types), "RTTI candidates,", slots, "slots")
    linux_keys = bindings(so, 0x44370, 0x456e2, 0x28b000, 0x9b80, 0x83c, 0x840)
    mac_keys = bindings(root / "puzzlemaker_dll.dylib", 0xe81d0, 0xe95b0, 0xe81de, 0x10d396, 0xfb5ae, 0xfb5aa)
    with (root / "keybindings.tsv").open("w") as out:
        print("action", "name", "qt_key", "modifiers", "mac_action", "mac_name", "mac_qt_key", "mac_modifiers",
              sep="\t", file=out)
        for a, b in zip(linux_keys, mac_keys):
            print(*a, *b, sep="\t", file=out)
    print(sum(a == b for a, b in zip(linux_keys, mac_keys)), "matching default bindings")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    index(parser.parse_args().directory)
