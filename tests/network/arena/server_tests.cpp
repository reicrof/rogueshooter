// Exercise the real Relay pump, simulation and confirmation path with
// scripted Fieldwork events. Only seat zero needs a client-side mirror.
#include "session.h"
#include <cassert>
using namespace relay;

struct fw_net_t
{
   std::deque<fw_net_message_t> inbox;
   std::vector<uint32_t> confirmations;
   fw_net_t *host = nullptr;
   bool reject = false;
   fw_net_playout_t playout{};
   unsigned prediction = 0;
   unsigned sends = 0;
   RelayActor owned{};
   uint32_t tick = 0, ack = 0;
   RelayInfo info{0, 0, INITIAL_PROPS, 0, {}};
   struct Slot
   {
      RelayProp prop;
      uint32_t tick;
   } slots[INITIAL_PROPS + 2]{};
   std::deque<unsigned> changed;
   unsigned reads = 0;
};
struct RelayRegistry
{
};

extern "C"
{
   fw_net_t *fw_net_listen(const fw_net_config_t *) { return new fw_net_t; }
   fw_net_t *fw_net_connect(const fw_net_config_t *cfg)
   {
      auto *net = new fw_net_t;
      net->playout = cfg->playout;
      return net;
   }
   void fw_net_disconnect(fw_net_t *net) { delete net; }
   fw_net_stats_t fw_net_stats(const fw_net_t *, fw_peer_t) { return {}; }
   double relay_render_tick(const fw_net_t *net) { return net->tick - .75; }
   void fw_net_update(fw_net_t *) {}
   bool fw_net_poll(fw_net_t *net, fw_net_message_t *m)
   {
      if (net->inbox.empty())
         return false;
      *m = net->inbox.front();
      net->inbox.pop_front();
      return true;
   }
   bool fw_net_send_event(fw_net_t *net, fw_peer_t, const void *bytes, size_t size)
   {
      fw_net_buffer_t w{(uint8_t *)bytes, size, 0, false};
      net->confirmations.push_back(fw_net_get(&w, 4));
      assert(fw_net_done(w));
      return true;
   }
   bool fw_net_send_input(fw_net_t *net, uint64_t seq, const void *bytes, size_t size)
   {
      ++net->sends;
      if (net->reject)
         return false;
      fw_net_message_t m{};
      m.kind = FW_NET_INPUT;
      m.peer = 1;
      m.tick = seq;
      m.size = size;
      memcpy(m.data, bytes, size);
      net->host->inbox.push_back(m);
      return true;
   }
   bool relay_enable(fw_net_t *net, RelayOptions options)
   {
      net->prediction = options.prediction_ms;
      return true;
   }
   bool relay_due(const fw_net_t *, uint32_t tick) { return tick % snapshotTicks == 0; }
   RelayRegistry *relay_create(unsigned) { return new RelayRegistry; }
   void relay_destroy(RelayRegistry *registry) { delete registry; }
   bool relay_focus(RelayRegistry *, fw_net_t *host, fw_peer_t, unsigned index, uint32_t ack)
   {
      if (!index)
         host->ack = ack;
      return true;
   }
   bool relay_publish(RelayRegistry *, fw_net_t *host, uint32_t tick, const RelayInfo *,
                      const RelayActor *actors, const RelayProp *)
   {
      host->tick = tick;
      host->owned = actors[0];
      return true;
   }
   bool relay_info(fw_net_t *net, RelayInfo *info)
   {
      *info = net->info;
      return true;
   }
   uint64_t relay_actor(fw_net_t *net, unsigned index, RelayActor *actor, uint64_t *ack)
   {
      if (index)
         return 0;
      *actor = net->host->owned;
      *ack = net->host->ack;
      return net->host->tick;
   }
   bool relay_poll_changed_prop(fw_net_t *net, unsigned *index)
   {
      if (net->changed.empty())
         return false;
      *index = net->changed.front();
      net->changed.pop_front();
      return true;
   }
   uint64_t relay_prop(fw_net_t *net, unsigned index, RelayProp *prop)
   {
      ++net->reads;
      *prop = net->slots[index].prop;
      return net->slots[index].tick;
   }
   bool relay_sample_prop(const fw_net_t *, unsigned, double, RelayProp *) { return false; }
}

static void event(const Connection &net, fw_net_kind_t kind, fw_peer_t peer = 1)
{
   fw_net_message_t m{};
   m.kind = kind;
   m.peer = peer;
   net->inbox.push_back(m);
}
static void input(Server &s, fw_peer_t peer, int id, Input c)
{
   fw_net_message_t m{};
   m.kind = FW_NET_INPUT;
   m.peer = peer;
   m.tick = c.seq;
   uint8_t bytes[FW_NET_INPUT_BYTES];
   m.size = writeInput(bytes, id, c);
   memcpy(m.data, bytes, m.size);
   s.net->inbox.push_back(m);
}
static void advance(Server &s, int ticks = 1)
{
   s.receive();
   for (int i = 0; i < ticks; ++i)
      s.step();
}

static void firing()
{
   Server s({});
   event(s.net, FW_NET_JOIN);
   event(s.net, FW_NET_JOIN, 2);
   Input c{};
   c.active = true;
   c.seq = 1;
   input(s, 1, 0, c);
   input(s, 2, 1, c);
   advance(s, 14);

   // Only the original view and a slightly upward shot yield a headshot.
   auto &a = s.world.now.a[0], &b = s.world.now.a[1];
   b.shield = 0;
   b.pos.x = 2;
   c.seq = 15;
   c.view = 14;
   c.pitch = .005f;
   c.fire = true;
   input(s, 1, 0, c);
   c.seq = 16;
   c.view = 0;
   c.pitch = 0;
   c.yaw = c.f = 1;
   c.fire = false;
   input(s, 1, 0, c);
   advance(s);
   assert(a.shotSeq == 15 && b.health == 45 && a.yaw == 1 && a.pos.x > 0);
   assert(s.world.shotAttempts == 1 && !s.world.shotFallbacks);
   advance(s, 8);
   assert(s.net->ack == 16 && s.net->owned.shot_seq == 15);

   // One last pressed input, followed by silence beyond the cooldown.
   c.f = 0;
   c.fire = true;
   c.seq = 17;
   input(s, 1, 0, c);
   advance(s, 13);
   assert(s.world.shots[0] == 2 && a.shot == 24);
   assert(s.world.shotAttempts == 2 && s.world.shotFallbacks == 1);
   input(s, 1, 0, c);
   c.seq = 15;
   input(s, 1, 0, c);
   advance(s);
   assert((s.net->confirmations == std::vector<uint32_t>{15, 17}));

   // A held rifle gets a new sample each tick. Cooldown rejects the
   // intermediate requests and the final release leaves no buffered fire.
   for (c.seq = 18; c.seq <= 36; ++c.seq)
   {
      input(s, 1, 0, c);
      advance(s);
   }
   c.fire = false;
   input(s, 1, 0, c);
   advance(s, 12);
   assert((s.net->confirmations == std::vector<uint32_t>{15, 17, 18, 27, 36}));
}

static void reservation()
{
   Server s({});
   event(s.net, FW_NET_JOIN);
   Input c{};
   c.active = true;
   c.seq = 1;
   c.yaw = .5f;
   c.f = 1;
   input(s, 1, 0, c);
   advance(s, 12);
   auto &a = s.world.now.a[0];
   a.health = 37;
   a.shield = 0;
   a.kills = 5;
   V pos = a.pos;
   uint32_t life = a.life;

   c.fire = true;
   c.seq = 2;
   input(s, 1, 0, c);
   event(s.net, FW_NET_LOST);
   c.seq = 3;
   input(s, 1, 0, c); // A lost peer cannot reactivate itself.
   event(s.net, FW_NET_JOIN, 2);
   input(s, 2, 0, c); // The reservation still excludes other peers.
   advance(s, 2);
   assert(!s.online && s.peers[0] == 1 && a.active && a.health == 37 && !a.shield);
   assert(a.yaw == .5f && !(a.pos - pos).len() && !a.shot);
   event(s.net, FW_NET_RESUMED);
   c.seq = 2;
   input(s, 1, 0, c); // Pre-loss retransmission.
   advance(s);
   assert(s.online == 1 && !a.shot && a.life == life && a.health == 37 && a.kills == 5 && !a.shield);
   c.seq = 3;
   c.fire = false;
   c.f = 0;
   c.active = false;  // Stale image from before deployment.
   c.sync = true;
   c.yaw = 1;
   input(s, 1, 0, c);
   advance(s);
   assert(a.active && a.yaw == .5f && a.life == life && a.health == 37 && !a.shield && !(a.pos - pos).len());
   c.sync = false;
   c.active = true;
   c.yaw = .5f;

   // An opponent can still kill the reserved player. Resuming cannot
   // skip the respawn countdown or grant another shield.
   event(s.net, FW_NET_LOST);
   Input opponent = c;
   opponent.seq = 4;
   opponent.fire = true;
   opponent.yaw = angle(a.pos - spawnPoints[1]);
   opponent.pitch = .005f;
   input(s, 2, 1, opponent);
   advance(s);
   assert(!a.health && a.dead == 150 && a.attacker == 1);
   advance(s, 147);
   event(s.net, FW_NET_RESUMED);
   c.seq = 4;
   input(s, 1, 0, c);
   advance(s);
   assert(!a.health && a.dead == 2 && a.life == life && a.kills == 5);
   event(s.net, FW_NET_LOST);
   advance(s, 2);
   assert(a.health == 100 && a.shield == 94 && a.life != life && s.world.respawns[0] == 1);
   event(s.net, FW_NET_RESUMED);
   advance(s);
   assert(a.shield == 93 && a.deaths == 1 && s.world.respawns[0] == 1);
}

static void replacement()
{
   Server s({});
   event(s.net, FW_NET_JOIN);
   Input c{};
   c.seq = 1;
   c.active = true;
   input(s, 1, 0, c);
   advance(s, 14);
   auto &w = s.world;
   auto &a = w.now.a[0];
   a.kills = 5;
   a.pos.x = .4f;
   c.seq = 15;
   c.fire = true;
   input(s, 1, 0, c);
   advance(s);
   assert(a.shotSeq == 15);
   RemoteMotion remote;
   remote.push(w.now, 0);
   uint32_t life = a.life;
   c.seq = 16;
   input(s, 1, 0, c);
   event(s.net, FW_NET_LEFT);
   s.receive();
   assert(!a.health && !a.active && !s.peers[0] && !s.packets[0] && !s.lastSeen[0]);
   assert(!a.shot && !a.shotSeq && !w.shots[0] && !s.commands[0].seq && !s.triggers[0].fire);
   for (auto &frame : w.history)
      assert(!frame.a[0].health && !frame.a[0].shot);

   // Same seat, same death count, nearby pose and no empty publication.
   event(s.net, FW_NET_JOIN, 2);
   c.seq = 1;
   c.fire = false;
   input(s, 2, 0, c);
   advance(s);
   assert(a.life != life && s.net->owned.life == a.life && !a.kills && !a.deaths && !a.shotSeq);
   assert(a.health == 100 && a.shield == 94 && !w.respawns[0] && s.net->ack == 1);
   remote.push(w.now, .02);
   Actor shown = a;
   remote.sample(0, 15.5, shown);
   assert(shown.pos.x == 0);

   // Undeploy and redeploy without a death. A lagged shot cannot hit
   // the new life through its predecessor's pose.
   life = a.life;
   c.seq = 2;
   c.active = false;
   input(s, 2, 0, c);
   advance(s);
   event(s.net, FW_NET_LOST, 2);
   advance(s);
   event(s.net, FW_NET_RESUMED, 2);
   c.seq = 3;
   c.active = c.sync = true;  // Old image still showed a deployed player.
   input(s, 2, 0, c);
   advance(s);
   assert(!a.active && !a.health && a.life == life);
   c.seq = 4;
   c.sync = false;
   input(s, 2, 0, c);
   advance(s);
   assert(a.life != life && !a.deaths);
   a.shield = 0;
   w.now.a[1].pos = spawnPoints[1];
   c.yaw = PI;
   c.view = 16;
   w.shoot(1, c);
   assert(a.health == 100);
   c.view = 0;
   w.shoot(1, c);
   assert(a.health == 66);
}

static void clientLoss()
{
   Config cfg{};
   cfg.host = true;
   Session session(cfg);
   Server &s = *session.server;
   Client &cl = session.clients[0];
   cl.net->host = s.net.get();
   assert(cl.net->playout.max_ms == 125 && cl.net->prediction == 100);
   for (auto &bot : session.clients)
      if (bot.id >= 2)
         assert(!bot.net->playout.min_ms && !bot.net->prediction);
   auto signal = [&](fw_net_kind_t kind)
   {
      event(s.net, kind);
      event(cl.net, kind);
      session.receive(cl);
   };
   session.controls.active = true;
   session.controls.f = 1;
   signal(FW_NET_JOIN);
   session.send();
   advance(s, 2);
   session.receive(cl);
   auto &local = session.view.local;
   assert(cl.ready && cl.state.a[0].life == s.world.now.a[0].life);
   V pos = local.prediction;
   cl.net->reject = true;
   session.send();
   assert(!(local.prediction - pos).len() && !session.pending[session.seq].seq);
   cl.net->reject = false;
   session.send();
   assert((local.prediction - pos).len() > .1f);
   session.held = session.controls.fire = true;
   signal(FW_NET_LOST);
   assert(!cl.online && !cl.ready && !session.held && !session.controls.fire);
   for (const auto &c : session.pending)
      assert(!c.seq);
   unsigned sends = cl.net->sends;
   V frozen = local.prediction;
   for (int i = 0; i < FW_TICK_RATE; ++i)
      session.send();
   assert(!(local.prediction - frozen).len() && cl.net->sends == sends);
   advance(s, 2);
   signal(FW_NET_RESUMED);
   advance(s, 2);
   session.receive(cl);
   assert(cl.online && !cl.ready && s.net->tick > cl.state.tick); // Still the old ACK.
   session.send();
   s.receive();
   auto &c = s.commands[0];
   assert(c.seq == session.seq && c.active && !c.f && !c.r && !s.triggers[0].fire);
   assert(!(local.prediction - frozen).len());
   advance(s, 2);
   session.receive(cl);
   assert(cl.ready && session.view.remote.count == 1 && !(local.prediction - pos).len());
   assert(session.view.displayTick() == cl.net->tick - .75);
   Input cursor{};
   cursor.active = true;
   session.control(cursor, false, true);
   session.presented(cursor, 120.7);
   assert(session.controls.view == 121 && session.held);
   cursor.yaw = .25f;
   session.control(cursor, true, true);
   session.presented(cursor, 123);
   cursor.yaw = .75f;
   session.control(cursor, false, false);
   assert(session.controls.fire && session.controls.view == 121 && session.controls.yaw == .25f);

   // Even without a LOST event, a stalled replica eventually freezes.
   cl.lastStateTime = seconds() - 1;
   session.receive(cl);
   session.send();
   assert(cl.online && !cl.ready && !(local.prediction - pos).len());
}

static void changedProps()
{
   Config cfg{};
   cfg.autoPlay = true;
   cfg.duration = 10;
   Session session(cfg);
   // The other window took a second to start. Time the full room once,
   // without extending this deadline at every update or reconnect.
   session.deadline = seconds() + cfg.duration - 1;
   Client &cl = session.clients[0];
   fw_net_t host, &net = *cl.net;
   net.host = &host;
   net.info.online = N;
   host.tick = FW_TICK_RATE;
   event(cl.net, FW_NET_JOIN);
   Freshness expected[2];
   uint64_t updates = 0, possible = 0;
   auto check = [&](unsigned reads)
   {
      const bool sample = cl.ready;
      auto previous = cl.ticks;
      host.tick += snapshotTicks;
      ++host.ack;
      net.reads = 0;
      session.receive(cl);
      assert(cl.ready && cl.state.tick == host.tick && net.changed.empty() && net.reads == reads);
      const auto &p = cl.state.props;
      assert(p.count() == net.info.count);
      // Compare every cached slot and both telemetry groups to a full scan.
      for (int i = 0; i < p.count(); ++i)
      {
         auto &slot = net.slots[i];
         assert(cl.ticks[i] == slot.tick && p.present(i) == bool(slot.tick));
         if (!slot.tick)
            continue;
         const auto &pose = p.poses[i];
         assert(p.generation(i) == slot.prop.generation);
         assert(pose.pos.x == slot.prop.position[0] && pose.pos.y == slot.prop.position[1] &&
                pose.pos.z == slot.prop.position[2]);
         assert(pose.rot.x == slot.prop.rotation[0] && pose.rot.y == slot.prop.rotation[1] &&
                pose.rot.z == slot.prop.rotation[2] && pose.rot.w == slot.prop.rotation[3]);
         if (sample && slot.tick > previous[i])
            ++updates;
         if (sample && previous[i])
         {
            Vec3 d = pose.pos - Vec3{host.owned.x, 0, host.owned.z};
            expected[d.dot(d) <= NEARBY_RADIUS * NEARBY_RADIUS].add(snapshotTicks, host.tick, previous[i], slot.tick);
         }
      }
      if (sample)
         possible += p.count();
      assert(cl.updates == updates && cl.possible == possible);
      for (int i = 0; i < 2; ++i)
      {
         const auto &got = session.freshness[i], &want = expected[i];
         assert(got.ages == want.ages && got.gaps == want.gaps && got.ticks == want.ticks &&
                got.samples == want.samples && got.updates == want.updates);
      }
   };
   auto change = [&](unsigned i, uint32_t generation)
   {
      net.slots[i] = {{{float(i), float(generation), 0}, {0, 0, 0, 1}, generation}, host.tick + snapshotTicks};
      net.changed.push_back(i);
   };
   for (unsigned i = 1; i < INITIAL_PROPS; ++i)
      change(i, 0);
   const double earliestDeadline = seconds() + cfg.duration;
   check(INITIAL_PROPS);
   assert(!cl.completeTick);
   assert(session.allJoined && session.deadline >= earliestDeadline);
   const double deadline = session.deadline;
   change(0, 0);
   change(INITIAL_PROPS, 1); // Pose before count.
   check(1);
   assert(cl.completeTick == host.tick);
   host.owned.x = 10; // Reclassify even unchanged props.
   check(0);

   net.info.count += 2;
   change(INITIAL_PROPS + 1, 1);
   net.slots[1] = {};
   net.changed.push_back(1);
   change(3, 2);
   session.receive(cl); // Stale focus must leave all changes pending.
   assert(net.changed.size() == 3 && cl.state.props.present(1));
   check(4);
   check(0);
   change(1, 3);
   check(1);

   event(cl.net, FW_NET_LOST);
   session.receive(cl);
   net.info.count = INITIAL_PROPS;
   net.slots[0] = {};
   change(3, 4);
   net.changed.clear(); // Reconnect resets the change feed.
   host.ack = 0;
   event(cl.net, FW_NET_RESUMED);
   session.receive(cl);
   assert(!cl.ready && cl.state.props.present(0) && cl.state.props.generation(3) == 2);
   check(INITIAL_PROPS);
   check(0);
   // An extra snapshot between regular ticks never subtracts from the
   // loss count. Crossing the next regular boundary without it counts once.
   int gaps = cl.gaps;
   ++host.tick;
   session.receive(cl);
   assert(cl.gaps == gaps && cl.possible == possible + INITIAL_PROPS);
   host.tick += snapshotTicks;
   session.receive(cl);
   assert(cl.gaps == gaps + 1 && cl.possible == possible + 3 * INITIAL_PROPS);
   assert(session.deadline == deadline);
}

int main()
{
   firing();
   reservation();
   replacement();
   clientLoss();
   changedProps();
   puts("Relay firing, seat ownership, client reconnect and changed prop tests passed");
}
