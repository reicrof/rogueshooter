#include "forge.h"
#include "comic/scene.h"
#include "readback.h"
#include <math.h>
#include <string.h>

typedef struct
{
   Forge forge;
   fw_post_shader_t copy;
   unsigned frame;
   uint64_t hash[LANDMARKS];
} Test;

// The normal preview draws UI on the swapchain last. Keep the same postprocessed
// image in a readable texture, then replay the engine's uploaded UI batch there.
static void overlay(fw_game_t *g, const fw_view_t *v, const fw_scene_draw_t *d, fw_frame_overlay_t *out)
{
   Test *s = g->state;
   forge_module().overlay(g, v, d, out);
   CHECK(out->post.count == 2);
   if (s->forge.hide)
      CHECK(!out->ui);
   else
      CHECK(out->ui && out->ui->count > 100 && out->ui->count < FW_UI_WORKSPACE_QUADS);
   fw_post_pass_t *p = fw_alloc_push_struct_array(g->frame, fw_post_pass_t, 3);
   memcpy(p, out->post.passes, sizeof(*p) * 2);
   p[2] = (fw_post_pass_t){s->copy, NULL};
   out->post = (fw_post_chain_t){p, 3};
}
static void capture_ui(fw_renderer_t *r, const fw_ui_canvas_t *ui)
{
   SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(r->gpu);
   CHECK(cmd);
   SDL_GPUColorTargetInfo color = {
       .texture = r->post_targets[0], .load_op = SDL_GPU_LOADOP_LOAD, .store_op = SDL_GPU_STOREOP_STORE};
   SDL_GPUDepthStencilTargetInfo depth = {
       .texture = r->depth,
       .load_op = SDL_GPU_LOADOP_DONT_CARE,
       .store_op = SDL_GPU_STOREOP_DONT_CARE,
       .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
       .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE};
   SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depth);
   CHECK(pass);
   SDL_BindGPUGraphicsPipeline(pass, r->overlay);
   SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){r->ui_atlas, r->linear_sampler}, 1);
   float size[4] = {ui->width, ui->height, 1.f / r->atlas_width, 1.f / r->atlas_height};
   SDL_PushGPUVertexUniformData(cmd, 0, size, sizeof(size));
   SDL_BindGPUVertexBuffers(pass, 0, &(SDL_GPUBufferBinding){r->quads, 0}, 1);
   SDL_DrawGPUPrimitives(pass, 6, ui->count, 0, 0);
   SDL_EndGPURenderPass(pass);
   CHECK(SDL_SubmitGPUCommandBuffer(cmd));
}

static void pointer(fw_game_t *g, fw_game_event_type_t type, float x, float y)
{
   Layout l = forge_layout(fw_game_viewport(g));
   forge_module().event(g, &(fw_game_event_t){.type = type, .button = 1, .x = x * l.scale, .y = y * l.scale});
}
static void click(fw_game_t *g, fw_ui_rect_t r)
{
   pointer(g, FW_GAME_POINTER_DOWN, r.x + r.w * .5f, r.y + r.h * .5f);
   pointer(g, FW_GAME_POINTER_UP, r.x + r.w * .5f, r.y + r.h * .5f);
}
static void press(fw_game_t *g, fw_game_key_t key)
{
   forge_module().event(g, &(fw_game_event_t){.type = FW_GAME_KEY_DOWN, .key = key});
}
static void ticks(fw_game_t *g, unsigned n)
{
   for (unsigned i = 0; i < n; i++)
      forge_module().fixed_update(g, false);
}

enum
{
   STILLS = LANDMARKS + 17,
   CLIP = 360,
   STYLE_CLIP = 180
};
static void fixture(fw_game_t *g, unsigned i, Layout l)
{
   Forge *s = g->state;
   if (i == 0)
      return;
   if (i <= LANDMARKS)
   {
      click(g, l.presets[i - 1]);
      ticks(g, 32);
      CHECK(!s->linked && !memcmp(&s->live, &landmarks[i - 1].build, sizeof(Build)));
   }
   else
      switch (i - LANDMARKS)
      {
         case 1:
            // A drag stays captured after crossing into another axis.
            pointer(g, FW_GAME_POINTER_DOWN, l.cx + l.radius, l.cy);
            pointer(g, FW_GAME_POINTER_MOVE, l.cx - 10, l.cy - l.radius);
            pointer(g, FW_GAME_POINTER_UP, l.cx - 10, l.cy - l.radius);
            CHECK(s->live.ranks[1] == 0 && s->live.ranks[0] == 4 && !s->drag);
            click(g, l.save[0]);
            CHECK(!memcmp(&s->ends[0], &s->live, sizeof(Build)));
            break;
         case 2:
            click(g, l.presets[6]);
            ticks(g, 34);
            click(g, l.save[1]);
            CHECK(!memcmp(&s->ends[1], &landmarks[6].build, sizeof(Build)));
            pointer(g, FW_GAME_POINTER_DOWN, l.bar.x + l.bar.w, l.bar.y + 18);
            pointer(g, FW_GAME_POINTER_MOVE, l.bar.x + l.bar.w * .25f, l.bar.y + 18);
            pointer(g, FW_GAME_POINTER_UP, l.bar.x + l.bar.w * .25f, l.bar.y + 18);
            CHECK(fabsf(s->live.ranks[0] - 3.25f) < 1e-5f && fabsf(s->live.ranks[1] - 1.25f) < 1e-5f);
            break;
         case 3:
            click(g, l.play);
            ticks(g, 210);
            CHECK(s->direction == -1 && s->playing && fabsf(s->mix - .875f) < .001f);
            click(g, l.play);
            CHECK(!s->playing);
            break;
         case 4:
            click(g, l.reset);
            click(g, l.load[0]);
            CHECK(s->linked && s->mix == 0);
            press(g, FW_KEY_SPACE);
            ticks(g, 15);
            CHECK(s->gun.action_ticks == 30);
            break;
         case 5:
            click(g, l.load[1]);
            CHECK(s->mix == 1 && s->gun.action_ticks == 30);
            ticks(g, 21);
            press(g, FW_KEY_5);
            break;
         case 6:
            click(g, l.reset);
            click(g, l.style);
            CHECK(s->mode == NOIR);
            break;
         case 7:
            press(g, FW_KEY_9);
            CHECK(s->mode == STORYBOOK);
            break;
         case 8:
            click(g, l.style);
            CHECK(s->mode == ASTRAL);
            click(g, l.style);
            CHECK(s->mode == CEL);
            press(g, FW_KEY_9);
            click(g, l.load[0]);
            press(g, FW_KEY_H);
            CHECK(s->hide && s->mode == STORYBOOK);
            break;
         case 9:
            forge_mix(s, .5f);
            break;
         case 10:
            forge_mix(s, 1);
            break;
         case 11:
            press(g, FW_KEY_H);
            click(g, l.presets[1]);
            ticks(g, 32);
            press(g, FW_KEY_H);
            break;
         case 12:
            press(g, FW_KEY_H);
            click(g, l.reset);
            press(g, FW_KEY_X);
            CHECK(s->mode == ASTRAL && !s->hide);
            break;
         case 13:
            press(g, FW_KEY_H);
            press(g, FW_KEY_A);
            break;
         case 14:
            forge_mix(s, .5f);
            break;
         case 15:
            forge_mix(s, 1);
            break;
         case 16:
            press(g, FW_KEY_H);
            click(g, l.presets[1]);
            ticks(g, 32);
            press(g, FW_KEY_H);
            break;
      }
   pointer(g, FW_GAME_POINTER_MOVE, l.w - 10, 190);
}

static void reel(fw_game_t *g, unsigned i, Layout l)
{
   Forge *s = g->state;
   if (i == 0)
      click(g, l.load[0]);
   if (i == 16 || i == 250)
      click(g, l.play);
   if (i == 254)
      click(g, l.presets[6]);
   if (i == 283)
      click(g, l.save[0]);
   if (i >= 292 && i <= 337)
   {
      float t = (i - 292) / 45.f;
      float x = l.cx - (20 + (l.radius - 20) * (.2f + .8f * t));
      pointer(g, i == 292 ? FW_GAME_POINTER_DOWN : i == 337 ? FW_GAME_POINTER_UP : FW_GAME_POINTER_MOVE, x, l.cy);
   }
   if (i == 340)
      press(g, FW_KEY_SPACE);
   if (i < 292)
      pointer(g, FW_GAME_POINTER_MOVE, l.w - 10, 190);
   s->yaw = 1.85f + .31f * cosf(i * .046f);
   s->pitch = .18f + .097f * sinf(i * .055f);
   ticks(g, 2);
}
typedef enum
{
   FIXTURES,
   MERGE_REEL,
   STORY_REEL,
   ASTRAL_REEL
} CaptureMode;

static void style_reel(fw_game_t *g, unsigned i, bool astral)
{
   Forge *s = g->state;
   if (!i)
   {
      press(g, astral ? FW_KEY_X : FW_KEY_9);
      press(g, FW_KEY_A);
      press(g, FW_KEY_H);
      CHECK(s->mode == (astral ? ASTRAL : STORYBOOK) && s->hide && s->mix == 0);
   }
   if (i == 30 || i == 150)
      press(g, FW_KEY_RETURN);
   s->yaw = 1.82f + .38f * cosf(.032f * i);
   s->pitch = .158f + .106f * sinf(.034f * i);
   ticks(g, 2);
   if (i == 150)
      CHECK(s->mix == 1 && !s->playing);
}

static void update(fw_game_t *g, bool paused)
{
   (void)paused;
   Test *s = g->state;
   if (!s->copy)
   {
      s->copy = fw_renderer_load_post_shader(g->renderer, "copy.frag", 0);
      CHECK(s->copy);
   }
   Layout l = forge_layout(fw_game_viewport(g));
   CaptureMode record = *(const CaptureMode *)g->launch;
   if (record == STORY_REEL || record == ASTRAL_REEL)
      style_reel(g, s->frame, record == ASTRAL_REEL);
   else if (record == MERGE_REEL)
      reel(g, s->frame, l);
   else
      fixture(g, s->frame, l);
}
static void presented(fw_game_t *g, fw_frame_info_t info)
{
   Test *s = g->state;
   CaptureMode record = *(const CaptureMode *)g->launch;
   CHECK(info.parts_visible > 3 && fw_renderer_asset_stats(g->renderer).sun_shadow_instances);
   if (!s->forge.hide)
      capture_ui(g->renderer, &s->forge.ui);
   char path[80];
   if (record)
   {
      const char *dir = record == ASTRAL_REEL ? "astral" : record == STORY_REEL ? "story" : "frames";
      snprintf(path, sizeof path, "forge/%s/%04u.png", dir, s->frame);
   }
   else
      snprintf(path, sizeof path, "forge/frame-%02u.png", s->frame);
   uint64_t hash = readback(g->renderer, info, 0, path);
   if (!record && s->frame && s->frame <= LANDMARKS)
   {
      for (unsigned i = 0; i < s->frame - 1; i++)
         CHECK(hash != s->hash[i]);
      s->hash[s->frame - 1] = hash;
   }
   unsigned count = record == STORY_REEL || record == ASTRAL_REEL ? STYLE_CLIP : record ? CLIP : STILLS;
   if (++s->frame == count)
   {
      puts("PASS  Forge chart, landmarks, inputs, blend playback, in-flight actions, meshes and UI");
      fw_game_exit(g, 0);
   }
}
int main(int argc, char **argv)
{
   CaptureMode record = FIXTURES;
   if (argc > 1 && !strcmp(argv[1], "--record"))
      record = MERGE_REEL;
   if (argc > 1 && !strcmp(argv[1], "--storybook"))
      record = STORY_REEL;
   if (argc > 1 && !strcmp(argv[1], "--astral"))
      record = ASTRAL_REEL;
   fw_game_config_t config = forge_config();
   config.width = 1280;
   config.height = 720;
   config.fixed_frame = config.immediate_present = true;
   fw_game_module_t module = forge_module();
   module.state_size = sizeof(Test);
   module.fixed_update = update;
   module.overlay = overlay;
   module.presented = presented;
   return fw_game_run(&config, &module, &record);
}
