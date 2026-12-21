#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace relay
{
struct Vec3
{
   float x = 0, y = 0, z = 0;
   Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
   Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
   Vec3 operator*(float f) const { return {x * f, y * f, z * f}; }
   float dot(Vec3 b) const { return x * b.x + y * b.y + z * b.z; }
   Vec3 cross(Vec3 b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
};
struct Quat
{
   float x = 0, y = 0, z = 0, w = 1;
   Quat inverse() const { return {-x, -y, -z, w}; }
   float dot(Quat b) const { return x * b.x + y * b.y + z * b.z + w * b.w; }
   Quat normalized() const
   {
      float scale = 1 / sqrtf(dot(*this));
      return {x * scale, y * scale, z * scale, w * scale};
   }
};
inline Vec3 rotate(Quat q, Vec3 v)
{
   Vec3 axis{q.x, q.y, q.z};
   Vec3 t = axis.cross(v) * 2;
   return v + t * q.w + axis.cross(t);
}
struct Pose
{
   Vec3 pos;
   Quat rot;
};

constexpr Vec3 DROP_CENTER{0, 7, 0};
constexpr float DROP_HALF = 1.4f;
constexpr int CRATES = 12, INITIAL_PROPS = 24, DEFAULT_PROPS = 256, MAX_PROPS = 4096;
inline float propExtent(int i)
{
   if (i < CRATES)
      return i % 2 ? .54f : .63f;
   return i >= INITIAL_PROPS ? .50f : .42f + (i % 3) * .07f;
}
struct Props
{
   std::vector<Pose> poses = std::vector<Pose>(INITIAL_PROPS);
   // Local poses are dense. Remote slots can arrive out of order and lag
   // behind the match-wide drop serial. Generation zero is a valid occupant.
   static constexpr uint32_t missing = UINT32_MAX;
   std::vector<uint32_t> received;
   int limit = DEFAULT_PROPS;
   uint32_t spawns = 0, lastDrop = 0;
   int count() const { return int(poses.size()); }
   int slots() const { return limit - INITIAL_PROPS; }
   bool present(int i) const { return received.empty() || received[i] != missing; }

   // A drop replaces the oldest ball when full. The spawn serial also
   // identifies the occupant of every slot, even after missed snapshots.
   uint32_t generation(int i) const
   {
      if (i < int(received.size()))
         return received[i];
      if (i < INITIAL_PROPS)
         return 0;
      uint32_t first = i - INITIAL_PROPS + 1;
      return spawns < first ? 0 : 1 + (spawns - first) / slots();
   }
};

// Ray parameters are horizontal metres, matching the player hit test.
// Using a local ray also works on a tumbling crate in an older snapshot.
struct Ray
{
   Vec3 origin, dir;
   float box(Vec3 center, Vec3 half, float limit) const
   {
      Vec3 p = origin - center;
      float lo = 0, hi = limit;
      auto slab = [&](float pos, float d, float size)
      {
         if (fabsf(d) < 1e-6f)
            return fabsf(pos) <= size;
         float a = (-size - pos) / d, b = (size - pos) / d;
         lo = std::max(lo, std::min(a, b));
         hi = std::min(hi, std::max(a, b));
         return lo <= hi;
      };
      return slab(p.x, dir.x, half.x) && slab(p.z, dir.z, half.z) && slab(p.y, dir.y, half.y)
                 ? lo : limit;
   }
   float prop(int i, const Pose &pose, float limit) const
   {
      Vec3 p = origin - pose.pos;
      float r = propExtent(i);
      if (i < CRATES)
      {
         Quat q = pose.rot.inverse();
         return Ray{rotate(q, p), rotate(q, dir)}.box({}, {r, r, r}, limit);
      }
      float a = dir.dot(dir), b = p.dot(dir), c = p.dot(p) - r * r;
      if (c <= 0)
         return 0;
      float det = b * b - a * c;
      return b >= 0 || det < 0 ? limit : std::min(limit, (-b - sqrtf(det)) / a);
   }
};
} // namespace relay
