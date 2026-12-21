#include "render.h"
#include <cstdlib>

using namespace relay;

constexpr int width = 1152, height = 648, warmup = 12, frames = 100;

static void measure(Screen &screen, const Config &cfg, int total)
{
   auto world = std::make_unique<World>();
   world->seedProps(total);
   Frame &frame = world->now;
   if (frame.props.count() != total)
      throw std::runtime_error("unexpected seeded prop count");
   for (int i = 0; i < N; ++i)
   {
      world->spawn(i, true);
      frame.a[i].active = true;
      frame.a[i].shield = 0;
   }

   auto view = std::make_unique<View>();
   view->peers = N;
   view->local.prediction = frame.a[cfg.lane].pos;
   Input input;
   input.active = true; // Lane zero looks straight down the center.

   // Repeat one scene at successive ticks to exercise interpolation without
   // advancing physics or letting elapsed wall time change the view.
   constexpr double period = double(snapshotTicks) / FW_TICK_RATE;
   frame.tick = FW_TICK_RATE;
   view->remote.push(frame, 0);
   frame.tick += snapshotTicks;
   view->remote.push(frame, period);

   std::array<double, frames> ms;
   for (int i = -warmup; i < frames; ++i)
   {
      SDL_Event event;
      while (SDL_PollEvent(&event))
         if (closed(event))
            throw std::runtime_error("benchmark interrupted");
      const auto start = Clock::now();
      screen.draw(cfg, *view, input, false, 0, 0, 1.5 * period, frame.tick - snapshotTicks * .5, 120, false, false);
      glFinish();
      if (i >= 0)
         ms[i] = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
      if (i == -warmup)
      {
         // A hidden drawable must still produce the bright center crosshair.
         GLubyte pixel[4]{};
         glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
         if (pixel[0] < 200 || pixel[1] < 200)
            throw std::runtime_error("missing crosshair in hidden framebuffer");
      }
   }
   if (glGetError() != GL_NO_ERROR)
      throw std::runtime_error("OpenGL draw failed");
   std::sort(ms.begin(), ms.end());
   double median = (ms[(frames - 1) / 2] + ms[frames / 2]) / 2;
   printf("%d,%d,%.4f,%.4f\n", total, frames, median, ms[(frames * 95 - 1) / 100]);
   fflush(stdout);
}

int main(int argc, char **argv)
try
{
   std::vector<int> counts;
   for (int i = 1; i < argc; ++i)
   {
      char *end;
      long n = std::strtol(argv[i], &end, 10);
      if (*end || n < INITIAL_PROPS || n > MAX_PROPS)
      {
         fprintf(stderr, "usage: render_stress [prop-count ...] (range %d..%d)\n", INITIAL_PROPS, MAX_PROPS);
         return 2;
      }
      counts.push_back(int(n));
   }
   if (counts.empty())
      counts = {48, 96, 128, 256, 512, 768, 1024, 1536, 2048};

   Config cfg;
   Screen screen;
   screen.init(cfg, true);
#ifdef RELAY_SDL2
   if (SDL_GL_SetSwapInterval(0) != 0 || SDL_GL_GetSwapInterval() != 0)
#else
   int interval = -1;
   if (!SDL_GL_SetSwapInterval(0) || !SDL_GL_GetSwapInterval(&interval) || interval != 0)
#endif
      throw std::runtime_error("could not verify that vsync is off");
   int w = 0, h = 0;
   SDL_GetWindowSizeInPixels(screen.win, &w, &h);
   printf("render pixels=%dx%d players=%d swap_interval=0 present=0 sync=glFinish\n", w, h, N);
   if (w != width || h != height)
      throw std::runtime_error("expected a 1152x648 drawable");
   puts("props,frames,median_ms,p95_ms");
   for (int count : counts)
      measure(screen, cfg, count);
   return 0;
}
catch (const std::exception &e)
{
   fprintf(stderr, "render_stress: %s\n", e.what());
   return 1;
}
