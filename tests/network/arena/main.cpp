#include "render.h"
#include <cstdlib>
using namespace relay;
static void display(const Config &cfg, Session &session, Screen &screen)
{
   Input input;
   const View &v = session.view;
   Samples frameTimes;
   int slowFrames = 0;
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
   session.begin();
   while (session.running)
   {
      double begin = cfg.offscreen ? seconds() : 0;
      SDL_Event e;
      while (SDL_PollEvent(&e))
      {
         if (closed(e))
            session.running = false;
         if (unfocused(e) && input.active)
            capture(false);
         if (key(e))
         {
            if (key(e) == SDLK_ESCAPE)
               capture(false);
            if (key(e) == quitKey && !input.active)
               session.running = false;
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
            input.pitch = clamp(input.pitch - e.motion.yrel * .00225f, -MAX_PITCH, MAX_PITCH);
         }
      }
      auto keys = SDL_GetKeyboardState(nullptr);
      input.f = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
      input.r = keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
      input.fire = input.active && (click || held);
      session.control(input, click, held);
      session.pump();
      double now = seconds();
      auto &me = v.remote.latest().a[cfg.lane];
      if (cfg.autoPlay)
      {
         input.active = true;
         input.yaw = me.yaw;
         input.pitch = me.pitch;
      }
      if (session.clients[0].ready && me.health && ((cfg.autoPlay && me.shot != previous.shot) ||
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
      double remoteTick = v.displayTick();
      screen.draw(cfg, v, input, keys[SDL_SCANCODE_TAB], kick, bob, now, remoteTick, fps, snap, !cfg.offscreen);
      if (cfg.offscreen)
      {
         glFinish();
         if (begin - start >= 1 && v.peers == N)
         {
            double elapsed = seconds() - begin;
            frameTimes.add(elapsed);
            slowFrames += elapsed > 1. / 60;
         }
      }
      // The next input was aimed at the remote poses on this frame.
      session.presented(input, remoteTick);
      captured |= snap;
      nextFrame += 1. / (input.active ? 120 : 30);
      double delay = nextFrame - seconds();
      if (delay > 0)
         session.waitUntil(nextFrame);
      else
         nextFrame = seconds();
   }
   if (cfg.offscreen)
      printf("frame_ms count=%zu p50=%.3f p95=%.3f p99=%.3f over=%d\n", frameTimes.count,
             frameTimes.p(.5), frameTimes.p(.95), frameTimes.p(.99), slowFrames);
}
int main(int argc, char **argv)
try
{
   if (argc < 7)
   {
      fprintf(stderr, "usage: relay host|join 0|1 local-ip other-ip port session-hex --cert file [--key file] [--auto] [--headless] "
                      "[--seconds N] [--capture file.ppm] [--props COUNT] [--offscreen] [--raw-poses] [--lz4-report] "
                      "[--round-robin|--fixed-radius] [--no-join-boost] [--no-distant] [--no-prediction] [--motion-report]\n");
      return 2;
   }
   Config c;
   c.host = std::string(argv[1]) == "host";
   c.lane = atoi(argv[2]);
   int port = atoi(argv[5]);
   c.local = argv[3];
   c.other = argv[4];
   c.port = uint16_t(port);
   c.key = strtoull(argv[6], nullptr, 16);
   if ((!c.host && std::string(argv[1]) != "join") || c.lane < 0 || c.lane > 1 ||
       !c.key || port <= 0 || port > 65535)
      throw std::runtime_error("bad session arguments");
   for (int i = 7; i < argc; i++)
   {
      std::string opt = argv[i];
      if (opt == "--cert" && i + 1 < argc)
         c.cert = argv[++i];
      else if (opt == "--key" && i + 1 < argc)
         c.privateKey = argv[++i];
      else if (opt == "--raw-poses")
         c.raw = true;
      else if (opt == "--round-robin")
         c.priority = Priority::RoundRobin;
      else if (opt == "--fixed-radius")
         c.priority = Priority::Nearby;
      else if (opt == "--no-join-boost")
         c.joinBoost = false;
      else if (opt == "--no-distant")
         c.distant = false;
      else if (opt == "--no-prediction")
         c.predict = false;
      else if (opt == "--motion-report")
         c.motionReport = true;
      else if (opt == "--lz4-report")
         c.lz4 = true;
      else if (opt == "--headless")
         c.headless = true;
      else if (opt == "--offscreen")
         c.offscreen = true;
      else if (opt == "--watch-stdin")
         c.watch = true;
      else if (opt == "--auto")
         c.autoPlay = true;
      else if (opt == "--props" && i + 1 < argc)
         c.initialProps = std::stoi(argv[++i]);
      else if (opt == "--seconds" && i + 1 < argc)
         c.duration = atoi(argv[++i]);
      else if (opt == "--capture" && i + 1 < argc)
         c.capture = argv[++i];
      else
         throw std::runtime_error("bad option");
   }
   if (c.cert.empty() || (c.host && c.privateKey.empty()) ||
       c.initialProps < INITIAL_PROPS || c.initialProps > MAX_PROPS)
      throw std::runtime_error("invalid prop count or missing session certificate/key");
   Session session(c);
   if (c.headless)
   {
      session.begin();
      session.waitUntil(std::numeric_limits<double>::infinity());
   }
   else
   {
      Screen screen;
      screen.init(c, c.offscreen);
      display(c, session, screen);
   }
   return session.report() ? 0 : 1;
}
catch (std::exception &e)
{
   fprintf(stderr, "Relay 149: %s\n", e.what());
   return 2;
}
