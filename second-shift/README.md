# Rogue Shooter

The last electric is leaving Platform 12. Cross the station, find the amber core and fight through the generating hall to reach the freight quay. Choose the station or one of three additional districts on the title screen. All four maps use the [gameplay code in this repository](relay/).

## Play on Linux

Unpack the Linux x86-64 archive into an empty directory and run `./second-shift` from there. Keep the assets and shaders next to the executable. The game needs a Vulkan-capable graphics driver.

| Input | Action |
| --- | --- |
| WASD and mouse | Walk and look |
| Left mouse | Fire, hold for automatic fire |
| Space | Jump |
| F1 | Enter the test shed or resume your run |
| G in the test shed | Open or close the live grain sliders |
| 1 – 4 | Forge, shotgun, lever action, revolver |
| 5 – 8 | Courier, Patrol, melee, throwable |
| 9 | Frontier revolver progression |
| R during play | Reload the equipped weapon. Empty weapons reload automatically. |
| T then Y | Choose an upgrade and install it. In slots 5 and 9 this selects a fitting. |
| I in slots 5 and 9 | Turn the weapon for inspection. You can install parts while looking at it. |
| B | Toggle gib collision outlines (off by default) |
| E | Use the payphone or vending machine, or return to the phone after defeat |
| Left or right arrow | Fit Overcharge or Quick Cycle when prompted |
| Esc | Pause or resume |
| Left or right arrow while paused | Choose a map for a fresh run |
| R while paused | Start the selected map or restart the current one |
| Enter or Space in a menu | Activate the focused control |

### Game menu

Use the mouse, arrow keys or Tab. Choose **Start run** to begin. During a run, **Esc** opens the pause menu. **Resume** continues the current run even if you browsed other districts. **Quit game** asks before closing.

Choose **Developer** from either menu to tune print grain against a sharp, paused view. Use **Apply** to keep the preview for this session. **Cancel** or **Esc** restores all three settings as they were when you opened the page. **Reset** previews the defaults. The F1 shed uses the same settings.

### Spatial sound and atmosphere

Fieldwork's HRTF renderer is enabled by default for headphone listening, with stereo fallback if its filter bank cannot load. Shots, impacts and creature bursts have world positions and distance attenuation. Fixed walls muffle them. Weapon handling and suit feedback stay centered. Room acoustics add short reflections under the platform canopy and longer tails in the generating hall; the open Saltworks areas use quieter, shorter reflections. Audio follows the primary camera and pauses with the game.

Bullet impacts leave projected marks on scenery and freight. Marks on crates, drums and reels follow their physical movement. Creature spray becomes surface decals in each breed's color, and charges leave scorches. Marks fade after 20–30 seconds; restarting or changing maps clears the level's effects.

The four districts use local haze, steam, shadowed lamp beams and automatic skylight. Charges add sparks, rising smoke, a short flash and distance-limited camera shake. Volume animation follows game time, including pause. F12 exposes the named volumes and acoustic rooms for inspection. The acoustic regions start from the station's room layout or the additional districts' encounter markers; edits to acoustic rooms currently last for the session.

### Choose a route

Press **Esc**, browse with **← / →** and press **R** to start fresh. **Esc** cancels the selection and resumes your run. To try a map while keeping your current run, use **F1 → Map** instead.

| Map | Command-line name | Route |
| --- | --- | --- |
| Second Shift | `second-shift` | Platform 12, the turbine galleries and Freight Quay |
| Saltworks | `saltworks` | Cross the spillway and the citadel on the dam crest or drop into the channels below. Follow the brine pipes to Low Tide. |
| Kiln Row | `kiln-row` | Climb into Hot Blast, fight through the partitions at Annealing and descend past the crucible to Slag Tip. |
| Night Mail | `night-mail` | Leave the platforms for the sorting office. Climb through Dead Letters and cross under the high line to Last Collection. |

In each new district, fit the amber core in the first room. Defeat the Inspectors to open the numbered shutters and follow the route to the teal extraction ring. Watch for nine minions, including Ragwings and all four Burrling breeds. The mint **Service** sign marks a side room with a Night Call phone and a suit repair machine.

Launch a particular map from the unpacked folder with `./second-shift --map night-mail` or from the project root with `zig build run -- --map night-mail`.

### Courier progression (slot 5)

Press **5** to draw the Wren. **I** shows the side profile. **T** cycles the remaining fittings and **Y** installs one. The three bars show what is installed in mint and the selected fitting in amber. Each minion you kill with any weapon earns one part. Each fitting spends one part, or one Inspector ticket when you have no parts. The test shed makes all fittings free.

Pick the three fittings in any order. A longer barrel tightens spread. The magazine changes capacity. The third fitting depends on the model.

| Model | Type | Magazine | Third fitting | Effect |
| --- | --- | --- | --- | --- |
| Wren | Pocket pistol | 7 → 11 | Compensator | Less kick and quicker repeat shots |
| Kestrel | Service pistol | 15 → 20 | Reflex sight | Tighter spread |
| Shrike | Submachine gun | 25 → 35 | Muzzle brake | Less kick and quicker repeat shots |
| Osprey | Carbine | 36 → 48 | Prism scope | Tighter spread |

With all three installed, **R** works even on a full magazine. Finishing the reload, including an automatic reload, draws the next model with its own three open slots. Switching away mid-reload keeps your current build. A fully fitted Osprey stays equipped on reload. In the **F1** shed use **Upgrade** to advance, go back, jump to the finished Osprey or reset to the Wren.

Each frame is a separate rigid assembly. The slide or bolt, magazine, barrel and third fitting have their own meshes. The hand and muzzle sockets travel with the moving parts. The two sights improve accuracy without changing the camera. See `courier.c` for stats and assembly, `art/courier.py` for the Blender source and `shaders/courier.glsl` for finishes.

Run `zig build courier` with Blender and Cycles to rebuild the parts library. `art/courier_finish.py` bakes the rounded frames and moving actions into one shared 2048 × 2048 contact shadow map. Each pair is isolated from the other models and removable upgrades during the bake. The walnut and textured grips keep their own grain coordinates. No baking is required to play the game.

Use `zig build courier-study` to save an editable `zig-out/bin/second-shift/courier.blend` with linked stock and fitted assemblies. The hidden **Parts and sockets** collection holds the local originals. Run `zig build courier-preview` for the comparison sheets and the 60 fps in-game clip in `examples/`. From the build folder, `./check --evolution` exercises the controls and `./check --courier` renders profiles and cylinder close-ups and three-quarter views.

### Frontier progression (slot 9)

Press **9** for Frontier. The original revolver remains in slot 4. Frontier shares Courier’s parts and tickets and keeps its own fittings and ammunition. For a quick preview, enter the **F1** test shed, press **9**, then **I** to inspect. The handguns swing the cylinder out to show each chamber before turning sideways. Use **T** to select a fitting and **Y** to install it. Each capacity upgrade adds one chamber and fits a new cylinder. The three-shot cylinder has a rounded triangular cross section. Later cylinders get wider and rounder, with flutes starting at five shots. Firing rotates the cylinder. Its size reflects maximum capacity, even when empty.

The capacity track stays selected until the last cylinder is installed or you press **T**. Fit the longer barrel (30% less spread) and the model-specific accessory in any order. Each fitting costs one part or ticket and is free in the shed.

| Model | Action | Capacity | Accessory | Effect |
| --- | --- | --- | --- | --- |
| Pilgrim | Single-action snub-nose | 3 → 4 → 5 | Walnut grip scales | Less recoil and faster recovery |
| Marshal | Double action, swing-out cylinder | 6 → 7 → 8 | Target sight | Tighter spread |
| Outrider | Lever-action revolving rifle | 9 → 10 → 11 → 12 | Optic | Tighter spread without camera zoom |

Finish a reload with all four fittings on Pilgrim or Marshal to step up to the next model. Outrider takes five fittings. **R** works even on a full cylinder when a new model is ready. Each change draws a separate weapon with fresh fitting slots. A fully fitted Outrider keeps its upgrades. In the shed the **Upgrade** row can also skip straight to the last build or reset to Pilgrim.

Pilgrim’s thumb pulls the hammer back after each shot. Marshal cycles on a quicker trigger rhythm. Both revolvers swing out their cylinders and reload with a speedloader. On Outrider the lever indexes the exposed cylinder and ejects one case per shot. The support hand feeds cartridges through the side gate one at a time. Switching weapons keeps rounds already inserted. Cocking and cycling are automatic.

Edit the parts and pivot sockets in `art/frontier.py` and the timing and stats in `frontier.c`. The blued steel, walnut and checkering use `shaders/frontier.glsl`. Run `zig build frontier` with Blender and Cycles to rebuild `assets/frontier.glb`. Use `zig build frontier-study` for an editable `zig-out/bin/second-shift/frontier.blend` with linked stock and fitted models. Run `zig build frontier-preview` for the two in-engine comparison sheets, the ten cylinders at a common scale and a 60 fps clip. For a studio rendering of the stock meshes use `zig build frontier-studio`. The studio setup uses Cycles lighting and materials, with the rifle shown at reduced scale on the bottom row. From the build directory, `./check --frontier` renders profiles and cylinder close-ups and `./check --frontier-run` tests both transitions, payments, reloading, switching weapons and returning from the shed.

### Weapons and hands

Every weapon retains its own ammo and upgrades. Hold fire to repeat at the weapon’s current cadence. Switching cancels a reload. Each Inspector drops one ticket, usable for either upgrades or repairs. Core bonuses apply across the arsenal and also raise the corresponding Forge stat. Melee uses reach and a timed strike in place of gunfire and ammunition. Throwables follow a gravity arc, burst on contact and can repeat their blast with split upgrades.

The right glove follows the sampled grip. The support hand follows the moving fore-end, lever action, magazine or cartridge carrier. Break-action weapons tip open and accept shells along the bore. The revolver exchanges its full ring of cartridges. A reload still replenishes the full capacity in one action. Each contact pose uses the weapon’s current shape, including during an upgrade.

`handling.c` advances the walk, aim lag, kick and landing springs on the fixed gameplay clock. `hands.c` samples them between ticks, positions the weapon, poses the fingers and solves each elbow from its wrist and shoulder. The same release pose supplies the grenade’s world position and orientation. First-person movement leaves the camera and crosshair stable.

Edit the Courier and Frontier gloves in `art/courier_gloves.py`. Each hand uses a continuous mesh from wrist to fingertips. The generator smooths the control mesh and traces its seams after subdivision. Keep the same vertex order and count in every pose, including stitches.

The right index finger moves through **Lift** on the way to **Clear** during inspection and reloads. **Deep** adapts the other fingers and thumb to each frame. It adds to the index pose independently. The support hand braces the pistol in play, drops away during inspection and follows the magazine during a reload. On long guns it returns to the fore-end. The revolvers share a curved grip pose. Pilgrim uses the independent **Cock** key for the thumb. Outrider has a separate pose for the fingers in the lever loop.

For the other weapons, edit `art/gloves.py`. After either change, run `zig build gloves` from the project root, then rebuild. The generator works in millimetres and exports metres to `assets/gloves.glb`. Preserve the wrist origins and these part names when replacing the meshes.

| Part | Animation contract |
| --- | --- |
| CourierGrip | Right hand with Pull, Lift, Clear and Deep keys |
| PilgrimGrip | Revolver hand with Pull, Lift, Clear and Cock keys |
| OutriderGrip | Lever hand with Pull, Lift and Clear keys |
| CourierSupport | Left hand with Brace, Open and Pinch keys |
| CourierSleeve | Forearm with the Courier leather cuff and canvas finish |
| Grip | Right hand with Open, Pull and Fist shape keys |
| Cradle | Left hand with Open and Pinch shape keys |
| Sleeve, Upper | Rigid forearm and upper arm, anchored at the wrist and elbow |
| Load, Carrier, Flash | Shell, revolver carrier and muzzle flash |

The other seven weapon families live in `../weapon-kit/assets`. Their sockets and upgrade shapes come from the JSON recipes. Run `zig build showcase` to record the gameplay sequence at 60 fps. It includes the first platform, the F1 range, reloading, a jump, a melee swing and a throw.

### F1 test shed

**F1** puts the run aside and enters a separate playable firing range. Press **F1** again from any test destination to restore the run, including player location, pause state, enemies, opened gates, core, ticket count and weapon inventory. Cosmetic debris clears on return. The return point lives in memory until you quit. F12 and the engine console retain their usual functions.

Use **Up / Down** to select a row, **Left / Right** to choose a value, and **Enter** to apply it. **Tab** hides or shows the panel. Movement, firing, reloading and jumping work with the panel open.

| Row | What to try |
| --- | --- |
| Enemy | Spawn a mixed pack, a single Burrling or Ragwing, a flight of three Ragwings, an Inspector, or an empty range. Each spawn resets the shed. |
| Map | Visit a station room or enter Saltworks, Kiln Row or Night Mail with the current test loadout. Choose Test shed to return to the range. |
| Weapon | Equip any family. Number keys 1 through 9 also work. |
| Upgrade | Press T to select a stat, then apply a free rank change, set all ranks, or test a core modifier. |
| Item | Add a ticket, damage or repair the suit, refill ammo, or arm Night Call. Try the phone and vending machine with E. |
| Minion AI | Switch between Watch and Chase. The Inspector uses its own pursuit logic. |

The three backstops count individual projectile hits and centre hits, including each shotgun pellet. The distance is measured from the camera to the last target hit. Press **B** to inspect fragment colliders. Selecting a new test area or enemy resets health, temporary items, ammo and scores.

Press **G** in any F1 test area to free the pointer and tune the print. Drag a slider, or use **Up / Down** to choose one and **Left / Right** to adjust it. Hold **Shift** for ten steps. **Reset defaults** or **Backspace** restores all three settings. **G** returns to aiming and **F1** returns to the saved run. Changes apply immediately across maps and last until you quit. Launch directly into this panel with `./second-shift --grain`.

| Slider | Range | Default | Effect |
| --- | --- | --- | --- |
| Grain size | 0.40–2.50 px | 0.92 px | Sets the spacing on surfaces and sky. |
| Intensity | 0–200% | 100% | Zero removes the print grain while preserving the material texture. |
| Depth falloff | 3–63 m | 38 m | Sets where surface grain reaches its minimum contrast. The fade begins at 2 m. The sky is independent of depth. |

Run `zig build shed` to rebuild just the test map. The keyboard regression runs as `./check --shed` from the build folder. The target `zig build showcase` records a short HUD-free gameplay clip.

### Original station route

1. **Platform 12** — The signal box is on the right. Climb the steel stairs to visit the dispatch desk, or enter the canteen on the left through its side door. Clear the two Inspectors. Walk into the amber core by the red points lever and choose your upgrade. Overcharge doubles damage. Quick Cycle doubles firing speed.
2. **Turbine Hall** — The center ramp descends between the turbines. The two outer galleries give you a higher line of sight. Clear three Inspectors to open the far shutter.
3. **Freight Quay** — Use the shipping containers for cover. Clear the final three Inspectors, then step onto the teal pad beside the generator under the far railway.

### Loose freight

The station has 39 loose objects. Try shooting the crate supporting the toolbox on the left, or push the striped drum to your right. The F1 shed has five more objects alongside the target lanes. A shove, melee hit, gunshot or nearby blast can tip the drums and send the cable reels rolling. Loose freight blocks shots without granting hits, kills or tickets. F1 restores placement and momentum. A fresh run resets the stacks.

To place more, add a Blender empty at the support point with a `freight` string of `Crate`, `Drum`, `Reel` or `Toolbox`. The station exporter has a `freight()` helper for this. The local collision dimensions and response are in `freight.c`. The prop library in `art/freight.py` uses metre units and centre pivots. Rebuild with `zig build station shed freight` in this directory. Run `zig build freight-preview` to capture the interaction test with the game's sound cues mixed on the simulation timeline.

### Sound

The game picks a report from the active weapon form and cycles through three takes. Reloads follow the same feed and hand positions as the visible weapon. The latch, extraction, seating and closing cues trigger individually, so pausing or switching weapon interrupts the sequence. The shed plates ring, creature hits sound wet, and shots into empty sky have no impact sound.

Run `zig build sounds` to regenerate the 48 original mono 48 kHz WAVs with Python's standard library and write a short listening reel to `examples/yard-sounds.wav`. The game loads the baked files without running Python.

### Ragwings

One Ragwing stalks Platform 12 and two more guard Freight Quay. Watch for the wings to lock and the jaw to open. The Ragwing lunges along a fixed line after a 26-tick warning. Sidestep as it dives or hit its body during the windup. A bite costs 14 suit points. Ragwings in the same room take turns attacking and share the pack’s damage cooldown. They do not count towards the gate objectives.

In the F1 shed, select **Enemy → Ragwing** or **Ragwing flight** and press **Enter**. Set **Minion AI → Chase** to test the attack. Press **B** to see the physics shapes when you shoot one. A lethal hit immediately releases the wings, two halves of the mouth, forelegs, mask, abdomen and glowing core from their current flight pose. A short crack and thump accompany the first red spray. Fast droplets fan out across the shot while the heavier spray carries through and leaves marks on the scenery.

### Burrlings

Three Burrlings guard the Platform 12 walkway. Briar has a bright amber eye. Hoarfrost lurks behind a cable trunk and Ripsaw watches the right lane. Burrlings, their hitboxes and their fragments are four times the size of the original animation study. A lethal hit releases the shell, eye and two fans of spray on the same tick, carrying the momentum of a running or airborne creature. Ripsaw perches on the far canteen table, Hoarfrost waits by the left wall of the turbine hall, and Nightbloom sits between the rails on the freight quay. After a short grace period they chase within their room, vault low obstacles and flash before committing to a jump attack. Sidestep during the windup or shoot them in flight. Each bite costs 10 suit points. The pack shares the Inspectors’ damage cooldown. They count toward accuracy and leave the Inspector objectives and ticket rewards unchanged.

The shot pushes nine pieces in the direction of fire. Overcharge gives a stronger impulse. The curved eye rolls, the shell and limbs tumble, and each variant leaves its own colour of spray on the scenery. The effect clears in two seconds. Pause freezes it. Restart restores all six creatures.

Press **B** before firing to see the active physics shapes. Mint outlines show the paired capsules on each crown and foreleg, plus the four boxes on the jaws and shell halves. Dashed lines mark far box edges. Gold shows the eye sphere. The overlay draws through scenery. The boxes measure 87% of each mesh’s local dimensions, so thin extremities can extend beyond them. The meshes shrink during the final fade while their colliders keep the original size until removal. Spray uses line traces and has no rigid bodies. A custom action bound to B takes priority.

### Station services

- **Night Call** — Stand at the red handset under the blue hood on your right as you arrive. Press E to save one return. If you go down, press E again to come back to the phone at full health. Your upgrade, opened gates, and defeated enemies stay as they were. The phone works once per run.
- **Stores** — Every Inspector you defeat gives you a ticket. The red machine outside the canteen takes one ticket for up to 40 suit points. Walk up to the front and press E.
- **Rail signals** — The green lenses mark a cleared platform, an open station shutter, and an active extraction pad. Trains and industrial machinery are scenery.

Restarting begins a fresh run and clears the phone and tickets.

## Build from the workspace

Rogue Shooter owns the game, its maps, sound effects, menu shaders and the [weapon kit](../weapon-kit/). The [relay](relay/) directory contains the controller, level rules, encounters, camera, HUD and stock carbine. It started from the Relay sample and evolves here independently. Changes to Foundry's rooms have no effect on this build.

Keep a sibling Fieldwork checkout at `../Fieldwork`. Run these commands from the Rogue Shooter repository root with Zig 0.16.0 and Python 3. The first build fetches the pinned dependencies. Zig builds Fieldwork, SDL3, the shader compiler, and Rogue Shooter together. Linux and Windows use Vulkan. macOS uses Metal.

```sh
zig build -j6
zig build -j6 test-menu test-physics
zig build -j6 test-effects
zig build -j6 test
zig build run
zig build -Doptimize=ReleaseFast package
```

The game and its private runtime files live in `zig-out/bin/second-shift/`. Use `-p` to keep release or cross-target outputs separate. The package step writes `Rogue-Shooter.tar.gz` or `Rogue-Shooter.zip` under that prefix. The check programs use worker physics. The full test includes the entity catalog, menu, physics, spatial effects and routes.

The current port uses the sibling Fieldwork SDK layout with optional engine samples under `test/`. A default game build does not need the old Foundry sample paths. `test-effects` runs offscreen and checks HRTF initialization, map occlusion bindings, acoustic regions, moving decal receivers, particles, rendered decal/volume differences, frozen effects while paused, restart cleanup and all four maps. Its comparison images are saved beside the check executable.

`sound_defs.h` declares the reflected sound and effect catalog. Zig generates its stable IDs using the SDK helper in `tools/world_build.zig`; `sound.c` emits cues only from gameplay ticks. `art/effect_atlas.py` generates the impact sheet during the build. The staged HRTF filter includes the engine's notice and license. `atmosphere.c` owns acoustic profiles and frame-only volume/light descriptions. The painted shaders sample Fieldwork's automatic skylight and local lights while retaining their signed-depth ink pass. GTAO remains disabled because that pass uses HDR alpha for outlines; enabling it requires changing the ink pipeline first. The effect catalog supports the engine's recording system, but this port does not enable a full-game replay mode.

### Regenerate the districts

The three district GLBs ship with the game. They are fixed, curated rolls of the Roguelike floor generator. Playing or compiling the game requires no planner or Blender installation.

To rebuild them, use Blender and the sibling `Roguelike` checkout with the v2 floor planner and Karst kit (tested at `b760213`). Build the planner there first. From the Rogue Shooter repository root, run

```sh
zig build districts
zig build test-districts
```

Set `ROGUELIKE` and `PLANNER` on the districts command to override the project and executable paths. The separate `art` target rebuilds the original assets.

- `art/districts.json` specifies five main rooms, one service branch, interior stamps, cover and enemy weights. `art/districts.py` passes the profile and seeds 4, 79 and 11 to the planner, then builds geometry, collision and encounters in Blender. The `CUTS` entries pair each seed with its room names and elevations.
- Saltworks uses the Karst kit's socket checks for the twelve modules in its two dam rooms. These rooms need opposite north and south exits and custom upper and lower spawn positions. Check the connectors, landmarks and spawn points again when changing seeds.
- The GLB marker `District` stores the map name and seed. `Roost 0` through `Roost 8` store each minion's room and breed. `Night Call` and `Repair` position services. Night Mail also places the moving train with `High line`.
- `test-districts` drives the player through combat, the core choice, the service detour and extraction in each district. `postcards` captures stills and `district-tour` records a silent camera tour to `examples/districts.mp4` with FFmpeg, drawtext and Ubuntu fonts.

### Edit and verify

`zig build test`, `zig build test-routes`, `zig build test-districts` and individual checks such as `./check --menu` use Fieldwork's `fw_game_config_t.offscreen` option. Scripted input exercises capture and release without taking desktop focus or moving your pointer. Zig builds Fieldwork and SDL3 together. Rendering checks need Vulkan on Linux and Windows or Metal on macOS.

- `grain_defaults` in `shift.c` sets the starting values in hundredths of a pixel, percent and metres. The material shaders use the mesh UVs so the grain follows the paint. `shaders/paper.glsl` blends two fixed scales based on the area covered by a pixel. The sky uses view direction. Palette-only meshes and parts without UVs stay clean. Give new props a continuous UV patch per face to pick up the effect. Run `./check --grain` from the build directory to verify all three controls against the rendered frames.
- `shaders/grain.frag` handles the final ink, glow, vignette and muzzle flash. By then alpha holds outline and emission data. Apply depth-dependent texture before that resolve. To check motion, run `zig build district-tour`, open `examples/districts.mp4` and watch the ramp and the red shutter during the second Saltworks shot.
- `art/create_shift.py` builds the environment, marker volumes and collision boxes from Blender geometry. It uses Blender X for right, Y for forward and Z for up. Fieldwork receives X, Z, −Y. Run `zig build art` to regenerate the environment, actors, gloves and the Courier, Frontier, revolver, melee and throwable libraries. Save hand edits separately.
- `assets/maps/second-shift.glb` contains the static level. The hidden box helpers are both collision and navigation inputs. The `relay_room` and `relay_kind` properties on empty nodes define encounters. `assets/shift-actors.glb` contains the moving train and the Inspector's coat and boots.
- `shift.c` connects those assets and the Forge model to the local [game controller](relay/play.c). `shaders/` contains the sky, painted materials, safety stripes and print finish. The build shares the weapon kit's noise, outline resolve and antialiasing code.
- `art/ragwing.py` builds the nine live parts, their deformation targets, collider helpers and the spray. Run `zig build ragwing` to rebuild `assets/ragwing.glb` in Blender. The lip and cheek curves define the bite. Each tooth and the exposed interior follow the same jaw movement. `ragwing.c` handles flight, banking and the handoff to physics. The same build target runs `art/ragwing_sound.py` to regenerate the impact sound. Run `zig build flight` to capture the close-up, burst, dive and group in Fieldwork at 60 fps. The video mixes the in-game sounds at the two verified hit frames to keep them in sync during GPU readback.
- `muscle` in `art/ragwing.py` paints the heart and cut surfaces. It uses the atlas and vessel functions in `burrlings/tissue.py`. Keep the shell and glowing markings in the palette strip and the separate spray palette intact. Run `./check --tissue` from the build directory to inspect the jaw, heart and abdomen together in `tissue-4.png`.
- `station.c` loads the district markers and manages minions and debris. The original station uses the `platform` array for positions and facing angles. Keep the two extra trim boxes in `prepare` aligned with the enamel table and turbine wall panel if you edit the station.
- `fragments.c` runs the nine solid bodies at 480 Hz in Fieldwork’s cosmetic scene. Four short steps per 120 Hz spray update keep the thin, fast capsules from dipping through the floor. The eye uses a sphere. Each crown and foreleg uses two capsule helpers from the GLB. Jaws and shell halves use fitted boxes. They collide with scenery immediately and with one another after 0.1 seconds. Spray uses segment queries. The debris cannot move actors, hit moving doors, trigger sensors or block gunfire.
- Each map candidate owns its own debris scene and up to nine simultaneous bursts. The gameplay record stores the hit and release decision. Host memory holds the pieces, spray and burst IDs. Restart or a restore discards the transient effects. Only the nine named solids are submitted to physics. A full scene still allows the hit, reward and spray.
- Run `zig build compound` to export an editable Blender example, run the public SDK checks and capture all the colliders. Look in `zig-out/bin/second-shift/compound/` for the Blender file and Briar sheet. The left foreleg combines an oriented capsule with a tapered 12-vertex hull on one body. The right foreleg uses two boxes for comparison. See [authoring](burrlings/README.md#compound-colliders).
- `zig build test-physics` tests the simulation without a window. `zig build impacts` records a real-time first-person shot and four half-speed close-ups to `examples/burrling-physics.mp4`.
- `zig build colliders` records the impact sequence with live physics outlines and renders all nine pieces at the same scale for each variant. The labelled sheets and clip in `examples/` use FFmpeg with drawtext and Ubuntu fonts. Dimensions come from the shapes in the solver.
- `zig build test` checks 5,544 configurations across 47 forms, including all 32 Courier and 40 Frontier combinations, exercises the five model changes, tests pursuit, vaulting, pounces, Ragwing dives and group timing, minion hits, surface contacts, pause and restart, runs five input-driven playthroughs, verifies the ticket repair and payphone return, and records twelve GPU views. The gallery route includes dispatch and canteen visits. `zig build capture` records a silent 3D camera tour with FFmpeg.
- `zig build package` archives the selected build. Pass `-Doptimize=ReleaseFast` for a release package.
