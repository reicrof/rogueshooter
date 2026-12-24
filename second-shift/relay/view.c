#include "relay.h"
#include "carbine.h"

#include <stdio.h>
#include <string.h>

#define INK 0x111f28f4
#define PAPER 0xf5efdcff
#define AMBER 0xffbc68ff
#define AQUA 0x77e0cdff

static const char *weapon_name(RelayUpgrade upgrade)
{
   static const char *const names[] = {"Pulse carbine", "Carbine / Overcharge", "Carbine / Quick cycle"};
   return names[upgrade];
}

static void hud(fw_game_t *g, bool aimed)
{
   Relay *app = g->state;
   RelayRun *r = &app->encounter->run;
   fw_ui_canvas_t *ui = &app->hud;
   fw_game_ui_begin(g, ui);
   ui->theme.accent = AQUA;
   ui->theme.control = 0x243840ff;
   ui->theme.border = 0x42575eff;
   ui->theme.text = PAPER;
   ui->theme.radius = 3;

   static const char *const objective[] = {
       "", "Collect the amber core", "Fit the relay core", "Cross into the next room",
       "Reach the teal extraction pad", "Extraction complete", "Suit offline"};
   char text[196];
   snprintf(text, sizeof(text), "Clear the room   /   %u remaining", r->room->living);
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){22, 20, 392, 66}, 5, INK);
   fw_ui_rect(ui, (fw_ui_rect_t){22, 20, 4, 66}, r->room == app->encounter->level.start ? AMBER : AQUA);
   fw_ui_text(ui, 39, 26, FW_UI_HEADING, 16, 1, AMBER, r->room->name);
   fw_ui_text(ui, 39, 49, FW_UI_BODY, 19, 0, PAPER, r->phase == FIGHT ? text : objective[r->phase]);

   float bottom = ui->height - 72;
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){22, bottom, 246, 50}, 5, INK);
   snprintf(text, sizeof(text), "SUIT  %d", r->health);
   fw_ui_text(ui, 37, bottom + 4, FW_UI_HEADING, 19, 1, PAPER, text);
   fw_ui_rect(ui, (fw_ui_rect_t){38, bottom + 33, 210, 5}, 0x42575eff);
   fw_ui_rect(ui, (fw_ui_rect_t){38, bottom + 33, r->health * 2.1f, 5}, r->health > 30 ? AQUA : AMBER);

   float right = ui->width - 278;
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){right, bottom, 256, 50}, 5, INK);
   fw_ui_text(ui, right + 14, bottom + 4, FW_UI_HEADING, 18, 0, PAPER, weapon_name(r->upgrade));
   snprintf(text, sizeof(text), "%s  /  Hold to fire", fw_bindings_hint(g->input, FIRE));
   fw_ui_text(ui, right + 15, bottom + 27, FW_UI_BODY, 14, 0, AMBER, text);

   float cx = ui->width * .5f, cy = ui->height * .5f;
   if (!fw_game_paused(g))
   {
      uint32_t color = aimed ? AMBER : PAPER;
      fw_ui_rect(ui, (fw_ui_rect_t){cx - 9, cy - 1, 5, 2}, color);
      fw_ui_rect(ui, (fw_ui_rect_t){cx + 4, cy - 1, 5, 2}, color);
      fw_ui_rect(ui, (fw_ui_rect_t){cx - 1, cy - 9, 2, 5}, color);
      fw_ui_rect(ui, (fw_ui_rect_t){cx - 1, cy + 4, 2, 5}, color);
      if (r->hurt_until > r->time.game_ticks + FW_TICKS_MS(500))
         fw_ui_rect(ui, (fw_ui_rect_t){0, 0, ui->width, 7}, 0xf17355ff);
      return;
   }

   fw_ui_rect(ui, (fw_ui_rect_t){0, 0, ui->width, ui->height}, 0x07121aa8);
   float x = cx - 243, y = cy - 102;
   fw_ui_rounded_rect(ui, (fw_ui_rect_t){x, y, 486, 204}, 9, INK);
   fw_ui_rect(ui, (fw_ui_rect_t){x + 24, y + 22, 40, 3}, AMBER);
   const char *title = app->menu ? "Run paused" : r->phase == FIT_CORE ? "Fit the relay core"
                               : r->phase == ESCAPED ? "Extraction complete" : "Suit offline";
   fw_ui_text(ui, x + 24, y + 34, FW_UI_HEADING, 35, 0, PAPER, title);
   if (!app->menu && r->phase == FIT_CORE)
   {
      fw_ui_text(ui, x + 25, y + 92, FW_UI_BODY, 18, 0, PAPER, "Choose one carbine modification.");
      ui->theme.accent = AMBER;
      fw_ui_key_hint(ui, (fw_ui_rect_t){x + 25, y + 122, 436, 32}, fw_bindings_hint(g->input, POWER),
                  "Overcharge   /   double damage");
      ui->theme.accent = AQUA;
      fw_ui_key_hint(ui, (fw_ui_rect_t){x + 25, y + 156, 436, 32}, fw_bindings_hint(g->input, CYCLE),
                  "Quick cycle   /   double fire rate");
   }
   else
   {
      if (app->menu)
         fw_ui_key_hint(ui, (fw_ui_rect_t){x + 25, y + 91, 430, 32}, fw_bindings_hint(g->input, PAUSE), "Resume");
      else
      {
         snprintf(text, sizeof(text), "%u hits from %u shots   /   %s", r->hits, r->shots, weapon_name(r->upgrade));
         fw_ui_label(ui, (fw_ui_rect_t){x + 25, y + 91, 436, 32}, FW_UI_BODY, 18, PAPER, text);
      }
      fw_ui_rect(ui, (fw_ui_rect_t){x + 25, y + 135, 436, 1}, 0x354952ff);
      ui->theme.accent = AMBER;
      fw_ui_key_hint(ui, (fw_ui_rect_t){x + 25, y + 151, 244, 30}, fw_bindings_hint(g->input, RESTART), "Restart run");
      fw_ui_key_hint(ui, (fw_ui_rect_t){x + 288, y + 151, 170, 30}, fw_bindings_hint(g->input, QUIT), "Quit");
   }
}

static fw_instance_t box(fw_vec3_t center, fw_vec3_t size, fw_vec3_t tint, fw_surface_t tile)
{
   return (fw_instance_t){.center = center, .size = size, .tint = tint, .tile = tile};
}

fw_camera_t relay_camera(const fw_game_t *g, float alpha)
{
   const RelayRun *r = &((const Relay *)g->state)->encounter->run;
   fw_vec3_t player = fw_entity_pose(g->entities, r->player, alpha).position;
   return (fw_camera_t){.eye = fw_add(player, fw_vec3(0, .59f, 0)), .yaw = r->yaw, .pitch = r->pitch};
}

void relay_scene(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Relay *app = ctx->state;
   scene->maps = &app->drawing;
   scene->map_count = 1;
   relay_draw(app->encounter, ctx, scene);
}

// Show authored spawns, including newly placed objects, without creating
// gameplay bodies or starting the encounter.
static void preview(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const fw_map_marker_t *markers = fw_map_markers(ctx->editor_map);
   unsigned capacity = 0, wardens = 0, count = 0;
   for (const fw_map_marker_t *m = markers; m; m = m->next)
      ++capacity;
   fw_instance_t *actors = fw_alloc_push_struct_array(ctx->frame, fw_instance_t, capacity);
   fw_instance_t *boxes = fw_alloc_push_struct_array(ctx->frame, fw_instance_t, capacity);
   for (const fw_map_marker_t *m = markers; m; m = m->next)
   {
      char kind[24];
      if (fw_map_marker_string(m, "relay_kind", kind, sizeof(kind)) != FW_MAP_STRING)
         continue;
      const float *t = m->transform;
      fw_vec3_t center = fw_vec3(t[12], t[13], t[14]);
      if (!strcmp(kind, "warden"))
      {
         actors[wardens] = box(center, fw_vec3(1, 1, 1), fw_vec3(.92f, .34f, .18f), FW_PANEL);
         actors[wardens++].yaw = atan2f(t[8], t[10]);
      }
      else if (!strcmp(kind, "gate"))
      {
         fw_vec3_t size = {fabsf(t[0]) + fabsf(t[4]) + fabsf(t[8]), fabsf(t[1]) + fabsf(t[5]) + fabsf(t[9]),
                           fabsf(t[2]) + fabsf(t[6]) + fabsf(t[10])};
         boxes[count++] = box(center, size, fw_vec3(.65f, .37f, .19f), FW_HAZARD);
      }
      else if (!strcmp(kind, "core"))
         boxes[count++] = box(center, fw_vec3(.7f, .7f, .7f), fw_vec3(1.6f, .88f, .22f), FW_SIGNAL);
      else if (!strcmp(kind, "exit"))
         boxes[count++] = box(fw_add(center, fw_vec3(0, 1.2f, 0)), fw_vec3(.2f, 2.4f, .2f), fw_vec3(.3f, 1.4f, 1), FW_SIGNAL);
   }
   fw_rigid_batch_t *batches = fw_scene_rigid_batches(scene, ctx->frame, 2);
   batches[0] = (fw_rigid_batch_t){
       .mesh = relay_warden_mesh, .palette = warden_palette, .poses = actors, .count = wardens, .flags = FW_RIGID_DRAW};
   batches[1] = fw_rigid_boxes(boxes, count);
}

void relay_draw(const RelayEncounter *encounter, const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   if (ctx->editor_map)
   {
      preview(ctx, scene);
      return;
   }
   const RelayRun *r = &encounter->run;
   fw_vec3_t player = fw_entity_pose(ctx->entities, r->player, ctx->alpha).position;
   fw_rigid_batch_t *batches = fw_scene_rigid_batches(scene, ctx->frame, 2);
   unsigned living = 0;
   fw_instance_t *actors = fw_alloc_push_struct_array(ctx->frame, fw_instance_t, encounter->level.warden_count);
   fw_entity_id_t *ids = fw_alloc_push_struct_array(ctx->frame, fw_entity_id_t, encounter->level.warden_count);
   for (unsigned i = 0; i < encounter->level.warden_count; ++i)
   {
      const Warden *w = &encounter->level.wardens[i];
      if (w->health <= 0)
         continue;

      unsigned index = living++;
      fw_vec3_t center = fw_entity_pose(ctx->entities, w->id, ctx->alpha).position;
      fw_vec3_t tint = w->flash_until > r->time.game_ticks ? fw_vec3(1.7f, 1.5f, 1.2f) : fw_vec3(.92f, .34f, .18f);
      actors[index] = box(center, fw_vec3(1, 1, 1), tint, FW_PANEL);
      actors[index].yaw = atan2f(center.x - player.x, center.z - player.z);
      ids[index] = w->id;
   }
   batches[0] = (fw_rigid_batch_t){
       .mesh = relay_warden_mesh, .palette = warden_palette, .poses = actors, .entities = ids,
       .count = living, .flags = FW_RIGID_DRAW | FW_RIGID_PICK};

   fw_instance_t *boxes = fw_alloc_push_struct_array(ctx->frame, fw_instance_t, encounter->level.room_count + 1);
   unsigned n = 0;
   for (unsigned i = 0; i < encounter->level.room_count; ++i)
   {
      const RelayRoom *room = &encounter->level.rooms[i];
      if (fw_entity_lookup(ctx->entities, room->gate_id).body)
         boxes[n++] = box(room->gate.center, room->gate.size, fw_vec3(.65f, .37f, .19f), FW_HAZARD);
   }
   if (r->phase == FIND_CORE || r->phase == FIT_CORE)
   {
      float spin = (float)(r->time.game_ticks % (4 * FW_TICK_RATE)) * FW_TICK_DT * 1.5707963f;
      fw_vec3_t center = fw_add(r->room->reward.center, fw_vec3(0, .16f * sinf(2 * spin), 0));
      boxes[n] = box(center, fw_vec3(.7f, .7f, .7f), fw_vec3(1.6f, .88f, .22f), FW_SIGNAL);
      boxes[n].yaw = spin;
      boxes[n++].tilt = .75f;
   }
   if (r->phase == EXTRACTION)
      boxes[n++] = box(fw_add(r->room->reward.center, fw_vec3(0, 1.2f, 0)), fw_vec3(.2f, 2.4f, .2f), fw_vec3(.3f, 1.4f, 1), FW_SIGNAL);
   batches[1] = fw_rigid_boxes(boxes, n);
}

void relay_overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *scene, fw_frame_overlay_t *out)
{
   Relay *app = g->state;
   const RelayRun *r = &app->encounter->run;
   bool aimed = relay_aim(g, view, scene).value != 0;

   carbine_draw(r->upgrade != STOCK, r->shots ? r->time.game_ticks - r->last_shot : UINT64_MAX, g->frame, view, out);
   hud(g, aimed);
   out->ui = &app->hud;
}
