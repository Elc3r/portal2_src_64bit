"""Follow the stock pedestal's two output events through the compiled IO proxy."""
from collections import Counter
from pathlib import Path
import re
import struct
import sys


def verify(path):
    data = path.read_bytes()
    offset, length = struct.unpack_from("<II", data, 8)
    text = data[offset:offset+length].decode("latin1")
    outputs = {}
    for block in re.findall(r"^\{\n(.*?)^\}", text, re.M | re.S):
        pairs = re.findall(r'^"([^"]+)" "([^"]*)"', block, re.M)
        name = dict(pairs).get("targetname", "")
        for key, value in pairs:
            if "\x1b" not in value:
                continue
            target, action, param, delay, count = value.split("\x1b")
            for event in (key, action):
                match = re.fullmatch(r"OnProxyRelay(\d+)", event)
                if match and not 1 <= int(match[1]) <= 30:
                    raise ValueError(f"{name} uses unavailable relay {event}")
            outputs.setdefault((name, key), []).append((target, action, param, float(delay), int(count)))

    for state, slot in (("activated", 1), ("deactivated", 2)):
        actual = Counter()
        for proxy, event, param, delay, count in outputs["button3-relay_" + state, "OnTrigger"]:
            if (proxy, param, delay, count) != ("button3-proxy", "", 0, -1):
                raise ValueError(f"Unexpected {state} path via {proxy}")
            actual.update(outputs[proxy, event])
        devices = ["doorexit1", "indicator_toggle18"] + [f"angledPanel{i}" for i in range(4, 14)]
        expected = Counter((name+"-proxy", f"OnProxyRelay{slot}", "", 0, -1) for name in devices)
        if state == "activated":
            expected.update((f"indicator_panel{i}-proxy", "OnProxyRelay3", "", 0, -1) for i in range(19, 29))
        if actual != expected:
            raise ValueError(f"{state} missing {expected-actual}, extra {actual-expected}")
    print("All 34 pedestal actions reach the exit, panels, toggle and timers exactly once")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
