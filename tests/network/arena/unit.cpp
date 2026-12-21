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
   fw_net_message_t m{};
   m.tick = 123;
   uint8_t data[FW_NET_INPUT_BYTES];
   size_t n = writeInput(data, 3, c);
   memcpy(m.data, data, n);
   Input decoded{};
   int id;
   for (m.size = 0; m.size < n; ++m.size)
      assert(!readInput(m, id, decoded));
   assert(readInput(m, id, decoded) && id == 3 && decoded.seq == 123);
   assert(decoded.yaw == c.yaw && decoded.pitch == c.pitch && decoded.r == -1 && decoded.view == 227 &&
          decoded.active && decoded.fire);
   m.data[0] = N;
   assert(!readInput(m, id, decoded));
   m.data[0] = 3;
   m.data[n - 1] = 4;
   assert(!readInput(m, id, decoded)); // A sync cannot carry movement.
   m.data[n - 1] = 8;
   assert(!readInput(m, id, decoded));
   for (float f : {NAN, INFINITY, -INFINITY, 10.f})
   {
      c.yaw = f;
      writeInput(data, 3, c);
      memcpy(m.data, data, n);
      assert(!readInput(m, id, decoded));
   }
}
static void compression()
{
   Lz4Report report{};
   uint8_t payload[FW_NET_PAYLOAD]{};
   lz4_record(&report, payload, 1);
   assert(report.packed == 2 && !report.compressed);
   lz4_record(&report, payload, sizeof(payload));
   assert(report.packets == 2 && report.compressed == 1);
   assert(report.raw == 1 + sizeof(payload) && report.packed < report.raw);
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

static void growProps()
{
   World w;
   Input cmd[N]{};
   w.step(cmd);
   for (int i = 0; i <= DEFAULT_PROPS - INITIAL_PROPS; ++i)
   {
      w.drop();
      w.step(cmd);
   }
   assert(w.now.props.count() == DEFAULT_PROPS);
   assert(w.now.props.generation(INITIAL_PROPS) == 2);
   assert(w.now.props.generation(INITIAL_PROPS + 1) == 1);
   // Match metadata can arrive ahead of a slot's replacement.
   Props lagged = w.now.props;
   lagged.received.resize(lagged.count(), 1);
   assert(lagged.generation(INITIAL_PROPS) == 1);
}

static void propCombat()
{
   World w;
   w.now.props.limit = 48;
   Input cmds[N]{};
   for (int i : {0, 1})
   {
      cmds[i].active = cmds[i].fire = true;
      cmds[i].yaw = i ? PI : 0;
      cmds[i].pitch = atan2f(DROP_CENTER.y - EYE, 17);
   }
   for (int tick = 0; tick < 9; ++tick)
      w.step(cmds);
   auto &p = w.now.props;
   assert(p.spawns == 2 && p.lastDrop == 9 && p.count() == INITIAL_PROPS + 2);
   float height = p.poses[INITIAL_PROPS].pos.y;
   assert(height > 4 && height < DROP_CENTER.y - DROP_HALF);
   for (int tick = 0; tick < 8; ++tick)
      w.step(cmds);
   assert(p.spawns == 2 && p.poses[INITIAL_PROPS].pos.y < height);
   assert(traceShot({}, forward(0), MAX_PITCH, p).dispenser);
   // From outside the east block the close shooter is blocked, the distant one sees over it.
   assert(!traceShot({8, 0}, {-1, 0}, atan2f(DROP_CENTER.y - EYE, 8), p).dispenser);
   assert(traceShot({16, 0}, {-1, 0}, atan2f(DROP_CENTER.y - EYE, 16), p).dispenser);
   for (int tick = 0; tick < 250; ++tick)
      w.step(cmds);
   assert(p.count() == p.limit && int(p.spawns) > p.slots());
   for (const auto &pose : p.poses)
      assert(pose.pos.y >= 0 && fabsf(pose.pos.x) <= WALL && fabsf(pose.pos.z) <= WALL);

   for (int i : {0, CRATES, INITIAL_PROPS})
   {
      World arena;
      int id = i == CRATES ? 1 : 0;
      float side = id ? -1 : 1;
      Input inputs[N]{};
      auto &c = inputs[id];
      c.active = true;
      c.yaw = id ? PI : 0;
      auto &props = arena.now.props;
      if (i == INITIAL_PROPS)
         arena.drop();
      auto &pose = props.poses[i];
      pose.pos = {0, propExtent(i), side * 14};
      arena.physics.reset(i, pose, {});
      for (int tick = 0; tick < 20; ++tick)
         arena.step(inputs);
      c.f = 1;
      for (int tick = 0; tick < 25; ++tick)
         arena.step(inputs);
      assert(side * pose.pos.z < 13.6f); // kinematic player contact
      c.f = 0;
      pose = {{.18f, propExtent(i), side * 10}, {}};
      arena.physics.reset(i, pose, {});
      c.pitch = atan2f(pose.pos.y - EYE, fabsf(pose.pos.z - arena.now.a[id].pos.z));
      c.fire = true;
      arena.step(inputs);
      assert(side * pose.pos.z < 9.92f && pose.pos.y > propExtent(i));
      assert(fabsf(pose.rot.w) < .999999f);
   }
}

static void propHistory()
{
   World w;
   Input inputs[N]{};
   inputs[0].active = true;
   for (int tick = 0; tick < 10; ++tick)
      w.step(inputs);
   auto &p = w.now.props;
   p.limit = 48;
   const uint32_t drops = p.slots();
   for (uint32_t i = 0; i < drops; ++i)
   {
      w.drop();
      for (int n = 0; n < 9; ++n)
         w.step(inputs);
   }
   uint32_t tick = w.now.tick;
   Frame &past = w.history[tick % HISTORY];
   past.props.poses[INITIAL_PROPS].pos = {0, EYE, 14};
   w.step(inputs);
   w.drop();
   auto &ball = p.poses[INITIAL_PROPS];
   ball.pos = {5, .5f, 15};
   w.physics.reset(INITIAL_PROPS, ball, {});
   inputs[0].view = tick;
   inputs[0].fire = true;
   w.step(inputs);
   assert(fabsf(ball.pos.z - 15) < .001f); // delayed shot saw the previous occupant

   RemoteMotion remote;
   past.props.poses[0].rot = {0, 0, 0, -1};
   remote.push(past, 0);
   remote.push(w.now, .04);
   Props before = remote.sampleProps(tick + .5), after = remote.sampleProps(tick + 1);
   assert(before.poses[INITIAL_PROPS].pos.z == 14 && before.spawns == drops);
   assert(after.poses[INITIAL_PROPS].pos.z == ball.pos.z && after.spawns == drops + 1);
   assert(fabsf(after.poses[0].rot.w) > .99f);

   // The new drop count may arrive one publication before the new pose.
   // Never interpolate between two different occupants of that slot.
   Frame lagged = past;
   lagged.tick = tick + 2;
   lagged.props.lastDrop = tick + 1;
   lagged.props.spawns = drops + 1;
   lagged.props.received.resize(lagged.props.count(), 1);
   Frame caughtUp = w.now;
   caughtUp.tick = tick + 4;
   RemoteMotion sparse;
   sparse.push(lagged, .1);
   sparse.push(caughtUp, .13);
   auto middle = sparse.sampleProps(tick + 3).poses[INITIAL_PROPS];
   assert(middle.pos.x == ball.pos.x && middle.pos.z == ball.pos.z);
}

static void propFreshness()
{
   MotionReport::Distribution samples;
   assert(samples.p95() == 0);
   for (int i = 0; i < 19; ++i)
      samples.add(10.07f);
   samples.add(42123);
   assert(fabsf(samples.p95() - 10.1f) < .001f);
   samples.add(42123);
   assert(samples.p95() == 42123);

   Freshness stats;
   // A stale pose contributes age at each observation, and one gap when
   // its replacement arrives. Elapsed server time includes lost packets.
   stats.add(2, 12, 10, 10);
   stats.add(4, 16, 10, 10);
   stats.add(2, 18, 10, 18);
   assert(stats.ticks == 8 && stats.updates == 1 && stats.samples == 3);
   assert(stats.ages[0] == 1 && stats.ages[2] == 1 && stats.ages[6] == 1 && stats.gaps[8] == 1);
   assert(Freshness::p95(stats.ages, 3) == 6000. / FW_TICK_RATE);
   assert(Freshness::p95(stats.gaps, 1) == 8000. / FW_TICK_RATE);
}

static void sparseProps()
{
   Frame frame;
   auto &p = frame.props;
   assert(p.present(0));
   p.received.assign(p.count(), Props::missing);
   // A higher slot arrives first. An absent foreground slot with old pose
   // data cannot be rendered as an obstacle or intercept the ray.
   p.poses[0].pos = {0, EYE, 8};
   p.poses[CRATES].pos = {0, EYE, 6};
   assert(traceShot({0, 10}, forward(0), 0, p).prop == -1);
   p.received[CRATES] = 0;
   assert(traceShot({0, 10}, forward(0), 0, p).prop == CRATES);

   RemoteMotion remote;
   frame.tick = 10;
   remote.push(frame, 0);
   assert(!remote.sampleProps(10).present(0));
   frame.tick = 12;
   p.received[0] = 0;
   p.poses[0].pos.z = 4;
   p.poses[CRATES].pos.z = 8;
   remote.push(frame, .033);
   auto middle = remote.sampleProps(11);
   assert(middle.present(0) && middle.poses[0].pos.z == 4);  // First pose snaps into place.
   assert(middle.poses[CRATES].pos.z == 7);                  // Existing pose interpolates.
   assert(!middle.present(1));
}

static void propBlocking()
{
   World w;
   Input cmd[N]{};
   cmd[0].active = cmd[1].active = true;
   for (int t = 0; t < 100; ++t)
      w.step(cmd);
   // The ball has moved sideways since the client aimed. Its recorded pose
   // still shields the opponent, and the impulse goes to the live ball.
   auto &ball = w.now.props.poses[CRATES];
   ball.pos = {2, EYE, 9};
   w.physics.reset(CRATES, ball, {});
   w.history[100 % HISTORY].props.poses[CRATES].pos = {0, EYE, 9};
   cmd[0].view = 100;
   cmd[0].fire = true;
   w.step(cmd);
   assert(w.now.a[1].health == 100 && ball.pos.z < 8.9f);
   // A closer player wins the same ray. The box beyond doesn't trigger.
   w.now.a[1].pos = {0, 15.8f};
   cmd[0].view = 0;
   cmd[0].pitch = atan2f(DROP_CENTER.y - EYE, 17);
   w.shoot(0, cmd[0]);
   assert(w.now.a[1].health < 100 && !w.now.props.spawns);

   // A rotated corner sticks out past the unrotated half extent.
   Pose crate{{.75f, EYE, 5}, {0, sinf(PI / 8), 0, cosf(PI / 8)}};
   Ray ray{{0, EYE, 10}, {0, 0, -1}};
   assert(ray.prop(0, crate, 10) < 5);
   crate.rot = {};
   assert(ray.prop(0, crate, 10) == 10);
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
   // The engine owns the clock. Actor samples use its fractional tick.
   for (int i = 0; i <= 150; i++)
   {
      frame.tick = 100 + 2 * i;
      player.pos.x = i * .01f;
      player.yaw = i % 2 ? PI - .1f : -PI + .1f;
      double t = i * 2. / FW_TICK_RATE;
      remote.push(frame, t);
      double tick = std::max(100., frame.tick - 2.25);
      assert(tick >= last && tick <= frame.tick);
      last = tick;
      Actor shown = player;
      remote.sample(1, tick, shown);
      assert(fabsf(shown.pos.x - float(tick - 100) * .005f) < .0001f);
      assert(fabsf(shown.yaw) > 3);
   }
   Actor respawned = player;
   ++respawned.deaths;
   respawned.pos = {5, 10};
   remote.sample(1, last, respawned);
   assert(respawned.pos.x == 5);
   frame.tick += 60;
   remote.push(frame, 6);
   assert(remote.count == 1 && remote.latest().tick == frame.tick);
   // At the boost rate, a 125 ms playout delay still needs both samples.
   for (unsigned i = 0; i <= FW_TICKS_MS(150); ++i)
   {
      ++frame.tick;
      player.pos.x = i * .1f;
      remote.push(frame, 6 + (i + 1.) / FW_TICK_RATE);
   }
   double lag = .125 * FW_TICK_RATE;
   Actor delayed = player;
   remote.sample(1, frame.tick - lag, delayed);
   assert(fabs(delayed.pos.x - (player.pos.x - .1 * lag)) < .0001);
}
int main()
{
   packets();
   compression();
   combat();
   growProps();
   propCombat();
   propHistory();
   propFreshness();
   sparseProps();
   propBlocking();
   prediction();
   remoteMotion();
   puts("Input, LZ4, combat, prop physics, prediction and interpolation passed");
}
