import json
from pathlib import Path
import tempfile
import unittest
from compile_catalog import build, check_library

class Recipes(unittest.TestCase):
    def reject(self, change, reason):
        with tempfile.TemporaryDirectory() as d:
            data = json.loads(Path("recipes/shotgun.json").read_text())
            change(data)
            Path(d,"broken.json").write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError,reason):
                build(Path(d))

    def test_unknown_parent(self):
        self.reject(lambda d:d["parts"]["stock"].update(parent="missing"),"unknown parent")
    def test_loop(self):
        self.reject(lambda d:d["parts"]["grip"].update(parent="muzzle"),"socket cycle")
    def test_bad_channel(self):
        self.reject(lambda d:d["parts"]["body"]["by"].update(kik={}),"unknown channel")
    def test_default(self):
        self.reject(lambda d:d["forms"].pop(),"default")
    def test_unknown_stage(self):
        self.reject(lambda d:d["stages"].append("bogus"),"form channel")
    def test_duplicate_stage(self):
        self.reject(lambda d:d["stages"].append("auto"),"unique form channels")
    def test_shadowed(self):
        self.reject(lambda d:d["forms"].insert(0,{"id":"always","action":"fire"}),"unreachable")
    def test_repeat(self):
        self.reject(lambda d:d["parts"]["indicator"]["repeat"].update(count=3),"repeat overflow")
    def test_curve(self):
        self.reject(lambda d:d["stats"].update(use_ticks=0),"use_ticks")
    def test_inherit(self):
        self.reject(lambda d:d.update(extends="shotgun"),"inheritance cycle")
    def test_negative(self):
        self.reject(lambda d:d["parts"]["upper"].update(size=[1,-1,1]),"non-positive")
    def test_invalid_factors(self):
        for extra in ({"unknown": [0]*6}, {"capacity": [0]*6, "fire_rate":[1.1]*6},
                      {"capacity":[1]*6, "fire_rate":[1]*5}, {"capacity":[0]*6}):
            self.reject(lambda d:d["shape"].update(blend={"product":extra}),
                        "declared inputs|expects factors|expected 6 numbers")

    def test_editor_inputs(self):
        entities = []
        build(Path("recipes"), entities=entities)
        self.assertEqual(len(entities), len(list(Path("recipes").glob("*.json"))))
        # A variant inherits its parent's input axes. Derived stats stay private.
        for key in ("shotgun", "patrol"):
            self.assertIn(f'ENTITY(Weapons, "{key.title()}") PROP(weapon, id, "{key}")'
                          ' PROP(capacity, number, "0") PROP(fire_rate, number, "0")', entities)

    def test_art(self):
        self.assertEqual(build(Path("recipes"), Path("assets")), build(Path("recipes")))

    def test_missing_mesh_key_or_empty(self):
        for part, change, message in [
            ("handle", {"mesh":"lost_grip"}, "needs mesh lost_grip"),
            ("optic", {"mount":"lost_mount"}, "needs child Empty lost_mount"),
            ("stock", {"keys":{"lost_key":"auto"}}, "needs shape key lost_key")
        ]:
            recipe = json.loads(Path("recipes/shotgun.json").read_text())
            recipe["parts"][part].update(change)
            with self.assertRaisesRegex(ValueError,message):
                check_library(Path("assets/shotgun.glb"),recipe)

    def test_bad_variant(self):
        self.reject(lambda d:d.update(meshes={"missing":"field_grip"}), "unknown drawable")

    def test_bad_key(self):
        self.reject(lambda d:d["parts"]["body"].update(keys={"stacked":"marks"}), "needs a channel")

    def test_deterministic(self):
        self.assertEqual(build(Path("recipes")),build(Path("recipes")))

if __name__=="__main__":
    unittest.main()
