// A small FPS adapter for trusted local scripts, built with the public SDK.
#include <fieldwork/game.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include <stdio.h>
#include <string.h>

enum
{
   STRAFE,
   FORWARD,
   JUMP,
   FIRE,
   ACTIONS,
   MAX_ACTORS = 16,
   MAX_BOXES = 64
};
static const fw_binding_t controls[ACTIONS] = {
    [STRAFE] = {"strafe", "Strafe", .key = FW_KEY_D, .type = FW_ACTION_SIGNED_AXIS, .negative = FW_KEY_A},
    [FORWARD] = {"forward", "Move", .key = FW_KEY_W, .type = FW_ACTION_SIGNED_AXIS, .negative = FW_KEY_S},
    [JUMP] = {"jump", "Jump", .key = FW_KEY_SPACE},
    [FIRE] = {"fire", "Fire", .key = FW_MOUSE_LEFT},
};

typedef struct Actor
{
   fw_entity_id_t id;
   bool active;
} Actor;

typedef struct Level
{
   Actor actors[MAX_ACTORS];
   unsigned count;
} Level;

typedef enum Phase
{
   INIT,
   STEP,
   HUD,
   CLOSED
} Phase;
typedef enum Mode
{
   CHECK,
   SMOKE,
   PLAY
} Mode;
typedef struct Host
{
   lua_State *L;
   Phase phase;
   Mode mode;
   fw_physics_t *physics;
   int handles[MAX_ACTORS];  // Lua registry references, outside the world.
   fw_entity_id_t camera;
   float x, z, yaw, pitch;
   bool jump, fire;
   fw_instance_t boxes[MAX_BOXES * 2];
   unsigned count, frames;
   fw_ui_canvas_t ui;
} Host;

static const fw_vec3_t eye_offset = {0, .55f, 0};

static fw_game_t *game(lua_State *L, Phase phase)
{
   lua_getfield(L, LUA_REGISTRYINDEX, "fw.game");
   fw_game_t *g = lua_touserdata(L, -1);
   lua_pop(L, 1);
   if (((Host *)g->state)->phase != phase)
      luaL_error(L, "operation only allowed in %s", phase == INIT ? "init" : "fixed_update");
   return g;
}

static float number(lua_State *L, int index)
{
   double n = luaL_checknumber(L, index);
   luaL_argcheck(L, isfinite(n) && fabs(n) <= 100000, index, "expected finite game coordinate or speed");
   return (float)n;
}

static fw_vec3_t vector(lua_State *L, int index)
{
   luaL_checktype(L, index, LUA_TTABLE);
   for (int i = 1; i <= 3; ++i)
      lua_rawgeti(L, index, i);
   fw_vec3_t v = {number(L, -3), number(L, -2), number(L, -1)};
   lua_pop(L, 3);
   return v;
}

static int ticks(lua_State *L)
{
   double ms = luaL_checknumber(L, 1);
   luaL_argcheck(L, ms >= 0 && ms <= UINT32_MAX && floor(ms) == ms, 1, "expected whole milliseconds");
   lua_pushinteger(L, FW_TICKS_MS(ms));
   return 1;
}

static fw_instance_t block(fw_vec3_t center, fw_vec3_t size, fw_vec3_t color)
{
   return (fw_instance_t){.center = center, .size = size, .tint = color, .tile = FW_PANEL};
}

static int box(lua_State *L)
{
   fw_game_t *g = game(L, INIT);
   Host *h = g->state;
   fw_vec3_t c = vector(L, 1), d = vector(L, 2);
   luaL_argcheck(L, d.x > 0 && d.y > 0 && d.z > 0, 2, "box sizes must be positive");
   if (h->count + 2 > MAX_BOXES * 2 || !fw_physics_box(h->physics, c, d, 0, false))
      return luaL_error(L, "cannot add box");
   h->boxes[h->count++] = block(c, d, c.y < 0 ? fw_vec3(.32, .39, .46) : fw_vec3(.22, .29, .39));
   if (c.y >= 0)
   {
      fw_vec3_t tint = c.z < 0 ? fw_vec3(.1, .86, .87) : fw_vec3(.99, .48, .1);
      h->boxes[h->count++] = block(fw_add(c, fw_vec3(0, .29f * d.y, 0)), fw_vec3(d.x + .02f, .16f, d.z + .02f), tint);
   }
   return 0;
}

// Never convert an entity ID to a Lua number. Check its generation on each use.
static Actor *actor(lua_State *L, fw_game_t *g)
{
   fw_entity_id_t *id = luaL_checkudata(L, 1, "fw.character");
   fw_entity_ref_t ref = fw_entity_lookup(g->entities, *id);
   if (ref.kind != 1 || !ref.body || fw_entity_destroy_pending(g->entities, *id))
      luaL_error(L, "expired character");
   return ref.object;
}

static int character(lua_State *L)
{
   fw_game_t *g = game(L, INIT);
   Host *h = g->state;
   Level *level = fw_world_root(g->level);
   if (level->count == MAX_ACTORS)
      return luaL_error(L, "character limit reached");
   Actor *a = &level->actors[level->count];
   a->id = fw_entity_create(
       g->entities,
       (fw_entity_desc_t){
           .object = a,
           .kind = 1,
           .world = h->physics,
           .collider = {
               .type = FW_COLLIDER_CHARACTER,
               .center = vector(L, 1),
               .dimensions = {.8f, 1.8f, .8f},
               .normal_mask = FW_PHYSICS_CATEGORY_DEFAULT,
               .collision_layers = 1u << level->count}});
   if (!a->id.value)
      return luaL_error(L, "cannot spawn character");
   a->active = true;
   *(fw_entity_id_t *)lua_newuserdata(L, sizeof(a->id)) = a->id;
   luaL_setmetatable(L, "fw.character");
   lua_pushvalue(L, -1);
   h->handles[level->count++] = luaL_ref(L, LUA_REGISTRYINDEX);
   return 1;
}

static int follow(lua_State *L)
{
   fw_game_t *g = game(L, INIT);
   Host *h = g->state;
   h->camera = actor(L, g)->id;
   return 0;
}

static int position(lua_State *L)
{
   fw_game_t *g = game(L, STEP);
   fw_vec3_t p = fw_entity_position(g->entities, actor(L, g)->id);
   lua_pushnumber(L, p.x);
   lua_pushnumber(L, p.y);
   lua_pushnumber(L, p.z);
   return 3;
}

static int teleport(lua_State *L)
{
   fw_game_t *g = game(L, STEP);
   if (!fw_entity_teleport(g->entities, actor(L, g)->id, vector(L, 2), &(fw_vec3_t){0}))
      return luaL_error(L, "teleport rejected");
   return 0;
}

static int set_active(lua_State *L)
{
   fw_game_t *g = game(L, STEP);
   luaL_checktype(L, 2, LUA_TBOOLEAN);
   actor(L, g)->active = lua_toboolean(L, 2);
   return 0;
}

static float command(lua_State *L, const char *name)
{
   luaL_checktype(L, 2, LUA_TTABLE);
   lua_getfield(L, 2, name);
   float value = lua_isnil(L, -1) ? 0 : number(L, -1);
   lua_pop(L, 1);
   return value;
}

static int move(lua_State *L)
{
   fw_game_t *g = game(L, STEP);
   fw_entity_id_t id = actor(L, g)->id;
   float x = command(L, "x"), z = command(L, "z"), yaw = command(L, "yaw");
   float speed = number(L, 3) / fmaxf(1, hypotf(x, z));
   float jump = number(L, 4), y = fw_entity_velocity(g->entities, id).y;
   lua_getfield(L, 2, "jump");
   if (lua_toboolean(L, -1) && y <= .05f)
   {
      fw_solid_contacts_t floor = fw_body_solid_contacts(fw_entity_lookup(g->entities, id).body);
      for (unsigned i = 0; i < floor.count; ++i)
         if (floor.items[i].normal.y > .65f)
            y = jump;
   }
   float c = cosf(yaw), s = sinf(yaw);
   fw_vec3_t v = {speed * (c * x + s * z), y, speed * (s * x - c * z)};
   if (!fw_entity_set_velocity(g->entities, id, v))
      return luaL_error(L, "move rejected");
   return 0;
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

static int trace(lua_State *L)
{
   fw_game_t *g = game(L, STEP);
   Host *h = g->state;
   Level *level = fw_world_root(g->level);
   Actor *self = actor(L, g);
   fw_vec3_t eye = fw_add(fw_entity_position(g->entities, self->id), eye_offset);
   fw_vec3_t dir = fw_camera_forward((fw_camera_t){.yaw = command(L, "yaw"), .pitch = command(L, "pitch")});
   float range = number(L, 3);
   luaL_argcheck(L, range > 0, 3, "expected positive range");
   fw_ray_hit_t wall = fw_physics_ray_fixed(h->physics, eye, dir, range);
   float best = wall.body ? wall.distance : range;
   int hit = LUA_NOREF;
   for (unsigned i = 0; i < level->count; ++i)
   {
      Actor *other = &level->actors[i];
      if (other == self || !other->active)
         continue;
      fw_vec3_t offset = fw_sub(eye, fw_entity_position(g->entities, other->id));
      float t = capsule(offset, dir, best);
      if (t < best)
      {
         best = t;
         hit = h->handles[i];
      }
   }
   if (hit == LUA_NOREF)
      lua_pushnil(L);
   else
      lua_rawgeti(L, LUA_REGISTRYINDEX, hit);
   return 1;
}

static int quit(lua_State *L)
{
   fw_game_exit(game(L, STEP), 0);
   return 0;
}

static int fieldwork(lua_State *L)
{
   static const luaL_Reg methods[] = {
       {"position", position},
       {"teleport", teleport},
       {"set_active", set_active},
       {"move", move},
       {"trace", trace},
       {NULL, NULL}};
   static const luaL_Reg api[] = {
       {"ticks", ticks}, {"box", box}, {"character", character}, {"follow", follow}, {"quit", quit}, {NULL, NULL}};
   luaL_newmetatable(L, "fw.character");
   luaL_newlib(L, methods);
   lua_setfield(L, -2, "__index");
   lua_pop(L, 1);
   luaL_newlib(L, api);
   return 1;
}

// Sample the devices separately from marshalling a command. Headless clients
// can supply the same six fields without a window.
static void sample_input(fw_game_t *g)
{
   Host *h = g->state;
   bool playing = h->mode == PLAY && fw_window_captured(g->window);
   h->x = playing ? fw_game_action_value(g, STRAFE) : 0;
   h->z = playing ? fw_game_action_value(g, FORWARD) : 0;
   h->jump = playing && h->jump;
   h->fire = playing && (h->fire || fw_game_action_down(g, FIRE));
}

static void input(lua_State *L, Host *h)
{
   lua_createtable(L, 0, 6);
   lua_pushnumber(L, h->x);
   lua_setfield(L, -2, "x");
   lua_pushnumber(L, h->z);
   lua_setfield(L, -2, "z");
   lua_pushnumber(L, h->yaw);
   lua_setfield(L, -2, "yaw");
   lua_pushnumber(L, h->pitch);
   lua_setfield(L, -2, "pitch");
   lua_pushboolean(L, h->jump);
   lua_setfield(L, -2, "jump");
   lua_pushboolean(L, h->fire);
   lua_setfield(L, -2, "fire");
   h->fire = h->jump = false;
}

// Put the whole dispatch, including argument and result conversion, under pcall.
static int dispatch(lua_State *L)
{
   fw_game_t *g = lua_touserdata(L, 1);
   Host *h = g->state;
   if (h->phase == INIT)
   {
      lua_pushvalue(L, 1);
      lua_setfield(L, LUA_REGISTRYINDEX, "fw.game");
      luaL_openlibs(L);  // Trusted games only.
      luaL_requiref(L, "fieldwork", fieldwork, 0);
      const char *path = h->mode == CHECK ? "check.lua" : "arena.lua";
      if (luaL_loadfilex(L, path, "t") != LUA_OK)
         return lua_error(L);
      lua_call(L, 0, 1);
      luaL_checktype(L, -1, LUA_TTABLE);
      lua_setfield(L, LUA_REGISTRYINDEX, "fw.module");
   }
   lua_getfield(L, LUA_REGISTRYINDEX, "fw.module");
   const char *name = h->phase == INIT ? "init" : h->phase == STEP ? "fixed_update" : "hud";
   lua_getfield(L, -1, name);
   if (!lua_isfunction(L, -1))
      return luaL_error(L, "missing function %s", name);
   if (h->phase == INIT)
   {
      lua_call(L, 0, 0);
      if (!h->camera.value)
         return luaL_error(L, "call fw.follow(character) in init");
      return 0;
   }
   lua_pushinteger(L, fw_game_completed_ticks(g));
   if (h->phase == STEP)
   {
      input(L, h);
      lua_call(L, 2, 0);
   }
   else
   {
      lua_call(L, 1, 2);
      fw_ui_canvas_t *ui = &h->ui;
      fw_ui_rect(ui, (fw_ui_rect_t){20, ui->height - 65, 345, 44}, 0x08121eee);
      fw_ui_text(ui, 36, ui->height - 52, FW_UI_HEADING, 17, 0, 0x65ecdaff, luaL_checkstring(L, -2));
      uint32_t color = lua_toboolean(L, -1) ? 0xff803dff : 0xf2f4eaff;
      float x = ui->width * .5f, y = ui->height * .5f;
      for (int i = -1; i <= 1; i += 2)
      {
         fw_ui_rect(ui, (fw_ui_rect_t){x + i * 9 - 3, y - 1, 6, 2}, color);
         fw_ui_rect(ui, (fw_ui_rect_t){x - 1, y + i * 9 - 3, 2, 6}, color);
      }
   }
   return 0;
}

static int traceback(lua_State *L)
{
   const char *message = lua_tostring(L, 1);
   luaL_traceback(L, L, message ? message : "Lua error", 1);
   return 1;
}

static bool call(fw_game_t *g, Phase phase)
{
   Host *h = g->state;
   lua_State *L = h->L;
   h->phase = phase;
   lua_pushcfunction(L, traceback);
   lua_pushcfunction(L, dispatch);
   lua_pushlightuserdata(L, g);
   bool ok = lua_pcall(L, 1, 0, 1) == LUA_OK;
   if (!ok)
      fprintf(stderr, "%s\n", lua_tostring(L, -1));
   lua_settop(L, 0);
   h->phase = CLOSED;
   return ok;
}

static bool init(fw_game_t *g)
{
   Host *h = g->state;
   h->mode = *(const Mode *)g->launch;
   fw_world_set_root(g->level, fw_world_new(g->level, Level));
   h->physics = fw_physics_create(g->level);
   h->L = luaL_newstate();
   if (!h->physics || !h->L || !call(g, INIT))
      return false;
   if (h->mode == PLAY)
      fw_window_capture(g->window, true);
   return true;
}

static void event(fw_game_t *g, const fw_game_event_t *e)
{
   Host *h = g->state;
   bool pressed = fw_game_event_pressed(e);
   if (h->mode != PLAY)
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

static void update(fw_game_t *g, bool paused)
{
   Host *h = g->state;
   if (paused)
      return;
   sample_input(g);
   if (!call(g, STEP) || (h->mode == CHECK && fw_game_completed_ticks(g) >= 1000))
      fw_game_exit(g, 1);
}

static fw_physics_t *physics(fw_game_t *g)
{
   return ((Host *)g->state)->physics;
}

static fw_camera_t camera(const fw_game_t *g, float alpha)
{
   const Host *h = g->state;
   fw_vec3_t p = fw_entity_pose(g->entities, h->camera, alpha).position;
   return (fw_camera_t){.eye = fw_add(p, eye_offset), .yaw = h->yaw, .pitch = h->pitch};
}

static void scene(const fw_scene_context_t *ctx, fw_scene_draw_t *out)
{
   const Host *h = ctx->state;
   const Level *level = fw_world_root(fw_entity_level(ctx->entities));
   fw_instance_t *poses = fw_alloc_push_struct_array(ctx->frame, fw_instance_t, MAX_ACTORS * 3);
   unsigned count = 0;
   for (unsigned i = 0; i < level->count; ++i)
   {
      const Actor *a = &level->actors[i];
      if (!a->active || a->id.value == h->camera.value)
         continue;
      fw_vec3_t p = fw_entity_pose(ctx->entities, a->id, ctx->alpha).position;
      poses[count++] = block(p, fw_vec3(.63f, .8f, .54f), fw_vec3(1, .25f, .06f));
      poses[count++] = block(fw_add(p, eye_offset), fw_vec3(.46f, .44f, .44f), fw_vec3(.1f, .85f, .86f));
      poses[count++] = block(fw_add(p, fw_vec3(0, -.6f, 0)), fw_vec3(.46f, .6f, .36f), fw_vec3(.08f, .12f, .19f));
   }
   fw_rigid_batch_t *batches = fw_scene_rigid_batches(out, ctx->frame, count ? 2 : 1);
   batches[0] = fw_rigid_boxes(h->boxes, h->count);
   batches[0].flags |= FW_RIGID_STATIC;
   if (count)
      batches[1] = fw_rigid_boxes(poses, count);
}

static void overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *draw, fw_frame_overlay_t *out)
{
   (void)view;
   (void)draw;
   Host *h = g->state;
   fw_game_ui_begin(g, &h->ui);
   out->ui = &h->ui;
   if (!call(g, HUD))
      fw_game_exit(g, 1);
}

static void presented(fw_game_t *g, fw_frame_info_t info)
{
   Host *h = g->state;
   if (h->mode == SMOKE && ++h->frames == 6)
      fw_game_exit(g, info.draws ? 0 : 1);
}

static void shutdown_game(fw_game_t *g)
{
   Host *h = g->state;
   if (h->L)
      lua_close(h->L);
   if (h->physics)
      fw_physics_destroy(h->physics);
}

// The optional rules mode needs the public component and event SDK.
// Keep the original duel usable against the pre-migration sibling.
#if __has_include(<fieldwork/events.h>)
#include "rules.h"
#endif

int main(int argc, char **argv)
{
#if __has_include(<fieldwork/events.h>)
   if (argc > 1 && !strcmp(argv[1], "--rules"))
      return rules_main(argc, argv);
#endif
   Mode mode;
   if (argc == 2 && !strcmp(argv[1], "--check"))
      mode = CHECK;
   else if (argc == 2 && !strcmp(argv[1], "--smoke"))
      mode = SMOKE;
   else if (argc == 2 && !strcmp(argv[1], "--play"))
      mode = PLAY;
   else
   {
      fprintf(stderr, "Usage: host --check | --smoke | --play\n");
      return 2;
   }
   fw_game_config_t cfg = {
       .title = "Lua Arena",
       .threaded_physics = true,
       .entity_capacity = MAX_ACTORS,
       .input = {.actions = controls, .count = ACTIONS},
       .fixed_frame = mode != PLAY,
       .offscreen = mode == SMOKE,
       .resizable = true};
   fw_game_module_t module = {
       .state_size = sizeof(Host),
       .init = init,
       .fixed_update = update,
       .physics_tick = physics,
       .shutdown = shutdown_game};
   if (mode == CHECK)
      return fw_game_run_headless(&cfg, &module, &mode);
   module.event = event;
   module.camera = camera;
   module.build_scene = scene;
   module.overlay = overlay;
   module.presented = presented;
   return fw_game_run(&cfg, &module, &mode);
}
