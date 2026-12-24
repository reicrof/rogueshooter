// Standalone, non-checkpointed inspector for the public Fieldwork game API.
#include "weapon.h"
#include "studio.h"
#include <fieldwork/game.h>
#include "../editor_catalog.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct
{
   bool smoke;
   const char *recipe;
} Options;
typedef struct
{
   wk_state_t weapon;
   wk_art_t *art;
   bool boxes;
   unsigned current, pending, presented;
   uint64_t tick;
   wk_levels_t wanted;
   float heading, span;
   bool use, held, smoke;
   fw_ui_canvas_t ui;
} Inspector;

static wk_levels_t maximum(uint32_t id)
{
   wk_levels_t result = {0};
   for (unsigned i = 0; wk_axis(id, i); i++)
      result.rank[i] = WK_RANK;
   return result;
}

// Pick one scale per recipe so that upgrades can be compared at the same zoom.
static bool equip(Inspector *p, unsigned index)
{
   const char *key = wk_name(index);
   if (!wk_equip(&p->weapon, key, (wk_levels_t){0}))
      return false;
   p->current = p->pending = index;
   p->wanted = p->weapon.levels;
   p->use = false;
   wk_state_t target;
   wk_pose_t pose;
   if (!wk_equip(&target, key, maximum(p->weapon.recipe)) || !wk_sample(&target, 0, 0, &pose))
      return false;
   float lo = 0, hi = 0;
   for (unsigned i = 0; i < pose.count; i++)
   {
      const wk_node_t *n = pose.nodes + i;
      if (n->visibility <= 0)
         continue;
      lo = fminf(lo, fminf(n->base.z, n->tip.z));
      hi = fmaxf(hi, fmaxf(n->base.z, n->tip.z));
   }
   p->span = fmaxf(.6f, hi - lo);
   return true;
}
static bool init(fw_game_t *g)
{
   Inspector *p = g->state;
   p->heading = 1.82f;
   const Options *options = g->launch;
   p->smoke = options->smoke;
   p->art = fw_alloc_push_struct_array(g->engine, wk_art_t, wk_count());
   const fw_part_library_t **libs = fw_alloc_push_struct_array(g->engine, const fw_part_library_t *, wk_count());
   for (unsigned j = 0; j < wk_count(); j++)
   {
      wk_state_t s;
      if (!wk_equip(&s, wk_name(j), (wk_levels_t){0}))
         return false;
      const char *path = wk_library(s.recipe);
      if (!path)
         continue;
      for (unsigned k = 0; k < j; k++)
         if (libs[k] && !strcmp(wk_library(p->art[k].recipe), path))
         {
            libs[j] = libs[k];
            break;
         }
      if (!libs[j])
         libs[j] = fw_renderer_load_parts(g->renderer, path);
      if (!wk_bind(p->art + j, s.recipe, libs[j]))
      {
         fprintf(stderr, "Failed to bind %s to %s\n", path, wk_name(j));
         return false;
      }
   }
   unsigned i = 0;
   while (wk_name(i) && strcmp(wk_name(i), options->recipe))
      i++;
   if (i == wk_count())
   {
      fprintf(stderr, "Unknown recipe %s. Run make list to see available IDs.\n", options->recipe);
      return false;
   }
   return equip(p, i);
}

static void input(fw_game_t *g, const fw_game_event_t *e)
{
   Inspector *p = g->state;
   if (e->type != FW_GAME_KEY_DOWN || p->smoke)
      return;
   if (e->key == FW_KEY_LEFT || e->key == FW_KEY_RIGHT)
   {
      p->heading += e->key == FW_KEY_LEFT ? -.12f : .12f;
      return;
   }
   if (e->repeat)
      return;
   if (e->key == FW_KEY_ESCAPE)
      fw_game_exit(g, 0);
   if (e->key == FW_KEY_B)
      p->boxes = !p->boxes;
   if (e->key == FW_KEY_V)
      p->held = !p->held;
   if (e->key == FW_KEY_S)
      fw_game_set_time_scale(g, fw_game_time_scale(g) < 1 ? 1.f : .25f);
   if (e->key == FW_KEY_TAB)
      p->pending = (p->pending + (e->shift ? wk_count() - 1 : 1)) % wk_count();
   if (e->key == FW_KEY_SPACE)
      p->use = true;
   if (e->key == FW_KEY_M)
      p->wanted = maximum(p->weapon.recipe);
   if (e->key == FW_KEY_0)
      p->wanted = (wk_levels_t){0};
   if (e->key >= FW_KEY_1 && e->key <= FW_KEY_4)
   {
      unsigned i = e->key - FW_KEY_1;
      if (wk_axis(p->weapon.recipe, i))
         p->wanted.rank[i] = (p->wanted.rank[i] + (e->shift ? WK_RANK : 1)) % (WK_RANK + 1);
   }
}
static void update(fw_game_t *g, bool paused)
{
   if (paused)
      return;
   Inspector *p = g->state;
   p->tick++;
   if (p->smoke)
   {
      p->pending = p->presented / 4;
      p->held = (p->presented % 4) >= 2;
   }
   if (p->pending != p->current && !equip(p, p->pending))
   {
      fw_game_exit(g, 1);
      return;
   }
   if (p->smoke)
   {
      p->wanted = maximum(p->weapon.recipe);
      p->use = true;
      p->tick += 12;
   }
   if (!wk_retarget(&p->weapon, p->wanted, p->tick))
      fw_game_exit(g, 1);
   wk_result_t event;
   if (p->use)
      wk_begin(&p->weapon, p->tick, &event);
   p->use = false;
}
static fw_camera_t camera(const fw_game_t *g, float alpha)
{
   (void)alpha;
   const Inspector *p = g->state;
   if (p->held)
      return (fw_camera_t){0};
   return (fw_camera_t){.eye = {0, .6f, 2.35f}, .pitch = -.25f, .ortho_height = p->span * .79f};
}
static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *draw)
{
   const Inspector *p = ctx->state;
   studio(draw);
   if (p->held)
      return;
   wk_pose_t pose, rest;
   wk_state_t neutral = p->weapon;
   neutral.action_ticks = 0;
   if (!wk_sample(&p->weapon, p->tick, ctx->alpha, &pose) || !wk_sample(&neutral, p->tick, ctx->alpha, &rest))
      return;
   // Center on the resting profile, leaving the action free to move.
   float lo = 0, hi = 0;
   for (unsigned i = 0; i < rest.count; i++)
   {
      const wk_node_t *n = rest.nodes + i;
      float k = n->visibility;
      lo = fminf(lo, k * fminf(n->base.z, n->tip.z));
      hi = fmaxf(hi, k * fmaxf(n->base.z, n->tip.z));
   }
   float mid = .5f * (lo + hi);
   fw_vec3_t origin = fw_vec3(-mid * sinf(p->heading), .025f, mid * cosf(p->heading));
   if (!p->boxes && p->art[p->current].recipe)
   {
      fw_view_t basis = fw_view_prepare((fw_camera_t){.yaw = p->heading}, (fw_viewport_t){1, 1, 1});
      wk_meshes(&pose, p->art + p->current, &basis, origin, 1, ctx->frame, &draw->parts);
      return;
   }
   fw_rigid_batch_t *batch = fw_scene_rigid_batches(draw, ctx->frame, 1);
   wk_world_batch(&pose, origin, p->heading, 1, ctx->frame, batch);
}
static void overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *draw, fw_frame_overlay_t *out)
{
   (void)draw;
   Inspector *p = g->state;
   wk_result_t result;
   if (!wk_resolve(&p->weapon, &result))
   {
      fw_game_exit(g, 1);
      return;
   }
   if (p->held)
   {
      wk_pose_t pose;
      fw_vec3_t hand = fw_vec3(.18f, -.16f, .52f);
      fw_vec3_t origin;
      fw_view_t basis = held_basis(*view, &origin);
      bool mesh = !p->boxes && p->art[p->current].recipe;
      if (!wk_sample(&p->weapon, p->tick, fw_game_alpha(g), &pose) ||
          !(mesh ? wk_meshes(&pose, p->art + p->current, &basis, origin, .68f, g->frame, &out->parts)
                 : wk_overlay(&pose, view, hand, .54f, g->frame, out)) ||
          (mesh && !out->parts.count))
      {
         fw_game_exit(g, 1);
         return;
      }
   }
   fw_ui_canvas_t *ui = &p->ui;
   fw_game_ui_begin(g, ui);
   out->ui = ui;
   const uint32_t ink = 0x101a21f2, paper = 0xfbf6eaff, gold = 0xffbf61ff, mint = 0x70dfc3ff;
   char line[192];
   float w = ui->width, h = ui->height;
   fw_ui_rect(ui, (fw_ui_rect_t){0, 0, w, 95}, ink);
   fw_ui_rect(ui, (fw_ui_rect_t){0, h - 103, w, 103}, ink);
   snprintf(line, sizeof line, "%s   /   %s   /   %s", wk_name(p->current), wk_form(&result), wk_action(&result));
   fw_ui_text(ui, 28, 12, FW_UI_HEADING, 26, 0, paper, line);
   if (p->art[p->current].recipe)
      fw_ui_text(ui, w - 317, 17, FW_UI_MONO, 15, 0, gold, p->boxes ? "B   BOXES" : "B   MESH");
   fw_ui_text(ui, w - 164, 17, FW_UI_MONO, 15, 0, mint, p->held ? "V   IN HAND" : "V   PROFILE");
   fw_ui_text(ui, w - 164, 56, FW_UI_MONO, 15, 0, mint, fw_game_time_scale(g) < 1 ? "S   0.25x" : "S   1.00x");
   float x = 28;
   for (unsigned i = 0; wk_stat_name(result.recipe, i); i++)
   {
      snprintf(line, sizeof line, "%s  %.3g", wk_stat_name(result.recipe, i), result.stats[i]);
      fw_ui_text(ui, x, 57, FW_UI_MONO, 16, 0, gold, line);
      x += fw_ui_text_width(FW_UI_MONO, 16, 0, line) + 25;
   }
   for (unsigned i = 0; wk_axis(result.recipe, i); i++)
   {
      x = 28 + i * (w - 56) / WK_INPUTS;
      snprintf(line, sizeof line, "[%u]  %s", i + 1, wk_axis(result.recipe, i));
      fw_ui_text(ui, x, h - 94, FW_UI_BODY, 18, 0, paper, line);
      for (int j = 0; j < WK_RANK; j++)
         fw_ui_rect(ui, (fw_ui_rect_t){x + j * 24, h - 63, 20, 5}, j < p->weapon.levels.rank[i] ? mint : 0x42505aff);
   }
   fw_ui_text(
       ui,
       28,
       h - 37,
       FW_UI_BODY,
       16,
       0,
       paper,
       "Tab   Recipe       1-4   Raise       Shift   Reverse       M   Max       0   Reset       Space   Use       "
       "Arrows   Rotate       Esc   Exit");
}
static void presented(fw_game_t *g, fw_frame_info_t info)
{
   Inspector *p = g->state;
   if (!p->smoke)
      return;
   bool mesh = p->art[p->current].recipe != 0;
   if (!info.draws || (!p->held && !(mesh ? info.parts_visible : info.rigid_visible)) ||
       (p->held && info.parts_visible))
   {
      fprintf(stderr, "Missing draws for %s\n", wk_name(p->current));
      fw_game_exit(g, 1);
   }
   else if (++p->presented == 4 * wk_count())
   {
      printf("Presented %u frames across %u recipes.\n", p->presented, wk_count());
      fw_game_exit(g, 0);
   }
}
int main(int argc, char **argv)
{
   bool smoke = argc == 2 && !strcmp(argv[1], "--smoke");
   fw_hdr_t hdr = {.pbr = true, .exposure_ev = .16f};
   fw_game_config_t config = {
       .hdr = &hdr,
       .title = "Fieldwork   /   Weapon study",
       .resizable = true,
       .fixed_frame = smoke,
       .offscreen = smoke,
       .width = 1080,
       .height = 675};
   fw_game_module_t module = {
       .editor_groups = "Weapons",
       .editor_catalog = rogue_editor_catalog,
       .state_size = sizeof(Inspector),
       .init = init,
       .event = input,
       .fixed_update = update,
       .camera = camera,
       .build_scene = scene,
       .overlay = overlay,
       .presented = presented};
   Options options = {smoke, argc > 1 && !smoke ? argv[1] : "shotgun"};
   return fw_game_run(&config, &module, &options);
}
