#include "render.h"
#include <cstdlib>
using namespace relay;
static void display(const Config &cfg, Shared &shared, Screen &screen)
{
   Input input;
   input.yaw = cfg.lane ? PI : 0;
   Actor previous{};
   int frames = 0, fps = 0;
   double start = seconds(), count = start, lastShot = 0;
   double nextFrame = start;
   bool captured = false, held = false, click = false;
   auto capture = [&](bool active)
   {
      input.active = active;
      held = click = false;
      captureMouse(screen.win, active);
   };
   while (shared.running)
   {
      SDL_Event e;
      while (SDL_PollEvent(&e))
      {
         if (closed(e))
            shared.running = false;
         if (unfocused(e) && input.active)
            capture(false);
         if (key(e))
         {
            if (key(e) == SDLK_ESCAPE)
               capture(false);
            if (key(e) == quitKey && !input.active)
               shared.running = false;
            if (key(e) == muteKey)
               screen.muted = !screen.muted;
         }
         if (e.type == mouseDown && e.button.button == SDL_BUTTON_LEFT)
         {
            if (input.active)
               held = click = true;
            else
               capture(true);
         }
         if (e.type == mouseUp && e.button.button == SDL_BUTTON_LEFT)
            held = false;
         if (e.type == mouseMotion && input.active)
         {
            input.yaw = remainderf(input.yaw + e.motion.xrel * .00225f, 2 * PI);
            input.pitch = clamp(input.pitch - e.motion.yrel * .00225f, -1.15f, 1.15f);
         }
      }
      auto keys = SDL_GetKeyboardState(nullptr);
      input.f = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
      input.r = keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
      input.fire = input.active && (click || held);
      View v;
      {
         std::lock_guard<std::mutex> lock(shared.mutex);
         v = shared.view;
         bool queued = shared.controls.fire && input.active;
         shared.controls = input;
         shared.controls.fire |= queued;
         shared.held = held;
      }
      double now = seconds();
      auto &me = v.remote.latest().a[cfg.lane];
      if (cfg.autoPlay)
      {
         input.active = true;
         input.yaw = me.yaw;
         input.pitch = me.pitch;
      }
      if (me.health && ((cfg.autoPlay && me.shot != previous.shot) ||
                        (!cfg.autoPlay && input.fire && now - lastShot >= .15)))
      {
         lastShot = now;
         screen.play(0);
      }
      if (me.kills != previous.kills)
         screen.play(3);
      else if (me.hit != previous.hit)
         screen.play(1);
      if (me.hurt != previous.hurt)
         screen.play(2);
      previous = me;
      click = false;
      float kick = std::max(0.f, 1.f - float(now - lastShot) * 9);
      float bob = (input.f || input.r) ? .013f * std::sin((now - start) * 12) : .003f * std::sin((now - start) * 3);
      ++frames;
      if (now - count >= 1)
      {
         fps = int(frames / (now - count) + .5);
         if (count == start) {
            printf("Window rendering at %d FPS\n", fps);
            fflush(stdout);
         }
         count = now;
         frames = 0;
      }
      bool snap = !captured && !cfg.capture.empty() && now - start >= 1.2 && me.health && v.peers == N;
      screen.draw(cfg, v, input, keys[SDL_SCANCODE_TAB], kick, bob, now, fps, snap);
      // The next input was aimed at the remote poses on this frame.
      input.view = uint32_t(std::llround(v.remote.tick(now)));
      captured |= snap;
      nextFrame += 1. / (input.active ? 120 : 30);
      double delay = nextFrame - seconds();
      if (delay > 0)
         std::this_thread::sleep_for(std::chrono::duration<double>(delay));
      else
         nextFrame = seconds();
   }
}
int main(int argc, char **argv)
try
{
   if (argc < 7)
   {
      fprintf(stderr, "usage: relay host|join 0|1 local-ip other-ip port session-hex [--auto] [--headless] "
                      "[--seconds N] [--capture file.ppm]\n");
      return 2;
   }
   Config c;
   c.host = std::string(argv[1]) == "host";
   c.lane = atoi(argv[2]);
   int port = atoi(argv[5]);
   c.local = address(argv[3], port);
   c.other = address(argv[4], port);
   c.key = strtoull(argv[6], nullptr, 16);
   if (c.lane < 0 || c.lane > 1 || !c.key || port <= 0 || port > 65535)
      throw std::runtime_error("bad session arguments");
   for (int i = 7; i < argc; i++)
   {
      std::string opt = argv[i];
      if (opt == "--headless")
         c.headless = true;
      else if (opt == "--watch-stdin")
         c.watch = true;
      else if (opt == "--auto")
         c.autoPlay = true;
      else if (opt == "--seconds" && i + 1 < argc)
         c.duration = atoi(argv[++i]);
      else if (opt == "--capture" && i + 1 < argc)
         c.capture = argv[++i];
      else
         throw std::runtime_error("bad option");
   }
   Shared shared;
   Session session(c, shared);
   if (c.headless)
      return session.run() ? 0 : 1;
   Screen screen;
   screen.init(c);
   bool ok = false;
   std::thread network(
       [&]
       {
          try
          {
             ok = session.run();
          }
          catch (std::exception &e)
          {
             fprintf(stderr, "network error: %s\n", e.what());
             shared.running = false;
          }
       });
   display(c, shared, screen);
   shared.running = false;
   network.join();
   return ok ? 0 : 1;
}
catch (std::exception &e)
{
   fprintf(stderr, "Relay 149: %s\n", e.what());
   return 2;
}
