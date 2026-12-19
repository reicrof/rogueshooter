#pragma once
#include <fieldwork/renderer.h>

// Local orientation for the in-hand view. Keep the butt below the camera.
static inline fw_view_t held_basis(fw_view_t view, fw_vec3_t *origin)
{
   *origin = fw_add(
       view.camera.eye,
       fw_add(fw_scale(view.right, .137f), fw_add(fw_scale(view.up, -.107f), fw_scale(view.forward, .275f))));
   fw_camera_t camera = view.camera;
   camera.yaw -= .175f;
   camera.pitch += .061f;
   return fw_view_prepare(camera, view.viewport);
}

// The fixed studio lighting is shared by the turntable and the GPU fixture.
static inline void studio(fw_scene_draw_t *d)
{
   static const fw_environment_t env = {
       .ambient = {.34f, .37f, .42f},
       .atmosphere_tint = {.046f, .056f, .078f},
       .sun = {
           .type = FW_LIGHT_SUN,
           .direction = {.34f, -.81f, -.58f},
           .color = {1, .87f, .72f},
           .intensity = 1.03f,
           .cast_shadows = true}};
   static const fw_light_t lights[] = {
       {.position = {.37f, .65f, -.38f}, .color = {.53f, .73f, 1}, .intensity = 2.1f, .radius = 2.6f},
       {.position = {-.51f, .28f, 1.0f}, .color = {1, .86f, .70f}, .intensity = 1.03f, .radius = 2.6f}};
   d->environment = &env;
   d->lights = lights;
   d->light_count = 2;
   d->sun_resolution = 1024;
   d->shadow_distance = 3;
}
