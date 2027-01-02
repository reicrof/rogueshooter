# Plan Three

Address the reported rendering, loading, and alignment problems first, then improve each game's effects and UI. Treat Neon Rush as a complete visual rework against the original Unity version. Keep the Quick Play thumbnail issue as a separate investigation.

## 1. Separate investigation — Quick Play thumbnails

- **Reported sequence:** Open the Quick Play game-selection menu, switch away with Alt-Tab, then return. All thumbnails appeared blank.
- Reproduce the problem and investigate thumbnail rendering and resource handling when the application loses and regains focus.
- Fix the confirmed cause without assuming that it is related to any individual game's rendering problems.

Success check: thumbnails remain visible or recover correctly after repeated switches away from and back to the menu.

## 2. Outrace the Sun

- **Distant lines:** Fix the aliasing and moiré shimmer visible in the distance.
- **Wheel rotation:** Correct the wheels' rotation axes relative to the car.
- **Car effects:** Rework the effects around cars; the current treatment looks like plain geometry.
- **Black sky:** Compare with the original Unity version and restore the intended sky appearance. The user suspects that the original sky was not black; this comparison still needs verification.
- **Sound effects:** Compare the current sounds with the Unity version and restore the intended assets or playback behavior where differences are confirmed. The reported mismatch is not yet verified.

Success checks: distant lines remain stable in motion, wheels rotate correctly, the car effects look polished, and the sky and sound effects match the intended reference.

## 3. Roulette

- **Game title:** Verify the original Russian name and correct the naming discrepancy.
- **Camera:** Aim lower and center the character's head in the frame.
- **Gun/barrel asset:** Use the intended asset and restore the missing barrel rotation described during the playtest.
- **Card-draw area:** Reduce the background opacity.
- **Reverse card:** Investigate and correct the reported defect. The playtest did not establish whether the problem is its appearance, behavior, or both.
- **Gun holding and shot reactions:** Fix the gun floating when someone gets shot. Explore a custom gun-holding animation and check that the gun stays correctly positioned throughout the relevant animations.
- **Background snow:** Improve the snow so its appearance and motion feel more natural.

The rest of the game was considered fine; keep the work focused on these items.

Success checks: the camera frames the head correctly, the intended gun asset rotates and stays attached appropriately, the card area is less opaque, the reverse card is corrected against its intended design, and the snow looks more convincing.

## 4. Tank Rumble

- **Slow loading:** Measure the unusually long load, identify the bottleneck, and reduce the delay.
- **Lag spike:** Investigate the reported gameplay hitch and measure its cause. Do not assume it shares a cause with the slow loading.
- **Image transparency:** Fix the black backgrounds around images where transparency is intended.
- **Fire effects:** Rework their visual appearance.
- **UI circle:** Explore a sprite-based graphic to replace the current geometric treatment.
- **Overall UI:** Rework the interface into a cohesive, polished design.

Success checks: loading and frame-time measurements show the effect of performance fixes, transparent images have no unwanted black backgrounds, and the fire effects and UI form a consistent visual presentation.

## 5. Ford War

- **Outer-circle lines:** Investigate overlapping-looking strokes and unwanted brightness buildup. Additive blending was suggested as a possible cause during the playtest; verify the geometry and blending before choosing a fix.
- **Colors:** Move toward a brighter, vibrant HDR neon appearance.
- **Large laser appearance:** Rework the beam effect.
- **Laser origin:** Correct the beam's position so it emerges from the ship's intended firing point rather than appearing offset to the side.

Success checks: circle outlines remain clean without distracting overlap artifacts, the scene has the intended neon intensity, and the laser looks convincing and remains aligned with the ship as it moves and turns.

## 6. Neon Rush — complete visual rework

Use the original Unity version as the visual target for the entire pass.

- **Helmet:** Match the original Unity helmet's appearance as closely as possible.
- **Arena:** Rework its appearance to match the Unity reference.
- **Trails:** Rebuild the trail effect to match the original game's look and motion.
- **Neon presentation:** Restore the bright, vibrant neon character through the colors, lighting, glow, and effects.
- **Overall consistency:** Review the helmet, arena, and trails together against equivalent views of the Unity version so the result feels like the same game.

Success check: a comparison with the Unity reference demonstrates a close visual match across the helmet, arena, trails, and overall neon presentation.

## Deferred and unchanged games

- **Pachi Pachi:** Deferred until a later playtest; no feedback recorded yet.
- **Quick Tab:** Looked fine; no changes requested.

## Validation

Follow [the project's testing guidance](AGENTS.md) and, when testing the engine, [Fieldwork's instructions](../Fieldwork/AGENTS.md).

- Prefer focused checks and targeted sanitizer checks. Use worker physics; compare with single-threaded physics only after a multithreading issue appears.
- Run Fieldwork checks through its quiet runner from the engine checkout. Set `FW_TEST_OFFSCREEN=1` for standalone scripted runs with the current SDK.
- Keep automated tests and frame captures off the desktop. If offscreen startup fails, report the failure without retrying visibly.
- Run arcade games or launch a visible preview only when explicitly requested. Run network checks only if network files change.
- Record before-and-after loading and frame-time measurements for Tank Rumble, and compare reference-dependent visual and audio changes against the original Unity material available locally.

This file records planned work. The reported bugs and suspected causes have not yet been reproduced or confirmed.
