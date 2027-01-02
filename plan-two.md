# Plan Two

Implement the fixes and polish first, then evaluate the Frontlight Arcade experiments separately.

## 1. Fix input reliability — Lord of the Forest

Investigate the reported loss of mouse control when the cursor leaves the game area. Check capture and focus handling, then fix the confirmed cause.

Success check: mouse controls remain reliable during gameplay and recover correctly after switching away and returning.

## 2. Improve gameplay and player identification

- **Double D Bounce:** Start all players on a larger platform. Add an aura around the locally controlled character so it’s easy to identify. Make nameplate backgrounds slightly more transparent while keeping names readable. Preserve the game’s overall look.
- **Disc Arena:** Blend walking and throwing so characters can throw naturally while moving.
- **Nerfwar:** Give darts physical collisions and lightweight, foam-like behavior, including believable ground bounces.

Success checks: the controlled player is easy to spot, movement and throwing work together, and darts collide and settle consistently.

## 3. Rework visual presentation

- **Disc Arena:** Improve the lighting; make the half-sphere deeper, rounder, and less visibly faceted; improve explosion and shield effects; rework the UI into a cohesive, polished design.
- **Lord of the Forest:** Prototype sprite-based graphics for the UI around the birds, replacing the current geometric-looking treatment.
- **Frontlight Arcade:** Rework the UI while preserving the parts of the game that already look good.

Success check: effects communicate clearly during gameplay, labels remain readable, and each game’s UI feels intentional and consistent.

## 4. Run the Frontlight Arcade experiments

Keep each experiment independently switchable so its appearance and performance can be compared with the current game.

- **Ragdoll deaths:** Prototype ragdoll physics for enemies and other characters when they die. Evaluate how it looks and behaves when several deaths happen together.
- **Interactive sand:** Inspect how Concourse uses **Fieldwork Surface Layer**, then prototype footprints and grenade explosions affecting the sand.
- **Performance comparison:** Measure the same scene with sand effects disabled and enabled. Record frame times, spikes, physics cost, and memory use, including a busy scene with many footprints and explosions. Compare ragdolls separately, then both experiments together.

Use the measurements to decide whether each experiment is worth keeping and what limits or optimizations it needs.

## Validation and scope

Use focused checks and worker physics. Follow Fieldwork’s testing instructions and quiet runner; standalone scripted checks must use `FW_TEST_OFFSCREEN=1`. Keep automated checks and captures off the desktop, and reserve game launches for an explicit request.

**This Is Not a Ripoff:** No changes requested.
