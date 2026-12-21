#include "world.h"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <string_view>
#include <vector>
using namespace relay;

static void benchmark(int count, int steps)
{
   using Clock = std::chrono::steady_clock;
   auto world = std::make_unique<World>();
   world->seedProps(count);
   Brain brains[N]{};
   for (int i = 0; i < N; ++i)
   {
      brains[i].rng = fw_rng_stream(149, i);
      brains[i].turn = angle(V{} - spawnPoints[i]);
   }
   auto rng = fw_rng_stream(149, N);
   std::vector<double> ms(steps);
   uint64_t moving = 0;
   int over = 0;
   for (int step = -FW_TICK_RATE; step < steps; ++step)
   {
      const auto &now = world->now;
      Input commands[N];
      for (int i = 0; i < N; ++i)
         commands[i] = brains[i].think(i, now, now.tick + 1, false);

      world->keepPropsMoving(rng);

      const auto start = Clock::now();
      world->step(commands);
      const auto elapsed = Clock::now() - start;
      if (step < 0)
         continue;
      ms[step] = std::chrono::duration<double, std::milli>(elapsed).count();
      over += ms[step] > 1000. / FW_TICK_RATE;
      const auto &before = world->history[(now.tick - 1) % HISTORY].props;
      for (int i = 0; i < count; ++i)
      {
         Vec3 delta = now.props.poses[i].pos - before.poses[i].pos;
         moving += delta.dot(delta) > 1e-8f; // More than 0.1 mm this tick.
      }
   }
   std::sort(ms.begin(), ms.end());
   double median = (ms[(steps - 1) / 2] + ms[steps / 2]) / 2;
   auto percentile = [&](int p) { return ms[(ms.size() * p - 1) / 100]; };
   printf("%d,%d,%.1f,%.4f,%.4f,%.4f,%d\n", count, steps, double(moving) / steps,
          median, percentile(95), percentile(99), over);
   fflush(stdout);
}

static int number(std::string_view arg)
{
   int value;
   auto result = std::from_chars(arg.data(), arg.data() + arg.size(), value);
   return result.ec == std::errc{} && result.ptr == arg.data() + arg.size() ? value : 0;
}

int main(int argc, char **argv)
{
   int steps = 360;
   std::vector<int> counts;
   for (int i = 1; i < argc; ++i)
   {
      if (std::string_view(argv[i]) == "--steps" && i + 1 < argc)
         steps = number(argv[++i]);
      else
         counts.push_back(number(argv[i]));
      if (steps <= 0 || (!counts.empty() && (counts.back() < INITIAL_PROPS || counts.back() > MAX_PROPS)))
      {
         fprintf(stderr, "usage: stress [--steps N] [props ...] (range %d..%d)\n", INITIAL_PROPS, MAX_PROPS);
         return 2;
      }
   }
   if (counts.empty())
   {
      for (int n : {48, 96, 128, 256, 512, 768, 1024, 1536, 2048, 2560, 3072})
         if (n < MAX_PROPS)
            counts.push_back(n);
      counts.push_back(MAX_PROPS);
   }
   puts("props,steps,mean_moving,median_ms,p95_ms,p99_ms,over_budget");
   for (int n : counts)
      benchmark(n, steps);
}
