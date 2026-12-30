# Fieldwork integration plan — rigid bodies, colliders and breakable objects

**Agent handoff** · RogueShooter / Second Shift is the first consumer.

## Mission

Move reusable rigid fragment simulation, collider import and collision inspection into Fieldwork. Migrate Second Shift's four Burrlings to the public C API. An artist should be able to replace a generated collision box with several hand-placed shapes in Blender, re-export, and inspect the result in the game without editing physics code.

**First usable milestone** — Ship boxes, spheres, compound colliders, automatic fitting, a bounded cosmetic debris scene, burst lifecycle and debug drawing. Preserve the existing game while doing it. Prove reuse with an unrelated breakable crate. Continue with general gameplay integration, freely rotating capsules and convex hulls as separately tested milestones.

This is an implementation plan. The API names, helper conventions and staging below are proposals. The current behavior and paths are taken from the local working trees. Complete A–D together for the first milestone. Track E separately and report each capability independently.

## 1. Establish a reproducible baseline

Work from the common parent of the sibling directories `Fieldwork/` and `RogueShooter/`. Below, **engine** means `Fieldwork/` and **game** means `RogueShooter/second-shift/`. The integration requires write access to both trees.

1. Read `Fieldwork/AGENTS.md`, the simulation checkpoint and game module sections in `Fieldwork/README.md`, `Fieldwork/docs/mesh-parts.md` and the game's `README.md`. Inspect local changes before editing. The engine checkout inspected for this plan includes modified qu3e and physics files plus untracked mesh-part sources. Preserve this work. A fresh checkout of HEAD alone may lack it.
2. Record the current source revision, dirty paths and test results. Rebuild the SDK from matching sources before linking the game. At inspection time the qu3e headers were newer than the debug and release archives. Use the separate output directories below. Keep the release SDK directory name prefixed with `release-` so the Second Shift Makefile enables `NDEBUG` for the matching renderer layout.
3. Save the pre-migration collision sheets, impact footage and metrics outside the build output. Record a seeded pose trace for the nine solids, first contact times and removal ticks. Capture the original test results even if a pre-existing issue blocks one check.

```sh
# Run from the parent of both repositories. These are existing targets.
git -C Fieldwork status --short
make -C Fieldwork MODE=debug DHOP=0 OUT=build/debug-debris fieldwork
make -C RogueShooter/second-shift OUT=build/debug-debris \
  SDK=../../Fieldwork/build/debug-debris all physics-check
# Requires a graphics session. Runs both routes, services, gib hits and scene captures.
make -C RogueShooter/second-shift OUT=build/debug-debris \
  SDK=../../Fieldwork/build/debug-debris check
```

### Source map

| Start here | What matters |
| --- | --- |
| Engine `src/fieldwork/physics.h`, `physics.cpp`, `physics_worker.c`, `entity.c` | Current body creation, locked dynamic boxes, published poses, ownership and worker synchronization |
| Engine `src/fieldwork/part_data.c`, `part_data.h`, `parts.h`, `renderer_parts.c` | CPU decoding, sockets, mesh-local vertices and transfer from import scratch to retained metadata |
| Engine `src/fieldwork/map.h`, `map_glb.c`, `game_map.c` | Static oriented boxes, map placement, staging, activation, rollback and release |
| Game `fragments.cpp`, `fragments.h` | Current private qu3e scene, solver scaling, rigid bodies, spray queries, collider inspection and cleanup |
| Game `station.c`, `station.h`, `burrlings/gibs.c`, `burrlings/gibs.h` | Hit and animation timing, spawn poses and velocities, visual fade, blood and scene submission |
| Game `burrlings/` — `fracture.py`, `gib_shapes.py`, `export.py`, `assets/gibs/` | Fracture authoring, local pivots, generated geometry data and original part libraries |
| Game `collider_overlay.c`, `shaders/colliders.frag`, `check.c`, `physics_check.c`, `art/collider_reel.py` | Live shape readback, keyboard toggle, measurements, recordings and regression tests |

## 2. Preserve this behavior during migration

| Feature | Second Shift reference |
| --- | --- |
| Handoff | Briar, Ripsaw, Hoarfrost and Nightbloom play `Burst` for four frame intervals at 30 fps. Swap to fragments at the end, once per accepted hit. Keep the separate `Death` clip available. |
| Rigid pieces | Two shell halves, two crowns, two fangs, two forelegs and one eye. Eight freely rotating boxes use 87% of each local full dimension. Eye radius is half the local X extent, about 5.55 cm. |
| Motion | Two 120 Hz substeps per 60 Hz game tick. Copy gameplay gravity, currently −18 m/s² on Y. The existing solver uses 10 iterations and a private length scale of 16. Keep external values in metres, seconds and radians. |
| Contact | Scenery is solid from release. Allow 0.1 s for initially overlapping pieces to separate before mutual collisions. Eye restitution/friction are 0.55/0.36. Other pieces use 0.32/0.75. Angular damping is 0.68. |
| World | Static map colliders plus the canteen tabletop and turbine hall wall panel. Effects cannot push actors, stop gunfire, change objectives or trigger sensors. Moving doors currently do not participate. |
| Spray | 144 drops, 22 jets and 16 sparks per burst. Trace moving particles against the nearest fixed surface. Preserve variant colors and correctly oriented stains on walls and slopes. |
| Lifetime | Bodies expire individually within two seconds. Rendered pieces shrink during the fade while their colliders remain full size. Pause freezes simulation. Restart clears active effects and restores targets. |

Use these as **game settings and regression fixtures**. Keep creature names, the eye selection, the 87% fit, station coordinates and effect colors out of Fieldwork.

## 3. Ownership and public API

| Fieldwork owns | RogueShooter owns |
| --- | --- |
| Reusable local shape definitions, fitting, compound mass and inertia, body poses, collision filters and queries | Which meshes are fragments, per-part fit overrides, release pose, hit strength, spin and random seed |
| Optional cosmetic physics scene, bounded slots, generation-checked IDs, expiration, pose sampling and debug primitives | Animation transitions, gameplay consequences, blood simulation and materials, fade curves, camera and input bindings |
| Static geometry ingestion, additional effect-only colliders and lifecycle operations | Authored map details, selection of participating surfaces and the existing B shortcut |

Expose C11 data and opaque handles through exported headers. Keep qu3e types, allocator details and unit conversions private. Use a renderer-independent shape descriptor shared by the importer, solver and inspector. Reuse existing vector, pose and allocation conventions. Distinguish full dimensions in the API from half extents in the solver.

| Proposed API family | Contract |
| --- | --- |
| `fw_part_colliders`, `fw_collider_fit` | Read immutable part-local shape metadata or fit a requested primitive from local bounds. Make CPU data accessible to headless tests. |
| `fw_debris_create`, `fw_debris_add_static`, `fw_debris_destroy` | Create an isolated scene with explicit gravity, timestep and budgets. Copy placed static shapes and optional extras. Release all owned resources. |
| `fw_debris_spawn` | Accept an array of fragment descriptors. Each includes a stable caller key, local shapes, initial world pose, linear and angular velocity, material, filters and lifetime. Return a burst ID and status. Copy inputs before returning. |
| `fw_debris_step`, `fw_debris_sample`, `fw_debris_trace_static` | Step once per fixed substep. Enumerate live members by key, sample previous/current transforms and return nearest segment hit with position, distance and normal. |
| `fw_debris_visit_shapes`, `fw_debris_remove`, `fw_debris_clear` | Enumerate actual placed shapes including compound children. Invalidate stale handles on removal, expiry, restart and scene replacement. |

A generic caller should be able to express the handoff this simply. The calls below are illustrative.

```c
// Once when Burst finishes. Build the descriptors from the posed pieces.
fw_debris_burst_id_t id = {0};
if (fw_debris_spawn(scene, pieces, count, &id) == FW_DEBRIS_OK)
    effect->burst = id;
// A cosmetic allocation failure must never cancel the kill.

// Once per unpaused fixed tick, shared by every active burst.
for (unsigned step = 0; step < 2; ++step) {
    fw_debris_step(scene);
    update_all_spray(scene, 1.0f / 120.0f);
}
```

## 4. Implementation sequence

### A. Extract the rigid-body backend

- Introduce a shared internal body builder. Accept an explicit motion type, rotation locks, orientation, angular velocity, damping, mass or density, friction, restitution and an array of local shapes. Preserve existing `fw_physics_box`, character, sphere and zero-initialized descriptor behavior. Existing dynamic boxes must remain rotation-locked.
- Start with oriented boxes and spheres. Attach multiple primitives to one body with local offsets and rotations. Compute collective mass, center of mass and inertia. Preserve the visual pivot when the center of mass is offset. Test an asymmetric two-box foreleg under spin.
- Move small-object scaling into the backend. Convert positions, dimensions, gravity, velocities, queries and reported hit distances consistently. Keep angular units unchanged. Verify that a given impulse produces the documented velocity change at both unit scales.
- Keep authoritative gameplay stepping under the existing host/worker publication contract. No game callback should inspect live solver objects during an in-flight solve.

**Exit test** — A free box tumbles, a legacy box stays upright, an eye rolls and an offset compound rotates around its center of mass without the mesh drifting.

### B. Add part-local collision authoring and fallback fitting

Use a direct child mesh under a named rigid part. The parent determines ownership. The suffix identifies a shape within that part. The proposed importer should accept this Blender hierarchy.

```text
ForeL
  COL_BOX_Upper
  COL_BOX_Lower
Eye
  COL_SPHERE_Core
Husk0
  COL_BOX_Shell
Husk1                 (no helper, automatic fit)
```

1. Classify helper nodes before both passes of `part_decode`. Exclude them from visible part counts, materials, render bounds, draw batches, picking and socket discovery. Preserve ordinary mesh nodes and child Empty sockets. Keep the map importer's existing conventions separate.
2. Use mesh-local rest geometry in metres. Apply the helper's parent-relative transform exactly once. Keep the imported part pivot, helper offset and rotation. Preserve the root placement separately for assembly or release. Follow Blender's Y-up GLB conversion. Bake valid box scale, require uniform sphere scale and reject shear, invalid dimensions and unsupported transforms with an asset and node diagnostic.
3. Prefer all valid authored children together. If none exist, fit the requested fallback to the union of the visible part's rest-position primitives. Use the local min/max midpoint and full dimensions. Compute bounds once at import. Permit an explicit opt-out for effect meshes. Malformed explicit helpers must produce a diagnostic rather than silently changing shape.
4. Retain data past scratch release. Deep-copy metadata like sockets in `renderer_parts.c` and provide a CPU-only decoding path. Store values or stable IDs inside simulation state. Validate duplicate names, missing parents, excessive counts, degenerate geometry and nonfinite values.
5. Update the game exporter. `fracture.py` generates temporary objects at Burst frame 4, then deletes them. Give artists a persistent helper collection keyed by breed and fragment name in the source scene or a companion Blender file. Copy matching helpers into the generated part's local frame after pivot recentering, include them in the selected GLB export, and leave originals intact. Update `gib_shapes.py` and `gib_bake.py` to exclude helpers from visual node lists and the portable explosion animation. Preserve the cut-face overlap validation.

**Exit test** — Export an example foreleg with two boxes. Both move as one body. Changing a helper updates the overlay after re-export. Removing both restores automatic fitting. Existing libraries without helpers retain their visual output.

### C. Implement the cosmetic scene and burst lifecycle

- Build the scene during candidate map preparation. Copy collider geometry with the placement transform, including rotated ramps and extra trim. Stage host resources in `candidate->host` using candidate storage. Activate only after success. Clean up on failed preparation, normal release, restart and map replacement. Keep the previous map usable on failure.
- Use fixed-capacity pools with explicit limits for bursts, bodies and shapes. Initially provision the game for at least four simultaneous nine-piece bursts plus their compound children. Reserve all pieces atomically or return a capacity error. Continue gameplay and allow spray alone on overflow. Avoid allocations in steady-state stepping. Report counts and high-water marks.
- Resolve spawn overlap per burst. Suppress only same-burst pairs during the grace period, preserve scenery and unrelated burst collisions, and refresh broad-phase eligibility at expiry. Avoid assigning one finite collision-layer bit per fragment. Skip idle solves.
- Keep cosmetic resources outside the checkpoint image. Clear effects and invalidate host references on restore or timeline discontinuity. Never store pointers to game-owned bursts, renderer data or callbacks in persistent simulation records. Retain runs without checkpoint or rewind opt-in.

**Exit test** — Concurrent bursts expire independently, stale IDs fail safely, a paused scene does not advance, a failed spawn leaks nothing and a restarted map contains no old debris.

### D. Move inspection into Fieldwork and migrate Second Shift

- Build a reusable debug draw path from live or published collider snapshots. Compose body and local shape transforms. Support multiple shapes per body, perspective and orthographic views, and explicit overflow reporting. Remove the game shader's fixed 36-shape assumption. Preserve the mint box, dashed rear edges and gold sphere option. Keep drawing and data collection off by default.
- Replace `FragmentWorld` incrementally behind the game adapter. Compare seeded captures before deleting the old solver. Preserve `station.c` hit timing, shot direction, Overcharge, optional targets, tickets and room progression. Keep the two small trim surfaces in game data. Use static segment queries for spray and separate solid lifetime from visual scale.
- Remove direct qu3e includes, vendor include paths and game-side scene management. Keep the public C++ linker requirement where needed. Leave the standalone study and portable bake working. Retire only the game runtime's redundant geometry generation once imported bounds and release pivots match.
- Keep B as the game's toggle and respect remapped actions. Update the sheet renderer to enumerate every child collider and label real dimensions. Supply an opt-in compound foreleg example alongside the unchanged nine-shape baseline.
- Wire new sources, public headers and shaders into Fieldwork's `Makefile`, SDK export, hot reload and packaging. Update `docs/mesh-parts.md` and the game README. Demonstrate a headless crate breakup using the same API with no Burrling assets or naming rules.

**Exit test** — The public SDK builds a separate C client. The game contains no qu3e access. Capture all four variants, the compound example and the crate. Overlay on/off produces identical simulation traces.

### E. Extend authoritative bodies and additional shape types

Deliver these as separate changes after the first migration passes. Share descriptors and backend code with the cosmetic scene.

1. **Gameplay rigid bodies.** Expose opt-in free rotation and compounds through entity creation. Audit single-shape assumptions in `fw_body_t`, fixed queries, support radius, fit tests, contact reporting, sensors, removal, debug snapshots and checkpoint visitors. Specify body-level enter/exit semantics when several shape pairs overlap. Publish orientations and angular velocities safely in both physics modes.
2. **Oriented capsules.** Add `COL_CAPSULE_*` with a documented local axis, radius and total height. The inspected backend has upright character-specific behavior. A general capsule needs rotated bounds, mass and inertia, ray queries, narrow-phase pairs and debug drawing. Keep character movement and slope rules isolated.
3. **Convex hulls.** Add `COL_CONVEX_*` after selecting and documenting a supported solver path. The inspected qu3e fork lacks a general hull shape. Evaluate native hull support against an explicit compound approximation. Record cost, licensing and platform impact. True hull support requires deterministic cooking, validation and limits, inertia, broad and narrow phase, queries, debug edges and storage relocation. Label approximations honestly. Reject unsupported requests with actionable diagnostics until implemented.

For checkpointed gameplay, follow `Fieldwork/AGENTS.md`. Use level-owned allocation and registered references, update the native world visitor for every new link including reusable pooled storage, and test relocation with the old reservation occupied. Preserve save/load, rewind, replay, input capture and failed-load rollback. Advance the restored world for at least another tick. Cosmetic cleanup must not reset authoritative state.

## 5. Verification and handoff

Add an engine `test-debris` target and include it in the normal test suite. Cover malformed imports, helper filtering, pivot transforms, compound contacts, slopes, simultaneous bursts, grace-period expiry, capacity exhaustion, stale handles, restart and allocation balance. Exercise both inline and threaded gameplay. Measure idle and peak frame cost and compare repeated seeded runs on the same build. Compare cross-build behavior using tolerances for contact timing, position and orientation, and document any intentional differences.

```sh
# Existing engine checks, run from the parent of both repositories.
make -C Fieldwork test-api test-parts test-spheres test-solid-contacts test-maps
make -C Fieldwork test-checkpoint test-module test-editor
make -C Fieldwork test-debris  # new target to implement

# Rebuild the SDK and rerun the baseline game commands above after migration.
make -C RogueShooter/second-shift/burrlings verify
make -C RogueShooter/second-shift OUT=build/debug-debris \
  SDK=../../Fieldwork/build/debug-debris colliders
make -C Fieldwork MODE=release DHOP=0 OUT=build/release-debris fieldwork
make -C RogueShooter/second-shift OUT=build/release-debris \
  SDK=../../Fieldwork/build/release-debris physics-check check package
```

Use a fresh game output directory for the final package. The game capture and package targets write to shared `examples/` and archive paths. Preserve baseline copies first. The viewer verification target regenerates portable clips. The standalone viewer build currently assumes the default debug SDK, so rebuild that SDK too if you run the viewer. Use a graphics session for GPU and editor checks. Report any skipped test and its actual blocker.

### Final acceptance checklist

- [ ] All four original variants still release nine rigid pieces. The eye rolls, shells tumble, Ripsaw falls off the table and Hoarfrost spray reaches the visible wall panel.
- [ ] The two-box foreleg demonstrates one body with two local shapes. Blood, spark, jet and stain meshes receive no rigid bodies. The crate proves the public API works outside Second Shift.
- [ ] B shows the solver's shapes during motion and fade. The artist can change a helper without changing game code. No helper enters normal rendering.
- [ ] Both game routes, services, pause, restart, map rollback, ownership and checkpoint regressions pass. The packaged game launches with all required assets and shaders.
- [ ] Deliver the engine and game changes separately, identify their build dependency, attach before/after captures and measurements, and report the status of each milestone. Explicitly list any remaining limits on authoritative bodies, capsules and convex hulls.
