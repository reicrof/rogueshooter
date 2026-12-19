#include "scene.h"
#include "readback.h"
#include <string.h>

static const char *const frames[] = {
    "comic",
    "cel",
    "noir",
    "no-contours",
    "sun",
    "orbit",
    "shotgun",
    "half",
    "double",
    "semi",
    "tilt",
    "wire",
    "kiln",
    "drypoint",
    "night",
    "frost",
    "kiln-yard",
    "kiln-gun",
    "drypoint-gun",
    "night-gun",
    "frost-gun",
    "crossing-side",
    "crossing-reverse",
    "kiln-orbit",
    "fault",
    "fault-gun",
    "upgrade",
    "cooled",
    "meridian",
    "meridian-open",
    "meridian-step",
    "carbine",
    "carbine-cycle",
    "marksman",
    "sniper",
    "sniper-angle",
    "sniper-held",
    "carbine-held",
    "meridian-held",
    "sniper-drypoint",
    "meridian-scope",
    "meridian-scope-night",
    "storybook",
    "storybook-yard",
    "storybook-gun",
    "storybook-wash",
    "astral-gun",
    "astral-yard",
    "astral",
    "astral-orbit",
    "astral-reverse"};
typedef struct
{
   Outpost scene;
   fw_post_shader_t copy;
   unsigned frame;
   uint64_t hashes[SDL_arraysize(frames)];
} Capture;

static void capture_overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *draw, fw_frame_overlay_t *out)
{
   Capture *run = g->state;
   outpost_module().overlay(g, view, draw, out);
   CHECK(out->post.count == 2);
   // Append an identity pass so the original output is in post_targets[0].
   fw_post_pass_t *passes = fw_alloc_push_struct_array(g->frame, fw_post_pass_t, 3);
   memcpy(passes, out->post.passes, 2 * sizeof(*passes));
   passes[2] = (fw_post_pass_t){run->copy, NULL};
   out->post = (fw_post_chain_t){passes, 3};
}

static void set_level(Outpost *s, uint8_t rank)
{
   CHECK(wk_retarget(&s->gun, (wk_levels_t){{rank, rank}}, s->tick));
}

static void press(fw_game_t *g, fw_game_key_t key)
{
   outpost_module().event(g, &(fw_game_event_t){.type = FW_GAME_KEY_DOWN, .key = key});
}

static void fixture(fw_game_t *g, unsigned frame)
{
   Outpost *s = g->state;
   // Hold time still for A/B comparisons, including the moving helmet and gloves.
   switch (frame)
   {
      case 0:
         press(g, FW_KEY_TAB);
         press(g, FW_KEY_2);
         CHECK(!s->crossing);
         break;
      case 1:
         press(g, FW_KEY_1);
         break;
      case 2:
         press(g, FW_KEY_3);
         break;
      case 3:
         press(g, FW_KEY_2);
         press(g, FW_KEY_I);
         break;
      case 4:
         press(g, FW_KEY_I);
         for (unsigned i = 0; i < 19; ++i)
            press(g, FW_KEY_E);
         break;
      case 5:
         press(g, FW_KEY_0);
         outpost_module().event(g, &(fw_game_event_t){.type = FW_GAME_POINTER_DOWN, .button = 1});
         outpost_module().event(g, &(fw_game_event_t){.type = FW_GAME_POINTER_MOVE, .dx = 67.5f});
         outpost_module().event(g, &(fw_game_event_t){.type = FW_GAME_POINTER_UP, .button = 1});
         CHECK(!s->dragging && fabsf(s->angle - .54f) < .001f);
         break;
      case 6:
         press(g, FW_KEY_V);
         CHECK(s->inspect);
         break;
      case 7:
         press(g, FW_KEY_B);
         s->tick += 11;
         break;
      case 8:
         s->tick += 11;
         break;
      case 9:
         press(g, FW_KEY_M);
         s->tick += 22;
         break;
      case 10:
         s->angle = 2.42f;
         s->elevation = .48f;
         break;
      case 12:
         press(g, FW_KEY_TAB);
         press(g, FW_KEY_V);
         press(g, FW_KEY_4);
         CHECK(s->crossing && !s->inspect);
         CHECK(wk_equip(&s->gun, "shotgun", (wk_levels_t){{3, 3}}));
         break;
      case 13:
      case 14:
      case 15:
         press(g, FW_KEY_4 + frame - 12);
         break;
      case 16:
         press(g, FW_KEY_4);
         press(g, FW_KEY_TAB);
         break;
      case 17:
         press(g, FW_KEY_TAB);
         press(g, FW_KEY_V);
         break;
      case 18:
      case 19:
      case 20:
         press(g, FW_KEY_4 + frame - 17);
         break;
      case 21:
         press(g, FW_KEY_V);
         s->angle = 1.51f;
         break;
      case 22:
         press(g, FW_KEY_6);
         s->angle = 3.14f;
         break;
      case 23:
         press(g, FW_KEY_4);
         s->angle = .42f;
         s->elevation = .22f;
         break;
      case 24:
         press(g, FW_KEY_0);
         press(g, FW_KEY_8);
         break;
      case 25:
         press(g, FW_KEY_V);
         break;
      case 26:
         press(g, FW_KEY_M);
         s->tick += 14;
         break;
      case 27:
         s->tick += 27;
         break;
      case 28:
         press(g, FW_KEY_L);
         press(g, FW_KEY_4);
         press(g, FW_KEY_Z);
         CHECK(s->gun.recipe == s->lever.recipe && s->inspect && !s->magnification);
         break;
      case 29:
      case 32:
      {
         wk_result_t shot;
         CHECK(wk_begin(&s->gun, s->tick, &shot));
         s->tick += s->gun.action_ticks / 2;
         break;
      }
      case 30:
         s->tick += 50;
         press(g, FW_KEY_N);
         s->tick += 16;
         break;
      case 31:
         s->tick += 30;
         break;
      case 33:
      case 34:
         s->tick += 40;
         press(g, FW_KEY_N);
         s->tick += 40;
         break;
      case 35:
         s->angle = 2.41f;
         s->elevation = .35f;
         break;
      case 36:
         press(g, FW_KEY_V);
         break;
      case 37:
         press(g, FW_KEY_B);
         press(g, FW_KEY_C);
         press(g, FW_KEY_D);
         press(g, FW_KEY_P);
         press(g, FW_KEY_F);
         s->tick += 40;
         for (unsigned i = 0; i < 4; ++i)
            CHECK(s->gun.levels.rank[i] == 1);
         break;
      case 38:
         press(g, FW_KEY_B);
         s->tick += 40;
         break;
      case 39:
         press(g, FW_KEY_M);
         press(g, FW_KEY_L);
         CHECK(s->gun.recipe == s->shotgun.recipe && s->gun.levels.rank[0] == 5);
         press(g, FW_KEY_L);
         CHECK(s->gun.recipe == s->lever.recipe && s->gun.levels.rank[3] == 5);
         press(g, FW_KEY_5);
         press(g, FW_KEY_V);
         s->tick += 40;
         break;
      case 40:
         press(g, FW_KEY_4);
         press(g, FW_KEY_Z);
         CHECK(!s->inspect && s->magnification == 4);
         break;
      case 41:
         press(g, FW_KEY_6);
         press(g, FW_KEY_N);
         CHECK(!s->magnification && !s->gun.levels.rank[0]);
         press(g, FW_KEY_N);
         press(g, FW_KEY_N);
         s->tick += 40;
         press(g, FW_KEY_Z);
         CHECK(s->magnification == 2);
         break;
      case 42:
         press(g, FW_KEY_Z);
         press(g, FW_KEY_9);
         outpost_reset(s);
         CHECK(!s->magnification && s->mode == STORYBOOK && s->crossing);
         break;
      case 43:
         press(g, FW_KEY_TAB);
         break;
      case 44:
         press(g, FW_KEY_V);
         CHECK(s->inspect);
         break;
      case 45:
         press(g, FW_KEY_I);
         CHECK(s->no_lines);
         break;
      case 46:
         press(g, FW_KEY_I);
         press(g, FW_KEY_X);
         CHECK(!s->no_lines && s->mode == ASTRAL);
         break;
      case 47:
         press(g, FW_KEY_V);
         break;
      case 48:
         press(g, FW_KEY_TAB);
         CHECK(s->crossing && !s->inspect);
         break;
      case 49:
         s->angle = .58f;
         s->elevation = .22f;
         s->tick += 90;
         break;
      case 50:
         s->angle = 3.14159265f;
         s->elevation = .19f;
         break;
   }
}

enum
{
   SHOT = 72,
   STREET = (FAULT - KILN + 1) * SHOT,
   LENGTH = STREET + 105,
   STYLE_SHOT = 90,
   MERIDIAN_LENGTH = 462
};

static void reel(Outpost *s, unsigned i)
{
   s->tick = i * 2;
   if (i < STREET)
   {
      // Keep camera and light continuous through the first five cuts.
      s->mode = KILN + i / SHOT;
      s->angle = .396f * sinf(i * .031f);
      s->elevation = .019f + .108f * sinf(i * .036f);
      s->sun = -.99f + .34f * sinf(i * .028f);
      if (i == 45 || i == 202 || i == 321)
      {
         wk_result_t shot;
         CHECK(wk_begin(&s->gun, s->tick, &shot));
      }
      return;
   }
   unsigned t = i - STREET;
   if (!t)
   {
      s->inspect = true;
      outpost_reset(s);
      CHECK(wk_equip(&s->gun, "shotgun", (wk_levels_t){0}));
   }
   s->angle = 1.97f + .47f * cosf(t * .056f);
   s->elevation = .23f + .168f * sinf(t * .061f);
   if (t == 14)
      set_level(s, 3);
   if (t == 48)
      s->mode = KILN;
   if (t == 60)
      set_level(s, 5);
   if (t == 88)
   {
      wk_result_t shot;
      CHECK(wk_begin(&s->gun, s->tick, &shot));
   }
}

// The same controls as the live view. Half-speed on the turntable, then
// normal speed in the crossing to show the magnified view.
static void meridian_reel(fw_game_t *g, unsigned i)
{
   Outpost *s = g->state;
   if (!i)
   {
      press(g, FW_KEY_L);
      press(g, FW_KEY_V);
   }
   s->tick = i + 1;
   if (i < 376)
   {
      s->angle = 1.86f + .42f * cosf(.035f * i);
      s->elevation = .177f + .117f * sinf(.031f * i);
      s->sun = -.99f + .30f * sinf(.027f * i);
      if (i == 98 || i == 213 || i == 271)
         press(g, FW_KEY_N);
      if (i == 13 || i == 142 || i == 326)
      {
         wk_result_t shot;
         CHECK(wk_begin(&s->gun, s->tick, &shot));
      }
      return;
   }
   if (i == 376)
      press(g, FW_KEY_V);
   s->tick += i - 376;
   if (i == 405 || i == 446)
      press(g, FW_KEY_Z);
   if (s->magnification)
   {
      s->pan_x = .024f * sinf((i - 405) * .12f);
      s->pan_y = .061f * (1.f - cosf((i - 405) * .081f)) * .5f;
   }
}

typedef enum
{
   FIXTURES,
   CROSSING_REEL,
   MERIDIAN_REEL,
   STORY_REEL,
   ASTRAL_REEL
} CaptureMode;

static void style_reel(fw_game_t *g, unsigned i, bool astral)
{
   Outpost *s = g->state;
   if (!i)
      press(g, astral ? FW_KEY_X : FW_KEY_9);
   if (i == STYLE_SHOT)
      press(g, FW_KEY_TAB);
   s->tick = 2 * i;
   float t = (i % STYLE_SHOT) / (float)STYLE_SHOT;
   s->angle = .205f * cosf(3.14159f * t) * (s->crossing ? 1 : -1);
   s->elevation = .033f + .038f * sinf(3.14159f * t);
}

static void prepare(fw_game_t *g, bool paused)
{
   (void)paused;
   Capture *run = g->state;
   if (!run->copy)
   {
      run->copy = fw_renderer_load_post_shader(g->renderer, "copy.frag", 0);
      CHECK(run->copy);
      press(g, FW_KEY_H);
      CHECK(run->scene.hide);
   }
   CaptureMode record = *(const CaptureMode *)g->launch;
   if (record == STORY_REEL || record == ASTRAL_REEL)
      style_reel(g, run->frame, record == ASTRAL_REEL);
   else if (record == MERIDIAN_REEL)
      meridian_reel(g, run->frame);
   else if (record == CROSSING_REEL)
      reel(&run->scene, run->frame);
   else
      fixture(g, run->frame);
   bool wires = !record && run->frame == 11;
   if (wires != (renderer_wireframe_stats(g->renderer) != NULL))
      renderer_toggle_wireframe(g->renderer);
   CHECK(wires == (renderer_wireframe_stats(g->renderer) != NULL));
}

static void presented(fw_game_t *g, fw_frame_info_t info)
{
   Capture *s = g->state;
   CaptureMode record = *(const CaptureMode *)g->launch;
   CHECK(info.width && info.height && info.parts_visible >= (s->scene.inspect ? 5u : 4u));
   if (!renderer_wireframe_stats(g->renderer))
      CHECK(fw_renderer_asset_stats(g->renderer).sun_shadow_instances > 0);
   char path[80];
   if (record)
   {
      const char *dir = record == ASTRAL_REEL ? "astral" : record == STORY_REEL ? "story" :
                        record == MERIDIAN_REEL ? "lever" : "frames";
      snprintf(path, sizeof path, "%s/%04u.png", dir, s->frame);
   }
   else
      snprintf(path, sizeof path, "%s.png", frames[s->frame]);
   uint64_t hash = readback(g->renderer, info, 0, path);
   if (!record)
   {
      for (unsigned j = 0; j < s->frame; j++)
         CHECK(hash != s->hashes[j]);
      s->hashes[s->frame] = hash;
      printf("%s   %u visible world parts   %u draws\n", path, info.parts_visible, info.draws);
   }
   const unsigned counts[] = {SDL_arraysize(frames), LENGTH, MERIDIAN_LENGTH, 2 * STYLE_SHOT, 2 * STYLE_SHOT};
   unsigned count = counts[record];
   if (++s->frame == count)
   {
      puts("PASS  Fieldwork comic scene, part poses, shadow maps, ink and GPU readback");
      fw_game_exit(g, 0);
   }
}

int main(int argc, char **argv)
{
   CaptureMode record = FIXTURES;
   if (argc > 1 && !strcmp(argv[1], "--record"))
      record = CROSSING_REEL;
   if (argc > 1 && !strcmp(argv[1], "--lever"))
      record = MERIDIAN_REEL;
   if (argc > 1 && !strcmp(argv[1], "--storybook"))
      record = STORY_REEL;
   if (argc > 1 && !strcmp(argv[1], "--astral"))
      record = ASTRAL_REEL;
   fw_game_config_t cfg = outpost_config();
   cfg.fixed_frame = true;
   cfg.immediate_present = true;
   fw_game_module_t module = outpost_module();
   module.state_size = sizeof(Capture);
   module.fixed_update = prepare;
   module.overlay = capture_overlay;
   module.presented = presented;
   return fw_game_run(&cfg, &module, &record);
}
