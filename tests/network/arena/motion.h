#pragma once
#include "bridge.h"
#include "world.h"
#include <iterator>

namespace relay
{
constexpr float NEARBY_RADIUS = 6.f;
constexpr unsigned snapshotTicks = 2, holdTicks = FW_TICKS_MS(200);

struct LocalMotion
{
   struct Stamp
   {
      uint32_t tick, ack;
   };
   Stamp recent[holdTicks / snapshotTicks + 1]{};
   unsigned head = 0;
   V prediction{}, step{}, error{};
   double stepped = 0, corrected = 0;

   // Both peers advance one movement step per tick. During jitter the host
   // repeats an input, then receives several at once. Its packet ack can
   // stall or catch up in pieces while the simulated body keeps moving.
   // Use the best recent tick/sequence alignment for movement only. Age
   // anchors out at the host's hold limit so clock drift cannot accumulate.
   unsigned replayCount(uint32_t seq, uint32_t ack, uint32_t tick)
   {
      unsigned outstanding = seq - ack, repeated = 0;
      for (auto stamp : recent)
      {
         unsigned steps = tick - stamp.tick, packets = ack - stamp.ack;
         if (stamp.tick && steps <= holdTicks && steps > packets)
            repeated = std::max(repeated, steps - packets);
      }
      recent[head] = {tick, ack};
      head = (head + 1) % std::size(recent);
      return outstanding - std::min(outstanding, repeated);
   }
   void advance(const Input &c, double due)
   {
      V before = prediction;
      move(prediction, c);
      step = prediction - before;
      stepped = due;
   }
   V remaining(double now) const
   {
      // Limit the visible catch-up speed even after a late reversal.
      double duration = std::max(.075, error.len() / 6.);
      return error * float(clamp(1 - (now - corrected) / duration, 0., 1.));
   }
   V eye(double now) const
   {
      float fraction = float(clamp((now - stepped) * FW_TICK_RATE, 0., 1.));
      V base = prediction - step * (1 - fraction);
      V p = base + remaining(now);
      if (blocked(p) || fabsf(p.x) > WALL - .4f || fabsf(p.z) > WALL - .4f)
         return blocked(base) ? prediction : base;
      return p;
   }
   void reconcile(const Actor &old, const Actor &actor, uint32_t seq, uint32_t ack, uint32_t tick,
                  const Input (&pending)[256], double now)
   {
      V next = actor.pos;
      bool reset = !old.health || !actor.health || old.life != actor.life || old.deaths != actor.deaths ||
                   seq - ack >= 128;
      if (reset)
         *this = {};
      if (actor.health && seq - ack < 128)
         for (unsigned i = replayCount(seq, ack, tick); i; --i)
            move(next, pending[(seq + 1 - i) % 256]);

      V correction = prediction - next;
      if (correction.len() > 1.25f)
      {
         step = error = {};
      }
      else if (!reset && correction.dot(correction) > 1e-10f)
      {
         error = remaining(now) + correction;
         corrected = now;
      }
      // Simulation always takes the correction immediately. Only the camera
      // consumes the residual, and mouse look is never delayed.
      prediction = next;
   }
};

// Sample a continuous server clock instead of restarting interpolation on
// each packet. Keep one snapshot of headroom on a clean LAN. Following a
// stall, build a bounded cushion gradually and shed it as the link recovers.
struct RemoteMotion
{
   static constexpr double minDelay = snapshotTicks + .25, maxDelay = 7.5;
   Frame frames[6]{};
   unsigned head = 0, count = 0;
   double received = 0, cursor = 0, rate = 1, delay = minDelay;

   const Frame &latest() const { return frames[head]; }
   double tick(double now) const
   {
      return std::min(double(latest().tick), cursor + std::max(0., now - received) * FW_TICK_RATE * rate);
   }
   void push(const Frame &s, double now)
   {
      if (!count || s.tick - latest().tick > FW_TICKS_MS(150))
      {
         count = 0;
         cursor = s.tick;
         rate = 1;
         delay = minDelay;
      }
      else
      {
         double gap = (now - received) * FW_TICK_RATE;
         cursor = tick(now);
         // Keep the target within the host's 150 ms shot history. Release
         // one millisecond per 100 ms and limit changes in playback speed.
         delay = clamp(std::max(gap + .25, delay - gap * .01), minDelay, maxDelay);
         rate = 1 + clamp((s.tick - delay - cursor) * .16, -.12, .12);
      }
      received = now;
      head = (head + 1) % std::size(frames);
      frames[head] = s;
      if (count < std::size(frames))
         ++count;
   }
   float sample(int id, double at, Actor &actor) const
   {
      unsigned i = head;
      for (unsigned n = 1; n < count; ++n)
      {
         const Frame &to = frames[i];
         i = (i + std::size(frames) - 1) % std::size(frames);
         const Frame &from = frames[i];
         const Actor &a = from.a[id], &b = to.a[id];
         V d = b.pos - a.pos;
         // Do not reach through a respawn or teleport to an earlier pose.
         if (!b.health || b.life != actor.life || b.deaths != actor.deaths)
            return 0;
         if (!a.health || a.life != actor.life || a.deaths != actor.deaths || d.len() >= 1)
         {
            actor.pos = b.pos;
            actor.yaw = b.yaw;
            actor.pitch = b.pitch;
            return 0;
         }
         if (at < from.tick && n + 1 < count)
            continue;
         float u = float(clamp((at - from.tick) / (to.tick - from.tick), 0., 1.));
         actor.pos = a.pos + d * u;
         actor.yaw = a.yaw + remainderf(b.yaw - a.yaw, 2 * PI) * u;
         actor.pitch = a.pitch + (b.pitch - a.pitch) * u;
         return clamp(d.len() * 12 / (to.tick - from.tick), 0.f, 1.f);
      }
      return 0;
   }
   Props sampleProps(double at, const fw_net_t *net = nullptr) const
   {
      unsigned i = head;
      for (unsigned n = 1; n < count; ++n)
      {
         const Frame &to = frames[i];
         i = (i + std::size(frames) - 1) % std::size(frames);
         const Frame &from = frames[i];
         if (at < from.tick && n + 1 < count)
            continue;
         float u = float(clamp((at - from.tick) / (to.tick - from.tick), 0., 1.));
         // Change occupants at the drop, never sweep a recycled ball across the room.
         Props result = at >= to.props.lastDrop ? to.props : from.props;
         if (net)
         {
            for (int j = 0; j < result.count(); ++j)
            {
               RelayProp p;
               // A recycled slot may already have a newer occupant in the
               // client mirror. Keep the old one until the displayed drop.
               if (!result.present(j) || !relay_sample_prop(net, j, at, &p) || p.generation != result.generation(j))
                  continue;
               const float *v = p.position, *q = p.rotation;
               result.poses[j] = {{v[0], v[1], v[2]}, {q[0], q[1], q[2], q[3]}};
            }
            return result;
         }
         int common = std::min(from.props.count(), to.props.count());
         for (int j = 0; j < common; ++j)
         {
            if (!from.props.present(j) || !to.props.present(j) || from.props.generation(j) != to.props.generation(j))
               continue;
            const Pose &a = from.props.poses[j], &b = to.props.poses[j];
            Pose &p = result.poses[j];
            p.pos = a.pos + (b.pos - a.pos) * u;
            float v = a.rot.dot(b.rot) < 0 ? -u : u;
            p.rot = Quat{a.rot.x * (1 - u) + b.rot.x * v, a.rot.y * (1 - u) + b.rot.y * v,
                         a.rot.z * (1 - u) + b.rot.z * v, a.rot.w * (1 - u) + b.rot.w * v}.normalized();
         }
         return result;
      }
      return latest().props;
   }
};
} // namespace relay
