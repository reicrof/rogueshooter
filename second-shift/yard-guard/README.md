# Rogue Shooter · Yard Guard

Four enemy motion studies for the sky railway. These run in a separate Fieldwork viewer. The original map, encounter controller, and enemy roster are unchanged.

![Four studies rendered in Fieldwork](lineup.png)

## Watch or edit

- **yard-guard.mp4** shows the four attacks in the actual map, with synthesized timing cues. Each shot runs four seconds.
- **yard-guard.blend** is an editable blocking pass in Blender 4.0. Press Space to play all four studies together at 24 fps. Each collection has a root and rigid parts with local pivots. Select a part and open the Dope Sheet to adjust the beats. The Hound travels forward, then resets at the loop boundary.
- **yard-guard.glb** contains the rigid meshes at rest for the Fieldwork parts loader. **pulse.glb** holds the warning ring. The viewer animates the parts in code. The film's sound, captions, lamp flashes, and floor effects are separate from the Blender blocking pass.

## Encounter ideas

| Enemy | Warning | Suggested player response | Moving parts |
|---|---|---|---|
| Baggage Hound | The empty baggage tug backs up and opens its jaw. Its beacon flashes twice. | Sidestep after it commits. A missed charge leaves the engine exposed. | Roll the wheels together by distance travelled. Hinge the bumper once. |
| Droplight | Two pools of light meet under the hook. | Leave the circles. Fire at the winch while it reels the hook in. | Tilt both lamps on one axle. One extension value drives the cable and hook. |
| Turnstile | The red signal blinks twice. The arms wind back. | Jump the low sweep or stand outside its reach. | Rotate all three arms as one piece. |
| Bellman | The conductor rises and the brass clapper swings to one side. | Shoot the exposed clapper before it rings to prevent a call for more Inspectors. | Bob and lean the body. Swing the clapper on one pivot. |

The viewer demonstrates the warnings and attacks. Damage, collisions, interrupt windows, enemy decisions and reinforcement spawning are design proposals.

## Run from the Rogue Shooter workspace

With the same Fieldwork SDK and dependencies as Rogue Shooter, use `zig build run-yard-guard`. Left and right arrows select a study. Space pauses or resumes it. Esc closes the viewer. The viewer is silent.

The `art` target uses Blender to regenerate both GLBs and the Blender file from `models.py` and `poses.py`. Save hand edits to a separate file first. The `movie` target uses FFmpeg, Python 3 and the Ubuntu Medium font to rebuild the contact sheet and the film from GPU captures. The frame sequence goes into `second-shift/build/guard-reel`.

In `study.c`, the four pose functions take elapsed seconds. Each emits a short list of part transforms. For a playable version, drive these functions from each enemy's attack timer and attach gameplay events to the same beats.
