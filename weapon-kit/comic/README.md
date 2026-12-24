# Outpost 07 · The crossing

[Watch the crossing](../examples/crossing/crossing.mp4) · [Compare five styles](../examples/crossing/studies.jpg) · [Original outpost capture](../examples/outpost/outpost.mp4) · [Wireframe](../examples/outpost/wire.png)

From the RogueShooter root, run `make -C weapon-kit comic`. This Linux/Vulkan target uses the [Fieldwork engine SDK](../INSTALL.md), SDL3 and glslc. If the SDK hasn't been built, run `make -C ../Fieldwork fieldwork` first. The four GLBs are supplied. Blender is optional.

Start at the crossing in **Kiln**. Drag past the signal keeper and switch styles to compare the same pose. Press **V**, **B**, then **M** to see a heat band run along the shotgun during the upgrade. Press **F11** to inspect the triangles while the model turns.

## Meridian

Run `make -C weapon-kit lever` to open the [single-shot pistol](../examples/meridian.jpg) on the turntable. Press **N** three times, pausing to try **Space** after each upgrade. The pistol folds into a lever-action carbine, then gains a scope and finally becomes a heavy sniper rifle. [Watch the recording](../examples/meridian.mp4).

**Z** on either scoped form opens a magnified view of the scene. Drag to pan, then press **Z** to lower the scope. The lens changes the camera field of view and adds a circular reticle in the post shader. Changing ranks exits the lens to show the morph. The [recipe guide](../README.md#meridian) lists the thresholds for individual upgrades.

## Astral

Press **X** in either scene. Use **H** to hide the interface, **V** to examine the weapon and **Tab** to change locations. **0** still resets the view. [Watch the merge and both scenes](../examples/astral/astral.mp4) · [Desert outpost](../examples/astral/yard.png) · [Weapon Forge](../examples/astral/forge.png)

![The Astral view of the rail crossing](../examples/astral/crossing.png)

- [nebula.glsl](nebula.glsl) draws clouds and several layers of stars around a pale opening in the sky. The floating rocks and observatory are procedural sky silhouettes. They follow the camera's viewing direction in the world and frame the model on the turntable.
- [astral.glsl](astral.glsl) shades the 3D meshes. It uses metal, wood, glass, shadow visibility and light direction to separate the planes of each object. The glow follows the keeper's lantern and the lights on the model. The window bars are aligned with the crossing's existing six-pane bays.
- [stardust.glsl](stardust.glsl) adds a halo around marked lights. Astral uses the sign of the depth channel to flag those light sources. The bright sky is excluded from the halo. The final layer of fine grain stays fixed to the screen.

## Storybook

Press **9** to try Storybook. **H** hides the interface and **I** lifts the pencil lines from the washes. Use **Tab** to change sets or **V** for a weapon close-up. [Watch the Forge merge and both sets](../examples/storybook/storybook.mp4) · [Desert outpost](../examples/storybook/yard.png) · [Weapon Forge](../examples/storybook/forge.png)

![Storybook at the rail crossing](../examples/storybook/crossing.png)

- [storybook.glsl](storybook.glsl) mixes transparent layers of pigment according to the surface material, lighting and shadows. Parts with UVs carry their own paint as they move. Distant objects fade toward the paper color.
- [margins.glsl](margins.glsl) draws the gold stars and planets. The turntable reserves space for the model. In perspective, the marks follow the viewing direction.
- [tonemap.frag](tonemap.frag) puts most of each line on the far side of a depth break and uses color differences for small creases. The private floating-point buffer tags Storybook samples by storing red as `-1 - red` until this pass. This leaves depth intact and gives the next pass a full channel for pencil coverage.
- [pencil.glsl](pencil.glsl) varies the pressure of the stroke, lets color bleed over its edges and adds paper grain. The grain stays still when the camera stops.

## Other rendering studies

NuSan's [Lava Temple](https://www.shadertoy.com/view/WtyXDt) inspired the thin contour lines, warm light under cold surfaces and vertical beams in Kiln. Fault explores the same idea with moving cracks and stronger silhouettes. The GLSL and mesh designs here are original. The geometry uses Fieldwork's existing triangle pipeline.

| Key | Look | Detail to watch |
| --- | --- | --- |
| 4 | [Kiln](../examples/crossing/kiln.png) | Cool top planes turn orange along their lower edges. The light columns drift behind the girders. |
| 5 | [Drypoint](../examples/crossing/drypoint.png) | Lines follow the moving coat, head and gloves. Distant lines fade into the paper. |
| 6 | [Night](../examples/crossing/night.png) | A swinging lamp throws a moving pool of light onto the wet track. |
| 7 | [Frost](../examples/crossing/frost.png) | Powder collects on upward-facing planes. The chimneys dissolve into the sky. |
| 8 | [Fault](../examples/crossing/fault.png) | Hot cracks and rising cinders frame the silhouette against an eclipse. |

| Control | Action |
| --- | --- |
| 1 / 2 / 3 | Cel, Comic, Noir |
| 4–8 | Kiln, Drypoint, Night, Frost, Fault |
| 9 | Storybook |
| X | Astral |
| Tab | Swap the rail crossing and desert while retaining the current style |
| Drag / arrows / wheel | Orbit, tilt and zoom |
| R / 0 | Toggle automatic rotation or reset view and lighting |
| Q / E | Rotate the directional light |
| I / F11 | Toggle ink outlines or Fieldwork wireframe |
| V | Switch between the first-person scene and weapon turntable |
| L | Swap shotgun and Meridian, preserving both builds |
| N | Cycle through sample builds for the current weapon |
| D / P | Raise damage or precision on Meridian. Hold Shift to reverse |
| Z | Toggle the scope on the marksman or sniper. Drag to pan |
| C / F | Raise capacity or fire rate. Hold Shift to reverse. Ranks wrap at 0 and 5. |
| B / M | Base or maximum ranks |
| Space | Play the current action and recoil |
| H / Esc | Hide controls or exit |

## Renderer

The app stages shaders in `build/outpost/shaders` next to the executable. The regular preview and other Fieldwork programs keep the stock shaders. The capture tool requests the processed scene through the public frame capture API.

1. [scene.c](scene.c) submits the set and articulated character as world parts. It samples the active weapon recipe for either a view model or a world object on the turntable. The engine's part vertex shader applies the pose and shape keys before lighting.
2. [pbr_map.frag](pbr_map.frag) uses the GLB base color, metallic and roughness factors, deformed normals, view direction and Fieldwork sun shadow map. It chooses discrete color bands and places narrow reflections on steel. The opaque RGBA16F target stores display colors and signed view depth. Negative depth marks shaded pixels.
3. [tonemap.frag](tonemap.frag) finds depth discontinuities in four directions. Opposing samples suppress outlines on flat slopes. The pass writes line coverage and the shadow flag into separate intervals of alpha.
4. [press.frag](press.frag) gives Cel a fine contour, adds screen-space halftones in Comic shadows, or uses spot red and diagonal hatching for Noir. [smooth.frag](smooth.frag) smooths high-contrast steps before Fieldwork draws the UI.

The new materials live in [pigment.glsl](pigment.glsl). [stock.glsl](stock.glsl) supplies the surface noise and fractures. The rail meshes have local, metre-scaled UV projections for the hatch marks. On the weapons, paint uses the existing authored UVs. Night uses a procedural point light following the lamp rig and a reflected streak on the track. The rain, snow and cinders are screen-space effects. The sky is procedural and Q and E rotate the directional light independently.

The demo repurposes two vectors in its private lighting layout. Atmosphere tint carries the style index plus one, elapsed seconds and the rail scene flag. Ambient carries the heat phase and the encoded horizontal weapon direction. Kiln and Fault run a 600 ms wave after a rank change, independently of gameplay stats. These conventions are local to the demo. A general renderer would need separate uniforms before sharing the scene with stock lighting, reflection probes, skinned meshes or transparent effects. This is an opaque mesh study with no combat simulation.

## Rebuild and verify

- `make -C weapon-kit comic-build` builds the demo without starting it. Restart it after changing shader code.
- `make -C weapon-kit comic-test` exercises the mode and camera controls, outlines, sun, morphs and wireframe. It checks submitted parts, shadow casters and distinct GPU frame hashes. Inspect the PNGs in `weapon-kit/build/outpost` for art quality.
- `make -C weapon-kit astral-reel` records the Forge merge and both 3D sets to `build/outpost/astral.mp4` with FFmpeg.
- `make -C weapon-kit storybook-reel` records the Forge merge and both 3D sets to `build/outpost/storybook.mp4` with FFmpeg.
- `make -C weapon-kit comic-reel` records a 465-frame sequence at 30 fps using FFmpeg and saves `build/outpost/crossing.mp4` under the kit. The recording uses scripted camera motion at two simulation ticks per frame.
- `make -C weapon-kit lever-reel` captures the weapon at half speed and the scene at normal speed, then writes `build/outpost/meridian.mp4`.
- `make -C weapon-kit comic-art` regenerates and overwrites the two scenery libraries from [the crossing](../art/create_crossing.py) and [the outpost](../art/create_outpost.py) in Blender. The [shotgun](../art/shotgun.blend) has its own [artist workflow](../ARTIST_GUIDE.md).
