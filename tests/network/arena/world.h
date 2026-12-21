#pragma once
#include "props.h"
#include <fieldwork/game_time.h>
extern "C"
{
#include <fieldwork/random.h>
}
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>

namespace relay
{
using std::clamp;
constexpr int N = 16, HISTORY = 16;
constexpr float PI = 3.14159265f, WALL = 22, EYE = 1.53f;
constexpr float MAX_PITCH = 1.54f; // The underside of the target is hittable from directly below.
const char *const names[N] = {"LINUX", "NEO", "ECHO", "BYTE", "FLUX", "ION",  "ROOK", "NOVA",
                              "JOLT",  "LUX", "KITE", "ZERO", "RUSH", "VOLT", "ONYX", "ASH"};
struct V
{
   float x = 0, z = 0;
   V operator+(V b) const { return {x + b.x, z + b.z}; }
   V operator-(V b) const { return {x - b.x, z - b.z}; }
   V operator*(float f) const { return {x * f, z * f}; }
   float dot(V b) const { return x * b.x + z * b.z; }
   float len() const { return sqrtf(dot(*this)); }
};
inline V forward(float a)
{
   return {sinf(a), -cosf(a)};
}
inline V right(V f)
{
   return {-f.z, f.x};
}
inline float angle(V d)
{
   return atan2f(d.x, -d.z);
}
struct Box
{
   float x, z, w, d, h;
}; // half extents in the ground plane
constexpr Box cover[] = {
    {-5, 0, 2, 2.8f, 3.7f},  {5, 0, 2, 2.8f, 3.7f},     {-13, -5, 2, 1.3f, 2.4f}, {13, 5, 2, 1.3f, 2.4f},
    {13, -5, 2, 1.3f, 2.4f}, {-13, 5, 2, 1.3f, 2.4f},   {-6, -11, 3, 1.2f, 2.8f}, {6, 11, 3, 1.2f, 2.8f},
    {-6, 11, 3, 1.2f, 2.8f}, {6, -11, 3, 1.2f, 2.8f},   {-16, 14, 1.3f, 2, 2.1f}, {16, -14, 1.3f, 2, 2.1f},
    {16, 14, 1.3f, 2, 2.1f}, {-16, -14, 1.3f, 2, 2.1f}, {-18, 0, 1.2f, 2.5f, 3},  {18, 0, 1.2f, 2.5f, 3}};
constexpr V spawnPoints[] = {{0, 17},    {0, -17}, {-10, 17},  {10, -17}, {10, 17},  {-10, -17}, {-19, 9},
                             {19, -9},   {19, 9},  {-19, -9},  {-9, 1},   {9, -1},   {-3, -7},   {3, 7},
                             {-12, -10}, {12, 10}, {-19, -18}, {19, 18},  {19, -18}, {-19, 18}};
struct Input
{
   uint32_t seq = 0, view = 0;
   float yaw = 0, pitch = 0, f = 0, r = 0;
   bool fire = false, active = false, sync = false;
};
struct Actor
{
   V pos;
   float yaw = 0, pitch = 0;
   uint32_t shot = 0, hit = 0, hurt = 0, shotSeq = 0;
   uint16_t kills = 0, deaths = 0;
   uint8_t health = 0, dead = 0, shield = 0, attacker = 255, victim = 255;
   bool active = false;
   uint32_t life = 0;
};
using Roster = std::array<Actor, N>;
struct Frame
{
   uint32_t tick = 0;
   Roster a{};
   Props props{};
};
// Native bodies belong exclusively to the server. Snapshot history and
// remote interpolation need only the poses and the drop serial.
class PropPhysics
{
   struct Impl;
   std::unique_ptr<Impl> impl;

public:
   PropPhysics();
   ~PropPhysics();
   void reset(int index, const Pose &pose, Vec3 velocity);
   void kick(int index, Vec3 direction, Vec3 offset);
   void step(Props &props, const Roster &players, const std::array<V, N> &movement);
};
inline bool blocked(V p)
{
   for (auto b : cover)
      if (fabsf(p.x - b.x) < b.w + .36f && fabsf(p.z - b.z) < b.d + .36f)
         return true;
   return false;
}
inline void move(V &p, const Input &c)
{
   V f = forward(c.yaw);
   V d = f * c.f + right(f) * c.r;
   d = d * ((6.9f * FW_TICK_DT) / std::max(1.f, d.len()));
   constexpr float lim = WALL - .4f;
   V next{clamp(p.x + d.x, -lim, lim), p.z};
   if (!blocked(next))
      p = next;
   next = {p.x, clamp(p.z + d.z, -lim, lim)};
   if (!blocked(next))
      p = next;
}
inline float trace(V p, V d, float slope = 0)
{
   Ray ray{{p.x, EYE, p.z}, {d.x, slope, d.z}};
   float distance = 70;
   for (auto b : cover)
      distance = ray.box({b.x, b.h / 2, b.z}, {b.w, b.h / 2, b.d}, distance);
   return distance;
}
struct ShotPath
{
   Ray ray;
   float distance;
   int prop = -1;
   bool dispenser = false;
};
inline ShotPath traceShot(V p, V d, float pitch, const Props &props)
{
   float slope = tanf(pitch);
   ShotPath hit{{{p.x, EYE, p.z}, {d.x, slope, d.z}}, trace(p, d, slope)};
   float target = hit.ray.box(DROP_CENTER, {DROP_HALF, DROP_HALF, DROP_HALF}, hit.distance);
   if (target < hit.distance)
   {
      hit.distance = target;
      hit.dispenser = true;
   }
   for (int i = 0; i < props.count(); ++i)
   {
      if (!props.present(i))
         continue;
      float near = hit.ray.prop(i, props.poses[i], hit.distance);
      if (near < hit.distance)
      {
         hit.prop = i;
         hit.distance = near;
         hit.dispenser = false;
      }
   }
   return hit;
}
struct Brain
{
   fw_random_stream_t rng{};
   float turn = 0, side = 1, error = 0;
   V last{};
   int avoid = 0;
   Input think(int id, const Frame &world, uint32_t seq, bool duel)
   {
      Input c;
      c.active = true;
      c.seq = seq;
      c.view = world.tick;
      const auto &me = world.a[id];
      c.yaw = me.yaw;
      if (!me.health)
         return c;
      float best = 36;
      int target = -1;
      for (int j = 0; j < N; j++)
      {
         const auto &a = world.a[j];
         if (j == id || !a.health || a.shield || (duel && j != 1 - id))
            continue;
         V v = a.pos - me.pos;
         float dist = v.len();
         if (dist < best && dist < trace(me.pos, v * (1 / std::max(.001f, dist))))
         {
            target = j;
            best = dist;
         }
      }
      if (duel)
      {
         c.yaw = angle(world.a[1 - id].pos - me.pos);
         c.fire = true;
         return c;
      }
      if (seq % 25 == 1)
      {
         side = fw_rng_unit(&rng) < .5f ? 1 : -1;
         error = (fw_rng_unit(&rng) - .5f) * (id < 2 ? .035f : .17f);
         if ((me.pos - last).len() < .55f)
         {
            avoid = 19;
            turn = me.yaw + side * 1.9f;
         }
         last = me.pos;
      }
      if (avoid > 0)
      {
         --avoid;
         c.yaw = turn;
         c.f = 1;
         return c;
      }
      if (target >= 0)
      {
         float goal = angle(world.a[target].pos - me.pos) + error;
         float delta = remainderf(goal - me.yaw, 2 * PI);
         c.yaw = me.yaw + clamp(delta, -.14f, .14f);
         c.f = best < 5 ? -.55f : best > 13 ? .85f : .12f;
         c.r = .68f * side;
         c.fire = fabsf(delta) < .10f;
      }
      else
      {
         if (seq % 90 == 1 || fabsf(me.pos.x) > 19 || fabsf(me.pos.z) > 19)
            turn = angle(V{} - me.pos) + fw_rng_unit(&rng) - .5f;
         c.yaw = turn;
         c.f = 1;
      }
      c.yaw = remainderf(c.yaw, 2 * PI);
      return c;
   }
};
struct World
{
   fw_game_time_t clock{};
   Frame now{}, history[HISTORY]{};
   uint64_t shotAttempts = 0, shotFallbacks = 0;
   uint32_t respawns[N]{}, shots[N]{}, hits[N]{};
   uint32_t lives[N]{}; // Survives seat reuse, independently of the scoreboard.
   PropPhysics physics;
   World()
   {
      // Paired positions keep the opening duel and the spawn points clear.
      constexpr V sites[] = {{-3, 14}, {8, 6}, {-13, 10}, {15, 1}, {-5, 6}, {11, 18},
                             {2, 14}, {-7, 15}, {1.7f, 5}, {-10, 7}, {-19, 5}, {14, 9}};
      static_assert(std::size(sites) * 2 == INITIAL_PROPS);
      for (int i = 0; i < INITIAL_PROPS; ++i)
      {
         V p = sites[i / 2] * (i % 2 ? -1 : 1);
         auto &pose = now.props.poses[i];
         pose.pos = {p.x, propExtent(i), p.z};
         physics.reset(i, pose, {});
      }
   }
   // Pre-fill the drop slots for a repeatable load test. Visit a shuffled
   // grid so every size uses the whole yard. Start the extra balls in motion.
   void seedProps(int total)
   {
      auto &p = now.props;
      if (now.tick || p.count() != INITIAL_PROPS || total < INITIAL_PROPS || total > MAX_PROPS)
         throw std::invalid_argument("invalid initial prop count");
      if (total == INITIAL_PROPS)
         return;
      p.limit = total;
      p.poses.reserve(total);
      for (int n = 0; p.count() < total; ++n)
      {
         constexpr int width = 36, cells = width * width;
         int cell = (n * 503) % cells;
         V v{(cell % width - 17.5f) * 1.2f, (cell / width - 17.5f) * 1.2f};
         if (blocked(v) || (fabsf(v.x) < 2 && fabsf(v.z) < 2))
            continue;
         bool clear = true;
         for (V s : spawnPoints)
            if ((v - s).len() < 1.1f)
               clear = false;
         if (!clear)
            continue;
         int i = p.count();
         V d = forward(i * 2.4f);
         p.poses.push_back({{v.x, 2.1f + (n / cells) * 1.25f, v.z}, {}});
         physics.reset(i, p.poses.back(), {3 * d.x, 0, 3 * d.z});
      }
   }
   void keepPropsMoving(fw_random_stream_t &rng)
   {
      // Benchmark only. Stagger nudges so bodies stay awake without a
      // synchronized burst of contacts. Offset part of the shot's lift.
      constexpr int interval = FW_TICK_RATE / 2;
      for (int i = now.tick % interval; i < now.props.count(); i += interval)
      {
         V d = forward(2 * PI * fw_rng_unit(&rng)) * .18f;
         physics.kick(i, {d.x, -.15f, d.z}, {});
      }
   }
   void drop()
   {
      auto &props = now.props;
      int slot = INITIAL_PROPS + props.spawns % props.slots();
      if (slot == props.count())
         props.poses.emplace_back();
      // Spread consecutive drops around the underside, including simultaneous hits.
      V out = forward(float(props.spawns % 8) * (3 * PI / 4));
      Vec3 pos = DROP_CENTER + Vec3{out.x, -DROP_HALF - propExtent(slot) - .05f, out.z};
      auto &pose = props.poses[slot];
      pose = {pos, {}};
      physics.reset(slot, pose, {out.x * 3, -1.5f, out.z * 3});
      ++props.spawns;
      props.lastDrop = now.tick;
   }
   void retire(int id)
   {
      now.a[id] = {};
      for (auto &frame : history)
         frame.a[id] = {};
      for (auto &a : now.a)
      {
         if (a.attacker == id)
            a.attacker = 255;
         if (a.victim == id)
            a.victim = 255;
      }
      respawns[id] = shots[id] = hits[id] = 0;
   }
   void spawn(int id, bool first)
   {
      auto &a = now.a[id];
      V p = spawnPoints[id];
      float best = -1;
      if (!first)
      {
         for (V point : spawnPoints)
         {
            float score = 100;
            for (auto &other : now.a)
               if (other.health)
                  score = std::min(score, (other.pos - point).len());
            if (score > best)
            {
               p = point;
               best = score;
            }
         }
         respawns[id]++;
      }
      a.life = ++lives[id];
      a.pos = p;
      a.health = 100;
      a.dead = 0;
      a.shield = id < 2 ? 95 : 45;
      a.yaw = angle(V{} - p);
   }
   void shoot(int id, const Input &c)
   {
      auto &a = now.a[id];
      uint32_t t = now.tick;
      a.shot = t;
      a.shotSeq = c.seq;
      a.shield = 0;
      shots[id]++;
      // Rewind targets to the last rendered snapshot, capped at 150 ms.
      const Frame &past = history[c.view % HISTORY];
      bool historical = c.view && t - c.view <= FW_TICKS_MS(150) && past.tick == c.view;
      ++shotAttempts;
      shotFallbacks += !historical;
      const Frame &view = historical ? past : now;
      V d = forward(c.yaw);
      ShotPath path = traceShot(a.pos, d, c.pitch, view.props);
      float limit = path.distance;
      int victim = -1;
      bool head = false;
      for (int j = 0; j < N; j++)
      {
         const Actor &b = view.a[j], &live = now.a[j];
         if (j == id || !live.health || live.shield || !b.health || b.life != live.life)
            continue;
         V delta = b.pos - a.pos;
         float dist = delta.dot(d), side = fabsf(delta.dot(right(d)));
         float y = EYE + path.ray.dir.y * dist;
         if (dist < 0 || dist >= limit || y < .04f || y > 2.06f || side > (y > 1.63f ? .32f : .48f))
            continue;
         limit = dist;
         victim = j;
         head = y > 1.64f;
      }
      if (victim < 0)
      {
         int i = path.prop;
         if (path.dispenser)
            drop();
         else if (i >= 0 && view.props.generation(i) == now.props.generation(i))
         {
            // Use the historical contact point on the current rigid body.
            const Pose &then = view.props.poses[i];
            Vec3 dir = path.ray.dir;
            Vec3 local = rotate(then.rot.inverse(), path.ray.origin + dir * limit - then.pos);
            physics.kick(i, dir * (1 / sqrtf(dir.dot(dir))), rotate(now.props.poses[i].rot, local));
         }
         return;
      }
      auto &b = now.a[victim];
      a.hit = t;
      a.victim = victim;
      hits[id]++;
      b.hurt = t;
      b.attacker = id;
      int dmg = id < 2 ? (head ? 55 : 34) : 15;
      b.health = std::max(0, int(b.health) - dmg);
      if (!b.health)
      {
         b.dead = 150;
         b.deaths++;
         a.kills++;
      }
   }
   void step(const Input (&commands)[N]) { step(commands, commands); }
   void step(const Input (&commands)[N], const Input (&triggers)[N])
   {
      fw_game_time_step(&clock, false);
      now.tick = (uint32_t)clock.game_ticks;
      std::array<V, N> movement{};
      for (int i = 0; i < N; i++)
      {
         auto &a = now.a[i];
         auto &c = commands[i];
         if (a.dead)
            --a.dead;
         if (!c.active)
         {
            a.active = false;
            a.health = 0;
            continue;
         }
         if (!a.health && !a.dead)
            spawn(i, a.deaths == 0);
         a.active = true;
         if (!a.health)
            continue;
         if (a.shield)
            --a.shield;
         a.yaw = c.yaw;
         a.pitch = c.pitch;
         V start = a.pos;
         move(a.pos, c);
         movement[i] = a.pos - start;
      }
      for (int k = 0; k < N; k++)
      {
         int i = (k + now.tick) % N;
         auto &a = now.a[i];
         if (a.health && triggers[i].fire && now.tick - a.shot >= (i < 2 ? 9u : 24u))
            shoot(i, triggers[i]);
      }
      physics.step(now.props, now.a, movement);
      history[now.tick % HISTORY] = now;
   }
};
} // namespace relay
