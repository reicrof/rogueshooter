"""Validate weapon recipes and compile immutable C11 data from them."""
import argparse
from copy import deepcopy
from itertools import product
import json
import math
from pathlib import Path
import re
import struct
import zlib

def check(test, message):
    if not test:
        raise ValueError(message)

def name(value):
    check(isinstance(value, str) and re.fullmatch(r"[a-z][a-z_0-9]{0,47}", value),
          f"invalid identifier {value!r}")
    return value

def fields(record, allowed):
    check(isinstance(record, dict), "expected a JSON object")
    extra = set(record) - set(allowed.split())
    check(not extra, f"unknown fields {sorted(extra)}")

def num(x):
    check(type(x) in (float, int) and math.isfinite(x) and abs(x) <= 1e6,
          f"bad number {x!r}")
    return x

def vector(v, n=3):
    check(isinstance(v, list) and len(v) == n, f"expected {n} numbers in {v!r}")
    return [num(x) for x in v]

def names(d):
    check(isinstance(d, dict), "expected a named collection")
    return [name(n) for n in d]

def unique_pairs(pairs):
    data = {}
    for k, v in pairs:
        check(k not in data, f"duplicate field {k}")
        data[k] = v
    return data

def array(items):
    return "{" + (",".join(map(str,items)) or "0") + "}"

def change(v, base=False):
    return (vector(v.get("at",[0,0,0])) + vector(v.get("size",[0,0,0])) +
            [num(v.get(field,0)) for field in ("pitch","turn")] +
            [num(v.get("show", 1 if base else 0))])

def compile_recipe(key, recipe, rid):
    axes = recipe["inputs"]
    check(isinstance(axes,list) and 1 <= len(axes) <= 4 and
          len(set(map(name,axes))) == len(axes), "expected 1 to 4 distinct inputs")
    ticks = recipe.get("morph_ticks",18)
    check(type(ticks) is int and 1 <= ticks <= 65535, "invalid morph_ticks")
    stats, shapes, forms = recipe["stats"], recipe.get("shape",{}), recipe["forms"]
    check(1 <= len(names(stats)) <= 8 and "use_ticks" in stats, "need use_ticks and at most 8 stats")
    check(isinstance(forms,list) and 1 <= len(forms) <= 255, "invalid forms")
    names(shapes)
    tables = {}
    def curves(mapping, gameplay):
        out = []
        for channel,v in mapping.items():
            if not gameplay and isinstance(v,dict) and "stat" in v:
                fields(v,"stat")
                check(v.get("stat") in stats, f"{channel} references a missing stat")
                v = stats[v["stat"]]
            if not gameplay and isinstance(v,dict):
                fields(v,"product")
                factors = v.get("product")
                check(len(names(factors)) >= 2 and set(factors) <= set(axes),
                      f"{channel} product needs two or more declared inputs")
                curves_by_axis = {axes.index(k): vector(values,6) for k,values in factors.items()}
                check(all(0 <= x <= 1 for row in curves_by_axis.values() for x in row),
                      f"{channel} product expects factors in [0,1]")
                # Each axis occurs once. The extrema are also valid between ranks.
                keys = [math.prod(bound(row) for row in curves_by_axis.values()) for bound in (min,max)]
            else:
                if isinstance(v,list):
                    check(len(v)==2 and v[0] in axes, f"{channel} needs a declared input")
                    i = axes.index(v[0])
                    keys = vector(v[1],6)
                else:
                    i, keys = 0, [num(v)]*6
                curves_by_axis = {i:keys}
            if gameplay and channel == "use_ticks":
                check(all(type(x) is int and 0 < x <= 65535 for x in keys), "invalid use_ticks")
            if not gameplay:
                tables[channel] = keys
            mask = sum(1 << i for i in curves_by_axis)
            rows = array(array(curves_by_axis.get(i,[0])) for i in range(len(axes)))
            out.append(array([json.dumps(channel),mask,rows]))
        return out
    game = curves(stats, True)
    art = curves(shapes, False)

    motions = recipe.get("motions",{})
    names(motions)
    tracks = set()
    for action, motion in motions.items():
        tracks.update(names(motion))
        for track, samples in motion.items():
            vector(samples,5)
            check(samples[0]==samples[-1]==0, f"{track} must start and end at zero")
    unique = set()
    switches = set()
    rules = []
    for form in forms:
        fields(form, "id min action set")
        label = name(form["id"])
        name(form["action"])
        check(label not in unique, f"duplicate form {label}")
        unique.add(label)
        minimum = form.get("min",{})
        fields(minimum, " ".join(axes))
        rule = [minimum.get(i,0) for i in axes]
        check(all(type(x) is int and 0<=x<=5 for x in rule), f"invalid thresholds on {label}")
        rules.append(rule)
        switches.update(names(form.get("set",{})))
    check(not any(rules[-1]),"last form must cover the default")
    check(set(motions) <= {f["action"] for f in forms},"motion references an unused action")
    first = set()
    for levels in product(range(6), repeat=len(axes)):
        first.add(next(i for i,rule in enumerate(rules) if all(a>=b for a,b in zip(levels,rule))))
    for i,f in enumerate(forms):
        check(i in first, f"unreachable form {f['id']}")
    channels = list(shapes) + sorted(switches) + sorted(tracks)
    check(len(channels)<=24 and len(channels)==len(set(channels)),
          "at most 24 distinct shape, form and motion channels combined")
    for channel in switches:
        tables[channel] = [num(f.get("set",{}).get(channel,0)) for f in forms]
    stages = recipe.get("stages", [])
    check(isinstance(stages, list) and len(set(map(name, stages))) == len(stages),
          "stages must be an ordered list of unique form channels")
    for channel in stages:
        check(channel in switches and all(0 <= x <= 1 for x in tables[channel]),
              f"stage {channel} must be a form channel in [0,1]")
    for channel in tracks:
        tables[channel] = [0] + [x for action in motions.values() for x in action.get(channel,[])]
    prefix = "wk_data_" + key
    code = []
    def table(kind,suffix,rows):
        if not rows:
            return "NULL"
        label = prefix+"_"+suffix
        code.append(f"static const {kind} {label}[] = {{\n  " + ",\n  ".join(rows) + "\n};")
        return label
    resolved = []
    for i, f in enumerate(forms):
        motion = motions.get(f["action"],{})
        ptr = "NULL"
        if tracks:
            ptr = f"{prefix}_track_{i}"
            code.append(f"static const float {ptr}[][5] = " +
                        array(array(motion.get(t,[0]*5)) for t in sorted(tracks))+";")
        values = [0]*len(shapes)+[tables[c][i] for c in sorted(switches)]
        resolved.append(array([json.dumps(f["id"]),json.dumps(f["action"]),array(rules[i]),
                               array(values),ptr,len(tracks)]))
    palette = recipe["palette"]
    for swatch in names(palette):
        check(min(vector(palette[swatch]))>=0, f"negative palette value {swatch}")
    library = name(recipe["library"]) if "library" in recipe else None
    finishes = recipe.get("finishes", {})
    for role in names(finishes):
        check(library and role in palette and min(vector(finishes[role])) >= 0
              and max(finishes[role]) > 0, f"invalid mesh finish {role}")
    raw = recipe["parts"]
    check(names(raw),"need at least one part")
    meshes = recipe.get("meshes", {})
    for item in names(meshes):
        check(library and item in raw and "size" in raw[item], f"unknown drawable {item}")
        name(meshes[item])
    sequence, done = [], set()
    def visit(part, path):
        check(part not in path,f"socket cycle at {part}")
        if part in done:
            return
        check(part in raw, f"unknown parent {part}")
        node = raw[part]
        fields(node,"parent end at size pitch turn show by repeat material mesh keys mount")
        if "parent" in node:
            parent = name(node["parent"])
            visit(parent,path+[part])
            check("repeat" not in raw[parent],f"parent {parent} must be a single node")
        check(type(node.get("end",False)) is bool and
              (not node.get("end") or "parent" in node),f"invalid end on {part}")
        sequence.append(part)
        done.add(part)
    for part in sorted(raw):
        visit(part,[])
    nodes, bindings, indices, emitted = [], [], {}, set()
    for part in sequence:
        node = raw[part]
        indices[part] = len(nodes)
        drawable = "size" in node
        mat = node.get("material")
        check((drawable and mat in palette) or (not drawable and mat is None),
              f"{part} needs a known material for a box or no material for a socket")
        tint = palette.get(mat,[0,0,0])
        mesh = "NULL"
        mount = "NULL"
        keys = node.get("keys", {})
        check(len(names(keys)) <= 4, f"too many shape keys on {part}")
        if drawable and library:
            mesh = json.dumps(name(meshes.get(part,node.get("mesh",part))))
            for shape,channel in keys.items():
                check(channel in channels and min(tables[channel]) >= 0 and max(tables[channel]) <= 1,
                      f"{part}.{shape} needs a channel in [0,1]")
            if "mount" in node:
                check("parent" in node and "size" in raw[node["parent"]] and "repeat" not in node
                      and "pitch" not in node and not any(c.get("parent")==part for c in raw.values())
                      and not any(set(d) & {"at","pitch","turn"} for d in node.get("by",{}).values()),
                      f"{part} needs a rigid leaf mount on a mesh parent")
                mount = json.dumps(name(node["mount"]))
        else:
            check(not ({"mesh","keys","mount"} & node.keys()), f"{part} needs a library and size")
        v = change(node,True)
        check(not drawable or min(v[3:6]) > 0, f"{part} has non-positive rest dimensions")
        low = v[3:6]
        first = len(bindings)
        for channel,delta in node.get("by",{}).items():
            check(channel in channels, f"{part} reads unknown channel {channel}")
            fields(delta,"at size pitch turn show")
            check(drawable or "size" not in delta,f"size on socket {part}")
            d = change(delta)
            for j in range(3):
                low[j] += min(x*d[3+j] for x in tables[channel])
            bindings.append(array([channels.index(channel),array(d)]))
        check(not drawable or min(low)>0,f"{part} can have non-positive size, hide with show")
        copies, gate, step, angle, ring = 1, -1, [0,0,0], 0, False
        if "repeat" in node:
            rep = node["repeat"]
            fields(rep,"channel count step turn ring")
            ring = rep.get("ring",False)
            check(type(ring) is bool and not (ring and "turn" in rep),f"invalid ring on {part}")
            copies, gate = rep["count"], rep["channel"]
            check(type(copies) is int and 1<=copies<=48 and gate in channels, f"bad repeat on {part}")
            check(min(tables[gate])>=0 and max(tables[gate])<=copies, f"repeat overflow on {part}")
            gate,step,angle=channels.index(gate),vector(rep.get("step",[0,0,0])),num(rep.get("turn",0))
        for i in range(copies):
            local = v.copy()
            for j in range(3):
                local[j] += step[j]*i
            local[7] += angle*i
            label = part if gate<0 else f"{part}_{i}"
            check(label not in emitted,f"duplicate node {label}")
            emitted.add(label)
            nodes.append(array([json.dumps(label),indices.get(node.get("parent"),-1),
                                gate,int(node.get("end",False)),int(ring),i,array(tint),array(local),
                                first,len(bindings)-first,mesh,mount,
                                array(finishes.get(mat,[1,1,1])),
                                array(map(json.dumps, keys)),array(channels.index(c) for c in keys.values())]))
    check(len(nodes)<=48,"more than 48 expanded nodes")
    record = array([json.dumps(key),str(rid)+"u",array(map(json.dumps,axes)),len(axes),ticks,
                    len(game),len(art),len(nodes),len(forms),len(channels)-len(tracks),
                    table("curve_t","stats",game),table("curve_t","shape",art),
                    table("part_t","nodes",nodes),table("binding_t","bindings",bindings),
                    table("form_t","forms",resolved), len(stages),
                    array(channels.index(c) for c in stages),
                    json.dumps("assets/"+library+".glb") if library else "NULL"])
    return code,record

def check_library(path, recipe):
    """Catch broken authoring links before starting a renderer."""
    with path.open("rb") as source:
        header = source.read(20)
        check(len(header)==20, f"{path} has a truncated header")
        magic, version, size, length, kind = struct.unpack("<4sIII4s", header)
        check(magic==b"glTF" and version==2 and size==path.stat().st_size and
              length <= size-20 and kind==b"JSON" and size <= 32 << 20, f"invalid GLB {path}")
        data = json.loads(source.read(length))
    nodes = data["nodes"]
    objects = {}
    for n in nodes:
        if "mesh" not in n:
            continue
        key = n.get("name")
        check(key and len(key.encode()) < 64 and key not in objects, f"invalid or duplicate mesh name {key}")
        m = data["meshes"][n["mesh"]]
        keys = m.get("extras", {}).get("targetNames", [])
        check(len(keys) <= 4 and len(keys)==len(set(keys)), f"{key} has invalid shape key names")
        check("skin" not in n and 1 <= len(m["primitives"]) <= 16, f"{key} needs an unskinned mesh with 1-16 primitives")
        for p in m["primitives"]:
            check(p.get("mode",4)==4 and len(p.get("targets",[]))==len(keys), f"{key} needs triangles and named shape keys")
            for target in p.get("targets",[]):
                check("POSITION" in target and all("sparse" not in data["accessors"][i] for i in target.values()),
                      f"{key} needs dense position deltas, disable sparse shape keys")
        children = [nodes[i] for i in n.get("children",[])]
        objects[key] = keys, {c.get("name") for c in children if not set(c) & {"mesh","camera","light"}}
    for image in data.get("images",[]):
        check(image.get("mimeType")=="image/png" and "bufferView" in image, f"{path} needs embedded PNGs")
    def mesh(part):
        return recipe.get("meshes",{}).get(part,recipe["parts"][part].get("mesh",part))
    for part, spec in recipe["parts"].items():
        if "size" not in spec:
            continue
        obj = mesh(part)
        check(obj in objects, f"{part} needs mesh {obj} in {path}")
        for shape in spec.get("keys",{}):
            check(shape in objects[obj][0], f"{obj} needs shape key {shape} in {path}")
        if "mount" in spec:
            parent = mesh(spec["parent"])
            check(parent in objects and spec["mount"] in objects[parent][1],
                  f"{parent} needs child Empty {spec['mount']} in {path}")


def build(folder, assets=None, entities=None):
    raw, cache, ids = {}, {}, set()
    for path in sorted(folder.glob("*.json")):
        try:
            recipe = json.loads(path.read_text(), object_pairs_hook=unique_pairs)
            fields(recipe,"id extends morph_ticks inputs stats shape forms motions palette parts stages library finishes meshes")
            k = name(recipe["id"])
            check(k not in raw,f"duplicate recipe {k}")
            raw[k] = recipe
        except (ValueError, KeyError, TypeError) as error:
            raise ValueError(f"{path}: {error}") from error
    check(raw, "no recipes found")
    def expand(key, path):
        check(key in raw, f"missing recipe {key}")
        check(key not in path, f"inheritance cycle at {key}")
        if key in cache:
            return cache[key]
        source = raw[key]
        dst = {}
        if "extends" in source:
            dst = deepcopy(expand(name(source["extends"]),path+[key]))
            check("inputs" not in source,"variants retain parent inputs")
        for field,val in source.items():
            if field in ("parts","palette","stats","shape","motions","finishes","meshes"):
                names(val)
                dst.setdefault(field,{}).update(val)
            else:
                dst[field] = val
        cache[key] = dst
        return dst
    code, catalog = ["// Generated from recipes. Edit the JSON sources."], []
    for key in sorted(raw):
        try:
            rid = zlib.crc32(key.encode())
            check(rid != 0 and rid not in ids,f"ID collision on {key}")
            ids.add(rid)
            recipe = expand(key, [])
            declarations, spec = compile_recipe(key,recipe,rid)
            if assets is not None and "library" in recipe:
                check_library(assets / (recipe["library"]+".glb"), recipe)
        except (KeyError, IndexError, TypeError, ValueError, AttributeError, OverflowError, OSError) as error:
            raise ValueError(f"{key}: {error}") from error
        code.extend(declarations)
        catalog.append(spec)
        if entities is not None:
            props = "".join(f' PROP({axis}, number, "0")' for axis in recipe["inputs"])
            entities.append(f'ENTITY(Weapons, "{key.title()}") PROP(weapon, id, "{key}"){props}')
    code.append("static const recipe_t catalog[] = {\n  " + ",\n  ".join(catalog) + "\n};")
    return "\n".join(code)+"\n"

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--assets", type=Path)
    parser.add_argument("--entities", type=Path)
    args = parser.parse_args()
    try:
        entities = []
        result = build(args.folder, args.assets, entities)
        for path, contents in [(args.output, result), (args.entities, "\n".join(entities) + "\n")]:
            if path and (not path.exists() or path.read_text() != contents):
                tmp = path.with_suffix(".tmp")
                tmp.write_text(contents)
                tmp.replace(path)
    except (OSError, ValueError) as e:
        parser.error(str(e))
