"""Check the shipped GLB markers against the actual F12 sidecar."""
import json
from pathlib import Path
import struct
import sys


def check(catalog, maps):
    header, *rows, end = catalog.read_text().splitlines()
    assert header == "FieldworkEntities/1" and end == "end"
    named, kinds = {}, {}
    for row in rows:
        group, label, name, *fields = row.split("\t")
        if group in {"Geometry", "Lighting"}:
            continue
        # Typed engine presets (for example surface layers) have no legacy
        # marker discriminator. This check covers the game's named markers.
        if fields and fields[0].startswith("@component="):
            continue
        keys = [field.split(":")[0] for field in fields]
        assert len(keys) == len(set(keys)), label
        if name != "-":
            assert name not in named, name
            named[name] = set(keys)
        else:
            key, value = fields[0].split(":id=")
            assert (key, value) not in kinds, label
            kinds[key, value] = set(keys)

    count = 0
    used = set()
    for path in maps:
        with path.open("rb") as stream:
            stream.seek(12)
            size, tag = struct.unpack("<I4s", stream.read(8))
            assert tag == b"JSON"
            nodes = json.loads(stream.read(size))["nodes"]
        for node in nodes:
            if {"mesh", "camera", "skin", "children", "extensions"} & node.keys():
                continue
            name, extras = node["name"], node.get("extras", {})
            matches = [pair for pair in extras.items() if pair in kinds]
            if name in named:
                matches.append(name)
            assert len(matches) == 1, (path, name, extras)
            expected = named[name] if name in named else kinds[matches[0]]
            assert expected == extras.keys(), (path, name, expected, extras)
            assert all(isinstance(v, str) and v for v in extras.values()), (path, name)
            used.add(matches[0])
            count += 1
    assert used == set(named) | set(kinds), (set(named) | set(kinds)) - used
    print(f"PASS  {count} markers across {len(maps)} maps, {len(used)} game entities")


if __name__ == "__main__":
    check(Path(sys.argv[1]), sorted(Path("assets/maps").glob("*.glb")))
