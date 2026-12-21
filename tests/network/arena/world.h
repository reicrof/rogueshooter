#pragma once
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

namespace relay
{
using std::clamp;
constexpr int N = 16, HISTORY = 16;
constexpr float PI = 3.14159265f, WALL = 22, EYE = 1.53f;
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
   bool fire = false, active = false;
};
struct Actor
{
   V pos;
   float yaw = 0, pitch = 0;
   uint32_t shot = 0, hit = 0, hurt = 0, shotSeq = 0;
   uint16_t kills = 0, deaths = 0;
   uint8_t health = 0, dead = 0, shield = 0, attacker = 255, victim = 255;
   bool active = false;
};
using Roster = std::array<Actor, N>;
struct Frame
{
   uint32_t tick = 0;
   Roster a{};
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
// Slab intersection. All cover is taller than the eye and all targets.
inline float trace(V p, V d)
{
   float distance = 70;
   for (auto box : cover)
   {
      float lo = 0, hi = distance;
      auto slab = [&](float pos, float dir, float size)
      {
         if (fabsf(dir) < 1e-6f)
            return fabsf(pos) <= size;
         float a = (-size - pos) / dir, b = (size - pos) / dir;
         lo = std::max(lo, std::min(a, b));
         hi = std::min(hi, std::max(a, b));
         return lo <= hi;
      };
      if (slab(p.x - box.x, d.x, box.w) && slab(p.z - box.z, d.z, box.d))
         distance = lo;
   }
   return distance;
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
   uint32_t respawns[N]{}, shots[N]{}, hits[N]{};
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
      const auto &targets = (c.view && t - c.view <= 9 && past.tick == c.view) ? past.a : now.a;
      V d = forward(c.yaw);
      float limit = trace(a.pos, d);
      int victim = -1;
      bool head = false;
      for (int j = 0; j < N; j++)
      {
         const Actor &b = targets[j], &live = now.a[j];
         if (j == id || !live.health || live.shield || !b.health || b.deaths != live.deaths)
            continue;
         V delta = b.pos - a.pos;
         float dist = delta.dot(d), side = fabsf(delta.dot(right(d)));
         float y = EYE + tanf(c.pitch) * dist;
         if (dist < 0 || dist >= limit || y < .04f || y > 2.06f || side > (y > 1.63f ? .32f : .48f))
            continue;
         limit = dist;
         victim = j;
         head = y > 1.64f;
      }
      if (victim < 0)
         return;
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
   void step(const Input (&commands)[N])
   {
      fw_game_time_step(&clock, false);
      now.tick = (uint32_t)clock.game_ticks;
      for (int i = 0; i < N; i++)
      {
         auto &a = now.a[i];
         auto &c = commands[i];
         if (a.dead && !--a.dead && c.active)
            spawn(i, false);
         if (!c.active)
         {
            a.active = false;
            a.health = 0;
            continue;
         }
         if (!a.active && !a.dead)
            spawn(i, a.deaths == 0);
         a.active = true;
         if (!a.health)
            continue;
         if (a.shield)
            --a.shield;
         a.yaw = c.yaw;
         a.pitch = c.pitch;
         move(a.pos, c);
      }
      for (int k = 0; k < N; k++)
      {
         int i = (k + now.tick) % N;
         auto &a = now.a[i];
         if (a.health && commands[i].fire && now.tick - a.shot >= (i < 2 ? 9u : 24u))
            shoot(i, commands[i]);
      }
      history[now.tick % HISTORY] = now;
   }
};
} // namespace relay
