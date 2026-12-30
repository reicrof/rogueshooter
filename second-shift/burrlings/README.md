# Burrlings

Four small, single-eyed ambush creatures from the Second Shift canteen. They stand about 22–26 cm high when alert, counting the crown. Each has six legs and a curved eye with a movable pupil and two lids.

![The four Burrling variants](lineup.png)

## Death and breakup

[Watch all four deaths and explosions](deaths.mp4). Each five-second shot begins with the regular death. The burst follows with the first 0.31 seconds of breakup shown at half speed. The live viewer plays at normal speed by default. The MP4s are supplied separately from the asset ZIP.

![Burst colours in Fieldwork](bursts.png)

| Variant | Blood, streaks and ground marks |
| --- | --- |
| Briar | Amber, matching the four small lights on its forked antennae |
| Ripsaw | Red-orange |
| Hoarfrost | Cyan |
| Nightbloom | Hot pink |

**Death** runs for 1.5 seconds. Play once and hold the final frame. The seed recoils, bounces, curls its legs, and shuts its eye. The viewer dims the luminous pigment. Wither and Sprout remain available as a reversible pair.

**Burst** runs for four frame intervals at 30 fps. At frame 4, hide the animated actor and release the nine pieces. The eye, two crown branches, two jaws, two forelegs and two halves of the husk inherit their poses from that frame. Each burst adds 144 droplets, 22 tapered jets and 16 short sparks. The larger drops spread into stains on contact. Everything clears within two seconds of release.

* For a ready-to-play animation, use `assets/explosions/<name>.glb`. The Explosion clip starts at the handoff with the creature facing +Z at the origin. Import at 30 fps to see frames 0–60. This file contains animated rigid nodes and instances of the effects meshes.
* For runtime use in Fieldwork, load `assets/gibs/<name>.glb` as a part library. The nine pieces have local pivots. The other four mesh names are Blood, Spark, Spurt and Stain. Their source nodes are scaled down in the library so the unit meshes stay out of the way.
* The husk splits along the rig's X = 0 plane. Keep the two halves aligned at the handoff. `seal_husk` in `fracture.py` triangulates the cut through all layers together. Capping each shell layer separately creates overlapping faces that flicker when a piece turns. The interior now has a recessed eye socket and low ridges. The original perimeter stays on the seam. `gib_shapes.py` checks the entire cut for overlap in projection.
* `tissue.py` bakes a 384 × 768 texture with a palette strip, a wrap around the back of the eye and a cross-section through the shell. Edit `DYES` to change the colour of a breed or `relief` to change the socket depth. The wet highlights come from `debris.frag` in Fieldwork. Run `zig build burrlings-tissue` here to rebuild the fragments and portable explosions from the Blender rig. After rebuilding the game, run `./check --tissue` in the build directory to capture each breed under the game shader.
* In the playable Rogue Shooter build, breakup begins on the lethal hit. `../station.c` calls `gibs_spawn_at` with imported rest pivots and hands the result to `fragments_release`. The Fieldwork scene in `../fragments.c` handles the nine solids, including gravity, friction and rebounds. The spray sweeps against the same scenery, so it can splatter on walls or fall off a table. Run `zig build test-physics` from the Rogue Shooter repository root for a headless test.
* For the standalone viewer and portable animation bake, use `gibs_spawn` once per release with a zero-based variant index in the table order, foot position, yaw, floor Y, extra velocity in metres per second and seed. Call `gibs_step` twice per 60 Hz game tick. Iterate the slots and draw visible poses returned by `gibs_pose` using the current mesh index. Group by mesh after simulation because droplets switch to stain geometry. See `study.c` for loading, timing, light and batch submission. This preview uses a flat floor and does not collide with walls, other pieces or actors. It has no damage or AI logic.
* Paint values are in `fracture.py` under COLORS. The viewer uses `debris.frag` and `pigment.glsl`. Rebuild the assets after editing the palettes. The asset ZIP includes the model sources and viewer module. The native viewer also needs the rest of the Rogue Shooter workspace and Fieldwork SDK.

## Watch the warning

| Variant | Reel | Signature clip | What the player sees |
| --- | --- | --- | --- |
| Briar | 0–7 s | Skewer | Forked thorns lean back, then the whole crown drives forward. |
| Ripsaw | 7–14 s | Shear | Ivory hooks open wide and snap shut twice. |
| Hoarfrost | 14–21 s | Focus | The cyan pupil narrows to a hairline, holds, then recoils. |
| Nightbloom | 21–28 s | Bloom | A tight bud opens into a ring of flared crimson blades. |

The [movie](burrlings.mp4) uses in-engine captures. Labels and synthesized sound effects were added in the edit. This is an animation viewer. Damage, targeting, AI, and encounter placement remain outside the study.

## Inspect in Fieldwork

From the Rogue Shooter workspace, run `zig build run-burrlings`. This builds the shared Rogue Shooter sources and the sibling Fieldwork dependency, with separate viewer shaders. Use the supplied GLBs for playback without Blender.

| Keys | What they do |
| --- | --- |
| Left / Right | Select another variant |
| Up / Down | Select one of sixteen clips |
| K / G | Trigger or replay Death / Burst on the current variant |
| F | Play the selected creature’s signature |
| A / D | Rotate the camera |
| Space / N | Pause or resume / pause and advance one frame |
| S | Toggle quarter speed |
| Enter / H / Esc | Return to the automatic reel / hide controls / close |

## Use the assets

Each GLB contains one skinned mesh, one embedded palette texture, a shared 38-joint hierarchy and sixteen baked actions. The last four palette swatches emit light in the viewer through `skin.frag`. Other GLB viewers can show the pigments without the station’s bloom or shading.

* **Watch, Scuttle and Sprint** loop. The eye scans independently, the lids blink and the legs move in alternating groups of three. Advance the actor along local +Z by 0.12213 m per Scuttle or 0.20148 m per Sprint cycle to keep the feet planted.
* **Glare, Snap, Pounce and Dodge** provide the warning and attack motions. Pounce includes vertical travel. The viewer moves the actor forward 0.611 m from 35% to 77% of the clip. Dodge includes its sideways movement and return.
* **Hit, Wither and Sprout** handle a flinch, collapse and recovery. Hold Wither at its last frame until recovery. Sprout starts in the same pose.
* **Skewer, Shear, Focus and Bloom** work on all four meshes. The viewer assigns each a preferred variant.

Open `burrlings.blend` in Blender 4.0. Select a rig in the Outliner and choose an action in the Dope Sheet’s Action Editor. The four armature objects share the action library. Enable viewport overlays to see the bones. The source frame rate is 30 fps. Select frames 0 through the clip’s last key to inspect an action.

## Rebuild from the workspace

* `zig build burrlings-export` exports the saved Blender scene without changing it and regenerates the breakup meshes from frame 4 of Burst. Keep the mesh names, joint hierarchy and clip names, and use the same action library across all variants. The exporter recenters each rig for the GLB.
* `zig build burrlings-effects` captures the death and burst reel from the viewer and creates the four-colour preview.
* `zig build burrlings-bake` tests the C simulation and writes the four portable explosion GLBs.
* `zig build burrlings-verify` runs the bake and checks skin weights, action samples, loop seams and the collapse-to-recovery handoff. When the gib meshes change, `gib_shapes.py` also checks that both cut surfaces exist and contain no inverted or overlapping triangles. The verifier extracts six contact paths from the GLBs for the soft foot shadows.
* `zig build burrlings-art` regenerates **both the Blender file and GLBs**, replacing manual edits. Save edits separately. The generator uses `anatomy.py`, `movement.py` and the workspace’s mesh helpers.
* `zig build burrlings-movie` uses a graphics window, FFmpeg and the Ubuntu fonts to rebuild the reel and contact sheet.

## Compound colliders

The four shipped gib GLBs include eight capsule helpers each. At frame 4 of Burst, `fracture.py` follows the hip, knee and toe for each foreleg. It fits the crown stem and fork to each variant’s posed tips. Each pair tumbles as one rigid piece. This leaves nine bodies in all, with thirteen collision shapes. The helpers live in the exported GLBs. The game reads them during asset loading.

An authored collection replaces the generated pair for that part. Run `zig build compound` from the Rogue Shooter repository root. The generated `zig-out/bin/second-shift/compound/compound.blend` is a copy. Edit the capsule and hull in `Colliders.Briar.ForeL` or the two boxes in `Colliders.Briar.ForeR`. Each collection defines one body. The local origin is the centre of the foreleg at Burst frame 4. Rotation, scale and position use Blender axes in metres. Keep helpers unparented and apply modifiers. Add more collections as `Colliders.Breed.Part`. Give each helper a unique suffix.

- `COL_BOX_name` uses local bounds.
- `COL_SPHERE_name` requires equal diameters and uniform scale.
- `COL_CAPSULE_name` runs along local Blender Z (exported glTF Y). Match the X and Y diameters. Total height includes the caps.
- `COL_CONVEX_name` cooks a convex hull. Keep the helper within 256 exported positions and 24 hull vertices. Use multiple children for a concave shape.

The exporter copies these meshes under the temporary recentered part. Only the copies are deleted. Delete the collection to restore its default fit. The study and portable bake skip helpers and retain the shell cut-face validation.

To try an edit without overwriting the source GLBs, save the companion and run the following from `second-shift/`. Running the compound target again recreates the example, so save your own copy separately.

```sh
blender -b zig-out/bin/second-shift/compound/compound.blend --python-exit-code 1 -P "$PWD/burrlings/export.py" -- "$PWD/zig-out/bin/second-shift/compound/assets/burrlings"
(cd zig-out/bin/second-shift/compound && ./check --collider-sheet)
python3 art/collider_reel.py zig-out/bin/second-shift/compound zig-out/bin/second-shift/compound --sheets-only
```
