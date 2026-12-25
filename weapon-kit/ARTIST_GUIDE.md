# Making weapons for Fieldwork

Start with [shotgun.blend](art/shotgun.blend), [the base recipe](recipes/shotgun.json) and [Patrol](recipes/patrol.json). The Blender file is a tray of parts. The recipe assembles them in the preview. All commands below run inside `weapon-kit`.

[Watch the in-engine progression](examples/shotgun.mp4)

![Base semi-auto, in Fieldwork](examples/semi.png)

![Patrol using the same form and different meshes](examples/patrol.png)

## Editing Meridian

Open [lever.blend](art/lever.blend) and [lever.json](recipes/lever.json). The tray holds the parts in their local orientations. Turn the `wrist` key up on the handle to inspect the grip as it folds. The receiver uses `reinforced`, the stock uses `comb` and the scope uses `objective`. Keep the `scope_mount` Empty parented to `body`. The `lever` object pivots at its front pin and the separate `loop` inherits that rotation.

Save edits in Blender, then run `zig build export -- run-comic -- --lever`, `zig build test-weapon-kit` and `zig build run-comic -- --lever`. Press **N** to advance, **Space** to cycle the current action and **V** to inspect the held view. [Compare the four forms](examples/meridian.jpg) or [watch their transitions](examples/meridian.mp4).

To make a separate variant, run `python3 art/new.py variant sundown --base lever` and edit the generated recipe. Preview it with `zig build preview -- sundown`. The comic demo has dedicated slots for the original Meridian and shotgun. The source generator `art/create_lever.py` rebuilds both the original Blender file and GLB from scratch and overwrites manual edits.

## Choose the smallest change

| Goal | What to make |
| --- | --- |
| A different finish or stat curve | One small variant JSON |
| A different grip, head or housing | A replacement object with the same pivot and compatible keys, plus a `meshes` override |
| A new silhouette reached by upgrading | A form in the existing family, with any new parts and stages |
| A new class with different stats or branches | A separate recipe and Blender library |
| A new gameplay effect | Art and a game-side handler for the effect |

### Make an inherited variant

```sh
python3 art/new.py variant night_patrol --base shotgun
```

Open `recipes/night_patrol.json` and replace its contents with the following example.

```json
{
  "id": "night_patrol",
  "extends": "shotgun",
  "meshes": {
    "stock": "field_stock",
    "handle": "field_grip"
  },
  "finishes": {
    "metal": [0.52, 0.63, 0.85],
    "wood": [0.40, 0.61, 0.52]
  },
  "stats": {
    "shells": ["capacity", [2, 3, 4, 5, 6, 7]]
  }
}
```

```sh
zig build test-weapon-kit
zig build preview -- night_patrol
```

The replacement objects already exist in the shotgun library. No Blender export is needed for this change. Press **S** for quarter speed, **M** to maximize, **0** to reverse, **V** to see the held view and **B** to check the same pose as boxes. The left and right arrows orbit the model. **Space** plays its action.

The parent owns the attachment tree, timing, motions and upgrade thresholds. `meshes` changes the object used by a named part. `finishes` multiplies the base color of all materials on parts with the matching recipe role. The word `wood` is a role in this recipe, so it can also tint a replacement polymer grip. An omitted finish leaves Blender's colors intact. For selective changes to individual material slots, duplicate the object and change its materials in Blender.

### Start an independent family

```sh
python3 art/new.py family kestrel --base shotgun
```

This creates `art/kestrel.blend`, `assets/kestrel.glb` and `recipes/kestrel.json`. It leaves the originals in place and refuses to overwrite an existing family. The new family starts with the shotgun's behavior. Edit the copied files to make it your own.

1. Open the new Blender file. Select `body` in the Outliner and inspect **Object Data Properties → Shape Keys**. Move `stacked` and `armored` individually and together. Reset both to zero. Check `stock` and `field_stock` for the `cheek` key.
2. Make a replacement by duplicating an object with **Shift+D** and giving it a unique lowercase object name. Preserve the pivot and retain any keys or sockets that its recipe uses. Edit the geometry in Edit Mode. Moving a mesh object around in Object Mode only rearranges the tray.
3. In `recipes/kestrel.json` change the part's `mesh` field or add a `meshes` override. Use the Blender **object name**, which may differ from the mesh data name. If you rename a mounted parent, check that the exported child Empty name is still correct.
4. Save the Blender file, then export and test.

```sh
zig build export -- kestrel
zig build test-weapon-kit
zig build preview -- kestrel
```

The export reads the saved file from disk, writes `assets/kestrel.glb` and checks bindings across the catalog. The preview loads libraries at launch. Restart after re-export. For a completely different family, replace the inputs, stats, forms and parts in the copied JSON. Remove references to unused objects and motions. Keep a final unconditional form.

## Build a clean part

- **Coordinates.** Work in meters. Local Blender X points right, Y forward and Z up. The object origin is the pivot. Set rotation to zero and scale to one in the intended rest orientation before adding shape keys. Author a long part from its pivot toward local +Y. The recipe uses `[right, up, forward]` and `[width, height, length]`. A Blender location of `(0, .055, .071)` corresponds to recipe `[0, .071, .055]`.
- **Rest mesh.** A part's JSON `size` is its neutral reference size. The renderer scales by sampled size divided by reference size. Match the artist's mesh to the rest reference, particularly the length when a child uses `end: true`. Keep all real dimensions positive. Use `show` for parts that disappear.
- **Stretch.** Put the adjustable straight span in one object and end caps or collars in separate objects. In the example, `upper` grows and `crown` follows its end at a constant length. This preserves the sight detail. Split any detail that should stay circular during a long stretch into a separate node.
- **Attachments.** An ordinary child follows the parent base or tip. For a visual accessory on a specific surface, parent a named Empty directly to the supporting object, clear its parent inverse and set the desired local transform. The example uses `body → optic_mount`. The leaf `optic` specifies `"mount":"optic_mount"`. Its `at` is the box proxy placement. The mesh uses the Empty's full transform instead. Keep that socket on a rigid area. Shape keys move vertices independently of Empties.
- **Shape keys.** Use Basis plus up to four relative keys per mesh, with distinct names. Each key moves existing vertices. Keep vertex order and topology fixed. Model the two extreme poses, then inspect 25%, 50% and 75% and any mixed-key poses. Supply `"keys":{"armored":"auto"}` to map the Blender key on the left to a recipe channel on the right. The channel must stay between zero and one.
- **Topology changes.** If a part appears or disappears, make it a separate mesh. Use `show` and an attachment near a seam. Place a sleeve or overlapping panel over a joint if it would otherwise expose a gap. Use `repeat` for ribs and indicators. Repeated copies reuse the same GLB object.
- **Materials.** Use opaque Principled BSDF, a first UV set and packed PNGs. Blender's metallic and roughness factors, base color, normal, occlusion and emissive maps are supported by the PBR path. Bake procedural materials and geometry modifiers first. The example's grain texture is already packed.

## Design a progression

Think in terms of the changes a player should recognize at a glance. The shotgun has two continuous inputs and three ordered structural changes.

| Driver | Geometry | How it is authored |
| --- | --- | --- |
| `length` | Upper and lower tubes | Continuous length changes with independent end pieces |
| `marks` | Inlaid indicator count | Reads the exact shell stat, capped by the repeat count |
| `stack` | Barrel pair and receiver face | Two part offsets rotate and the receiver's `stacked` key changes the front profile |
| `tube` | End cap, stock, clasp and bolt | Parts grow from their existing attachment points |
| `auto` | Shroud, optic, grip, stock and body | Some pieces retract, others deploy and two shape keys change the contour |
| `stroke` | Pump movement | A five-sample action track layered over the upgrade pose |

The form resolver chooses the first eligible rule. A single upgrade can cross several thresholds. `stages` orders the shape changes while the game starts using the destination stats immediately. To add another intermediate, create a new form channel, use it in geometry or a key, set it on the relevant forms and insert its name into `stages`. Give the intermediate its own form rule only if players should be able to stop on it.

## Export and review

The supplied [export script](art/export.py) uses Blender 4.0's glTF exporter with binary GLB, Y Up, materials, UVs, normals, shape keys and shape normals. It disables animations, skinning, sparse deltas and modifier application. All mesh nodes are exported, including hidden objects. Keep construction geometry outside the export file. `art/create_shotgun.py` is a one-time generator for the original source art. Running it again replaces that source, so use `zig build export` for everyday work.

On this Linux installation the Blender glTF add-on needed NumPy. The local copy is in `build/blender-py`. On another machine with the same missing dependency and Blender using Python 3.12, run `python3.12 -m pip install --only-binary=:all: --target build/blender-py numpy==1.26.4`. Standard Blender distributions that include NumPy need no extra step.

The validator checks names, mesh overrides, mounts, shape channels, embedded image types and dense shape deltas. If an override fails, inspect the parent recipe's inherited keys first. With a preview open, check the smallest and largest ranks, one axis at a time, then combinations around each threshold. Inspect the model from both sides, trigger an action during a morph, and interrupt the transition by changing ranks again.

[Recipe reference and code integration](README.md) · [Fieldwork mesh API](../../Fieldwork/docs/mesh-parts.md)
