# Weapon Forge

[Watch the 12-second merge](../examples/forge/merge.mp4) · [Edit the recipe](../recipes/forge.json) · [Open the Blender library](../art/forge.blend)

Run `make -C weapon-kit forge` from the RogueShooter root on a Linux desktop with the [Fieldwork SDK](../README.md#try-it). The initial view is the halfway point between a pump shotgun and a sniper rifle.

![The live chart and its 50 percent slug rifle](../examples/forge/chart.png)

## Art direction

[Compare the pistol, pump and assault rifle before and after](../examples/forge/comparison.jpg). All three pairs use the same camera and stat presets.

**Comic** keeps the ink contour and screens the shadows with small halftone dots. **Cel** removes the dots on the model. Both use the base colors, metallic values and roughness from [the Blender library](../art/forge.blend). [The surface shader](../comic/forge.glsl) gives blued steel a narrow highlight and keeps the grain in the walnut visible. Use **Q** and **E** to check how the highlights move under the light.

To check a silhouette, set **Pistol** as A and **Revolver** as B. The slide recedes as the cylinder and the rib under the barrel grow. On longer builds, increasing fire rate shortens the stock and drives its `straight` shape key. The `comb` key still follows precision independently. These changes are specific to the Forge library. The original shotgun and Meridian libraries keep their own finishes.

### Astral

Press **X** or run `make -C weapon-kit astral` from the RogueShooter root. **H** hides the interface. Press **A**, then **Enter** to watch the pump grow into the sniper. The warm marks on the receiver follow capacity. Rotate the light with **Q** and **E** to see the steel pick up cooler reflections. Use **9** for Storybook and **2** for Comic while the merge continues.

[View the chart](../examples/astral/chart.png) · [See both environments](../comic/README.md#astral) · [Watch the recording](../examples/astral/astral.mp4)

![Astral on the Forge turntable](../examples/astral/forge.png)

### Storybook

Press **9** or launch directly with `make -C weapon-kit storybook`. **H** hides the interface. Press **A**, then **Enter** for the complete merge. **2** brings back Comic at the same point in the animation. The shader uses the existing materials and UVs, including the changing shape of the wood and barrel. [View the chart](../examples/storybook/chart.png) · [See the whole scene](../comic/README.md#storybook) · [Watch the merge](../examples/storybook/storybook.mp4)

![Watercolor and pencil on the Forge turntable](../examples/storybook/forge.png)

## Try a merge

1. Click **A** to load the pump. The gold outline shows the live values. The dashed outlines hold the two saved shapes.
2. Drag the slider toward **B**. The ribbed fore-end recedes, the wrist folds, the lever loop extends and the sight grows into a scope. The full sniper profile adds a heavy muzzle and bipod.
3. Press **Play** to move back and forth. Pause anywhere, then drag one gold node to branch from that point. Both reference shapes stay available.
4. To compare two other builds, choose **SMG** and click **Set A**. Raise precision and damage, then click **Set B**. Drag the slider or press Play. The builds are saved in this session only.

| Input | Effect |
| --- | --- |
| Drag a gold handle or click on an axis | Adjust one continuous rank from 0 to 5 |
| D, F, C, P | Raise damage, fire rate, capacity or precision by 0.25. Hold Shift to lower it |
| A, B | Load an endpoint. Hold Shift to replace that endpoint with the current build |
| Left, Right | Scrub by one percentage point |
| Enter | Toggle playback. From free edit, playback starts at A |
| Drag on the model, wheel, R, 0 | Orbit, zoom, toggle rotation or reset the camera |
| Space | Play the current firing action |
| Click the style name, 1–9, X | Cycle or select a rendering style |
| Q, E, H | Turn the light or hide the interface |
| Reset icon, Esc | Restore the initial pair and camera, or exit |

## How it works

The nine starting points in [forge.c](forge.c) are four numbers each. The editor equips the **forge** recipe once. Every change passes a new vector to `wk_drive`. For a blend fraction `t`, each rank is `A + t * (B - A)`. Each shape channel is then evaluated at the resulting ranks. Consequently a part can reach its maximum in the middle of the blend.

| Build | Damage | Fire rate | Capacity | Precision | Visible result |
| --- | ---: | ---: | ---: | ---: | --- |
| Pump | 5 | 2 | 4 | 0 | Heavy barrel, ribbed pump, short sight |
| 50% | 5 | 1.5 | 3 | 2.5 | Slug rifle with a partial optic and lever loop |
| Sniper | 5 | 1 | 2 | 5 | Long barrel, large optic, muzzle brake and bipod |

Simple curves interpolate between adjacent ranks. A shape can multiply several axis curves. For example the drum appears when both fire rate and capacity are high.

```json
"drum": {"product": {
  "fire_rate": [0, 0, 0, 0.12, 0.63, 1],
  "capacity":  [0, 0, 0, 0, 0, 1]
}}
```

Use at least two distinct recipe input names, with six factors in [0, 1] per input. The resulting channel can drive several changes. Here it expands the drum and retracts the box magazine. The shared frame uses the original mesh-parts renderer, shape keys and named mounts. The `fit` channel adjusts starting dimensions while preserving the authored mesh lengths used by the attachment system.

The live form label and action follow ordered rank thresholds. Geometry in this recipe depends on continuous channels throughout. Magazine counts and action duration round to whole units. An action already in progress retains its sampled form and cooldown. Fire rate is displayed in uses per second at the engine tick rate. Combat, ammunition consumption and balance are left to the host game.

To edit the model, save changes to [forge.blend](../art/forge.blend), run `make -C weapon-kit export ART=forge`, then restart the editor. [create_forge.py](../art/create_forge.py) is a source generator that reads the saved Meridian parts and adds the other mechanisms. Running it overwrites the Forge Blender file and GLB.

## Verification

Run `make -C weapon-kit test forge-test` to check the recipe and exercise the native controls using scripted pointer and key events. The latter uses Vulkan and writes 26 frames to `weapon-kit/build/outpost/forge`. Run `make -C weapon-kit forge-reel` to record an MP4 with the chart and live model. The capture harness replays the engine's UI batch onto a readable GPU target after the final ink pass.
