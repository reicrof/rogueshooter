// Test-only readback, following Fieldwork tests/pbr.c. The application only uses the public SDK.
#include "fieldwork/renderer_internal.h"
#include "fieldwork/game.h"
#include "weapon.h"
#include "studio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "readback.h"
static uint64_t capture(fw_renderer_t *r, fw_render_frame_t *frame, unsigned expected, const char *path)
{
   fw_frame_info_t info;
   CHECK(fw_renderer_frame(r, frame, &info));
   CHECK(info.width && info.height && info.parts_visible == expected);
   return readback(r, info, 0, path);
}
// Slow playback at 30 frames per second. The only cut changes recipes.
static void reel(fw_game_t *g, fw_render_frame_t f, const fw_part_library_t *lib)
{
   wk_state_t s;
   wk_art_t art;
   CHECK(wk_equip(&s, "shotgun", (wk_levels_t){0}) && wk_bind(&art, s.recipe, lib));
   for (unsigned i = 0; i < 336; i++)
   {
      fw_alloc_tmp_t tmp = fw_alloc_tmp_begin(g->frame);
      unsigned tick = i / 2;
      if (i == 42)
         CHECK(wk_retarget(&s, (wk_levels_t){{0, 2}}, tick));
      if (i == 110)
         CHECK(wk_retarget(&s, (wk_levels_t){{3, 3}}, tick));
      if (i == 190)
         CHECK(wk_retarget(&s, (wk_levels_t){{5, 5}}, tick));
      if (i == 270)
         CHECK(wk_equip(&s, "patrol", (wk_levels_t){{5, 5}}) && wk_bind(&art, s.recipe, lib));
      wk_pose_t pose;
      CHECK(wk_sample(&s, tick, .5f * (i % 2), &pose));
      float yaw = 1.81f + .31f * cosf(.035f * i);
      fw_view_t basis = fw_view_prepare((fw_camera_t){.yaw = yaw}, (fw_viewport_t){1, 1, 1});
      float front = wk_socket(&pose, "muzzle")->base.z;
      float rear = fminf(-.115f, wk_socket(&pose, "pad")->tip.z);
      float height = .405f + .24f * (front - rear - .612f);
      f.view = fw_game_view(g, (fw_camera_t){.eye = {0, .32f, 2}, .pitch = -.1587f, .ortho_height = height});
      fw_vec3_t origin = fw_add(fw_scale(basis.forward, -.5f * (front + rear)), fw_vec3(0, .061f, 0));
      CHECK(wk_meshes(&pose, &art, &basis, origin, 1, g->frame, &f.scene.parts));
      unsigned visible = 0;
      for (unsigned j = 0; j < f.scene.parts.count; j++)
         visible += f.scene.parts.batches[j].count;
      char path[64];
      snprintf(path, sizeof path, "roll/shot-%03u.png", i);
      capture(g->renderer, &f, visible, path);
      fw_alloc_tmp_end(&tmp);
   }
}
static void check(fw_game_t *g, bool paused)
{
   (void)paused;
   fw_renderer_t *r = g->renderer;
   const fw_part_library_t *library = fw_renderer_load_parts(r, "assets/shotgun.glb");
   CHECK(library && !fw_part_find(library, "missing"));
   const fw_part_t *body = fw_part_find(library, "body");
   int key = fw_part_weight(body, "stacked");
   fw_part_pose_t socket;
   CHECK(body && key >= 0 && fw_part_weight(body, "armored") >= 0 && fw_part_weight(body, "missing") == -1);
   CHECK(fw_part_socket(body, "optic_mount", &socket) && fabsf(socket.origin.z + .055f) < 1e-5f);
   fw_post_pass_t post = {fw_renderer_load_post_shader(r, "bloom_down.frag", 16), (float[4]){0}};
   CHECK(post.shader);
   fw_render_frame_t f = {.overlay.post = {&post, 1}};
   f.view = fw_game_view(g, (fw_camera_t){.eye = {0, .175f, 2}, .pitch = -.087f, .ortho_height = .54f});
   studio(&f.scene);
   uint64_t empty = capture(r, &f, 0, NULL);
   fw_part_pose_t obj[2] = {fw_part_identity(), fw_part_identity()};
   obj[0].origin.x = -.2f;
   obj[1].origin.x = .2f;
   fw_part_batch_t pair = {.part = body, .poses = obj, .count = 2};
   f.scene.parts = (fw_parts_t){&pair, 1};
   uint64_t a = capture(r, &f, 2, NULL);
   CHECK(a != empty && fw_renderer_asset_stats(r).sun_shadow_instances == 2);
   obj[0].weights[key] = .5f;
   uint64_t b = capture(r, &f, 2, NULL);
   obj[0].weights[key] = 1;
   uint64_t c = capture(r, &f, 2, NULL);
   CHECK(a != b && a != c && b != c);
   obj[1].origin.x = 25;
   capture(r, &f, 1, NULL);
   fw_frame_info_t info;
   obj[1].weights[key] = 1.1f;
   CHECK(!fw_renderer_frame(r, &f, &info));
   obj[1].weights[key] = 0;
   obj[1].x = (fw_vec3_t){0};
   CHECK(!fw_renderer_frame(r, &f, &info));
   obj[1] = fw_part_identity();
   f.scene.parts = (fw_parts_t){0};
   f.overlay.parts = (fw_parts_t){&pair, 1};
   CHECK(capture(r, &f, 0, NULL) != empty && !fw_renderer_asset_stats(r).sun_shadow_instances);
   f.overlay.parts = (fw_parts_t){0};
   const char *paths[] = {"sawed_off.png", "stacked.png", "pump.png", "semi.png", "patrol.png", "held.png"};
   wk_levels_t levels[] = {{{0, 0}}, {{0, 2}}, {{3, 3}}, {{5, 5}}, {{5, 5}}, {{3, 3}}};
   uint64_t images[6];
   for (unsigned j = 0; j < 6; j++)
   {
      bool held = j == 5;
      wk_state_t s;
      wk_pose_t p;
      wk_art_t art;
      CHECK(
          wk_equip(&s, j == 4 ? "patrol" : "shotgun", levels[j]) && wk_bind(&art, s.recipe, library) &&
          wk_sample(&s, 0, 0, &p));
      fw_view_t basis = fw_view_prepare((fw_camera_t){.yaw = held ? 0 : 1.88f}, (fw_viewport_t){1, 1, 1});
      float mid = .5f * (wk_socket(&p, "muzzle")->base.z + (j < 2 ? -.11f : wk_socket(&p, "pad")->tip.z));
      f.view = fw_game_view(
          g,
          held ? (fw_camera_t){0}
               : (fw_camera_t){.eye = {0, .32f, 2}, .pitch = -.1587f, .ortho_height = j < 2 ? .38f : .59f});
      fw_vec3_t origin =
          held ? fw_vec3(.18f, -.135f, -.52f) : fw_add(fw_scale(basis.forward, -mid), fw_vec3(0, .061f, 0));
      if (held)
         basis = held_basis(f.view, &origin);
      f.scene.parts = (fw_parts_t){0};
      CHECK(wk_meshes(&p, &art, &basis, origin, held ? .68f : 1, g->frame, held ? &f.overlay.parts : &f.scene.parts));
      unsigned expected = 0;
      for (unsigned i = 0; i < f.scene.parts.count; i++)
         expected += f.scene.parts.batches[i].count;
      images[j] = capture(r, &f, expected, paths[j]);
      for (unsigned k = 0; k < j; k++)
         CHECK(images[j] != images[k]);
   }
   if (*(const bool *)g->launch)
   {
      f.overlay.parts = (fw_parts_t){0};
      reel(g, f, library);
   }
   puts("PASS  GLB, socket, multi-material GPU morph, partial cull, shadows, invalid poses, six rendered examples");
   fw_game_exit(g, 0);
}
static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *out)
{
   (void)ctx;
   (void)out;
}
int main(int argc, char **argv)
{
   bool record = argc == 2 && !strcmp(argv[1], "--record");
   fw_hdr_t hdr = {.pbr = true, .exposure_ev = .16f};
   fw_game_config_t cfg = {
       .title = "Fieldwork part checks", .width = 1200, .height = 448, .fixed_frame = true, .hdr = &hdr};
   fw_game_module_t module = {.state_size = 1, .fixed_update = check, .build_scene = scene};
   return fw_game_run(&cfg, &module, &record);
}
