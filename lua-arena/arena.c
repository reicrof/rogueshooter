// Standalone C counterpart of arena.lua, using only the Fieldwork SDK.
#include <fieldwork/game.h>
#include <stdio.h>
#include <string.h>

typedef struct Pilot
{
   fw_entity_id_t body;
   fw_vec3_t start;
   unsigned hp, score;
   uint64_t next_shot, flash_until, respawn_at;
} Pilot;

typedef struct Arena
{
   Pilot player, bot;
} Arena;

typedef struct Command
{
   float x, z, yaw, pitch;
   bool jump, fire;
} Command;

typedef struct Host
{
   fw_physics_t *physics;
   fw_instance_t boxes[22];
   unsigned count, frames;
   float yaw, pitch;
   bool jump, fire, smoke;
   fw_ui_canvas_t ui;
} Host;

static const fw_vec3_t eye_offset = {0, .55f, 0};
enum
{
   STRAFE,
   FORWARD,
   JUMP,
   FIRE,
   ACTIONS
};
static const fw_binding_t controls[ACTIONS] = {
    [STRAFE] = {"strafe", "Strafe", .key = FW_KEY_D, .type = FW_ACTION_SIGNED_AXIS, .negative = FW_KEY_A},
    [FORWARD] = {"forward", "Move", .key = FW_KEY_W, .type = FW_ACTION_SIGNED_AXIS, .negative = FW_KEY_S},
    [JUMP] = {"jump", "Jump", .key = FW_KEY_SPACE},
    [FIRE] = {"fire", "Fire", .key = FW_MOUSE_LEFT},
};

static fw_instance_t block(fw_vec3_t center, fw_vec3_t size, fw_vec3_t color)
{
   return (fw_instance_t){.center = center, .size = size, .tint = color, .tile = FW_PANEL};
}

static bool box(fw_game_t *g, fw_vec3_t c, fw_vec3_t d)
{
   Host *h = g->state;
   if (h->count + 2 > sizeof(h->boxes) / sizeof(h->boxes[0]) || !fw_physics_box(h->physics, c, d, 0, false))
      return false;
   h->boxes[h->count++] = block(c, d, c.y < 0 ? fw_vec3(.32, .39, .46) : fw_vec3(.22, .29, .39));
   if (c.y >= 0)
   {
      fw_vec3_t tint = c.z < 0 ? fw_vec3(.1, .86, .87) : fw_vec3(.99, .48, .1);
      h->boxes[h->count++] = block(fw_add(c, fw_vec3(0, .29f * d.y, 0)), fw_vec3(d.x + .02f, .16f, d.z + .02f), tint);
   }
   return true;
}

static bool pilot(fw_game_t *g, Pilot *p, float z, unsigned layer)
{
   Host *h = g->state;
   p->start = fw_vec3(0, .91f, z);
   p->hp = 100;
   p->body = fw_entity_create(
       g->entities,
       (fw_entity_desc_t){
           .object = p,
           .kind = 1,
           .world = h->physics,
           .collider =
               {
                   .type = FW_COLLIDER_CHARACTER,
                   .center = p->start,
                   .dimensions = {.8f, 1.8f, .8f},
                   .normal_mask = FW_PHYSICS_CATEGORY_DEFAULT,
                   .collision_layers = layer,
               },
       });
   return p->body.value != 0;
}

static bool init(fw_game_t *g)
{
   Host *h = g->state;
   Arena *a = fw_world_new(g->level, Arena);
   fw_world_set_root(g->level, a);
   h->smoke = *(const bool *)g->launch;
   h->physics = fw_physics_create(g->level);
   if (!h->physics || !box(g, fw_vec3(0, -.5f, 0), fw_vec3(32, 1, 32)))
      return false;
   for (int s = -1; s <= 1; s += 2)
   {
      if (!box(g, fw_vec3(16 * s, 2, 0), fw_vec3(1, 4, 32)) ||
          !box(g, fw_vec3(0, 2, 16 * s), fw_vec3(32, 4, 1)) ||
          !box(g, fw_vec3(7 * s, 1.2f, -2 * s), fw_vec3(4, 2.4f, 1)) ||
          !box(g, fw_vec3(4 * s, .5f, 6 * s), fw_vec3(1, 1, 4)) ||
          !box(g, fw_vec3(11 * s, 1, 0), fw_vec3(1, 2, 4)))
         return false;
   }
   if (!pilot(g, &a->player, 12, 1) || !pilot(g, &a->bot, -12, 2))
      return false;
   if (g->window && !h->smoke)
      fw_window_capture(g->window, true);
   return true;
}

static bool move(fw_game_t *g, fw_entity_id_t id, Command cmd, float speed, float jump)
{
   float x = cmd.x, z = cmd.z;
   speed /= fmaxf(1, hypotf(x, z));
   float y = fw_entity_velocity(g->entities, id).y;
   if (cmd.jump && y <= .05f)
   {
      fw_body_t *body = fw_entity_lookup(g->entities, id).body;
      fw_solid_contacts_t floor = fw_body_solid_contacts(body);
      for (unsigned i = 0; i < floor.count; ++i)
         if (floor.items[i].normal.y > .65f)
            y = jump;
   }
   float c = cosf(cmd.yaw), s = sinf(cmd.yaw);
   fw_vec3_t v = {speed * (c * x + s * z), y, speed * (s * x - c * z)};
   return fw_entity_set_velocity(g->entities, id, v);
}

// Same upright capsule as Fieldwork's Arena. Only published positions are read.
static float capsule(fw_vec3_t p, fw_vec3_t dir, float limit)
{
   float a = dir.x * dir.x + dir.z * dir.z, b = p.x * dir.x + p.z * dir.z;
   float disc = b * b - a * (p.x * p.x + p.z * p.z - .16f);
   if (a > .000001f && disc >= 0)
   {
      float t = (-b - sqrtf(disc)) / a;
      if (t >= 0 && t < limit && fabsf(p.y + t * dir.y) <= .5f)
         limit = t;
   }
   for (int sign = -1; sign <= 1; sign += 2)
   {
      fw_vec3_t d = fw_add(p, fw_vec3(0, .5f * sign, 0));
      b = fw_dot(d, dir);
      disc = b * b - fw_dot(d, d) + .16f;
      if (disc >= 0)
      {
         float t = -b - sqrtf(disc);
         if (t >= 0 && t < limit)
            limit = t;
      }
   }
   return limit;
}

static Pilot *trace(fw_game_t *g, Pilot *p, Command cmd, float range)
{
   Host *h = g->state;
   Arena *a = fw_world_root(g->level);
   Pilot *other = p == &a->player ? &a->bot : &a->player;
   if (!other->hp)
      return NULL;

   fw_vec3_t eye = fw_add(fw_entity_position(g->entities, p->body), eye_offset);
   fw_vec3_t dir = fw_camera_forward((fw_camera_t){.yaw = cmd.yaw, .pitch = cmd.pitch});
   fw_ray_hit_t wall = fw_physics_ray_fixed(h->physics, eye, dir, range);
   float limit = wall.body ? wall.distance : range;
   fw_vec3_t offset = fw_sub(eye, fw_entity_position(g->entities, other->body));
   return capsule(offset, dir, limit) < limit ? other : NULL;
}

enum
{
   COOLDOWN = FW_TICKS_MS(200),
   RESPAWN = FW_TICKS_MS(1500)
};

static void fire(fw_game_t *g, Pilot *p, Command cmd, uint64_t tick)
{
   p->next_shot = tick + COOLDOWN;
   Pilot *enemy = trace(g, p, cmd, 60);
   if (!enemy)
      return;

   p->flash_until = tick + FW_TICKS_MS(110);
   enemy->hp = enemy->hp > 25 ? enemy->hp - 25 : 0;
   if (enemy->hp == 0)
   {
      ++p->score;
      enemy->respawn_at = tick + RESPAWN;
   }
}

static void update(fw_game_t *g, Pilot *p, Command cmd, uint64_t tick)
{
   if (!p->hp)
   {
      if (tick < p->respawn_at)
         return;
      fw_vec3_t stopped = {0};
      if (!fw_entity_teleport(g->entities, p->body, p->start, &stopped))
      {
         fw_game_exit(g, 1);
         return;
      }
      p->hp = 100;
   }
   if (!move(g, p->body, cmd, 6, 6.5f))
      fw_game_exit(g, 1);
   else if (cmd.fire && tick >= p->next_shot)
      fire(g, p, cmd, tick);
}

static Command bot_command(fw_game_t *g, uint64_t tick)
{
   Arena *a = fw_world_root(g->level);
   fw_vec3_t b = fw_entity_position(g->entities, a->bot.body);
   fw_vec3_t p = fw_entity_position(g->entities, a->player.body);
   double dx = (double)p.x - b.x, dz = (double)p.z - b.z;
   return (Command){
       .yaw = atan2(dx, -dz),
       .pitch = atan2((double)p.y - b.y, sqrt(dx * dx + dz * dz)),
       .x = tick % FW_TICKS_MS(3000) < FW_TICKS_MS(1500) ? .5f : -.5f,
       .fire = tick > 0 && tick % FW_TICKS_MS(1000) == 0,
   };
}

static void step(fw_game_t *g, uint64_t tick, Command input)
{
   Arena *a = fw_world_root(g->level);
   update(g, &a->player, input, tick);
   if (!fw_game_quitting(g))
      update(g, &a->bot, bot_command(g, tick), tick);
}

static void event(fw_game_t *g, const fw_game_event_t *e)
{
   Host *h = g->state;
   bool pressed = fw_game_event_pressed(e);
   if (h->smoke)
      return;
   if (e->type == FW_GAME_CLOSE || (pressed && e->key == FW_KEY_ESCAPE))
      fw_game_exit(g, 0);
   else if (e->type == FW_GAME_FOCUS_LOST)
   {
      h->fire = h->jump = false;
      fw_window_capture(g->window, false);
   }
   else if (!fw_window_captured(g->window))
   {
      if (e->type == FW_GAME_POINTER_DOWN)
         fw_window_capture(g->window, true);
   }
   else if (e->type == FW_GAME_POINTER_MOVE)
   {
      h->yaw = remainderf(h->yaw + e->dx * .0025f, 6.2831853f);
      h->pitch = fmaxf(-1.55f, fminf(1.55f, h->pitch - e->dy * .0025f));
   }
   else if (pressed)
   {
      h->jump |= e->action == JUMP;
      h->fire |= e->action == FIRE;
   }
}

static void fixed_update(fw_game_t *g, bool paused)
{
   if (paused)
      return;
   Host *h = g->state;
   Command cmd = {.yaw = h->yaw, .pitch = h->pitch};
   if (g->window && !h->smoke && fw_window_captured(g->window))
   {
      cmd.x = fw_game_action_value(g, STRAFE);
      cmd.z = fw_game_action_value(g, FORWARD);
      cmd.jump = h->jump;
      cmd.fire = h->fire || fw_game_action_down(g, FIRE);
   }
   h->fire = h->jump = false;
   step(g, fw_game_completed_ticks(g), cmd);
}

static fw_physics_t *physics(fw_game_t *g)
{
   return ((Host *)g->state)->physics;
}

static fw_camera_t camera(const fw_game_t *g, float alpha)
{
   const Host *h = g->state;
   const Arena *a = fw_world_root(g->level);
   fw_vec3_t p = fw_entity_pose(g->entities, a->player.body, alpha).position;
   return (fw_camera_t){.eye = fw_add(p, eye_offset), .yaw = h->yaw, .pitch = h->pitch};
}

static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *out)
{
   const Host *h = ctx->state;
   const Arena *a = fw_world_root(fw_entity_level(ctx->entities));
   fw_rigid_batch_t *batches = fw_scene_rigid_batches(out, ctx->frame, a->bot.hp ? 2 : 1);
   batches[0] = fw_rigid_boxes(h->boxes, h->count);
   batches[0].flags |= FW_RIGID_STATIC;
   if (a->bot.hp)
   {
      fw_instance_t *poses = fw_alloc_push_struct_array(ctx->frame, fw_instance_t, 3);
      fw_vec3_t p = fw_entity_pose(ctx->entities, a->bot.body, ctx->alpha).position;
      poses[0] = block(p, fw_vec3(.63f, .8f, .54f), fw_vec3(1, .25f, .06f));
      poses[1] = block(fw_add(p, eye_offset), fw_vec3(.46f, .44f, .44f), fw_vec3(.1f, .85f, .86f));
      poses[2] = block(fw_add(p, fw_vec3(0, -.6f, 0)), fw_vec3(.46f, .6f, .36f), fw_vec3(.08f, .12f, .19f));
      batches[1] = fw_rigid_boxes(poses, 3);
   }
}

static bool hud(const Arena *a, uint64_t tick, char *text, size_t size)
{
   const Pilot *p = &a->player;
   char status[32] = "Respawning...";
   if (p->hp)
      snprintf(status, sizeof(status), "%u HP", p->hp);
   snprintf(text, size, "%s      You %u   /   Bot %u", status, p->score, a->bot.score);
   return tick < p->flash_until;
}

static void overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *draw, fw_frame_overlay_t *out)
{
   (void)view;
   (void)draw;
   Host *h = g->state;
   fw_game_ui_begin(g, &h->ui);
   out->ui = &h->ui;
   char text[128];
   bool flash = hud(fw_world_root(g->level), fw_game_completed_ticks(g), text, sizeof(text));
   fw_ui_canvas_t *ui = &h->ui;
   fw_ui_rect(ui, (fw_ui_rect_t){20, ui->height - 65, 345, 44}, 0x08121eee);
   fw_ui_text(ui, 36, ui->height - 52, FW_UI_HEADING, 17, 0, 0x65ecdaff, text);
   uint32_t color = flash ? 0xff803dff : 0xf2f4eaff;
   float x = ui->width * .5f, y = ui->height * .5f;
   for (int i = -1; i <= 1; i += 2)
   {
      fw_ui_rect(ui, (fw_ui_rect_t){x + i * 9 - 3, y - 1, 6, 2}, color);
      fw_ui_rect(ui, (fw_ui_rect_t){x - 1, y + i * 9 - 3, 2, 6}, color);
   }
}

static void presented(fw_game_t *g, fw_frame_info_t info)
{
   Host *h = g->state;
   if (h->smoke && ++h->frames == 6)
      fw_game_exit(g, info.draws ? 0 : 1);
}

static void shutdown_game(fw_game_t *g)
{
   Host *h = g->state;
   if (h->physics)
      fw_physics_destroy(h->physics);
}

int main(int argc, char **argv)
{
   bool smoke = argc == 2 && !strcmp(argv[1], "--smoke");
   if (!smoke && (argc != 2 || strcmp(argv[1], "--play")))
   {
      fprintf(stderr, "Usage: arena-c --smoke | --play\n");
      return 2;
   }
   fw_game_config_t cfg = {
       .title = "C Arena",
       .threaded_physics = true,
       .entity_capacity = 2,
       .input = {.actions = controls, .count = ACTIONS},
       .fixed_frame = smoke,
       .offscreen = smoke,
       .resizable = true};
   fw_game_module_t module = {
       .state_size = sizeof(Host),
       .init = init,
       .event = event,
       .fixed_update = fixed_update,
       .physics_tick = physics,
       .camera = camera,
       .build_scene = scene,
       .overlay = overlay,
       .presented = presented,
       .shutdown = shutdown_game};
   return fw_game_run(&cfg, &module, &smoke);
}
