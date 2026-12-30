// Compile twice, exercising the examples' real static callbacks without exporting
// a test ABI. All measurements are headless, single-session, worker physics.
#define _POSIX_C_SOURCE 200809L
#include <time.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#define main example_main
#if BENCH_LUA
#include "../host.c"
typedef struct Command
{
   float x, z, yaw, pitch;
   bool jump, fire;
} Command;
#else
#include "../arena.c"
#endif
#undef main

enum Work
{
   DUEL,
   WITH_HUD,
   SQUAD,
   VOLLEY,
   QUERIES,
   REUSE,
   CHURN,
   BATCH,
   WORK_COUNT
};
static const char *names[WORK_COUNT] = {"duel", "hud", "squad", "volley", "queries", "reuse", "churn", "batch"};
typedef struct Options
{
#if BENCH_LUA
   Mode mode;  // init() reads only the first member of the launch record.
#else
   bool smoke;
#endif
   enum Work work;
   unsigned size, warmup, samples;
   FILE *output;  // NULL for the separate untimed verification pass.
} Options;

typedef struct Sample
{
   uint64_t gameplay, hud, total, gameplay_cpu;
} Sample;
typedef struct Projectile
{
   double x, z, vx, vz;
} Projectile;

typedef struct Bench
{
   Host host;
   fw_entity_id_t bodies[16];
   unsigned count;
   Sample *samples;
   uint64_t previous, initial_heap, peak_heap;
   uint64_t cpu_start;
   Projectile *pool;
   double result;
} Bench;

// Same packed storage and arithmetic for the C baseline and Lua's batch call.
static void create_pool(fw_game_t *g, Bench *b, unsigned size)
{
   b->pool = fw_world_array(g->level, Projectile, size);
   for (int i = 1; i <= (int)size; ++i)
      b->pool[i - 1] = (Projectile){i, -i, i % 7 - 3, i % 5 - 2};
}

static double advance_pool(Bench *b, unsigned size)
{
   double sum = 0;
   for (unsigned i = 0; i < size; ++i)
   {
      Projectile *p = &b->pool[i];
      p->x += p->vx;
      p->z += p->vz;
      sum += p->x + 2 * p->z;
   }
   return sum;
}

#if BENCH_LUA
static int batch_update(lua_State *L)
{
   fw_game_t *g = game(L, STEP);
   const Options *o = g->launch;
   lua_pushnumber(L, advance_pool(g->state, o->size));
   return 1;
}

static uint64_t heap_bytes(lua_State *L)
{
   return (uint64_t)lua_gc(L, LUA_GCCOUNT, 0) * 1024 + lua_gc(L, LUA_GCCOUNTB, 0);
}

static bool setup(fw_game_t *g, Bench *b, const Options *o)
{
   lua_State *L = b->host.L;
   if (o->work >= SQUAD)
   {
      b->host.phase = INIT;
      if (luaL_loadfile(L, "bench/stress.lua") != LUA_OK)
         goto failure;
      lua_getfield(L, LUA_REGISTRYINDEX, "fw.module");
      lua_pushstring(L, names[o->work]);
      lua_pushinteger(L, o->size);
      if (o->work == BATCH)
      {
         create_pool(g, b, o->size);
         lua_pushcfunction(L, batch_update);
      }
      if (lua_pcall(L, o->work == BATCH ? 4 : 3, 0, 0) != LUA_OK)
         goto failure;
      b->host.phase = CLOSED;
   }
   Level *level = fw_world_root(g->level);
   b->count = level->count;
   for (unsigned i = 0; i < b->count; ++i)
      b->bodies[i] = level->actors[i].id;
   lua_gc(L, LUA_GCCOLLECT, 0);
   b->peak_heap = b->initial_heap = heap_bytes(L);
   return true;
failure:
   fprintf(stderr, "%s\n", lua_tostring(L, -1));
   return false;
}

static bool run_work(fw_game_t *g, Bench *b, const Options *o, uint64_t tick, Command c)
{
   (void)o;
   (void)tick;
   Host *h = &b->host;
   h->x = c.x;
   h->z = c.z;
   h->yaw = c.yaw;
   h->pitch = c.pitch;
   h->jump = c.jump;
   h->fire = c.fire;
   return call(g, STEP);
}

static double field(lua_State *L, const char *key)
{
   lua_getfield(L, -1, key);
   double v = lua_tonumber(L, -1);
   lua_pop(L, 1);
   return v;
}
#else
static bool setup(fw_game_t *g, Bench *b, const Options *o)
{
   Arena *a = fw_world_root(g->level);
   b->bodies[0] = a->player.body;
   b->bodies[1] = a->bot.body;
   b->count = 2;
   if (o->work == SQUAD || o->work == VOLLEY)
   {
      const int lanes[] = {-6, 6, -12, 12, -3, 3, 9};
      Pilot *extra = fw_world_array(g->level, Pilot, 14);
      for (unsigned i = 0; i < 14; ++i)
      {
         Pilot *p = &extra[i];
         if (!pilot(g, p, i % 2 ? -12 : 12, 1u << (i + 2)))
            return false;
         p->start.x = lanes[i / 2];
         if (!fw_entity_teleport(g->entities, p->body, p->start, &(fw_vec3_t){0}))
            return false;
         b->bodies[b->count++] = p->body;
      }
   }
   if (o->work == REUSE || o->work == CHURN || o->work == BATCH)
      create_pool(g, b, o->size);
   return true;
}

// The two-pilot native trace only has one possible target. Match host.c's
// nearest-live-target loop in the larger scenarios.
static unsigned trace_all(fw_game_t *g, Bench *b, unsigned self, Command cmd)
{
   fw_vec3_t eye = fw_add(fw_entity_position(g->entities, b->bodies[self]), eye_offset);
   fw_vec3_t dir = fw_camera_forward((fw_camera_t){.yaw = cmd.yaw, .pitch = cmd.pitch});
   fw_ray_hit_t wall = fw_physics_ray_fixed(b->host.physics, eye, dir, 60);
   float best = wall.body ? wall.distance : 60;
   unsigned hit = 0;
   for (unsigned i = 0; i < b->count; ++i)
   {
      if (i == self)
         continue;
      fw_vec3_t d = fw_sub(eye, fw_entity_position(g->entities, b->bodies[i]));
      float t = capsule(d, dir, best);
      if (t < best)
      {
         hit = i + 1;
         best = t;
      }
   }
   return hit;
}

static bool run_work(fw_game_t *g, Bench *b, const Options *o, uint64_t tick, Command c)
{
   if (o->work <= WITH_HUD)
      step(g, tick, c);
   else if (o->work == SQUAD || o->work == VOLLEY)
   {
      bool shoot = o->work == VOLLEY || tick % 12 == 0;
      for (unsigned i = 0; i < b->count; ++i)
      {
         fw_vec3_t p = fw_entity_position(g->entities, b->bodies[i]);
         fw_vec3_t q = fw_entity_position(g->entities, b->bodies[i ^ 1]);
         double dx = (double)q.x - p.x, dz = (double)q.z - p.z;
         Command cmd = {
             .yaw = atan2(dx, -dz),
             .pitch = atan2((double)q.y - p.y, sqrt(dx * dx + dz * dz)),
             .x = (tick + (i + 1) * 7) % 90 < 45 ? .5f : -.5f,
             .jump = (tick + (i + 1) * 13) % 150 == 0};
         if (!move(g, b->bodies[i], cmd, 6, 6.5f))
            return false;
         if (shoot)
            b->result += trace_all(g, b, i, cmd) * (i + 1);
      }
   }
   else if (o->work == QUERIES)
   {
      double sum = 0;
      for (unsigned i = 0; i < o->size; ++i)
      {
         fw_vec3_t p = fw_entity_position(g->entities, b->bodies[i % 2]);
         sum = sum + p.x + p.y + p.z;
      }
      b->result = sum;
   }
   else
      b->result = advance_pool(b, o->size);
   return true;
}
#endif

// Repeat a 15-second sequence of aimed bursts, evasive movement and jumps.
static Command controls_for_tick(fw_game_t *g, const Bench *b, uint64_t tick)
{
   unsigned t = tick % 900;
   Command c = {
       .fire = t < 120 || t >= 510, .x = t >= 150 && t < 200, .z = t >= 170 && t < 220, .jump = t == 160 || t == 630};
   if (c.fire)
   {
      fw_vec3_t p = fw_entity_position(g->entities, b->bodies[0]);
      fw_vec3_t q = fw_entity_position(g->entities, b->bodies[1]);
      double x = (double)q.x - p.x, z = (double)q.z - p.z;
      c.yaw = atan2(x, -z);
      c.pitch = atan2((double)q.y - p.y, sqrt(x * x + z * z));
   }
   return c;
}

// Compare positions, velocities, timers, scores, emitted HUD quads and stress
// results in a separate pass. The timed pass checks its final state only.
static void snapshot(fw_game_t *g, Bench *b, const Options *o)
{
   for (unsigned i = 0; i < b->count; ++i)
   {
      fw_vec3_t p = fw_entity_position(g->entities, b->bodies[i]);
      fw_vec3_t v = fw_entity_velocity(g->entities, b->bodies[i]);
      printf("%a %a %a %a %a %a ", p.x, p.y, p.z, v.x, v.y, v.z);
   }
#if BENCH_LUA
   lua_State *L = b->host.L;
   lua_getfield(L, LUA_REGISTRYINDEX, "fw.module");
   b->result = field(L, "result");
   for (int i = 0; i < 2; ++i)
   {
      lua_getfield(L, -1, i ? "bot" : "player");
      printf(
          "%.0f %.0f %.0f %.0f %.0f ",
          field(L, "hp"),
          field(L, "score"),
          field(L, "nextShot"),
          field(L, "respawnAt"),
          field(L, "flashUntil"));
      lua_pop(L, 1);
   }
   lua_pop(L, 1);
#else
   Arena *a = fw_world_root(g->level);
   for (int i = 0; i < 2; ++i)
   {
      const Pilot *p = i ? &a->bot : &a->player;
      printf(
          "%u %u %" PRIu64 " %" PRIu64 " %" PRIu64 " ", p->hp, p->score, p->next_shot, p->respawn_at, p->flash_until);
   }
#endif
   fw_ui_canvas_t *u = &b->host.ui;
   uint64_t ui = 0;
   if (o->work == WITH_HUD && !o->output)
      ui = fw_replay_hash_bytes(1, u->quads, u->count * sizeof(*u->quads));
   printf("%a %" PRIu64 "\n", b->result, ui);
}

static bool begin(fw_game_t *g)
{
   const Options *o = g->launch;
   Bench *b = g->state;
   if (!fw_game_physics_threaded(g) || FW_TICK_RATE != 60 || !init(g) || !setup(g, b, o))
      return false;
   if (b->count != ((o->work == SQUAD || o->work == VOLLEY) ? 16u : 2u))
      return false;
   b->samples = fw_alloc_push_struct_array(g->engine, Sample, o->samples);
   return true;
}

static uint64_t cpu_ns(clockid_t clock_id)
{
   struct timespec ts;
   if (clock_gettime(clock_id, &ts))
      abort();
   return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

static void measure(fw_game_t *g, bool paused)
{
   uint64_t now = fw_monotonic_ns();
   const Options *o = g->launch;
   Bench *b = g->state;
   uint64_t t = fw_game_completed_ticks(g);
   if (paused)
   {
      fw_game_exit(g, 1);
      return;
   }
   if (t > o->warmup)
      b->samples[t - o->warmup - 1].total = now - b->previous;
   b->previous = now;
   if (t == o->warmup)
      b->cpu_start = cpu_ns(CLOCK_PROCESS_CPUTIME_ID);
   if (t == o->warmup + o->samples)
   {
      if (o->output)
      {
         uint64_t cpu = cpu_ns(CLOCK_PROCESS_CPUTIME_ID) - b->cpu_start;
         snapshot(g, b, o);
         uint64_t retained = 0;
#if BENCH_LUA
         lua_gc(b->host.L, LUA_GCCOLLECT, 0);
         retained = heap_bytes(b->host.L);
#endif
         printf("%" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n", b->initial_heap, b->peak_heap, retained, cpu);
         if (fwrite(b->samples, sizeof(Sample), o->samples, o->output) != o->samples)
         {
            fw_game_exit(g, 1);
            return;
         }
      }
      fw_game_exit(g, 0);
      return;
   }
   Command c = o->work <= WITH_HUD ? controls_for_tick(g, b, t) : (Command){0};
   // Bracket the expensive synthetic loops separately. A preemption can
   // lengthen their elapsed time without consuming any script CPU time.
   uint64_t cpu = o->work >= QUERIES ? cpu_ns(CLOCK_THREAD_CPUTIME_ID) : 0;
   uint64_t start = fw_monotonic_ns();
   bool ok = run_work(g, b, o, t, c);
   uint64_t end = fw_monotonic_ns();
   if (o->work >= QUERIES)
      cpu = cpu_ns(CLOCK_THREAD_CPUTIME_ID) - cpu;
   if (!ok)
   {
      fw_game_exit(g, 1);
      return;
   }
   uint64_t display = 0;
   if (o->work == WITH_HUD)
   {
      fw_frame_overlay_t out = {0};
      overlay(g, NULL, NULL, &out);
      display = fw_monotonic_ns() - end;
   }
   if (t >= o->warmup)
   {
      Sample *s = &b->samples[t - o->warmup];
      s->gameplay = end - start;
      s->hud = display;
      s->gameplay_cpu = cpu;
   }
   if (!o->output)
      snapshot(g, b, o);
#if BENCH_LUA
   if (!(t % 64))
   {
      uint64_t bytes = heap_bytes(b->host.L);
      if (bytes > b->peak_heap)
         b->peak_heap = bytes;
   }
#endif
}

int main(int argc, char **argv)
{
   if (argc != 6)
      return 2;
   Options o = {
#if BENCH_LUA
       .mode = SMOKE,
#else
       .smoke = true,
#endif
       .work = WORK_COUNT,
       .size = atoi(argv[2]),
       .warmup = atoi(argv[3]),
       .samples = atoi(argv[4])};
   for (int i = 0; i < WORK_COUNT; ++i)
      if (!strcmp(names[i], argv[1]))
         o.work = i;
   if (o.work == WORK_COUNT || !o.samples || o.samples > 1000000 || o.warmup > 100000 || o.size > 1000000)
      return 2;
   if (strcmp(argv[5], "-") && !(o.output = fopen(argv[5], "wb")))
      return 2;
   fw_game_config_t cfg = {
       .title = "Arena benchmark",
       .entity_capacity = 16,
       .fixed_frame = true,
       .threaded_physics = true,
       .input = {.actions = controls, .count = ACTIONS}};
   fw_game_module_t module = {
       .state_size = sizeof(Bench),
       .init = begin,
       .fixed_update = measure,
       .physics_tick = physics,
       .shutdown = shutdown_game};
   int result = fw_game_run_headless(&cfg, &module, &o);
   if (o.output && fclose(o.output))
      return 1;
   return result;
}
