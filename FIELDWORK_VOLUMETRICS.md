# Local volumetric effects for Fieldwork

**Proposal for the first release.** Let a game place a box of mist or an ellipsoid of glowing smoke in `build_scene`. Fieldwork measures how much of that volume is visible along each camera ray. The game supplies the look, from a few C values for uniform fog to a short GLSL function for moving steam. A wall in front of the volume hides it. A wall halfway through it shows half the path through the mist.

Start with a **uniform box**, validate depth and blending, then add ellipsoids and the custom shader hook. Use the same rendering path for both. Keep the existing distance haze, particles and post effects available independently. This gives games local atmosphere without requiring a simulation, 3D texture, persistent voxel grid or frame history.

## What a game author writes

All names below are proposed. The engine is the sibling `Fieldwork/` checkout. Game paths are relative to `RogueShooter/second-shift/`.

### Place mist with C

Call this helper from the scene builder. The example fills a 6 × 1 × 4 metre region above a floor marker. At the centre, a ray travelling four metres through the mist retains about 50% of the background. Moving the wall to two metres past the entrance leaves about 71%.

```c
static void platform_mist(const fw_scene_context_t *ctx, fw_scene_draw_t *scene,
                          fw_vec3_t floor_center)
{
    fw_volume_t *v = fw_alloc_push_struct(ctx->frame, fw_volume_t);
    *v = (fw_volume_t){
        .shape = FW_VOLUME_BOX,
        .center = fw_add(floor_center, fw_vec3(0, .5f, 0)),
        .half_extents = {3, .5f, 2},
        .extinction = .1733f,
        .tint = {.42f, .55f, .65f}
    };
    scene->volumes = (fw_volume_draw_t){.items = v, .count = 1};
}
```

To make a puff, choose `FW_VOLUME_ELLIPSOID`, grow the half extents with age and fade extinction to zero. For a glow that adds light to the image without obscuring the background, set extinction to zero and supply `emission`. To combine effects, allocate one array and assign the list once. Submit the important effects first.

### Proposed public contract

Put the value types in `src/fieldwork/draw.h`, append `fw_volume_draw_t volumes` to `fw_scene_draw_t` and declare the loader in `renderer.h`. The interface uses the existing C headers and keeps SDL resources private.

```c
typedef enum { FW_VOLUME_BOX, FW_VOLUME_ELLIPSOID } fw_volume_shape_t;
typedef unsigned fw_volume_shader_t;

typedef struct fw_volume_t {
    fw_volume_shape_t shape;
    fw_vec3_t center, half_extents;  // World metres, axis-aligned. Ellipsoid radii per axis.
    float extinction;               // Inverse metres. Zero transmits everything.
    fw_vec3_t tint;                  // Fog colour at full opacity, in scene RGB.
    fw_vec3_t emission;              // Added scene RGB per metre.
    fw_volume_shader_t shader;       // Zero selects uniform medium.
    float params[4];                 // Game-defined values for a custom shader.
} fw_volume_t;

typedef struct fw_volume_draw_t {
    const fw_volume_t *items;        // Borrowed through frame submission.
    unsigned count;
    float seconds;                   // Game-supplied presentation time.
} fw_volume_draw_t;

fw_volume_shader_t fw_renderer_load_volume_shader(fw_renderer_t *renderer,
                                                  const char *fragment_name);
```

- A zeroed scene has no volumes. Reject nonzero count with a null list. Skip individual malformed entries with a diagnostic, including nonpositive radii, invalid handles, negative optical coefficients or nonfinite inputs. Zero extinction and emission together can be culled for the uniform shader.
- Build the list from published state in `ctx->frame`. Scene construction may also run for picking or the editor. Advance ages and spawn events only during updates. Keep persistent effect inputs such as spawn tick and seed in game state, and keep renderer handles outside checkpoints. Volumes have no collision, picking or AI visibility behaviour.
- Load optional shaders once during game initialization. The renderer owns the handles until the session ends. A load failure returns zero with a diagnostic. The game can deliberately use the uniform fallback or omit that effect. No GPU work or registration in the scene callback.

### Give a vent its own effect

Load `fw_renderer_load_volume_shader(game->renderer, "steam.frag")` and cache the result in host state. For this example use an ellipsoid above the vent, with half extents of `{.5f, 1.5f, .5f}`, extinction of `1.2f`, a pale tint and the cached shader. Set `params` to `{.6f, 4.f, 0, 0}` for upward speed in metres per second and spatial frequency in radians per metre. Set `scene->volumes.seconds` from the same interpolated game clock as the trains in `shift.c`.

The game supplies only a function that describes the medium at one sample. Ship `fw_volume.glsl` with the SDK for authors. It declares the types and function prototype and provides the fragment entry point, camera math, depth fetch, integration and output. The sample exposes world position, local position relative to the centre divided by the radii, unit ray direction, seconds and the four parameters.

```glsl
#version 450
#extension GL_GOOGLE_include_directive : require
#include "fw_volume.glsl"

FwMedium fwVolumeSample(FwVolumePoint p, FwMedium base) {
    float edge = 1.0 - smoothstep(0.35, 1.0, length(p.local));
    float height = p.world.y - p.seconds * p.params.x;
    float wave = 0.7 + 0.3 * sin(height * p.params.y + 2.0 * p.local.x);
    base.extinction *= edge * wave;
    base.emission *= edge * wave;
    return base;
}
```

The function returns `extinction`, `tint` and `emission` in the same units as C. It can describe a soft boundary, moving bands, a cone inside a box or a glowing core. The game never has to reconstruct a ray or choose a blend state. In v1 the one extra parameter vector is the entire custom binding API. Compile the game fragment ahead of time and restart to change the code. Adjusting values needs no rebuild.

## How Fieldwork renders it

### Place the pass before the existing colour resolve

```text
Opaque world and first-person geometry → sky → decals → scene windows → particles
    → local volumes → bloom and tone mapping → game post chain → UI
```

In `src/fieldwork/renderer.c`, `encode_view` already draws this sequence apart from volumes. `fw_renderer_load_post_shader` operates on resolved display colour and receives no scene depth. Reuse the fullscreen triangle from `shaders/post.vert` with a dedicated scene-format pipeline.

1. **Select work.** Start with the primary HDR view, including orthographic cameras. Skip wireframe, reflection captures, secondary views and direct-to-display sessions. The parent sees fog up to a scene window's depth plane. Its oblique child projection needs separate handling later. Cull conservative bounding spheres with `fw_view_visible`. Keep the first eight visible entries, record overflow and sort those entries far to near by centre depth with stable ties. Eight is a starting budget.
2. **Preserve depth only when needed.** Today `prepare_targets` creates target-only D32 and the world pass discards depth. Before encoding an active frame, ensure the depth texture supports both target and sampler usage, as the shadow maps do. Upgrade lazily, retain it across frames and handle resize and teardown. Use `STORE` for the active primary view. If the format or allocation is unavailable, keep ordinary rendering usable and report the disabled effect once.
3. **Blend in place.** End the world pass. Load the existing HDR colour as the sole attachment in one new pass. Sample the detached D32 texture with an unfiltered, non-comparison fetch at the current pixel. Never sample the attached colour. Draw one triangle per volume, scissored to its conservative screen bounds. Use the whole viewport if the eye is inside or the bounds cross the near plane. End this pass before `gpu_draw_post`. No new colour buffer, depth copy or readback is needed.
4. **Protect the game's channels.** Output accumulated RGB and opacity. Use the blend factors from `renderer_particles.c`, with RGB `ONE, ONE_MINUS_SRC_ALPHA` and alpha `ZERO, ONE`, both additive. The result is `volumeRGB + transmittance * sceneRGB` with the original destination alpha. Second Shift stores signed depth there for `weapon-kit/comic/tonemap.frag`. Its sky also uses a special alpha value. Hardware depth is the occlusion source.

### Evaluate one pixel

Match `fw_view_screen_ray` in `draw.c` and the projection in `shaders/projection.glsl`. Start at the near plane with a normalized world direction. Use top-left pixel centres and the prepared camera basis. Given sampled depth `d` and clip distances `n, f`, forward depth is `n*f / (f - d*(f-n))` in perspective and `n + d*(f-n)` in orthographic. Use `f` for clear sky. The distance along the ray from its near-plane origin is `(forwardDepth - n) / dot(ray, forward)`. This conversion matters near screen edges.

Intersect the box by slabs or the ellipsoid by transforming the ray to a unit sphere. Keep the original distance parameter when scaling the direction. Clip the interval to `[0, surfaceDistance]`. Reject empty intervals, handle parallel rays explicitly, and start at zero when already inside.

For a uniform medium, evaluate the whole visible interval once. For custom shaders start with eight equally spaced midpoint samples **within that interval**. Each step uses its own length in metres. Accumulate from front to back with RGB `L = 0` and transmittance `T = 1`.

```text
x = extinction * stepLength
a = 1 - exp(-x)
w = stepLength * (1 - x/2)  if x < 0.0001, otherwise a / extinction
L = L + T * (tint * a + emission * w)
T = T * (1 - a)
output after the last step = (L, 1 - T)
```

The small-`x` branch also handles pure emission. Clamp invalid custom results before accumulation and keep output finite in the target format. Use one fixed shader layout, with depth at set 2 binding 0 and a packed `std140` camera and effect block at set 3 binding 0. Assert offsets in C. The stock fragment uses the same helpers and the single interval calculation.

## Implementation and acceptance

| Stage | Work | Ready when |
| --- | --- | --- |
| 1. Depth and uniform fog | Add the scene types, a private `renderer_volumes.c`, stock shader, depth handling and pass in Fieldwork. Register the C file in Make. Rebuild SDK and clients together after the scene layout change. | A test box clips against a wall and the weapon. With no visible volumes the original pass count, depth store policy and pixels are unchanged. |
| 2. Authoring | Add ellipsoids, the shader loader, shared GLSL include, session cleanup and the steam example. Export the include for Make and Zig clients. Add `steam.frag.spv` to the game's `SHADERS` list. The existing private fragment rule can compile it. | A game built against the SDK can combine a stock volume and a custom one without modifying an engine shader. Show the example in `docs/effects.md`. |
| 3. Controls and trial | Add `FW_RENDER_VOLUMES` to `renderer.h`, `render volumes` in `console.c` and the matching row in `src/game/interface.c`. Record visible, drawn and dropped counts. Try the vent in the F1 shed before placing effects on maps. | Toggling works on the next frame. Re-enabling reproduces the same paused image. The shed retains its grain, ink, HUD and menu behaviour. |

**Checks for the implementation**

- Test intersections and depth reconstruction at screen centre and corners, inside and outside, both projections, clear depth, near-plane crossings and zero-length hits. At extinction `ln(2)/4`, four metres should transmit 0.5 whether integrated in one or eight steps. Zero extinction should add exactly `emission * length`.
- Extend Fieldwork's `tests/hdr.c` pixel checks with a wall before, inside and behind a volume, signed alpha preservation, a sky ray, a particle, a portal, resize, feature reset, invalid input and a missing shader. Exercise the exported API in `tests/module.c`. Run `python3 tools/test_quiet.py check-shaders test-module test-hdr test-portals test-console` from Fieldwork.
- Use a matching rebuilt SDK for `make -C second-shift check`. Add a fixed-camera `./check --volumes` capture and rerun `./check --grain` in the game build directory. Compare the same paused scene with the feature off and on. Check sightlines through doors and fine weapon silhouettes in motion.
- Measure release frame times at 1080p with zero volumes, a small vent, a full-screen box and eight overlapping custom effects. Report median and p95, draw counts and actual GPU time where available. Compare stock and sampled paths before raising either limit.

**Deliberate limits.** These are art-directed colours. Glow does not illuminate nearby surfaces. Centre sorting approximates intersecting volumes, and particles do not write depth, so a foreground sprite can receive too much fog. First-person meshes do write depth and see only the short intervening path. Keep local densities modest where `shaders/shift.glsl` already paints distant mist. Its palette uses display-like values even in the HDR target, so tune tints in that palette.

If the next goal is **shafts through windows**, add optional sunlight visibility at each sample using the existing sun projection and shadow map. Share the projection helper with `lighting.glsl` and respect the sun-shadow switch. If overlap becomes the priority, integrate the combined media over shared ray intervals before considering a 3D grid. Neither extension is required for the vent.
