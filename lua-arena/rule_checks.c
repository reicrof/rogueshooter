// Standalone checks use the real Lua Arena adapter and public SDK.
#define main arena_entry
#include "host.c"
#undef main
#include <fieldwork/rewind.h>
#include <stdlib.h>
#define CHECK(x)                                                    \
   do                                                               \
   {                                                                \
      if (!(x))                                                     \
      {                                                             \
         fprintf(stderr, "check failed at %d: %s\n", __LINE__, #x); \
         exit(1);                                                   \
      }                                                             \
   } while (0)

enum
{
   SIZE = 64u << 20,
   SAMPLES = 61,
   WARMUP = 8
};

typedef struct Run
{
   RuleGame game;
   fw_game_module_t module;
   fw_alloc_t *world;
   fw_entity_registry_t *r;
   unsigned capacity;
} Run;

static void invoke(Run *run, const char *op, unsigned arg)
{
   CHECK(rules_call(&run->game, run->r, op, arg, NULL));
}

static void start(Run *run, const char *source, const char *path, unsigned count)
{
   // Match the rules host's map budget before adding benchmark copies.
   *run = (Run){.capacity = 256 + 2 * count};
   CHECK(rules_load(&run->game, source));
   lua_State *L = run->game.L;
   CHECK(luaL_loadfile(L, "rule_checks.lua") == LUA_OK);
   lua_getfield(L, LUA_REGISTRYINDEX, "fw.rules");
   script_push_id(L, (fw_entity_id_t){UINT64_MAX - 1});
   script_push_id(L, (fw_entity_id_t){UINT64_MAX});
   if (lua_pcall(L, 3, 0, 0) != LUA_OK)
   {
      fprintf(stderr, "%s\n", lua_tostring(L, -1));
      exit(1);
   }
   script_catalog(run->game.world, &run->module);
   run->world = fw_world_create(SIZE);
   CHECK(run->world);
   script_root(run->world);
   run->r = fw_entity_world_registry(run->world, run->capacity, 0);
   CHECK(run->r && fw_events_bind(run->r, run->module.events) && script_bind(run->game.world, run->r));
   fw_map_asset_t *map = fw_map_load_glb_with_components(path, run->module.components);
   CHECK(map && fw_map_bind_entities(run->r, map, (fw_placement_id_t){0}, NULL));
   fw_map_release(map);
   invoke(run, "init", 0);
}

static void finish(Run *run)
{
   lua_close(run->game.L);
   fw_alloc_release(run->world);
}

static void restore(Run *run)
{
   run->r = fw_entity_world_registry(run->world, run->capacity, 0);
   CHECK(run->r && fw_events_bind(run->r, run->module.events) && script_bind(run->game.world, run->r));
   invoke(run, "restore", 0);
}

static void branch(Run *run, bool quest)
{
   if (quest)
   {
      CHECK(fw_events_publish(run->r, 3));
      invoke(run, "published", 13);
      CHECK(fw_events_publish(run->r, 4));
      invoke(run, "published", 14);
   }
   else
   {
      invoke(run, "held", 0);
      invoke(run, "branch", 0);
   }
}

static void recycle(void *context, fw_entity_cleanup_t event)
{
   script_release(context, event.entity);
}

static void history_check(const char *map, const char *slot, bool quest)
{
   Run run;
   start(&run, quest ? "quest.lua" : "plates.lua", map, 0);
   if (quest)
   {
      invoke(&run, "check", 0);
      fw_entity_dispatch(run.r, recycle, run.world);
      CHECK(fw_events_publish(run.r, 1));
      invoke(&run, "published", 10);
      CHECK(fw_events_publish(run.r, 2));
      invoke(&run, "published", 11);
   }
   else
   {
      invoke(&run, "fixed_update", 3);
      invoke(&run, "held", 0);
   }
   CHECK(fw_world_save(run.world, slot, "arena-rule-check"));
   fw_rewind_history_t h = {0};
   CHECK(fw_rewind_init(&h, 8u << 20) && fw_rewind_record(&h, run.world));
   if (quest)
   {
      invoke(&run, "future", 0);
      CHECK(fw_events_publish(run.r, 3));
      invoke(&run, "published", 12);
   }
   else
      invoke(&run, "fixed_update", 4);
   CHECK(fw_rewind_record(&h, run.world) && fw_rewind_restore(&h, run.world, 1) == 1);
   fw_rewind_destroy(&h);
   restore(&run);
   branch(&run, quest);
   fw_alloc_t *copy = fw_world_load(slot, SIZE, "arena-rule-check");
   CHECK(copy && copy != run.world);
   fw_alloc_release(run.world);
   run.world = copy;
   restore(&run);
   branch(&run, quest);
   finish(&run);
   puts(
       quest ? "PASS  scoped events, overflow, tags, IDs, expired views and mid-quest branches"
             : "PASS  restored plate held, rewound gate and fresh branch");
}

static int order(const void *a, const void *b)
{
   uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
   return (x > y) - (x < y);
}

static void measure(const char *path, unsigned count)
{
   Run run;
   start(&run, "quest.lua", path, count);
   invoke(&run, "setup", count);
   lua_State *L = run.game.L;
   lua_gc(L, LUA_GCCOLLECT, 0);
   unsigned initial = lua_gc(L, LUA_GCCOUNT, 0), peak = initial;
   uint64_t start_pos = fw_alloc_pos(run.world);
   enum
   {
      BIND,
      IDLE,
      EMIT,
      PUBLISH,
      ONE,
      TWO,
      PASS,
      OPS
   };
   const char *labels[] = {"bind", "idle", "emit", "publish", "read", "read2", "pass"};
   uint64_t samples[OPS][SAMPLES], tick = 0;
   unsigned repeats = count == 1 ? 64 : 4;
   for (int i = -WARMUP; i < SAMPLES; ++i)
   {
      uint64_t t[OPS] = {0};
      for (unsigned j = 0; j < repeats; j++)
      {
         uint64_t start = fw_monotonic_ns();
         invoke(&run, "bind", 0);
         t[BIND] += fw_monotonic_ns() - start;
         CHECK(fw_events_publish(run.r, ++tick));
         start = fw_monotonic_ns();
         invoke(&run, "published", 0);
         t[IDLE] += fw_monotonic_ns() - start;
         invoke(&run, "reset", 0);
         start = fw_monotonic_ns();
         invoke(&run, "emit", 0);
         t[EMIT] += fw_monotonic_ns() - start;
         start = fw_monotonic_ns();
         CHECK(fw_events_publish(run.r, ++tick));
         t[PUBLISH] += fw_monotonic_ns() - start;
         for (unsigned pass = 1; pass <= 3; ++pass)
         {
            start = fw_monotonic_ns();
            invoke(&run, "published", pass);
            t[ONE + pass - 1] += fw_monotonic_ns() - start;
            unsigned bytes = lua_gc(L, LUA_GCCOUNT, 0);
            if (bytes > peak)
               peak = bytes;
         }
         invoke(&run, "verify", 0);
         CHECK(fw_alloc_pos(run.world) == start_pos);
      }
      if (i >= 0)
         for (unsigned op = 0; op < OPS; ++op)
            samples[op][i] = t[op] / repeats;
   }
   printf(
       "Lua %u quests, %u attempts, VM %u..%u KiB, median / p95 ns per batch\n",
       count,
       count == 1 ? 1 : 256,
       initial,
       peak);
   for (unsigned op = 0; op < OPS; op++)
   {
      qsort(samples[op], SAMPLES, sizeof(uint64_t), order);
      printf("%s %llu / %llu\n", labels[op], (unsigned long long)samples[op][30], (unsigned long long)samples[op][57]);
   }
   finish(&run);
}

int main(int argc, char **argv)
{
   if (argc != 4 && argc != 5)
      return 2;
   history_check(argv[1], argv[3], false);
   history_check(argv[2], argv[3], true);
   if (argc == 5 && !strcmp(argv[4], "--bench"))
   {
      measure(argv[2], 1);
      measure(argv[2], 256);
      measure(argv[2], 10000);
   }
   return 0;
}
