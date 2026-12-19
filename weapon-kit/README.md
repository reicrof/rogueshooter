# Morphing weapons for Fieldwork

**[Weapon Forge](forge/README.md)** combines the firearms on one interactive spider chart. Run `make forge` here, drag a stat, and use **Set A**, **Set B** and **Play** to explore a merge. [See the live chart](examples/forge/chart.png) · [Watch the transition](examples/forge/merge.mp4)

**[Astral](comic/README.md#astral)** silhouettes the models against a violet sky with drifting rocks, a distant observatory and warm lights. Run `make astral` here, or press **X** in Weapon Forge, Outpost or Meridian. [Watch the 12-second capture](examples/astral/astral.mp4).

**[Storybook](comic/README.md#storybook)** adds watercolor washes, pencil outlines and stars on ivory paper. Run `make storybook` here, or press **9** in Weapon Forge, Outpost or Meridian. [Watch the 12-second capture](examples/storybook/storybook.mp4).

A weapon in the inventory is **a recipe ID, a few upgrade ranks and the state of any transition in progress**. A recipe describes a family of shapes, the rules for choosing a form, and the game stats and action it produces. The game owns the results of using an item.

[Artist guide](ARTIST_GUIDE.md) · [Editable Blender library](art/shotgun.blend) · [In-engine video](examples/shotgun.mp4)

**[Meridian](#meridian)** starts as a single-shot pistol and grows into a lever-action sniper rifle. Run `make lever` and press **N** to step through the four forms. [Watch the evolution](examples/meridian.mp4) · [Compare the profiles](examples/meridian.jpg)

**[Outpost 07](comic/README.md)** is a separate 3D rendering demo. Run `make comic` to orbit the signal keeper, inspect either weapon and try ten styles. Press Tab to switch between the rail crossing and the desert. [Watch the rail crossing](examples/crossing/crossing.mp4) or [see the original three looks](examples/outpost/outpost.mp4).

This C11 preview uses Fieldwork's public mesh API for Forge, Meridian, the shotgun and Patrol. Meridian has a dedicated Blender library. The shotgun and Patrol share another. All three libraries export named sockets, shape keys and embedded PBR materials. Sidearms, revolvers, melee and throwable examples still use box geometry. The preview demonstrates assembly, movement, timing and stats. Combat, reloading and resource consumption are game responsibilities.

![In-engine pump form](examples/pump.png)

## Try it

These commands run from this folder on Linux with Python 3, Make, a C compiler and a C++ linker. The default layout places `RogueShooter` and `Fieldwork` side by side. If needed, build the SDK first with `make -C ../../Fieldwork fieldwork`. The kit uses the debug SDK, its shaders and UI atlas, and SDL3 from pkg-config or the engine's local SDK. Override `ENGINE_DIR`, `SDK` or `SDL_LIBS` for another layout. Use a fresh `OUT` directory when switching SDK builds.

```sh
make test
make run RECIPE=shotgun
```

The preview opens on the sawed-off. **Press S, then M** for a quarter-speed jump directly to semi-auto. Press **0** halfway through to reverse it. Alternatively, start at zero, press **2** once to stack the barrels, **1** once to reach the pump, then raise both ranks to four. **Space** plays the current action motion.

| Key | Effect |
| --- | --- |
| Tab, Shift + Tab | Next or previous recipe, starting at rank zero |
| 1–4, Shift + 1–4 | Cycle a listed rank forward or backward |
| M, 0 | Maximize or reset all ranks |
| Left, Right | Rotate the profile |
| B | Compare the current mesh with its box proxy |
| V | Switch between world and first-person views |
| S | Toggle quarter speed |
| Space, Esc | Use the item or exit |

`make smoke` presents four frames per recipe and exits. It uses an unmanaged X11 window to keep automated tests from waiting for window placement. The interactive preview uses the normal desktop window manager. If SDL waits for placement, try `SDL_X11_FORCE_OVERRIDE_REDIRECT=1 make run`. That setting can affect keyboard focus.

For a terminal-only inspection, run `make list` for the input order, then use any row below. The inspector prints the resolved form, action, stats and selected socket positions sampled during a morph from rank zero.

| Recipe and sample command | Input order | What to look for |
| --- | --- | --- |
| [Forge](recipes/forge.json) · `build/inspect forge 5 2 3 2` | damage, fire rate, capacity, precision | A single frame combines features from several stat curves |
| [Meridian](recipes/lever.json) · `build/inspect lever 5 5 5 5` | capacity, fire rate, damage, precision | The grip folds back into the stock and the lever stays on the scoped forms |
| [Shotgun](recipes/shotgun.json) · `build/inspect shotgun 4 4` | capacity, fire rate | Two barrels become a pump profile, then semi-auto |
| [Patrol](recipes/patrol.json) · `build/inspect patrol 5 5` | capacity, fire rate | Inherited stages with a different finish, trim and shell curve |
| [Sidearm](recipes/sidearm.json) · `build/inspect sidearm 3 1 4 2` | damage, fire rate, precision, capacity | Long marksman profile instead of the high-rate branch |
| [Revolver](recipes/revolver.json) · `build/inspect revolver 5 4 4` | capacity, damage, precision | Cylinder grows independently of the carbine and rifle thresholds |
| [Melee](recipes/melee.json) · `build/inspect melee 2 1 4 3` | damage, speed, reach, stagger | A longer haft and a heavier head combine into a halberd |
| [Throwable](recipes/throwable.json) · `build/inspect throwable 2 3 4 3` | power, radius, split, gravity | Petals follow pulse count and the cap separates as pull rises |

## How to author one family

1. **Choose the fixed landmarks.** Pick a grip as the root. Give important parts durable names. Attach a muzzle to the end of its barrel, a blade tip to its blade or a release marker to a throwable's core. One attachment tree survives the entire progression.
2. **Draw the extremes and the hard transitions.** Start at rank zero, then try every axis alone and every pair that changes behavior. Give each rank a shape change. Reserve named forms for major silhouette or action changes.
3. **Connect each input to two outputs.** Gameplay curves supply values such as `shells` and `use_ticks`. Shape curves supply lengths, spacing or the number of repeated parts. Reference an exact stat when the model must track it. An indicator count can read `{"stat":"shells"}`. A damage curve can change balance independently of a width curve.
4. **Resolve the form.** Test rules in order. Every rank in a rule's `min` must meet its inclusive threshold. The first match supplies an action ID and sets visual channels. The last rule is unconditional. This gives designers a way to decide which branch wins when two upgrades qualify at once.
5. **Order only the changes that need it.** For a direct upgrade the sampler eases continuous dimensions throughout. An optional `stages` list sequences the structural changes. Motion tracks then add the current action on top of the sampled shape.
6. **Test the edges.** Run `make test` and rotate the item in the preview. Check mixed builds, downgrades, a second upgrade during a transition, the first-person silhouette and the clearance around the grip. Numeric checks cannot judge occlusion or artistic quality.

### Meridian

![Meridian rendered in Kiln at four sample ranks](examples/meridian.jpg)

Use `make lever` for the comic turntable or `make run RECIPE=lever` for the standard mesh inspector. In the comic view, **N** visits balanced sample builds with all four ranks set to 0, 2, 3 and 5. **C**, **F**, **D** and **P** adjust individual ranks. Hold Shift to reverse. The standard inspector uses **1** through **4** in that order.

| Form | Requirement | Changes |
| --- | --- | --- |
| Single shot | Capacity 0 | One round, exposed hammer and hinged barrel |
| Lever action | Capacity 1 or higher | Grip folds into a stock. A magazine tube and lever appear. The lever and sliding bolt cycle together |
| Marksman | Capacity 1 and precision 3 or higher | Raised cheek rest and a scope. Press Z in the comic view to examine the scene |
| Sniper | Capacity 1, damage 4 and precision 4 or higher | Wider scope, extended barrel, muzzle brake and stowed bipod. The lever still cycles |

All thresholds are inclusive minima except the single-shot row. The [recipe](recipes/lever.json) checks the sniper first. Capacity changes the magazine length and brass round markers. Fire rate adds barrel bands and shortens the action. Damage reinforces the frame and thickens the barrel. Precision extends the barrel and narrows spread. Once the scope is available, precision ranks 3–5 magnify the comic view by 2×, 3× and 4×.

The 32-tick transition uses four ordered channels. `repeat` folds the grip and extends the stock, `loop_out` clears the grip before extending the lever, `glass` seats the scope and `match` expands the front bell and deploys the final trim. The `muzzle` socket tracks the tip even while the brake is hidden. The demo plays actions and displays stats. The host game owns ammo, hits and damage application.

### The shotgun transition

The example uses two ranks, each from 0 through 5. The table shows representative builds. The rules apply in the order written in the [recipe](recipes/shotgun.json).

| Capacity | Fire rate | Form | Game action | Visual change |
| --- | --- | --- | --- | --- |
| 0 | 0 | `sawed_off` | `break_open` | Side-by-side barrels share a central body |
| 0 | 1–5 | `over_under` | `break_open` | The pair rotates around the centerline |
| 1–3 | 0–5 | `pump` | `pump` | The lower part shortens and acquires a cap. A stock extends and the grip can slide |
| 4–5 | 0–3 | `pump` | `pump` | Extra capacity lengthens the profile while keeping the sliding grip |
| 4–5 | 4–5 | `semi` | `self_load` | A shroud and optic grow in as the sliding grip recedes |

`"stages": ["stack", "tube", "auto"]` tells the sampler how to make the jump from the first row to the last. At one third of the transition the barrels are stacked. At two thirds the pump silhouette is present. At the end the semi-auto form is complete. The model reaches those recognizable poses without storing a separate mesh for every rank combination.

A change takes 22 ticks, about 0.37 seconds at Fieldwork's 60 Hz. Only channels with remaining travel consume stage time. Retractions run in reverse order, followed by extensions in forward order. A change between two pump builds spends the whole duration on continuous adjustments. Each channel uses smoothstep easing. A new upgrade captures the current shape, so the position stays continuous even when the direction changes. The easing restarts and can change velocity.

**The new stats and form apply at the upgrade tick.** A direct jump never fires a temporary pump action. An action already started keeps its original event snapshot, track and duration. The next use sees the new form after the existing cooldown expires. This is a design choice in [weapon.c](weapon.c) that keeps gameplay independent of frame rate.

## Add a variant

Create `recipes/cinder.json` with this complete example, then run `make test` and `build/inspect cinder 5 5`. Restart the preview after rebuilding.

```json
{
  "id": "cinder",
  "extends": "shotgun",
  "palette": { "wood": [0.18, 0.06, 0.035] },
  "finishes": { "wood": [0.72, 0.6, 0.48] },
  "stats": { "shells": ["capacity", [2, 3, 4, 5, 6, 7]] },
  "parts": {
    "band": {
      "mesh": "stripe",
      "parent": "upper",
      "end": true,
      "at": [0, 0, -0.04],
      "size": [0.073, 0.073, 0.022],
      "material": "brass"
    }
  }
}
```

The band follows the moving muzzle. The inherited indicator count follows the new shell curve. All form rules, thresholds, actions, playback and attachment math are reused. [Patrol](recipes/patrol.json) is an included example with another set of overrides.

- `extends` copies an existing recipe. For `stats`, `shape`, `palette`, `parts`, `motions`, `finishes` and `meshes`, each key replaces the **entire named entry** or adds a new one. If replacing a part, provide its full definition.
- `forms` and `stages` each replace their complete list. Inputs retain their order. Define a new family if the upgrade axes change.
- A variant can use existing actions with no C changes. A genuinely new effect needs a game handler for the new action ID and its expected stats. The kit does not evaluate arbitrary scripts.
- The compiler scans `recipes/*.json` at build time. Keep IDs stable and unique. The catalog uses collision-checked CRC32 recipe IDs. Runtime recipe switching by `wk_equip` resets the pose. Smooth transitions operate **within one recipe**. Put shapes that should morph into one another in the same family as forms.

## Recipe reference

| Field | Contract |
| --- | --- |
| `id`, `inputs` | Lowercase identifiers, digits and underscores, beginning with a letter, up to 48 characters. One to four ordered input names. Each integer rank is 0–5. |
| `stats` | Up to eight named numbers or `["axis", [v0,v1,v2,v3,v4,v5]]` curves. `use_ticks` is required and is an integer from 1 through 65535. |
| `shape` | Same curve syntax or `{"stat":"name"}`. The six entries are the target values at each rank. [Product curves](forge/README.md#how-it-works) combine multiple inputs. |
| `forms` | Up to 255 ordered rules with unique `id`, `action`, optional `min` and optional `set`. Omitted channels default to zero. |
| `morph_ticks`, `stages` | Default duration 18 ticks. An optional list orders distinct form channels whose values lie in [0,1]. |
| `motions` | Action ID → track names → five evenly spaced samples from start through finish. First and last samples are zero. Tracks interpolate linearly. Shape, form and motion channels share 24 unique names. |
| `library` | Optional library ID. The name `shotgun` resolves to `assets/shotgun.glb`. |
| `meshes` | Per-part object name overrides. Default lookup uses the part's own `mesh`, then its part ID before repeat expansion. |
| `finishes` | Nonnegative RGB multipliers keyed by recipe material role. Absent entries preserve the Blender finish. |
| `palette` | Named RGB tints used by the box renderer. |
| `parts` | Up to 48 nodes after expanding repetitions. Parent order in the JSON is irrelevant. |

A part's `at` vector is relative to the `parent` base, or its tip with `end: true`. Coordinates are right, up, forward. Drawables use `size` for width, height and length and require a `material` from the palette. Length extends forward from the base. A node without a size is a socket. The `pitch` angle is inherited. `turn` rotates the offset about the forward axis. It does not roll the box. Author angles in degrees. The C pose reports radians.

`by` maps channel names to additive changes in `at`, `size`, `pitch`, `turn` or `show`. The sampler multiplies each change by that channel's value and adds it to the base. Use `show` to grow or shrink a part and its children at their anchor. Visibility is clamped to [0,1] and scales geometry, with no need for transparency. Keep the underlying sizes positive.

`repeat` reserves `count` leaf copies with a `channel` giving the active count. A fractional count partially grows the last copy. Supply `step` for a row, `turn` for a constant angular step, or `ring: true` for an evenly spaced circle that adjusts to the current count. Copies have names like `chamber_0`. Parent other nodes to the supporting part.

[compile_catalog.py](compile_catalog.py) checks inheritance and attachment cycles, unknown names and fields, bad dimensions, repeat overflow, malformed tracks, thresholds, reachability and the fallback rule. It emits immutable C tables into `build/catalog.inc`. There is no JSON parsing during gameplay.

## Connect it to a Fieldwork game

See [weapon.h](weapon.h) for the API and [preview.c](preview.c) for working callbacks. Compile `weapon.c` once with the generated catalog on the include path. Keep the preview's `main` out of the game build.

```c
// Once when the inventory item is created.
wk_state_t item;
bool ready = wk_equip(&item, "shotgun", (wk_levels_t){{0, 0}});

// In fixed_update, after checking pause and validating the upgrade.
if (ready && upgrade_requested)
    wk_retarget(&item, (wk_levels_t){{4, 4}}, tick);

// Check ammo or charges in the game before starting an action.
wk_result_t event;
if (ready && use_requested && has_resources && wk_begin(&item, tick, &event)) {
    // Dispatch wk_action(&event) here and spend the resource once.
    // Keep a copy of event for a delayed hit or a projectile.
}

// In overlay, borrowing the view and output supplied by Fieldwork.
wk_pose_t pose;
if (ready && wk_sample(&item, tick, fw_game_alpha(game), &pose))
    wk_overlay(&pose, view, fw_vec3(.18f, -.16f, .52f), .54f, game->frame, out);
```

- **Simulation.** Embed `wk_state_t` in the existing inventory record in the level world. Use one unpaused tick counter for upgrades, actions and rendering. Use `wk_resolve` for current stats and `wk_begin` for a value snapshot including cooldown. A caller can use `wk_stat(&event, "shells", &value)`. Decide in game code how capacity changes affect current ammo. The preview stores transient state in `game->state` and has no checkpoint support.
- **Game hooks.** In this Fieldwork checkout, [Relay's encounter code](../../Fieldwork/src/relay/encounter.c) owns shot timing and hit effects. Make one system responsible for cooldown when adapting `relay_shoot`. [Relay's view](../../Fieldwork/src/relay/view.c) and [the rooms game](../../Fieldwork/src/rooms.c) call `relay_carbine`. These are integration points for `wk_overlay`. Those sources have no new weapon integration.
- **Box rendering.** In `build_scene` use `ctx->alpha` and write `wk_world_batch` into one slot of the game's existing rigid batches. Allocate all batch slots together with `fw_scene_rigid_batches`. In `overlay` use the same sampled pose with the camera transform. These paths borrow frame memory. Repeated scene builds do not advance any timers. Both adapters are draw-only.
- **Sockets.** `wk_socket(&pose, "muzzle")` returns a node in grip space. Its `base` and `tip` can drive cosmetic effects. Check its `visibility` and transform into the destination space. Use the simulation snapshot and authoritative aim, reach or throw origin for gameplay. Rendering may be interpolated or skipped.
- **Direct manipulation.** `wk_drive(&item, ranks)` accepts four floats in recipe input order, with zero for unused axes. It applies the interpolated channels immediately. The caller animates the vector. `wk_retarget` can resume ordinary integer upgrades from that pose. The new `fraction` field changes the binary layout of `wk_state_t`. Rebuild consumers and version any serialized state.
- **Save and replay.** `wk_state_t` and `wk_result_t` contain no pointers. Store them in the game's world allocation and keep UI, callbacks, catalog pointers and GPU resources out of the checkpoint. Restore the corresponding tick counter too. Treat the catalog and its channel, form and stat ordering as part of the save schema. Bump the game's checkpoint tag or migrate saves when it changes. A production integration still needs the game's save, restore, replay and rewind tests.

## Rendering an authored library

Build Fieldwork and the kit against the same headers and shaders. The mesh API changed the size of the public scene and overlay structs. Rebuild hot modules together with their host. In this checkout the mesh patch has already been applied.

```c
// Initialize host state after equipping an item. Reuse a library by path across variants.
const char *path = wk_library(item.recipe);
const fw_part_library_t *library = fw_renderer_load_parts(game->renderer, path);
wk_art_t art;
if (!library || !wk_bind(&art, item.recipe, library))
    return false;

// In build_scene, reuse the binding and sample the same simulation tick.
fw_view_t basis = fw_view_prepare((fw_camera_t){.yaw = heading}, (fw_viewport_t){1,1,1});
wk_pose_t sampled;
if (wk_sample(&item, tick, ctx->alpha, &sampled))
    wk_meshes(&sampled, &art, &basis, origin, 1, ctx->frame, &scene->parts);
```

Check `wk_library` before loading. A null path selects the existing box path. Keep `wk_art_t` and the library in host state, outside saved simulation records. `wk_meshes` fills a fresh batch list, so concatenate lists in frame storage for multiple items in one view. For first person, use the view basis and a world-space hand origin, then supply `&out->parts` in the overlay. [preview.c](preview.c) shows both paths.

In a part, `keys` maps Blender names to visual channels with values from zero to one. `mount` replaces the proxy placement for a rigid leaf using the supporting mesh's child Empty. Mesh size changes multiply the object's rest dimensions. The `at` and `size` parameters also define the low-detail proxy. See the [artist guide](ARTIST_GUIDE.md) for export settings and concrete examples.

## Verification

`make test` validates the JSON and GLB binding names with Python and runs the headless C tests. `make smoke` opens the preview briefly and visits every recipe. `make gpu-test` uses engine-internal readback in a separate test executable and saves six PNGs under `build`. It checks that two instances can morph independently, that weights of zero, one-half and one yield different rendered frames, and that invalid transforms and weights are rejected. It checks culling, shadow counts and the overlay path. `make reel` records the sample progression with FFmpeg. The readback targets are for development in a complete Fieldwork checkout with SDL3 headers.

For the eight supplied recipes, [test.c](test.c) evaluates 6,768 rank combinations and compares 22,260 adjacent upgrades. Each changes the dimensions or placement of a drawable box. It checks intermediate poses, interrupted upgrades, reversals, action timing, copied state, sockets and Fieldwork submissions. [test_catalog.py](test_catalog.py) exercises the compiler. The GPU smoke test verifies frame presentation and profile visibility counts. These checks do not measure visual quality, test every pairwise transition or exercise an integrated combat loop.
