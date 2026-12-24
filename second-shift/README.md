# RogueShooter / Second Shift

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
| 5 – 8 | Sidearm, Patrol, melee, throwable |
| R during play | Reload the equipped weapon. Empty weapons reload automatically. |
| T then Y | Cycle the highlighted stat, then spend a ticket on a rank |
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

### Choose a route

Press **Esc**, browse with **← / →** and press **R** to start fresh. **Esc** cancels the selection and resumes your run. To try a map while keeping your current run, use **F1 → Map** instead.

| Map | Command-line name | Route |
| --- | --- | --- |
| Second Shift | `second-shift` | Platform 12, the turbine galleries and Freight Quay |
| Saltworks | `saltworks` | Cross the spillway and the citadel on the dam crest or drop into the channels below. Follow the brine pipes to Low Tide. |
| Kiln Row | `kiln-row` | Climb into Hot Blast, fight through the partitions at Annealing and descend past the crucible to Slag Tip. |
| Night Mail | `night-mail` | Leave the platforms for the sorting office. Climb through Dead Letters and cross under the high line to Last Collection. |

In each new district, fit the amber core in the first room. Defeat the Inspectors to open the numbered shutters and follow the route to the teal extraction ring. Watch for nine minions, including Ragwings and all four Burrling breeds. The mint **Service** sign marks a side room with a Night Call phone and a suit repair machine.

Launch a particular map from the unpacked folder with `./second-shift --map night-mail` or from the project root with `make -C second-shift run ARGS="--map night-mail"`.

### Weapons and hands

Every weapon retains its own ammo and upgrades. Hold fire to repeat at the current recipe cadence. Switching cancels a reload. Each Inspector drops one ticket, usable for either upgrades or repairs. Core bonuses apply across the arsenal and also raise the corresponding Forge stat. Melee uses reach and a timed strike in place of gunfire and ammunition. Throwables follow a gravity arc, burst on contact and can repeat their blast with split upgrades.

The right glove follows the sampled grip. The support hand follows the moving fore-end, lever action, magazine or cartridge carrier. Break-action weapons tip open and accept shells along the bore. The revolver exchanges its full ring of cartridges. A reload still replenishes the full capacity in one action. Each contact pose uses the weapon’s current shape, including during an upgrade.

`handling.c` advances the walk, aim lag, kick and landing springs on the fixed gameplay clock. `hands.c` samples them between ticks, positions the weapon, poses the fingers and solves each elbow from its wrist and shoulder. The same release pose supplies the grenade’s world position and orientation. First-person movement leaves the camera and crosshair stable.

To change the gloves independently, edit `art/gloves.py` and run `make -C second-shift gloves` from the project root, then rebuild. The generator works in millimetres and exports metres to `assets/gloves.glb`. Preserve the wrist origins and these part names when replacing the meshes.

| Part | Animation contract |
| --- | --- |
| Grip | Right hand with Open, Pull and Fist shape keys |
| Cradle | Left hand with Open and Pinch shape keys |
| Sleeve, Upper | Rigid forearm and upper arm, anchored at the wrist and elbow |
| Load, Carrier, Flash | Shell, revolver carrier and muzzle flash |

The weapon meshes live in `../weapon-kit/assets`. Their sockets and upgrade shapes come from the JSON recipes. Run `make -C second-shift showcase` to record the gameplay sequence at 60 fps. It includes the first platform, the F1 range, reloading, a jump, a melee swing and a throw.

### F1 test shed

**F1** puts the run aside and enters a separate playable firing range. Press **F1** again from any test destination to restore the run, including player location, pause state, enemies, opened gates, core, ticket count and weapon inventory. Cosmetic debris clears on return. The return point lives in memory until you quit. F12 and the engine console retain their usual functions.

Use **Up / Down** to select a row, **Left / Right** to choose a value, and **Enter** to apply it. **Tab** hides or shows the panel. Movement, firing, reloading and jumping work with the panel open.

| Row | What to try |
| --- | --- |
| Enemy | Spawn a mixed pack, a single Burrling or Ragwing, a flight of three Ragwings, an Inspector, or an empty range. Each spawn resets the shed. |
| Map | Visit a station room or enter Saltworks, Kiln Row or Night Mail with the current test loadout. Choose Test shed to return to the range. |
| Weapon | Equip any family. Number keys 1 through 8 also work. |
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

Run `make -C second-shift shed` to rebuild just the test map. The keyboard regression runs as `./check --shed` from the build folder. The target `make -C second-shift showcase` records a short HUD-free gameplay clip.

### Original station route

1. **Platform 12** — The signal box is on the right. Climb the steel stairs to visit the dispatch desk, or enter the canteen on the left through its side door. Clear the two Inspectors. Walk into the amber core by the red points lever and choose your upgrade. Overcharge doubles damage. Quick Cycle doubles firing speed.
2. **Turbine Hall** — The center ramp descends between the turbines. The two outer galleries give you a higher line of sight. Clear three Inspectors to open the far shutter.
3. **Freight Quay** — Use the shipping containers for cover. Clear the final three Inspectors, then step onto the teal pad beside the generator under the far railway.

### Loose freight

The station has 39 loose objects. Try shooting the crate supporting the toolbox on the left, or push the striped drum to your right. The F1 shed has five more objects alongside the target lanes. A shove, melee hit, gunshot or nearby blast can tip the drums and send the cable reels rolling. Loose freight blocks shots without granting hits, kills or tickets. F1 restores placement and momentum. A fresh run resets the stacks.

To place more, add a Blender empty at the support point with a `freight` string of `Crate`, `Drum`, `Reel` or `Toolbox`. The station exporter has a `freight()` helper for this. The local collision dimensions and response are in `freight.c`. The prop library in `art/freight.py` uses metre units and centre pivots. Rebuild with `make station shed freight` in this directory. Run `make freight-preview` to capture the interaction test with the game's sound cues mixed on the simulation timeline.

### Sound

The game picks a report from the active weapon form and cycles through three takes. Reloads follow the same feed and hand positions as the visible weapon. The latch, extraction, seating and closing cues trigger individually, so pausing or switching weapon interrupts the sequence. The shed plates ring, creature hits sound wet, and shots into empty sky have no impact sound.

Run `make -C second-shift sounds` to regenerate the 48 original mono 48 kHz WAVs with Python's standard library and write a short listening reel to `examples/yard-sounds.wav`. The game loads the baked files without running Python.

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

RogueShooter owns the game, its maps, sound effects, menu shaders and the [weapon kit](../weapon-kit/). The [relay](relay/) directory contains the controller, level rules, encounters, camera, HUD and stock carbine. It started from the Relay sample and evolves here independently. Changes to Foundry's rooms have no effect on this build.

Build from the RogueShooter root on Linux with Make, Python 3, a C compiler, a C++ linker, SDL3, Vulkan and `glslc`. The default layout looks for the Fieldwork engine SDK in `../Fieldwork/build/debug`. Build or update it with the first command.

```sh
make -C ../Fieldwork -j6 fieldwork
make -C second-shift -j6
make -C second-shift check
make -C second-shift run
```

### Using a standalone SDK

On the engine machine, run `make -j6 package-sdk MODE=release` from the Fieldwork root. Copy `build/release/fieldwork-sdk.tar.gz` to a Linux machine with the same architecture. From the RogueShooter root, extract it into an empty directory and set `SDK` to that directory.

```sh
export SDK="$PWD/build/fieldwork-sdk"
mkdir -p "$SDK"
tar -xzf /path/to/fieldwork-sdk.tar.gz -C "$SDK"
make -C second-shift -j6 OUT=build/release
make -C second-shift OUT=build/release check
make -C second-shift OUT=build/release package
```

[The shared Make settings](../fieldwork.mk) use `pkg-config sdl3` and `glslc` on the PATH, with support for the sibling checkout's local tools. Set `SDL_CFLAGS`, `SDL_LIBS` and `GLSLC` for a separate toolchain. Use a fresh `OUT` when switching SDKs. The game, its checks, the weapon kit and the optional creature studies use only public engine headers and SDK resources. All playable maps are supplied as GLBs.

### Regenerate the districts

The three district GLBs ship with the game. They are fixed, curated rolls of the Roguelike floor generator. Playing or compiling the game requires no planner or Blender installation.

To rebuild them, use Blender and the sibling `Roguelike` checkout with the v2 floor planner and Karst kit (tested at `b760213`). From the RogueShooter root, run

```sh
make -C ../Roguelike
make -C second-shift districts
make -C second-shift check-districts
```

Set `ROGUELIKE` and `PLANNER` on the districts command to override the project and executable paths. The separate `art` target rebuilds the original assets.

- `art/districts.json` specifies five main rooms, one service branch, interior stamps, cover and enemy weights. `art/districts.py` passes the profile and seeds 4, 79 and 11 to the planner, then builds geometry, collision and encounters in Blender. The `CUTS` entries pair each seed with its room names and elevations.
- Saltworks uses the Karst kit's socket checks for the twelve modules in its two dam rooms. These rooms need opposite north and south exits and custom upper and lower spawn positions. Check the connectors, landmarks and spawn points again when changing seeds.
- The GLB marker `District` stores the map name and seed. `Roost 0` through `Roost 8` store each minion's room and breed. `Night Call` and `Repair` position services. Night Mail also places the moving train with `High line`.
- `check-districts` drives the player through combat, the core choice, the service detour and extraction in each district. `postcards` captures stills and `district-tour` records a silent camera tour to `examples/districts.mp4` with FFmpeg, drawtext and Ubuntu fonts.

### Edit and verify

`make check`, `make check-routes`, `make check-districts` and individual checks such as `./check --menu` use Fieldwork's `fw_game_config_t.offscreen` option. Scripted input exercises capture and release without taking desktop focus or moving your pointer. These checks need a matching Fieldwork SDK, SDL3's offscreen driver and Vulkan. The game, explicit previews and recording commands still open their usual windows.

- `grain_defaults` in `shift.c` sets the starting values in hundredths of a pixel, percent and metres. The material shaders use the mesh UVs so the grain follows the paint. `shaders/paper.glsl` blends two fixed scales based on the area covered by a pixel. The sky uses view direction. Palette-only meshes and parts without UVs stay clean. Give new props a continuous UV patch per face to pick up the effect. Run `./check --grain` from the build directory to verify all three controls against the rendered frames.
- `shaders/grain.frag` handles the final ink, glow, vignette and muzzle flash. By then alpha holds outline and emission data. Apply depth-dependent texture before that resolve. To check motion, run `make -C second-shift district-tour`, open `examples/districts.mp4` and watch the ramp and the red shutter during the second Saltworks shot.
- `art/create_shift.py` builds the environment, marker volumes and collision boxes from Blender geometry. It uses Blender X for right, Y for forward and Z for up. Fieldwork receives X, Z, −Y. Run `make -C second-shift art` to regenerate the environment, actors, gloves and the sidearm, revolver, melee and throwable libraries. Save hand edits separately.
- `assets/maps/second-shift.glb` contains the static level. The hidden box helpers are both collision and navigation inputs. The `relay_room` and `relay_kind` properties on empty nodes define encounters. `assets/shift-actors.glb` contains the moving train and the Inspector's coat and boots.
- `shift.c` connects those assets and the Forge model to the local [game controller](relay/play.c). `shaders/` contains the sky, painted materials, safety stripes and print finish. The build shares the weapon kit's noise, outline resolve and antialiasing code.
- `art/ragwing.py` builds the nine live parts, their deformation targets, collider helpers and the spray. Run `make -C second-shift ragwing` to rebuild `assets/ragwing.glb` in Blender. The lip and cheek curves define the bite. Each tooth and the exposed interior follow the same jaw movement. `ragwing.c` handles flight, banking and the handoff to physics. The same build target runs `art/ragwing_sound.py` to regenerate the impact sound. Run `make -C second-shift flight` to capture the close-up, burst, dive and group in Fieldwork at 60 fps. The video mixes the in-game sounds at the two verified hit frames to keep them in sync during GPU readback.
- `muscle` in `art/ragwing.py` paints the heart and cut surfaces. It uses the atlas and vessel functions in `burrlings/tissue.py`. Keep the shell and glowing markings in the palette strip and the separate spray palette intact. Run `./check --tissue` from the build directory to inspect the jaw, heart and abdomen together in `tissue-4.png`.
- `station.c` loads the district markers and manages minions and debris. The original station uses the `platform` array for positions and facing angles. Keep the two extra trim boxes in `prepare` aligned with the enamel table and turbine wall panel if you edit the station.
- `fragments.c` runs the nine solid bodies at 480 Hz in Fieldwork’s cosmetic scene. Four short steps per 120 Hz spray update keep the thin, fast capsules from dipping through the floor. The eye uses a sphere. Each crown and foreleg uses two capsule helpers from the GLB. Jaws and shell halves use fitted boxes. They collide with scenery immediately and with one another after 0.1 seconds. Spray uses segment queries. The debris cannot move actors, hit moving doors, trigger sensors or block gunfire.
- Each map candidate owns its own debris scene and up to nine simultaneous bursts. The gameplay record stores the hit and release decision. Host memory holds the pieces, spray and burst IDs. Restart or a restore discards the transient effects. Only the nine named solids are submitted to physics. A full scene still allows the hit, reward and spray.
- Run `make -C second-shift compound` to export an editable Blender example, run the public SDK checks and capture all the colliders. Look in `second-shift/build/compound/` for the Blender file and Briar sheet. The left foreleg combines an oriented capsule with a tapered 12-vertex hull on one body. The right foreleg uses two boxes for comparison. See [authoring](burrlings/README.md#compound-colliders).
- `make -C second-shift physics-check` tests the simulation without a window. `make -C second-shift impacts` records a real-time first-person shot and four half-speed close-ups to `examples/burrling-physics.mp4`.
- `make -C second-shift colliders` records the impact sequence with live physics outlines and renders all nine pieces at the same scale for each variant. The labelled sheets and clip in `examples/` use FFmpeg with drawtext and Ubuntu fonts. Dimensions come from the shapes in the solver.
- `make -C second-shift check` checks all 6,768 rank combinations and 46 forms, tests pursuit, vaulting, pounces, Ragwing dives and group timing, minion hits, surface contacts, pause and restart, runs five input-driven playthroughs, verifies the ticket repair and payphone return, and records twelve GPU views. The gallery route includes dispatch and canteen visits. `make -C second-shift capture` records a silent 3D camera tour with FFmpeg. Both tasks open a test window.
- `make -C second-shift package` archives the selected build. Use `OUT=build/release SDK=../../Fieldwork/build/release` with a matching release SDK.
