# Automatic outdoor light spill in Fieldwork

Implement automatic outdoor lighting for enclosed spaces in the sibling [Fieldwork engine](../Fieldwork/). Use the connected Foundry and Blackout room as the demonstration. Read [Fieldwork's project instructions](../Fieldwork/AGENTS.md) before starting. Paths below are relative to that checkout.

## What the player should see

With the flashlight off, Blackout is almost dark apart from the amber work light and existing guide lights. Pressing **L** opens the sliding door. Cool, diffuse outdoor light first appears beside the exposed jamb, spreads across the floor and nearby objects, and becomes visible in the haze. Light falls off deeper into the room. Closing or reversing the door reverses the effect immediately. Walking across the threshold never switches the entire view between lighting states.

When the sun has a clear path through an opening, it also produces a distinct sunlit patch and a shaft in participating media. **The current Foundry sun is too steep to clear the lintel.** Keep that angle for the demo. The soft spill must work even in shade. Use a separate low-sun fixture to prove direct lighting.

## Contract for games

- A game can submit an ordinary map and moving opaque geometry with `scene->environment == NULL`. No interior box, portal marker, lamp, door ID, custom shader or per-frame lighting call is required. Test this path independently of Foundry.
- Preserve environment precedence in `src/fieldwork/renderer_lighting.c` (`gpu_lighting`). Use the supplied environment when present, otherwise the map sun and engine daylight defaults as applicable. An authored sky or sun color can still set the mood. Bake visibility separately from color so changing the lighting needs no rebake.
- Keep existing explicit interior settings usable as an artistic override. Define precedence so automatic and authored attenuation never darken the same contribution twice. Provide a way to disable automatic lighting for comparison and compatibility.
- Light existing fog, steam, smoke and grenade clouds according to their density. Clear air stays clear. Games still control whether a medium exists. Preserve emissive effects, local lights and deliberately shaped godrays.

## Implementation sequence

### 1. Establish a baseline and a small independent fixture

Keep the current exterior lamp available in a test or comparison mode. Record matched images for closed, partially open and open poses from inside and outside. Follow the [existing door benchmark](../Fieldwork/docs/volume-performance.md) for the baseline.

Build a small generated map with an exterior, a roofed room, a thick doorway and a sliding opaque box. Use the normal map and rigid draw APIs. Give it no lighting metadata. Include a sealed adjacent room to catch leaks. This fixture should keep working when translated, renamed or rendered from the other side.

### 2. Derive sky visibility from static geometry

Start with a deterministic, coarse 3D field of sky visibility. Prototype at 0.5 m spacing, then measure the quality and memory tradeoff. Build once during map preparation or upload. Use the common rendered triangles for GLB and generated maps in `src/fieldwork/map_internal.h` and `renderer_map.c`. Investigate reuse of the triangle index in `surface_internal.h`. Invisible collision helpers must not block light.

1. Conservatively identify solid boundaries, including thin walls. Sample a fixed set of directions toward the sky from free cells. Estimate exposure from unblocked directions. A flood fill from outside alone would classify every room with an open door as outdoors.
2. Find bounded openings between sheltered and exposed regions. Start with rectangular gaps in walls and roofs. Validate paths through the full wall thickness. Display inferred openings and exposure in a debug view before tuning appearance.
3. Separate the contribution through each movable opening from the remaining static visibility. One practical approach is to divide a gap into small patches and precompute which nearby cells can see each patch, weighted by its apparent area and exterior exposure. Retain incoming direction where useful for surface normals. Include each path once. A fully closed opening must contribute zero even though the static bake saw an empty doorway.
4. Store only useful regions or use an explicit memory cap with a safe fallback. Avoid a dense allocation spanning an entire sparse world. Keep immutable data in map space, apply placement origins, and isolate dynamic state per placement. Release and invalidate resources on replacement, editor reload and unload. Report bake time, peak scratch, persistent CPU and GPU bytes separately.

A 16 × 6 × 21 m region at 0.5 m spacing contains 16,128 cells. A single R8 channel uses about 16 KiB. Directional data, opening weights, padding and temporary buffers are extra. Measure the full level before choosing a storage format.

### 3. Account for moving geometry

Find opaque rigid geometry intersecting each opening using the submitted, interpolated render pose. Evaluate coverage before camera culling so a door behind the camera still casts a shadow. Use broad bounds to select candidates and the actual panel projection to determine coverage. Do not read Foundry's door switch or infer openness from elapsed time.

Update only affected patches and nearby cells when coverage changes. Preserve **which side** of the gap is exposed. A single brightness multiplier for the entire room loses the moving edge. Use fractional coverage to prevent stepping. Keep the result consistent across multiple views, reload, rewind and camera cuts. Never advance simulation from a render callback.

Start with opaque sliding panels. Document limitations for arbitrary moving occluders away from the opening, transparent materials, overlapping map pieces and destructible walls. Full multi-bounce global illumination is outside this first implementation.

### 4. Use one lighting model for surfaces and air

| Contribution | Implementation |
| --- | --- |
| Diffuse sky | Sample the same world-space visibility field on maps, rigid bodies, characters and media. Shade surfaces using the incoming direction and normal. Keep the exterior at its existing brightness. Prevent filtered samples from bleeding through walls. |
| Direct sun | Reuse the existing sun depth pass in `src/fieldwork/renderer_shadow.c`. Separate ambient attenuation from direct visibility in `shaders/lighting.glsl`. Do not suppress a verified sunlit point merely because it is indoors. When shadows are disabled or out of range, avoid admitting unshadowed sunlight into sealed rooms. |
| Volumetrics | Reuse `shaders/fw_volume.glsl` and `src/fieldwork/renderer_volumes.c`. Add scattering from the field once per density sample, preserve extinction and emission, and reuse existing sun visibility for shafts. Keep half resolution and depth-aware reconstruction. Benchmark a bounded integration interval for uniform haze before enabling the current 24-step sun path over a whole room. |
| Other lighting | Keep local shadow selection, flashlight, work light, emissive materials and reflection probes independent. Check outdoor distance haze separately so removing the old interior box does not wash out the room. |

Share the sampling logic across shaders. Preserve fast paths when the field is absent or irrelevant. Check shader resource bindings, sampler counts and uniform layouts on Vulkan and Metal, including custom volume shaders. Avoid a new shadow pass or a synthetic spotlight per opening.

### 5. Switch Foundry to automatic lighting

In `src/rooms.c`, replace the default blue range spotlight and manual Blackout interior box with the automatic path. Keep the room haze, real sliding panel, always-on industrial light and **F** flashlight throughout Foundry. Preserve the connected level and existing door controls. Review the lamp housing, marker and validation in `tools/build_concourse.py` and `src/rooms.c` so the final map and comparison mode agree.

Update `tests/spotlights.h` to check the intended light set per mode. The old benchmark expects three shadowed spots. Automatic mode should retain two with the flashlight on and consume no exterior shadow tile. Keep the original three-light checks for the reference mode.

## Acceptance checks

- Compare identical poses with outdoor diffuse contribution enabled and disabled. Measure interior floor, haze and sealed-room regions independently. With the sun blocked, closed-door spill should match the control within image noise. Integrated spill should grow from closed to half to open, with the brighter side following the exposed jamb. Verify the reverse motion and a mid-travel reversal.
- In the low-sun fixture, move the sun and an opaque blocker. The floor patch and volumetric shaft must agree with the shadow. Verify that a room with no medium still receives surface lighting.
- Check thin walls, a roof opening, two independent openings, a covered outdoor area, a translated map and a moving prop. Check a view looking away from the door. Inspect motion for light leaks, abrupt changes, flicker and stale updates.
- Capture the flashlight, amber beam and grenade smoke together. Verify no dropped volumes, missing shadows or double scattering. Compare unaffected outdoor views and the gallery's two godray shapes against the baseline.
- Run focused checks from Fieldwork using the quiet runner, one invocation at a time. Add tests for the new behavior. Follow the checkout's checkpoint, editor and sanitizer guidance for the files touched.

```sh
python3 tools/test_quiet.py test-maps test-rooms test-spotlights test-volumes
python3 tools/test_quiet.py test-pbr test-hdr
```

Use worker physics. Keep tests and captures offscreen. If offscreen startup fails, report it without a desktop retry.

## Benchmark on the MacBook Neo

Measure before optimizing. Extend the existing offscreen door harness with matched variants in the same release build. Keep the flashlight and industrial light on, camera paths identical and all unrelated settings fixed.

| Variant | What it measures |
| --- | --- |
| Current three lights and manual interior | Visual and performance reference |
| Manual interior without exterior lamp | Cost recovered by removing the lamp |
| Automatic lighting on surfaces only | Field updates and surface shading with existing local volumetrics intact |
| Automatic lighting on surfaces and in air | Full replacement and incremental atmospheric cost |

Existing reference commands follow. Add and document a variant selector in the harness.

```sh
FW_TEST_OFFSCREEN=1 DHOP=0 make bench-volumes ARGS="offscreen door"
FW_TEST_OFFSCREEN=1 DHOP=0 make bench-volumes ARGS="offscreen door outside"
```

Use Metal, 1080p HDR, PBR, probes, bloom, 960 × 540 volumes and 256 × 256 local shadow tiles. Warm up one cycle, measure twelve, and alternate variant and view order over four rounds. Collect median and p95 frame times for closed, opening, open and closing, plus paired differences. Keep image readback outside timing. Record the build, device, power settings and any dropped effects. Measure cold load and steady-state cost separately.

The [recorded three-light run](../Fieldwork/docs/volume-performance.md) measured 5.997 ms median and 8.237 ms p95 inside with the door open. Rerun the baseline alongside the new implementation. Earlier estimates for automatic lighting are speculative. Report measured results and visual compromises, including any regressions outside Blackout. If the Neo is unavailable, identify the missing measurement explicitly.

## Handoff

Deliver the engine changes, Foundry demonstration, focused regression tests, matched images, benchmark table and short engine documentation covering defaults, overrides and limitations. Explain which geometry is inferred, how moving occluders are handled and where the approximation fails.
