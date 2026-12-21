#include "session.h"
#include <cassert>
using namespace relay;

static void packets()
{
   Input c{};
   c.yaw = .3f;
   c.pitch = -.11f;
   c.r = -1;
   c.f = 1;
   c.view = 227;
   c.active = c.fire = true;
   Writer w;
   w.input(c);
   Input decoded{};
   for (int n = 0; n < w.n; n++)
   {
      Reader shortPacket{w.data, n};
      assert(!shortPacket.input(decoded));
   }
   Reader in{w.data, w.n};
   assert(in.input(decoded));
   assert(decoded.yaw == c.yaw && decoded.pitch == c.pitch && decoded.r == -1 && decoded.view == 227 &&
          decoded.active && decoded.fire);
   for (float f : {NAN, INFINITY, -INFINITY, 10.f})
   {
      c.yaw = f;
      Writer bad;
      bad.input(c);
      Reader r{bad.data, bad.n};
      assert(!r.input(decoded));
   }
   Frame s{}, other{};
   s.tick = 123;
   s.a[15].pos = {1.235f, -.25f};
   s.a[15].health = 99;
   Writer wire;
   wire.snapshot(s);
   for (int n = 0; n < wire.n; n++)
   {
      Reader truncated{wire.data, n};
      assert(!truncated.snapshot(other));
   }
   Reader read{wire.data, wire.n};
   assert(read.snapshot(other) && other.a[15].pos.x == 1.235f && other.a[15].health == 99);
   s.a[2].pos.x = NAN;
   Writer bad;
   bad.snapshot(s);
   Reader invalid{bad.data, bad.n};
   assert(!invalid.snapshot(other));
}
static void combat()
{
   World w;
   Input cmd[N]{};
   cmd[0].active = cmd[1].active = true;
   cmd[1].yaw = PI;
   for (int i = 0; i < 100; i++)
      w.step(cmd);
   cmd[0].fire = true;
   for (int i = 0; i < 19; i++)
   {
      cmd[0].seq++;
      w.step(cmd);
   }
   auto &a = w.now.a[0], &b = w.now.a[1];
   assert(a.kills == 1 && b.deaths == 1 && b.dead == 150 && b.health == 0 && b.attacker == 0);
   cmd[0].fire = false;
   for (int i = 0; i < 150; i++)
      w.step(cmd);
   assert(b.health == 100 && b.shield && w.respawns[1] == 1);
   a.pos = {5, 6};
   b.pos = {5, -6};
   b.shield = 0;
   w.shoot(0, cmd[0]);
   assert(b.health == 100);
   a.pos = {0, 6};
   b.pos = {0, -6};
   w.step(cmd);
   cmd[0].view = w.now.tick;
   b.pos = {1, -6};
   w.step(cmd);
   w.shoot(0, cmd[0]);
   assert(b.health == 66);
   for (int i = 0; i < 10; i++)
      w.step(cmd);
   w.shoot(0, cmd[0]);
   assert(b.health == 66);
   cmd[1].active = false;
   w.step(cmd);
   assert(!b.health && !b.active);
   V pos{5, 6};
   Input step;
   step.f = 1;
   for (int i = 0; i < 90; i++)
      move(pos, step);
   assert(pos.z > 3 && pos.z < 3.3f);
}

static void prediction()
{
   // A real Wi-Fi burst: three snapshots came back together, then the ack
   // caught up in two batches. Straight movement must stay at 6.9 m/s.
   LocalMotion motion;
   Input pending[256]{};
   Actor actor;
   actor.health = 100;
   auto advance = [&](unsigned seq)
   {
      Input c{};
      c.seq = seq;
      c.active = true;
      c.f = 1;
      pending[seq % 256] = c;
      motion.advance(c, seq * double(FW_TICK_DT));
   };
   motion.reconcile({}, actor, 561, 561, 592, pending, 0);
   for (unsigned i = 562; i <= 567; ++i)
      advance(i);
   V before = motion.prediction;
   double now = 567.5 * FW_TICK_DT;
   V eye = motion.eye(now);
   assert(fabsf(eye.z - before.z - .5f * 6.9f * FW_TICK_DT) < .00001f);
   for (unsigned tick : {594, 596, 598})
   {
      for (int i = 0; i < 2; i++)
         move(actor.pos, pending[562 % 256]);
      motion.reconcile(actor, actor, 567, tick < 598 ? 562 : 563, tick, pending, now);
      assert((motion.prediction - before).len() < .00001f);
      assert((motion.eye(now) - eye).len() < .00001f);
   }
   advance(568);
   advance(569);
   actor.pos = motion.prediction;
   motion.reconcile(actor, actor, 569, 569, 600, pending, now + .04);
   assert((motion.prediction - actor.pos).len() < .00001f);

   // Keep real unacknowledged moves. Retire old timing anchors and never
   // count an input twice after the circular command array wraps.
   assert(motion.replayCount(571, 570, 600 + holdTicks + 2) == 1);
   assert(motion.replayCount(574, 572, 600 + holdTicks + 4) == 2);
   LocalMotion fresh;
   advance(769);
   advance(770);
   fresh.reconcile({}, actor, 770, 768, 1000, pending, now);
   assert(fabsf(fresh.prediction.z - actor.pos.z + 2 * 6.9f * FW_TICK_DT) < .00001f);

   // A real correction takes effect immediately in prediction, smoothly
   // on screen. Death, respawn and large teleports must clear that offset.
   V old = fresh.eye(now);
   Actor corrected = actor;
   corrected.pos = old + V{.35f, 0};
   fresh.reconcile(actor, corrected, 772, 772, 1002, pending, now);
   assert((fresh.prediction - corrected.pos).len() < .00001f);
   assert((fresh.eye(now) - old).len() < .00001f);
   assert((fresh.eye(now + .1) - corrected.pos).len() < .00001f);
   Actor dead = corrected;
   dead.health = 0;
   dead.deaths++;
   fresh.reconcile(corrected, dead, 774, 774, 1004, pending, now + .01);
   assert((fresh.eye(now + .01) - dead.pos).len() < .00001f);
   actor.deaths = dead.deaths;
   fresh.reconcile(dead, actor, 776, 776, 1006, pending, now + .04);
   assert((fresh.eye(now + .04) - actor.pos).len() < .00001f);
   corrected.pos = {12, 10};
   corrected.deaths = actor.deaths;
   fresh.reconcile(actor, corrected, 778, 778, 1008, pending, now + .08);
   assert((fresh.eye(now + .08) - corrected.pos).len() < .00001f);
}

static void remoteMotion()
{
   RemoteMotion remote;
   Frame frame{};
   Actor &player = frame.a[1];
   player.health = 100;
   double last = 0;
   // Two regular seconds, a 100 ms burst, then packets back to back.
   for (int i = 0; i <= 150; i++)
   {
      frame.tick = 100 + 2 * i;
      player.pos.x = i * .01f;
      player.yaw = i % 2 ? PI - .1f : -PI + .1f;
      double t = (i >= 60 && i < 63 ? 62 : i) * 2. / FW_TICK_RATE;
      remote.push(frame, t);
      double tick = remote.tick(t);
      assert(tick >= last && tick <= frame.tick);
      last = tick;
      Actor shown = player;
      remote.sample(1, tick, shown);
      assert(fabsf(shown.pos.x - float(tick - 100) * .005f) < .0001f);
      assert(fabsf(shown.yaw) > 3);
      if (i == 63)
         assert(remote.delay >= 6);
   }
   Actor respawned = player;
   ++respawned.deaths;
   respawned.pos = {5, 10};
   remote.sample(1, last, respawned);
   assert(respawned.pos.x == 5);
   frame.tick += 60;
   remote.push(frame, 6);
   assert(remote.tick(6) == frame.tick);
}
int main()
{
   packets();
   combat();
   prediction();
   remoteMotion();
   puts("Codec, combat, delayed acknowledgements, camera corrections and remote interpolation passed");
}
