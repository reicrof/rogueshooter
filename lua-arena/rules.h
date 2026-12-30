#pragma once
#include "entities.h"

// A headless mode of the Arena host. Load declarations before creating the
// session, so GLB loading and replay use the same schemas as the script.
typedef struct RuleGame
{
   lua_State *L;
   ScriptWorld *world;
   const char *map, *recording;
   bool play;
} RuleGame;

static int rules_open(lua_State *L)
{
   const char *path = luaL_checkstring(L, 1);
   luaL_openlibs(L);
   luaL_requiref(L, "fieldwork", script_api, 0);
   lua_pushcfunction(L, ticks);
   lua_setfield(L, -2, "ticks");
   lua_pop(L, 1);
   FILE *file = fopen(path, "rb");
   if (!file)
      return luaL_error(L, "cannot open %s", path);
   luaL_Buffer buf;
   luaL_buffinit(L, &buf);
   char part[4096];
   size_t n;
   while ((n = fread(part, 1, sizeof(part), file)))
      luaL_addlstring(&buf, part, n);
   bool failed = ferror(file);
   fclose(file);
   if (failed)
      return luaL_error(L, "cannot read %s", path);
   luaL_pushresult(&buf);
   const char *source = lua_tolstring(L, -1, &n);
   lua_setfield(L, LUA_REGISTRYINDEX, "fw.source");
   if (luaL_loadbufferx(L, source, n, path, "t") != LUA_OK)
      return lua_error(L);
   lua_call(L, 0, 1);
   luaL_checktype(L, -1, LUA_TTABLE);
   lua_setfield(L, LUA_REGISTRYINDEX, "fw.rules");
   return 0;
}

static bool rules_load(RuleGame *a, const char *path)
{
   a->L = luaL_newstate();
   if (!a->L)
      return false;
   lua_State *L = a->L;
   lua_pushcfunction(L, traceback);
   lua_pushcfunction(L, rules_open);
   lua_pushstring(L, path);
   if (lua_pcall(L, 1, 0, 1) != LUA_OK)
   {
      fprintf(stderr, "%s\n", lua_tostring(L, -1));
      lua_close(L);
      a->L = NULL;
      return false;
   }
   lua_settop(L, 0);
   a->world = script_world(L);
   return true;
}

static bool rules_source(fw_game_t *g, const void *bytes, size_t size)
{
   const RuleGame *a = g->launch;
   size_t len;
   lua_getfield(a->L, LUA_REGISTRYINDEX, "fw.source");
   const char *source = lua_tolstring(a->L, -1, &len);
   bool same = len == size && !memcmp(source, bytes, size);
   lua_pop(a->L, 1);
   return same;
}

static bool rules_call(const RuleGame *a, fw_entity_registry_t *r, const char *name, uint64_t tick, bool *done)
{
   lua_State *L = a->L;
   ScriptWorld *w = a->world;
   lua_pushcfunction(L, traceback);
   lua_getfield(L, LUA_REGISTRYINDEX, "fw.rules");
   lua_pushstring(L, name);
   lua_rawget(L, -2);
   lua_remove(L, -2);
   lua_pushnumber(L, (lua_Number)tick);
   w->r = r;
   ++w->epoch;
   w->readonly = !strcmp(name, "restore");
   w->published = !strcmp(name, "published");
   bool ok = lua_pcall(L, 1, 1, 1) == LUA_OK;
   w->r = NULL;
   if (!ok)
      fprintf(stderr, "%s\n", lua_tostring(L, -1));
   if (done)
      *done = ok && lua_toboolean(L, -1);
   lua_settop(L, 0);
   return ok;
}

static bool rules_prepare(const fw_game_t *g, fw_game_map_t *candidate)
{
   const RuleGame *a = g->launch;
   candidate->data = script_root(candidate->level);
   return script_bind(a->world, candidate->entities) && rules_call(a, candidate->entities, "init", 0, NULL);
}

static void rules_destroyed(fw_game_t *g, fw_entity_id_t id, fw_entity_ref_t entity)
{
   (void)id;
   script_release(g->level, entity);
}

static void rules_activate(fw_game_t *g, const fw_game_map_t *ready)
{
   (void)g;
   (void)ready;
}

static bool rules_init(fw_game_t *g)
{
   const RuleGame *a = g->launch;
   if (!fw_game_load_map(g, a->map))
      return false;
   return a->play ? fw_game_replay_play(g, a->recording) : fw_game_replay_record(g, a->recording);
}

static void rules_restore(fw_game_t *g, void *root)
{
   (void)root;
   const RuleGame *a = g->launch;
   if (!script_bind(a->world, g->entities) || !rules_call(a, g->entities, "restore", fw_game_completed_ticks(g), NULL))
      fw_game_exit(g, 2);
}

static void rules_dispatch(fw_game_t *g, const char *name)
{
   const RuleGame *a = g->launch;
   bool done;
   uint64_t tick = fw_game_completed_ticks(g);
   if (tick > 100000 || !rules_call(a, g->entities, name, tick, &done))
      fw_game_exit(g, 2);
   else if (done && !a->play)
      fw_game_exit(g, 0);
}

static void rules_update(fw_game_t *g, bool paused)
{
   if (!paused)
      rules_dispatch(g, "fixed_update");
}

static void rules_published(fw_game_t *g)
{
   rules_dispatch(g, "published");
}

// Components, placements, tags and event batches already participate in
// Fieldwork's digest. This host has no other persistent game values.
static uint64_t rules_hash(const fw_game_t *g, uint64_t hash)
{
   (void)g;
   return hash;
}

static int rules_main(int argc, char **argv)
{
   if (argc != 7 || (strcmp(argv[4], "record") && strcmp(argv[4], "play")))
   {
      fprintf(stderr, "Usage: host --rules SCRIPT MAP record|play RECORDING SLOT\n");
      return 2;
   }
   RuleGame a = {.map = argv[3], .recording = argv[5], .play = !strcmp(argv[4], "play")};
   const fw_game_map_ops_t maps = {.prepare = rules_prepare, .activate = rules_activate};
   fw_game_module_t module = {
       .state_size = 1,
       .maps = &maps,
       .entity_destroyed = rules_destroyed,
       .init = rules_init,
       .fixed_update = rules_update,
       .load_data = rules_source,
       .checkpoint_restored = rules_restore,
       .replay_hash = rules_hash};
   if (!rules_load(&a, argv[2]))
      return 2;
   script_catalog(a.world, &module);
   if (module.events.count)
      module.events_published = rules_published;
   fw_game_config_t cfg = {
       .entity_capacity = 256,
       .threaded_physics = true,
       .fixed_frame = true,
       .gameplay_file = argv[2],
       .level_bytes = 8u << 20,
       .rewind_bytes = 8u << 20,
       .checkpoint = {.tag = "arena-rules-v1", .path = argv[6]}};
   int result = fw_game_run_headless(&cfg, &module, &a);
   lua_close(a.L);
   return result;
}
