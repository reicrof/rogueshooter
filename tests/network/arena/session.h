#pragma once
#include "bridge.h"
#include "precision.h"
#include "motion.h"
#include "motion_report.h"
#include <chrono>
#include <cinttypes>
#include <cstdio>
#include <deque>
#include <poll.h>
#include <thread>
#include <unistd.h>
#include <string>

namespace relay
{
enum class Priority { RoundRobin, Nearby, Adaptive };
using Clock = std::chrono::steady_clock;
inline double seconds()
{
   return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}
struct Config
{
   std::string local, other, cert, privateKey;
   uint16_t port = 0;
   Priority priority = Priority::Adaptive;
   bool joinBoost = true, distant = true;
   bool raw = false, lz4 = false, predict = true, motionReport = false;
   uint64_t key = 0;
   bool host = false, autoPlay = false, headless = false, watch = false, offscreen = false;
   int lane = 0, duration = 0, initialProps = INITIAL_PROPS;
   std::string capture;
   unsigned limit() const { return initialProps == INITIAL_PROPS ? DEFAULT_PROPS : initialProps; }
};
struct View
{
   const fw_net_t *client = nullptr;
   LocalMotion local{};
   RemoteMotion remote{};
   double displayTick() const { return client ? relay_render_tick(client) : remote.latest().tick; }
   float median = 0, tail = 0, confirmation = 0, hitMs = 0, peerRtt = 0;
   int peers = 0, gaps = 0;
};
struct Samples
{
   std::deque<float> values;
   size_t count = 0;
   void add(double elapsed)
   {
      values.push_back(float(elapsed * 1000));
      count++;
      if (values.size() > 36000)
         values.pop_front();
   }
   float p(float q, int n = 36000) const
   {
      if (values.empty())
         return 0;
      std::vector<float> buf(values.end() - std::min(n, int(values.size())), values.end());
      size_t index = size_t(ceil(q * buf.size())) - 1;
      std::nth_element(buf.begin(), buf.begin() + index, buf.end());
      return buf[index];
   }
   void report(const char *name) const
   {
      printf("%s_ms count=%zu p50=%.4f p95=%.4f p99=%.4f\n", name, count, p(.5f), p(.95f), p(.99f));
   }
};
static_assert(N == FW_NET_PLAYERS);
using Connection = std::unique_ptr<fw_net_t, decltype(&fw_net_disconnect)>;

enum class Role { Host, Viewer, Bot };
inline Connection connect(const Config &cfg, Role role, Lz4Report *report = nullptr)
{
   bool listen = role == Role::Host;
   fw_net_config_t net{};
   // The launcher provisions a self-signed certificate per test.
   // The protocol number separates sessions. It isn't a credential.
   net.protocol = uint32_t(cfg.key ^ (cfg.key >> 32) ^ 0x524c5905) | 1;
   net.endpoint = {(cfg.host ? cfg.local : cfg.other).c_str(), cfg.port, nullptr};
   net.cert = net.roots = cfg.cert.c_str();
   net.key = cfg.privateKey.c_str();
   if (role == Role::Viewer)
      net.playout = {(snapshotTicks + .25f) * 1000.f / FW_TICK_RATE, 125, 150};
   Connection result(listen ? fw_net_listen(&net) : fw_net_connect(&net), fw_net_disconnect);
   RelayOptions options{};
   options.limit = cfg.limit();
   options.compact = !cfg.raw;
   options.report = report;
   if (listen)
   {
      options.radius = cfg.priority == Priority::RoundRobin ? 0 : NEARBY_RADIUS;
      options.adaptive = cfg.priority == Priority::Adaptive;
      options.interval_ticks = snapshotTicks;
      options.join_boost_ms = cfg.joinBoost ? 1000 : 0;
      options.freshness_ms = cfg.distant && options.adaptive ? 1100 : 0;
   }
   else if (role == Role::Viewer && (cfg.predict || cfg.motionReport))
      options.prediction_ms = 100;
   if (!result || !relay_enable(result.get(), options))
      throw std::runtime_error("cannot open Fieldwork session or enable replication");
   return result;
}

// Fieldwork owns input sequencing, redundancy, acknowledgements and framing.
inline size_t writeInput(uint8_t (&data)[FW_NET_INPUT_BYTES], int id, const Input &c)
{
   FloatBlock out(data, sizeof(data));
   fw_net_put(&out.bytes, id, 1);
   fw_net_put(&out.bytes, c.view, 4);
   out.f32(c.yaw);
   out.f32(c.pitch);
   out.f32(c.f);
   out.f32(c.r);
   fw_net_put(&out.bytes, c.fire | (c.active << 1) | (c.sync << 2), 1);
   if (out.bytes.bad)
      throw std::length_error("input overflow");
   return out.bytes.pos;
}
inline bool readInput(fw_net_message_t &msg, int &id, Input &c)
{
   FloatBlock in(msg.data, msg.size);
   id = int(fw_net_get(&in.bytes, 1));
   c.seq = uint32_t(msg.tick);
   c.view = uint32_t(fw_net_get(&in.bytes, 4));
   c.yaw = in.f32();
   c.pitch = in.f32();
   c.f = in.f32();
   c.r = in.f32();
   unsigned flags = fw_net_get(&in.bytes, 1);
   c.fire = flags & 1;
   c.active = flags & 2;
   c.sync = flags & 4;
   return fw_net_done(in.bytes) && id < N && flags < 8 && c.seq && msg.tick == c.seq &&
          (!c.sync || (!c.fire && !c.f && !c.r)) &&
          fabsf(c.yaw) <= 8 && fabsf(c.pitch) <= MAX_PITCH && fabsf(c.f) <= 1 && fabsf(c.r) <= 1;
}

struct Server
{
   Samples publishTime;
   bool timing;
   Lz4Report compression{};
   Connection net;
   std::unique_ptr<RelayRegistry, decltype(&relay_destroy)> registry;
   World world;
   std::vector<RelayProp> props;
   fw_peer_t peers[N]{};
   Input commands[N]{}, triggers[N]{};
   uint32_t lastSeen[N]{}, packets[N]{};
   bool connected[N]{};
   int online = 0;
   explicit Server(const Config &cfg)
       : timing(cfg.autoPlay), net(connect(cfg, Role::Host, cfg.lz4 ? &compression : nullptr)),
         registry(relay_create(cfg.limit()), relay_destroy), props(cfg.limit())
   {
      if (!registry)
         throw std::runtime_error("cannot register Relay entities");
      world.seedProps(cfg.initialProps);
   }
   void reportDelivery() const
   {
      fw_net_delivery_t sum{};
      unsigned active = 0;
      for (int i = 0; i < N; ++i)
      {
         if (!connected[i])
            continue;
         ++active;
         auto d = fw_net_stats(net.get(), peers[i]).replication;
         sum.accepted += d.accepted;
         sum.rejected += d.rejected;
         sum.superseded += d.superseded;
         sum.handed_off += d.handed_off;
         sum.confirmed += d.confirmed;
         sum.expired += d.expired;
         sum.unmatched += d.unmatched;
         sum.outstanding += d.outstanding;
         sum.oldest_ticks = std::max(sum.oldest_ticks, d.oldest_ticks);
      }
      printf("delivery peers=%u accepted=%" PRIu64 " rejected=%" PRIu64 " superseded=%" PRIu64
             " handed_off=%" PRIu64 " confirmed=%" PRIu64 " expired=%" PRIu64 " unmatched=%" PRIu64
             " outstanding=%" PRIu64 " oldest_ticks=%" PRIu64 " shots=%" PRIu64 " fallback=%" PRIu64 "\n",
             active, sum.accepted, sum.rejected, sum.superseded, sum.handed_off, sum.confirmed,
             sum.expired, sum.unmatched, sum.outstanding, sum.oldest_ticks, world.shotAttempts, world.shotFallbacks);
   }
   void receive()
   {
      fw_net_update(net.get());
      fw_net_message_t msg;
      while (fw_net_poll(net.get(), &msg))
      {
         if (!msg.peer)
            continue;
         auto seat = std::find(std::begin(peers), std::end(peers), msg.peer);
         if (msg.kind == FW_NET_INPUT)
         {
            Input c;
            int i;
            if (!readInput(msg, i, c) || (peers[i] && (peers[i] != msg.peer || !connected[i])) ||
                (seat != std::end(peers) && seat != peers + i) || c.seq <= commands[i].seq)
               continue;
            // The last client image may predate a deploy or a withdrawal.
            // A neutral sync only establishes focus for an existing seat.
            if (c.sync && peers[i])
            {
               c.active = commands[i].active;
               c.yaw = commands[i].yaw;
               c.pitch = commands[i].pitch;
            }
            peers[i] = msg.peer;
            connected[i] = true;
            lastSeen[i] = world.now.tick;
            packets[i]++;
            // The rifle can fire at most once per step. Preserve the first
            // request's aim and view even if movement or a release follows.
            if (!c.active)
               triggers[i] = {};
            else if (c.fire && !triggers[i].fire)
               triggers[i] = c;
            c.fire = false;
            commands[i] = c;
         }
         else if (seat != std::end(peers))
         {
            int i = int(seat - peers);
            if (msg.kind == FW_NET_LOST)
            {
               // Reserve the same body, including its respawn timer. Only
               // controls stop. Keep the sequence floor across a reconnect.
               connected[i] = false;
               triggers[i] = {};
               const auto &a = world.now.a[i];
               commands[i] = {commands[i].seq, 0, a.yaw, a.pitch, 0, 0, false, a.active};
            }
            else if (msg.kind == FW_NET_RESUMED)
               connected[i] = true;
            else if (msg.kind == FW_NET_LEFT)
            {
               connected[i] = false;
               peers[i] = 0;
               commands[i] = triggers[i] = {};
               lastSeen[i] = packets[i] = 0;
               world.retire(i);
            }
         }
      }
   }
   void publish()
   {
      const Frame &s = world.now;
      RelayInfo info{s.props.spawns, s.props.lastDrop, uint16_t(s.props.count()), uint8_t(online), {}};
      RelayActor actors[N];
      for (int i = 0; i < N; ++i)
      {
         const auto &a = s.a[i];
         actors[i] = {a.pos.x, a.pos.z, a.yaw, a.pitch, a.shot, a.hit, a.hurt, a.shotSeq, a.kills,
                      a.deaths, a.health, a.dead, a.shield, a.attacker, a.victim, a.active, a.life};
         if (!connected[i])
            continue;
         if (i < 2)
            info.ping[i] = fw_net_stats(net.get(), peers[i]).rtt_ms;
         if (!relay_focus(registry.get(), net.get(), peers[i], i, commands[i].seq))
            throw std::runtime_error("invalid replication focus");
      }
      for (int i = 0; i < s.props.count(); ++i)
      {
         const auto &p = s.props.poses[i];
         props[i] = {{p.pos.x, p.pos.y, p.pos.z}, {p.rot.x, p.rot.y, p.rot.z, p.rot.w}, s.props.generation(i)};
      }
      if (!relay_publish(registry.get(), net.get(), s.tick, &info, actors, props.data()))
         throw std::runtime_error("Fieldwork replication failed");
   }
   void step()
   {
      online = 0;
      Input batch[N];
      for (int i = 0; i < N; i++)
      {
         online += connected[i];
         batch[i] = commands[i];
         if (world.now.tick - lastSeen[i] > holdTicks)
            batch[i].f = batch[i].r = 0;
      }
      world.step(batch, triggers);
      // Automatic fire requires a new pressed command each eligible tick.
      // Consume requests even when the player is dead or on cooldown.
      std::fill(std::begin(triggers), std::end(triggers), Input{});
      const auto &s = world.now;
      for (int i = 0; i < 2; ++i)
      {
         if (connected[i] && s.a[i].shot == s.tick)
         {
            uint8_t bytes[4];
            fw_net_buffer_t result{bytes, sizeof(bytes), 0, false};
            fw_net_put(&result, s.a[i].shotSeq, 4);
            fw_net_send_event(net.get(), peers[i], bytes, sizeof(bytes));
         }
      }
      if (relay_due(net.get(), s.tick))
      {
         double start = timing ? seconds() : 0;
         publish();
         if (timing && s.tick > FW_TICK_RATE && online == N)
            publishTime.add(seconds() - start);
      }
   }
   void report()
   {
      for (int i = 0; i < N; i++)
      {
         auto &a = world.now.a[i];
         printf("%s inputs=%u shots=%u hits=%u kills=%u deaths=%u respawns=%u\n", names[i], packets[i],
                world.shots[i], world.hits[i], a.kills, a.deaths, world.respawns[i]);
      }
   }
};
// Pool observations from this process's eight clients by distance in their
// most recently decoded world. Use server ticks to exclude clock jitter.
struct Freshness
{
   using Histogram = std::array<uint64_t, FW_TICK_RATE * 10 + 1>;
   Histogram ages{}, gaps{};
   uint64_t ticks = 0, samples = 0, updates = 0;
   void add(uint64_t elapsed, uint64_t tick, uint64_t previous, uint64_t current)
   {
      ticks += elapsed;
      ++samples;
      ++ages[std::min<uint64_t>(tick - current, ages.size() - 1)];
      if (current > previous)
      {
         ++updates;
         ++gaps[std::min<uint64_t>(current - previous, gaps.size() - 1)];
      }
   }
   static double p95(const Histogram &bins, uint64_t count)
   {
      uint64_t rank = count - count / 20;
      for (size_t i = 0; i < bins.size(); ++i)
      {
         if (bins[i] >= rank)
            return i * 1000. / FW_TICK_RATE;
         rank -= bins[i];
      }
      return 0;
   }
   void report(const char *group) const
   {
      printf("freshness group=%s radius_m=%.1f updates_per_prop_s=%.2f p95_age_ms=%.1f p95_gap_ms=%.1f samples=%llu\n",
             group, NEARBY_RADIUS, ticks ? double(updates) * FW_TICK_RATE / ticks : 0.,
             p95(ages, samples), p95(gaps, updates), (unsigned long long)samples);
   }
};
struct Client
{
   Connection net{nullptr, fw_net_disconnect};
   Brain brain{};
   Frame state{}, incoming{};
   int id = 0, snapshots = 0, gaps = 0;
   uint32_t firstTick = 0, completeTick = 0;
   double connectStart = 0, joinMs = 0;
   std::vector<uint64_t> ticks, previousTicks;
   uint64_t updates = 0, possible = 0;
   double lastSample = 0, propSeconds = 0;
   bool online = false, ready = false;
   bool rejoined = false;
   uint32_t resumeAfter = 0;
   double lastStateTime = 0;

   // Keep the last image frozen until the server acknowledges input from
   // this connection. The session sequence continues across reconnects.
   void waitForState(bool connected, uint32_t seq)
   {
      online = connected;
      ready = false;
      resumeAfter = seq;
      lastSample = 0;
      std::fill(ticks.begin(), ticks.end(), 0);
   }
   Input neutral(uint32_t seq, bool deploy) const
   {
      Input c{};
      c.seq = seq;
      c.active = deploy;
      c.sync = true;
      return c;
   }
   void init(int lane, const Config &cfg)
   {
      id = lane;
      brain.rng = fw_rng_stream(149, id);
      brain.turn = angle(V{} - spawnPoints[id]);
      connectStart = seconds();
      net = connect(cfg, id < 2 ? Role::Viewer : Role::Bot);
      ticks.resize(cfg.limit());
      incoming.props.limit = state.props.limit = int(cfg.limit());
   }

   // The focus record stamps each received publication. Other entities
   // are absolute deltas against their last acknowledged records.
   bool read(uint32_t &ack, RelayInfo &info, Freshness *stats)
   {
      Frame &s = incoming;
      RelayActor a;
      uint64_t processed;
      uint64_t tick = relay_actor(net.get(), id, &a, &processed);
      if (tick <= state.tick || processed <= resumeAfter)
         return false;
      if (!relay_info(net.get(), &info))
         return false;
      if (info.count > ticks.size() || info.count < INITIAL_PROPS || info.online > N ||
          tick > UINT32_MAX || processed > UINT32_MAX)
         throw std::runtime_error("invalid replicated world");
      ack = uint32_t(processed);
      s.tick = uint32_t(tick);
      for (int i = 0; i < N; ++i)
      {
         if (!relay_actor(net.get(), i, &a, &processed))
         {
            s.a[i] = {};
            continue;
         }
         s.a[i] = {{a.x, a.z}, a.yaw, a.pitch, a.shot, a.hit, a.hurt, a.shot_seq,
                   a.kills, a.deaths, a.health, a.dead, a.shield, a.attacker, a.victim, a.active, a.life};
      }
      // The caller swaps frames after reconciliation. Carry forward the
      // latest prop cache while keeping the old player states available.
      std::swap(s.props, state.props);
      auto &p = s.props;
      unsigned common = ready ? std::min(p.count(), int(info.count)) : 0;
      if (p.count() > info.count)
         std::fill(ticks.begin() + info.count, ticks.begin() + p.count(), 0);
      p.spawns = info.spawns;
      p.lastDrop = info.last_drop;
      p.poses.resize(info.count);
      p.received.resize(info.count);
      double now = seconds();
      bool steady = info.online == N && tick > FW_TICK_RATE;
      bool sample = steady && lastSample;
      if (sample)
      {
         possible += info.count * (1 + (tick - 1) / snapshotTicks - state.tick / snapshotTicks);
         propSeconds += info.count * (now - lastSample);
      }
      lastSample = steady ? now : 0;
      if (!firstTick)
         firstTick = s.tick;
      if (stats && sample)
         previousTicks.assign(ticks.begin(), ticks.begin() + common);
      auto refresh = [&](unsigned i)
      {
         RelayProp src;
         uint64_t updated = relay_prop(net.get(), i, &src);
         if (sample && updated > ticks[i])
            ++updates;
         ticks[i] = updated;
         if (!updated)
         {
            p.poses[i] = {};
            p.received[i] = Props::missing;
            return;
         }
         const float *v = src.position, *q = src.rotation;
         p.poses[i] = {{v[0], v[1], v[2]}, {q[0], q[1], q[2], q[3]}};
         p.received[i] = src.generation;
      };
      // A prop may arrive before the count grows to include it. Scan the
      // new range directly, including the whole mirror on join or resume.
      unsigned index;
      while (relay_poll_changed_prop(net.get(), &index))
         if (index < common)
            refresh(index);
      for (unsigned i = common; i < info.count; ++i)
         refresh(i);

      // Age and distance change even when a prop has no new record.
      if (stats && sample)
      {
         Vec3 eye{s.a[id].pos.x, 0, s.a[id].pos.z};
         for (unsigned i = 0; i < common; ++i)
         {
            if (!previousTicks[i] || !ticks[i])
               continue;
            Vec3 d = p.poses[i].pos - eye;
            stats[d.dot(d) <= NEARBY_RADIUS * NEARBY_RADIUS].add(tick - state.tick, tick, previousTicks[i], ticks[i]);
         }
      }
      if (!completeTick && std::find(p.received.begin(), p.received.end(), Props::missing) == p.received.end())
      {
         completeTick = s.tick;
         joinMs = (now - connectStart) * 1000;
      }
      // The local player must keep receiving corrections even if the
      // initial prop datagram was lost or the registry is still filling.
      return true;
   }
};
struct Session
{
   Config cfg;
   std::unique_ptr<Server> server;
   Client clients[N / 2];
   View view{};
   Input controls{};
   bool held = false, running = true, allJoined = false;
   Samples pings, confirmations, hitTimes, startupTime, hostTime, decodeTime, readTime;
   Freshness freshness[2];
   MotionReport motionReport;
   uint32_t seq = 0, confirmed = 0;
   Input pending[256]{};
   double sent[256]{};
   double start = 0, due = 0, simulationDue = 0, lastLog = 0, measure = 0;
   double deadline = 0;
   fw_net_stats_t baseline{};
   fw_random_stream_t propRng = fw_rng_stream(149, N);
   int duels = 0, over = 0;
   explicit Session(const Config &c) : cfg(c)
   {
      if (cfg.host)
         server = std::make_unique<Server>(cfg);
      for (int i = 0; i < N / 2; i++)
         clients[i].init(2 * i + cfg.lane, cfg);
   }
   void confirm(uint32_t ack)
   {
      if (!ack || ack <= confirmed || seq - ack >= 256 || !sent[ack % 256])
         return;
      confirmed = ack;
      double elapsed = seconds() - sent[ack % 256];
      confirmations.add(elapsed);
      view.confirmation = float(elapsed * 1000);
   }
   void waitForState(Client &cl, bool connected)
   {
      cl.waitForState(connected, seq);
      if (cl.id >= 2)
         return;
      held = controls.fire = false;
      confirmed = seq;
      std::fill(std::begin(pending), std::end(pending), Input{});
      std::fill(std::begin(sent), std::end(sent), 0.);
      V eye = view.local.eye(seconds());
      view.local = {};
      view.local.prediction = eye;
      view.client = nullptr;
   }
   void receive(Client &cl)
   {
      double start = cfg.autoPlay ? seconds() : 0;
      fw_net_update(cl.net.get());
      double decoded = cfg.autoPlay ? seconds() - start : 0;
      fw_net_message_t m;
      while (fw_net_poll(cl.net.get(), &m))
      {
         if (m.kind == FW_NET_LOST || m.kind == FW_NET_LEFT)
            waitForState(cl, false);
         else if (m.kind == FW_NET_JOIN || m.kind == FW_NET_RESUMED)
         {
            cl.rejoined |= m.kind == FW_NET_RESUMED;
            waitForState(cl, true);
         }
         else if (m.kind == FW_NET_EVENT && cl.ready && cl.id < 2 && m.size == 4)
         {
            fw_net_buffer_t w{m.data, m.size, 0, false};
            confirm(uint32_t(fw_net_get(&w, 4)));
         }
      }
      if (!cl.online)
         return;
      uint32_t ack;
      RelayInfo info;
      double readStart = cfg.autoPlay ? seconds() : 0;
      if (!cl.read(ack, info, cfg.autoPlay ? freshness : nullptr))
      {
         if (cl.ready && seconds() - cl.lastStateTime >= .5)
            waitForState(cl, true);
         return;
      }
      Frame &s = cl.incoming;
      if (cfg.autoPlay && info.online == N && s.tick > FW_TICK_RATE)
      {
         readTime.add(seconds() - readStart);
         decodeTime.add(decoded);
      }
      bool resumed = !cl.ready;
      cl.ready = true;
      cl.lastStateTime = seconds();
      if (!resumed)
         // Only missing regular publications count. Extra join updates are optional.
         cl.gaps += int((s.tick - 1) / snapshotTicks - cl.state.tick / snapshotTicks);
      cl.snapshots++;
      int id = cl.id;
      if (id < 2)
      {
         if (!allJoined && info.online == N)
         {
            allJoined = true;
            // Window startup can take longer than the 500 ms stale-state
            // timeout. Time rendered trials from the first full roster so
            // the host doesn't shut down while the other view still runs.
            if (cfg.autoPlay && !cfg.headless && cfg.duration)
               deadline = seconds() + cfg.duration;
         }
         pings.add(fw_net_stats(cl.net.get(), 0).rtt_ms / 1000.);
         const auto &a = s.a[id];
         if (a.kills != cl.state.a[id].kills && a.victim == 1 - id)
            duels++;
         // Only time the hit when its actual firing sequence is still in the snapshot.
         if (a.hit && a.hit != cl.state.a[id].hit && a.hit == a.shot && seq - a.shotSeq < 256 &&
             sent[a.shotSeq % 256])
         {
            double elapsed = seconds() - sent[a.shotSeq % 256];
            hitTimes.add(elapsed);
            view.hitMs = float(elapsed * 1000);
         }
         confirm(a.shotSeq);
         double now = seconds();
         if (resumed)
         {
            view.remote.count = 0;
            view.client = cl.net.get();
            motionReport.lastSnapshot = 0;
            motionReport.previous.clear();
         }
         view.local.reconcile(resumed ? Actor{} : cl.state.a[id], a, seq, ack, s.tick, pending, now);
         view.remote.push(s, now);
         if (server && cfg.motionReport && info.online == N && s.tick > FW_TICK_RATE)
            motionReport.add(view.remote, cl.net.get(), server->world, id);
         view.gaps = cl.gaps;
         view.peers = info.online;
         view.peerRtt = info.ping[1 - id];
      }
      std::swap(cl.state, cl.incoming);
   }
   // A click survives intervening render frames with the aim it was made
   // against. Continuous fire can use a newer frame between input ticks.
   void control(Input next, bool click, bool down)
   {
      if (controls.fire && next.active)
      {
         next.yaw = controls.yaw;
         next.pitch = controls.pitch;
         next.view = controls.view;
         click = true;
      }
      next.fire = next.active && click;
      controls = next;
      held = next.active && down;
   }
   void presented(Input &input, double tick)
   {
      input.view = uint32_t(std::llround(tick));
      if (!controls.fire)
         controls.view = input.view;
   }
   void send()
   {
      seq++;
      if (seq % 15 == 0)
      {
         view.median = pings.p(.50f, 300);
         view.tail = pings.p(.95f, 300);
      }
      for (auto &cl : clients)
      {
         if (!cl.online)
            continue;
         Input c;
         if (!cl.ready)
         {
            // Focus is established by the first command. Do not wait for
            // a snapshot without sending this neutral handshake.
            c = cl.neutral(seq, cl.id >= 2 || cfg.autoPlay || controls.active);
            if (cl.id < 2)
               controls.fire = false;
         }
         else if (cl.id >= 2 || cfg.autoPlay)
         {
            c = cl.brain.think(cl.id, cl.state, seq, cl.id < 2 && seq < 300);
            if (cl.id < 2 && seq < FW_TICK_RATE && cl.state.a[cl.id].health)
            {
               V toward = V{DROP_CENTER.x, DROP_CENTER.z} - cl.state.a[cl.id].pos;
               c.yaw = angle(toward);
               c.pitch = atan2f(DROP_CENTER.y - EYE, toward.len());
               c.fire = true;
            }
         }
         else
         {
            c = controls;
            c.fire |= held;
            controls.fire = false;
            c.seq = seq;
         }
         uint8_t bytes[FW_NET_INPUT_BYTES];
         size_t size = writeInput(bytes, cl.id, c);
         bool queued = fw_net_send_input(cl.net.get(), seq, bytes, size);
         if (cl.id < 2)
         {
            pending[seq % 256] = queued ? c : Input{};
            sent[seq % 256] = queued ? seconds() : 0;
            if (queued && cl.ready && cl.state.a[cl.id].health)
               view.local.advance(c, due);
         }
      }
   }
   void begin()
   {
      due = lastLog = start = seconds();
      deadline = start + cfg.duration;
      // Offset the host's fixed step from its clients. Give their QUIC
      // workers a quarter tick to deliver input without blocking rendering.
      simulationDue = due + .25 / FW_TICK_RATE;
      printf("%s %s QUIC %d\n", names[cfg.lane], cfg.host ? "hosting" : "joining", int(cfg.port));
      fflush(stdout);
   }
   // Fieldwork pumps on the main thread. Its I/O workers handle QUIC
   // independently of the simulation and rendering cadence.
   void pump()
   {
      double now = seconds();
      if (cfg.duration && now >= deadline)
      {
         running = false;
         return;
      }
      if (server)
         server->receive();
      for (auto &cl : clients)
         receive(cl);
      if (now < due && (!server || now < simulationDue))
         return;
      if (cfg.watch)
      {
         pollfd life{STDIN_FILENO, POLLIN, 0};
         if (poll(&life, 1, 0) > 0)
         {
            running = false;
            return;
         }
      }
      if (now >= due)
      {
         send();
         due += 1. / FW_TICK_RATE;
         if (now - due > .15)
            due = now + 1. / FW_TICK_RATE;
      }
      if (server && now >= simulationDue)
      {
         if (cfg.autoPlay && cfg.initialProps > INITIAL_PROPS)
            server->world.keepPropsMoving(propRng);
         double before = seconds();
         server->step();
         simulationDue += 1. / FW_TICK_RATE;
         if (now - simulationDue > .15)
            simulationDue = due + .25 / FW_TICK_RATE;
         if (cfg.autoPlay && !measure)
            startupTime.add(seconds() - before);
         if (cfg.autoPlay && server->online == N && seq > FW_TICK_RATE)
         {
            double elapsed = seconds() - before;
            hostTime.add(elapsed);
            over += elapsed > 1. / FW_TICK_RATE;
            if (!measure)
            {
               measure = seconds();
               baseline = fw_net_stats(server->net.get(), 0);
               server->compression = {};
            }
         }
      }
      if (now - lastLog >= 5 || seq % FW_TICK_RATE == 1)
      {
         for (auto &cl : clients)
         {
            auto status = fw_net_stats(cl.net.get(), 0);
            if (status.state == FW_NET_FAILED)
               throw std::runtime_error(status.reason);
         }
         if (now - lastLog >= 5)
         {
            printf("t=%.0f peers=%d snapshots=%d gaps=%d RTT_ms=%.2f p95=%.2f shot_ms=%.2f\n", now - start,
                   view.peers, clients[0].snapshots, view.gaps, view.median, view.tail, view.confirmation);
            fflush(stdout);
            lastLog = now;
         }
      }
   }
   void waitUntil(double deadline)
   {
      while (running)
      {
         double wake = server ? std::min(due, simulationDue) : due;
         double left = std::min(deadline, wake) - seconds();
         if (left > 0)
            std::this_thread::sleep_for(std::chrono::duration<double>(std::min(left, .002)));
         if (seconds() >= deadline)
            return;
         pump();
      }
   }
   bool report()
   {
      if (server && measure)
      {
         auto end = fw_net_stats(server->net.get(), 0);
         double elapsed = seconds() - measure;
         double tx = double(end.bytes_sent - baseline.bytes_sent) / elapsed;
         double rx = double(end.bytes_received - baseline.bytes_received) / elapsed;
         double initial = measure - start;
         const char *policy = cfg.priority == Priority::Adaptive ? "adaptive" :
                              cfg.priority == Priority::Nearby ? "nearby" : "round-robin";
         printf("traffic mode=%s seconds=%.3f down_Bps_per_peer=%.1f up_Bps_per_peer=%.1f server_Bps=%.1f policy=%s"
                " initial_seconds=%.3f initial_down_Bps_per_peer=%.1f initial_up_Bps_per_peer=%.1f\n",
                cfg.raw ? "raw" : "compact", elapsed, tx / N, rx / N, tx, policy, initial,
                baseline.bytes_sent / initial / N, baseline.bytes_received / initial / N);
         server->reportDelivery();
         if (cfg.motionReport)
            motionReport.report();
         if (cfg.lz4)
            lz4_print(&server->compression);
      }
      const auto &first = clients[0];
      if (cfg.autoPlay)
      {
         uint32_t slowest = 0;
         double slowestJoin = 0;
         if (server)
         {
            startupTime.report("startup_server");
            server->publishTime.report("publish");
         }
         decodeTime.report("decode");
         readTime.report("read");
         unsigned resumed = 0, ready = 0;
         for (const auto &cl : clients)
         {
            slowest = std::max(slowest, cl.completeTick ? cl.completeTick - cl.firstTick : UINT32_MAX);
            slowestJoin = std::max(slowestJoin, cl.joinMs);
            resumed += cl.rejoined;
            ready += cl.rejoined && cl.ready;
         }
         printf("recovery resumed=%u ready=%u\n", resumed, ready);
         printf("freshness initial_sync_max_ms=%.1f join_max_ms=%.1f\n",
                slowest == UINT32_MAX ? -1 : slowest * 1000. / FW_TICK_RATE,
                slowest == UINT32_MAX ? -1 : slowestJoin);
         freshness[1].report("near");
         freshness[0].report("far");
      }
      printf("freshness prop_updates_per_second=%.2f samples=%llu possible=%llu\n",
             first.propSeconds ? first.updates / first.propSeconds : 0.,
             (unsigned long long)first.updates, (unsigned long long)first.possible);
      if (cfg.host)
      {
         server->report();
         if (hostTime.count)
            printf("server_ms count=%zu p50=%.3f p95=%.3f p99=%.3f over=%d\n", hostTime.count,
                   hostTime.p(.5), hostTime.p(.95), hostTime.p(.99), over);
      }
      bool ok = allJoined && confirmations.count > 0;
      if (server && cfg.motionReport)
         ok &= motionReport.frames > 0 &&
               (motionReport.errors[1][0].positions.count || motionReport.errors[1][1].positions.count);
      for (auto &cl : clients)
      {
         printf("%s snapshots=%d gaps=%d props=%d drops=%u\n", names[cl.id], cl.snapshots, cl.gaps,
                cl.state.props.count(), cl.state.props.spawns);
         const auto &p = cl.state.props;
         ok &= cl.snapshots > 0 && cl.updates > 0;
         ok &= cfg.initialProps == INITIAL_PROPS ? p.spawns > 0 && p.count() > INITIAL_PROPS
                                                 : p.count() == cfg.initialProps;
         for (int i = 0; i < p.count(); ++i)
         {
            const auto &pose = p.poses[i];
            ok &= p.present(i) && cl.ticks[i] && std::isfinite(pose.pos.dot(pose.pos)) &&
                  fabsf(pose.rot.dot(pose.rot) - 1) < .01f;
         }
      }
      printf("%s %s all16=%d human_kills=%d rtt_n=%zu p50=%.3f p95=%.3f p99=%.3f max=%.3f shot_n=%zu "
             "p50=%.3f p95=%.3f max=%.3f hit_n=%zu p50=%.3f p95=%.3f max=%.3f\n",
             names[cfg.lane], cfg.host ? "host" : "client", int(allJoined), duels, pings.count, pings.p(.5),
             pings.p(.95), pings.p(.99), pings.p(1), confirmations.count, confirmations.p(.5),
             confirmations.p(.95), confirmations.p(1), hitTimes.count, hitTimes.p(.5), hitTimes.p(.95),
             hitTimes.p(1));
      fflush(stdout);
      return ok || !cfg.autoPlay;
   }
};
} // namespace relay
