#include "shift.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum
{
   USE = ACTION_COUNT
};

// The service faces are on the approach side of the two platform props.
// Keep the prompt out of the canteen on the other side of the brick wall.
typedef enum
{
   NONE,
   PHONE,
   STORES
} Service;
static Service nearby(const Shift *s)
{
   const RelayEncounter *e = s->relay.encounter;
   fw_vec3_t p = fw_entity_position(e->entities, e->run.player);
   fw_vec3_t phone = fw_sub(p, s->scenery.phone);
   fw_vec3_t repair = fw_sub(p, s->scenery.repair);
   if (phone.y >= 0 && phone.y <= 2.05f && phone.z > -.13f && hypotf(phone.x, phone.z) < 1.85f)
      return PHONE;
   if (repair.y >= 0 && repair.y <= 2.05f && repair.z > -.03f && hypotf(repair.x, repair.z) < 1.85f)
      return STORES;
   return NONE;
}

static void confirm(Shift *s, const char *notice)
{
   s->notice_until = s->relay.encounter->run.time.game_ticks + FW_TICKS_MS(1800);
   s->notice = notice;
   if (s->relay.confirm)
      fw_audio_play(s->relay.audio, 0, s->relay.confirm, .55f, false);
}

static void event(fw_game_t *g, const fw_game_event_t *ev)
{
   Shift *s = g->state;
   RelayRun *r = &s->relay.encounter->run;
   bool pressed = fw_game_event_pressed(ev);
   if (pressed && ev->action == RESTART && fw_game_paused(g))
   {
      s->tickets = 0;
      s->phone = IDLE_PHONE;
      s->notice = NULL;
   }
   if (!pressed || ev->action != USE)
   {
      relay_module.event(g, ev);
      return;
   }
   if (s->relay.menu)
      return;
   // Night Call is a single return to the phone. Leave the live encounter,
   // including defeated enemies and opened shutters, exactly where it was.
   if (r->phase == DOWN && s->phone == CALL_PLACED)
   {
      fw_vec3_t stopped = {0};
      if (!fw_entity_teleport(g->entities, r->player, fw_add(s->scenery.phone, fw_vec3(0, .93f, 1.32f)), &stopped))
         return;
      s->phone = CALL_USED;
      r->health = 100;
      r->phase = FIGHT;
      r->yaw = -.42f;
      r->pitch = -.055f;
      r->hurt_until = r->time.game_ticks + FW_TICKS_MS(1000);
      fw_game_set_paused(g, false);
      fw_window_capture(g->window, true);
      confirm(s, "Call answered   /   Suit restored");
      return;
   }
   if (fw_game_paused(g))
      return;
   Service at = nearby(s);
   if (at == PHONE && s->phone == IDLE_PHONE)
   {
      s->phone = CALL_PLACED;
      confirm(s, "Night Call   /   One return saved");
   }
   if (at == STORES && s->tickets && r->health < 100)
   {
      --s->tickets;
      r->health = r->health > 60 ? 100 : r->health + 40;
      confirm(s, "Repair dispensed   /   One ticket punched");
   }
}

static void service_prompt(fw_game_t *g)
{
   Shift *s = g->state;
   const RelayRun *r = &s->relay.encounter->run;
   fw_ui_canvas_t *ui = &s->relay.hud;
   bool paused = fw_game_paused(g);
   char price[88];
   const char *text = NULL;
   bool active = false;
   if (paused)
   {
      if (s->relay.menu || r->phase != DOWN || s->phone != CALL_PLACED)
         return;
      text = "Night Call   /   Return to the phone";
      active = true;
   }
   else if (s->notice && r->time.game_ticks < s->notice_until)
      text = s->notice;
   else
      switch (nearby(s))
      {
         case PHONE:
            active = s->phone == IDLE_PHONE;
            text = active                    ? "Night Call   /   Save a return"
                   : s->phone == CALL_PLACED ? "Night Call   /   Return saved"
                                             : "Night Call   /   Line closed";
            break;
         case STORES:
            active = s->tickets && r->health < 100;
            snprintf(price, sizeof price, "Repair +40   /   1 ticket   /   %u held", s->tickets);
            text = active             ? price
                   : r->health == 100 ? "Stores   /   Suit fully repaired"
                                      : "Stores   /   Inspectors carry tickets";
            break;
         default:
            return;
      }
   float w = fminf(404.f, ui->width - 30.f);
   float top = paused ? fminf(ui->height - 38.f, ui->height * .5f + 114.f) : ui->height * .69f;
   fw_ui_rect_t box = {(ui->width - w) * .5f, top, w, 38.f};
   fw_ui_rounded_rect(ui, box, 4, 0x241f32f6);
   box.x += 12;
   box.w -= 24;
   if (active)
      fw_ui_key_hint(ui, box, fw_bindings_hint(g->input, USE), text);
   else
      fw_ui_label(ui, box, FW_UI_BODY, 16, 0xffca87ff, text);
}

static bool equip(Shift *s)
{
   s->upgrade = STOCK;
   s->shots = 0;
   return wk_equip(&s->gun, "forge", (wk_levels_t){{2, 2, 3, 2}});
}

const PrintGrain grain_defaults = {.value = {92, 100, 38}};

static bool start(fw_game_t *game)
{
   Shift *s = game->state;
   s->grain = grain_defaults;
   if (!relay_module.init(game) || !equip(s))
      return false;
   const fw_part_library_t *actors = fw_renderer_load_parts(game->renderer, "assets/shift-actors.glb");
   if (!actors)
      return false;
   s->electric = fw_part_find(actors, "Electric");
   s->coat = fw_part_find(actors, "Inspector");
   s->boot = fw_part_find(actors, "Boot");
   s->print = fw_renderer_load_post_shader(game->renderer, "grain.frag", 16);
   s->smooth = fw_renderer_load_post_shader(game->renderer, "smooth.frag", 0);
   return s->electric && s->coat && s->boot && s->print && s->smooth &&
          (s->custom ||
           wk_bind(&s->carbine, s->gun.recipe, fw_renderer_load_parts(game->renderer, wk_library(s->gun.recipe))));
}

static void update(fw_game_t *game, bool paused)
{
   Shift *s = game->state;
   const RelayRoom *room = s->relay.encounter->run.room;
   unsigned before = room->living;
   relay_update(game, paused);
   if (room->living < before)
      s->tickets += before - room->living;
   RelayRun *run = &s->relay.encounter->run;
   // Jumping off the upper landing can clear a lower guardrail. Restore
   // the last entrance if the player slips beneath the suspended decks.
   if (!paused && fw_entity_position(game->entities, run->player).y < -8.f)
   {
      const RelayLevel *level = &s->relay.encounter->level;
      fw_vec3_t at = run->room == level->start ? level->player_spawn : run->room->entry.center;
      fw_vec3_t stopped = {0};
      if (!fw_entity_teleport(game->entities, run->player, at, &stopped))
         fw_game_exit(game, 1);
   }
   if (s->custom)
      return;
   if (run->shots < s->shots || (s->upgrade && !run->upgrade))
      equip(s);
   if (run->upgrade != s->upgrade)
   {
      wk_levels_t ranks = run->upgrade == OVERCHARGE ? (wk_levels_t){{5, 2, 3, 4}} : (wk_levels_t){{2, 5, 5, 2}};
      wk_retarget(&s->gun, ranks, run->time.game_ticks);
      s->upgrade = run->upgrade;
   }
   if (run->shots != s->shots)
   {
      wk_result_t action;
      // Relay owns cadence. Resample the visual kick for every accepted shot.
      s->gun.action_ticks = 0;
      if (wk_begin(&s->gun, run->time.game_ticks, &action))
         s->gun.action_ticks = relay_fire_interval(run->upgrade);
      s->shots = run->shots;
   }
}

// The private sky and lighting shaders share one atmosphere triplet. Its
// third float can represent these 24 integer bits exactly. See paper.glsl.
static float print_settings(const PrintGrain *grain, const RelayEncounter *e)
{
   unsigned signal = e->run.phase == EXTRACTION || e->run.phase == ESCAPED ? 3
                     : e->run.upgrade                                      ? 2
                     : !e->level.start->living                             ? 1
                                                                           : 0;
   return (float)(grain->value[GRAIN_SIZE] | (grain->value[GRAIN_INTENSITY] << 8) |
                  (grain->value[GRAIN_FALLOFF] << 16) | (signal << 22));
}

static void draw(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Shift *s = ctx->state;
   const RelayEncounter *e = s->relay.encounter;
   relay_scene(ctx, scene);
   float t = ((e->run.time.game_ticks % (FW_TICK_RATE * 1800)) + ctx->alpha) * FW_TICK_DT;
   fw_environment_t *sky = fw_alloc_push_struct(ctx->frame, fw_environment_t);
   *sky = (fw_environment_t){
       .ambient = {.32f, .29f, .44f},
       .atmosphere_tint = {1 + s->scenery.district, t, print_settings(&s->grain, e)},
       .sun = {
           .type = FW_LIGHT_SUN,
           .direction = {.72f, -.87f, .48f},
           .color = {1, .75f, .61f},
           .intensity = 1,
           .cast_shadows = true}};
   scene->environment = sky;
   scene->sun_resolution = 2048;
   scene->shadow_distance = 35;
   // Keep Relay's pick volume and entity IDs. Replace the block render with
   // the posed coat and boots, aligned with the interpolated physics body.
   fw_rigid_batch_t *rigid = fw_alloc_push_struct_array(ctx->frame, fw_rigid_batch_t, scene->rigid_count);
   fw_part_batch_t *b = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, 3);
   fw_part_pose_t *cars = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, 2);
   cars[0] = cars[1] = fw_part_identity();
   cars[0].origin = fw_vec3(fmodf(t * 9.1f + 74, 192) - 96, 10.353f, -27);
   cars[1].origin = fw_vec3(96 - fmodf(t * 7.4f + 88, 192), 3.453f, -82);
   b[0] = (fw_part_batch_t){.part = s->electric, .poses = cars, .count = 2};
   unsigned count = s->scenery.district ? 0 : 1;
   if (s->scenery.district == NIGHT_MAIL)
   {
      fw_vec3_t track = fw_scene_marker_position(ctx, "High line", s->scenery.track);
      cars[0].origin = fw_add(track, fw_vec3(fmodf(t * 9.1f + 50, 146) - 73, 0, 0));
      b[0].count = 1;
      count = 1;
   }
   for (unsigned i = 0; i < scene->rigid_count; i++)
   {
      rigid[i] = scene->rigid[i];
      const fw_rigid_batch_t *a = &rigid[i];
      if (a->mesh.parts != relay_warden_mesh.parts || !a->count)
         continue;
      rigid[i].flags = a->entities ? FW_RIGID_PICK : 0;
      fw_part_pose_t *coats = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, a->count);
      fw_part_pose_t *boots = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, 2 * a->count);
      for (unsigned j = 0; j < a->count; j++)
      {
         const fw_instance_t *actor = a->poses + j;
         float yaw = actor->yaw, c = -cosf(yaw), d = -sinf(yaw);
         fw_vec3_t velocity = a->entities ? fw_entity_velocity(ctx->entities, a->entities[j]) : (fw_vec3_t){0};
         float speed = fminf(1, fw_dot(velocity, velocity));
         float phase = t * 7.5f + j * 2.33f;
         fw_part_pose_t p = fw_part_identity();
         p.origin = actor->center;
         p.origin.y += .024f * speed * fabsf(sinf(phase));
         p.x = fw_vec3(c, 0, -d);
         p.z = fw_vec3(d, 0, c);
         coats[j] = p;
         for (int leg = 0; leg < 2; leg++)
         {
            float side = leg ? 1 : -1;
            float angle = side * .39f * sinf(phase) * speed;
            fw_part_pose_t foot = p;
            foot.origin = fw_part_point(p, fw_vec3(side * .173f, -.171f, 0));
            foot.y = fw_add(fw_scale(p.y, cosf(angle)), fw_scale(p.z, sinf(angle)));
            foot.z = fw_add(fw_scale(p.z, cosf(angle)), fw_scale(p.y, -sinf(angle)));
            boots[2 * j + leg] = foot;
         }
      }
      b[count++] = (fw_part_batch_t){.part = s->coat, .poses = coats, .count = a->count};
      b[count++] = (fw_part_batch_t){.part = s->boot, .poses = boots, .count = 2 * a->count};
   }
   scene->rigid = rigid;
   scene->parts = (fw_parts_t){b, count};
}

static void overlay(fw_game_t *game, const fw_view_t *view, const fw_scene_draw_t *scene, fw_frame_overlay_t *out)
{
   Shift *s = game->state;
   if (!fw_game_paused(game) && !strcmp(s->relay.encounter->level.start->name, "Test shed"))
   {
      // No extraction or core objective in free practice.
      fw_ui_canvas_t *ui = &s->relay.hud;
      fw_game_ui_begin(game, ui);
      float x = ui->width * .5f, y = ui->height * .5f, bottom = ui->height - 72;
      unsigned color = relay_aim(game, view, scene).value ? 0xffca87ff : 0xfff3dfff;
      for (int side = -1; side <= 1; side += 2)
      {
         fw_ui_rect(ui, (fw_ui_rect_t){x + side * 7 - 2, y - 1, 4, 2}, color);
         fw_ui_rect(ui, (fw_ui_rect_t){x - 1, y + side * 7 - 2, 2, 4}, color);
      }
      int hp = s->relay.encounter->run.health;
      char text[48];
      snprintf(text, sizeof text, "SUIT  %d     /     %u tickets", hp, s->tickets);
      fw_ui_rounded_rect(ui, (fw_ui_rect_t){22, bottom, 246, 50}, 5, 0x231e30fb);
      fw_ui_text(ui, 37, bottom + 4, FW_UI_HEADING, 17, 0, 0xffedcfff, text);
      fw_ui_rect(ui, (fw_ui_rect_t){38, bottom + 33, 210, 5}, 0x42575eff);
      fw_ui_rect(ui, (fw_ui_rect_t){38, bottom + 33, 2.1f * hp, 5}, 0x8ee0ceff);
      out->ui = ui;
   }
   else
      relay_overlay(game, view, scene, out);
   service_prompt(game);
   RelayRun *run = &s->relay.encounter->run;
   uint64_t tick = run->time.game_ticks;
   uint64_t age = run->shots ? tick - run->last_shot : UINT64_MAX;
   float kick = age < 6 ? 1.f - age / 6.f : 0;
   wk_pose_t pose;
   fw_camera_t cam = view->camera;
   fw_vec3_t center = fw_add(
       cam.eye,
       fw_add(
           fw_scale(view->right, .183f),
           fw_add(fw_scale(view->up, -.166f), fw_scale(view->forward, .316f - .036f * kick))));
   cam.yaw -= .164f;
   cam.pitch += .051f + .036f * kick;
   fw_view_t basis = fw_view_prepare(cam, view->viewport);
   if (!s->custom && wk_sample(&s->gun, tick, fw_game_alpha(game), &pose) &&
       wk_meshes(&pose, &s->carbine, &basis, center, .73f, game->frame, &out->parts))
   {
      out->boxes = NULL;
      out->box_count = 0;
   }
   float *params = fw_alloc_push_struct_array(game->frame, float, 4);
   params[0] = !s->quiet_use && age < 3 ? 1.f - age / 3.f : 0;
   fw_post_pass_t *post = fw_alloc_push_struct_array(game->frame, fw_post_pass_t, 2);
   post[0] = (fw_post_pass_t){s->print, params};
   post[1] = (fw_post_pass_t){s->smooth, NULL};
   out->post = (fw_post_chain_t){post, 2};
}

fw_game_module_t shift_module(void)
{
   fw_game_module_t module = relay_module;
   module.state_size = sizeof(Shift);
   module.init = start;
   module.event = event;
   module.fixed_update = update;
   module.build_scene = draw;
   module.overlay = overlay;
   return module;
}

fw_game_config_t shift_config(void)
{
   static const fw_hdr_t hdr = {.pbr = true};
   fw_game_config_t cfg = relay_config();
   static fw_binding_t actions[ACTION_COUNT + 1];
   memcpy(actions, cfg.input.actions, sizeof(fw_binding_t) * ACTION_COUNT);
   actions[USE] = (fw_binding_t){"service", "Use station equipment", .key = FW_KEY_E};
   cfg.input.actions = actions;
   cfg.input.count = ACTION_COUNT + 1;
   cfg.title = "RogueShooter   /   Second Shift";
   cfg.hdr = &hdr;
   cfg.level_bytes = 96u << 20;
   // Allow simultaneous bursts from all nine roosts plus scenery and overlays.
   cfg.instance_capacity = 4096;
   return cfg;
}
