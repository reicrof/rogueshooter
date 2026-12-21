#pragma once
#include "bridge.h"
#include "motion.h"
#include <chrono>
#include <cstdio>
#include <utility>

namespace relay
{
// Replay the same decoded publications through both presentation paths.
// The hosting process also holds the matching authoritative history.
struct MotionReport
{
   // Fixed precision and bounded storage even for hour-long stress tests.
   // Use tenths of a millimetre below 100 mm and millimetres up to 65 m.
   struct Distribution
   {
      size_t count = 0;
      std::vector<uint32_t> bins;
      void add(float mm)
      {
         unsigned i = unsigned(std::min(mm < 100 ? mm * 10 : mm + 900, 65900.f) + .5f);
         if (i >= bins.size())
            bins.resize(i + 1);
         ++bins[i];
         ++count;
      }
      float p95() const
      {
         size_t rank = count - count / 20;
         for (unsigned i = 0; i < bins.size(); ++i)
         {
            if (bins[i] >= rank)
               return i < 1000 ? i * .1f : float(i - 900);
            rank -= bins[i];
         }
         return 0;
      }
   };
   struct Errors
   {
      double sum = 0;
      Distribution positions, steps;
      static float mm(Vec3 v)
      {
         float length = 1000 * sqrtf(v.dot(v));
         if (!std::isfinite(length))
            throw std::runtime_error("nonfinite prop motion");
         return length;
      }
      void report(const char *mode, const char *group) const
      {
         printf("motion mode=%s group=%s samples=%zu mean_mm=%.3f p95_mm=%.3f steps=%zu p95_step_error_mm=%.3f\n",
                mode, group, positions.count, positions.count ? sum / positions.count : 0.,
                positions.p95(), steps.count, steps.p95());
      }
   };
   struct Previous
   {
      uint32_t tick = 0, generation = 0;
      Vec3 error[2]{};
   };
   std::vector<Previous> previous;
   Errors errors[2][2];
   double micros[2]{};
   size_t frames = 0;
   uint32_t lastSnapshot = 0;

   void add(const RemoteMotion &remote, fw_net_t *net, const World &world, int player)
   {
      const Frame &to = remote.latest();
      uint32_t prior = std::exchange(lastSnapshot, to.tick);
      if (!prior || to.tick - prior != snapshotTicks || remote.count < 2)
         return;
      const auto n = std::size(remote.frames);
      const Frame &from = remote.frames[(remote.head + n - 1) % n];
      if (from.tick != prior)
         return;

      // One score per simulation tick, including the midpoint between packets.
      for (uint32_t tick = prior; tick < to.tick; ++tick)
      {
         const Frame &truth = world.history[tick % HISTORY];
         if (truth.tick != tick)
            continue;
         auto sample = [&](bool predict) {
            using Clock = std::chrono::steady_clock;
            auto start = Clock::now();
            Props result = predict ? remote.sampleProps(tick, net) : remote.sampleProps(tick);
            micros[predict] += std::chrono::duration<double, std::micro>(Clock::now() - start).count();
            return result;
         };
         // Alternate which sampler gets first access to the snapshot data.
         bool reverse = (frames / snapshotTicks) % 2;
         const Props pair[] = {sample(reverse), sample(!reverse)};
         ++frames;
         previous.resize(truth.props.count());
         V focus = truth.a[player].pos;
         for (int i = 0; i < truth.props.count(); ++i)
         {
            uint32_t generation = truth.props.generation(i);
            auto matches = [&](const Props &p) {
               return i < p.count() && p.present(i) && p.generation(i) == generation;
            };
            if (!matches(from.props) || !matches(to.props) || !matches(pair[0]) || !matches(pair[1]))
               continue;
            Vec3 pos = truth.props.poses[i].pos;
            Vec3 d = pos - Vec3{focus.x, 0, focus.z};
            bool near = d.dot(d) <= NEARBY_RADIUS * NEARBY_RADIUS;
            auto &last = previous[i];
            for (int mode = 0; mode < 2; ++mode)
            {
               Vec3 error = pair[mode ^ reverse].poses[i].pos - pos;
               auto &group = errors[mode][near];
               float distance = Errors::mm(error);
               group.positions.add(distance);
               group.sum += distance;
               // Subtract the actual motion, including when a new packet arrives.
               if (last.tick + 1 == tick && last.generation == generation)
                  group.steps.add(Errors::mm(error - last.error[mode]));
               last.error[mode] = error;
            }
            last.tick = tick;
            last.generation = generation;
         }
      }
   }
   void report()
   {
      for (int i = 0; i < 2; ++i)
      {
         const char *mode = i ? "predicted" : "linear";
         errors[i][1].report(mode, "near");
         errors[i][0].report(mode, "far");
      }
      printf("motion_cost frames=%zu linear_us=%.3f predicted_us=%.3f\n", frames,
             frames ? micros[0] / frames : 0., frames ? micros[1] / frames : 0.);
   }
};
} // namespace relay
