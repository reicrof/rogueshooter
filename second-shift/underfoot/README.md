# Underfoot

Four minion studies for Rogue Shooter. These are visual prototypes running in the actual station with combat suspended. The video shows the warnings and movements. Their attack effects and AI are proposals.

[Watch the four packs](underfoot.mp4)

![Cinderkit, Ragwing, Burrling and Guttermaw](lineup.png)

## Encounter ideas

| Creature | Typical group | Warning and counterplay |
|---|---|---|
| Cinderkit | 3–4 on the platform | The lead kit crouches with its brush raised. Sidestep the staggered pounces or catch the pack in a line. |
| Ragwing | 4–5 by the quay | Its wings hold still for a beat before the dive. Shoot when it glides or move across its path. |
| Burrling | 3–4 on canteen tables | The twig legs fold under its seed. It springs forward, then needs a moment to uncurl after landing. |
| Guttermaw | 3–5 on the turbine floor | The mouth lifts and flares before a short lunge. Backpedal or step across it. A bite could briefly slow movement. |

Start with low health, brief attacks and generous hit volumes around the body. Reserve the warning glow for a readable target. Avoid stacking more than two simultaneous attacks in the first encounter. The small sizes are approximate full-size examples measured at rest. The viewer mixes in smaller individuals.

## Files and playback

- Open **underfoot.blend** in Blender 4.0 or later and press Space to play the four-second motion loops. Each creature has one mesh and three or four editable shape keys. The GLB contains the neutral meshes and their morph targets. Animation timing comes from the viewer.
- From the Rogue Shooter repository root, run `zig build run-underfoot`. The viewer uses the same SDK as Rogue Shooter. Use the arrow keys to change packs, Space to pause, and Esc to close. The synthesized sounds and labels are in the video only.
- **study.c** demonstrates timed movement, blending and a shared instance batch for each pack. **closeup.frag** adds local shadow and light around the small ground creatures in the study viewer. The regular map and its renderer are unchanged.
- The `art` target rebuilds both model files from **models.py** and replaces the supplied Blender file. Save edits separately. The `movie` target uses FFmpeg, Ubuntu fonts, and **reel.py** to make the video and lineup from Fieldwork GPU captures.
