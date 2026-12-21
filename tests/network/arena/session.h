#pragma once
#include "wire.h"
#include "motion.h"
#include <chrono>
#include <cstdio>
#include <deque>
#include <vector>
#include <mutex>
#include <atomic>
#include <poll.h>
#include <fcntl.h>

namespace relay
{
using Clock = std::chrono::steady_clock;
inline double seconds()
{
   return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}
struct Config
{
   sockaddr_in local{}, other{};
   uint64_t key = 0;
   bool host = false, autoPlay = false, headless = false, watch = false;
   int lane = 0, duration = 0;
   std::string capture;
};
struct View
{
   LocalMotion local{};
   RemoteMotion remote{};
   float median = 0, tail = 0, confirmation = 0, hitMs = 0, peerRtt = 0;
   int peers = 0, gaps = 0;
};
struct Shared
{
   std::mutex mutex;
   Input controls{};
   bool held = false;
   View view{};
   std::atomic<bool> running{true};
};
enum Kind
{
   COMMAND = 1,
   PONG,
   STATE,
   SHOT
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
};
struct Socket
{
   int fd = -1;
   void open(sockaddr_in addr)
   {
      fd = bound(addr, SOCK_DGRAM);
      check(fcntl(fd, F_SETFL, O_NONBLOCK), "nonblocking UDP");
      int size = 512 * 1024;
      setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &size, sizeof size);
   }
   ~Socket()
   {
      if (fd >= 0)
         close(fd);
   }
   void sendTo(const sockaddr_in &to, const Writer &w)
   {
      if (sendto(fd, w.data, w.n, 0, (const sockaddr *)&to, sizeof to) < 0 && errno != EAGAIN &&
          errno != ENOBUFS && errno != EHOSTUNREACH && errno != ENETUNREACH)
         check(-1, "UDP send");
   }
};
struct Server
{
   Socket socket;
   World world;
   sockaddr_in dest[N]{};
   Input commands[N]{};
   uint32_t lastSeen[N]{}, packets[N]{};
   float rtt[2]{};
   bool tap[N]{};
   int online = 0;
   void receive(const Config &cfg, Reader in, sockaddr_in src)
   {
      int kind, id;
      Input c;
      if (!in.header(cfg.key, kind, id, c.seq) || kind != COMMAND)
         return;
      bool local = id % 2 == cfg.lane;
      if (src.sin_addr.s_addr != (local ? cfg.local : cfg.other).sin_addr.s_addr)
         return;
      if (dest[id].sin_port && dest[id].sin_port != src.sin_port && world.now.tick - lastSeen[id] < 120)
         return;
      float ping = in.f32();
      if (!in.input(c) || !(ping >= 0 && ping < 60000))
         return;
      if (id < 2)
      {
         Writer w;
         w.header(cfg.key, PONG, id, c.seq);
         socket.sendTo(src, w);
         rtt[id] = ping;
      }
      if (dest[id].sin_port == src.sin_port && c.seq <= commands[id].seq)
         return;
      dest[id] = src;
      lastSeen[id] = world.now.tick;
      packets[id]++;
      tap[id] |= c.fire && !commands[id].fire;
      commands[id] = c;
   }
   void step(const Config &cfg)
   {
      online = 0;
      Input batch[N];
      for (int i = 0; i < N; i++)
      {
         if (world.now.tick - lastSeen[i] > 120)
         {
            dest[i] = {};
            commands[i] = {};
         }
         if (dest[i].sin_port)
            online++;
         batch[i] = commands[i];
         batch[i].fire |= tap[i];
         tap[i] = false;
         if (world.now.tick - lastSeen[i] > holdTicks)
         {
            batch[i].fire = false;
            batch[i].f = batch[i].r = 0;
         }
      }
      world.step(batch);
      const auto &s = world.now;
      for (int i = 0; i < N; i++)
      {
         if (!dest[i].sin_port)
            continue;
         if (i < 2 && s.a[i].shot == s.tick)
         {
            Writer result;
            result.header(cfg.key, SHOT, i, s.a[i].shotSeq);
            socket.sendTo(dest[i], result);
         }
         if (s.tick % snapshotTicks)
            continue;
         Writer w;
         w.header(cfg.key, STATE, i, commands[i].seq);
         w.u8(online);
         w.f32(rtt[1 - i % 2]);
         w.snapshot(s);
         socket.sendTo(dest[i], w);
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
struct Client
{
   Socket socket;
   Brain brain{};
   Frame state{};
   int id = 0, snapshots = 0, gaps = 0;
   void init(int lane, const Config &cfg)
   {
      id = lane;
      brain.rng = fw_rng_stream(149, id);
      brain.turn = angle(V{} - spawnPoints[id]);
      sockaddr_in ip = cfg.local;
      ip.sin_port = 0;
      socket.open(ip);
   }
};
struct Session
{
   Config cfg;
   Shared &shared;
   Server server;
   Client clients[N / 2];
   View view{};
   Samples pings, confirmations, hitTimes;
   uint32_t seq = 0, confirmed = 0;
   Input pending[256]{};
   double sent[256]{};
   sockaddr_in target;
   double start = 0;
   bool allJoined = false;
   int duels = 0;
   Session(const Config &c, Shared &s) : cfg(c), shared(s)
   {
      target = cfg.host ? cfg.local : cfg.other;
      if (cfg.host)
         server.socket.open(cfg.local);
      for (int i = 0; i < N / 2; i++)
         clients[i].init(2 * i + cfg.lane, cfg);
   }
   void confirm(uint32_t ack)
   {
      if (!ack || ack <= confirmed || seq - ack >= 256)
         return;
      confirmed = ack;
      double elapsed = seconds() - sent[ack % 256];
      confirmations.add(elapsed);
      view.confirmation = float(elapsed * 1000);
   }
   void receive(Client &cl, Reader in, sockaddr_in src)
   {
      if (src.sin_addr.s_addr != target.sin_addr.s_addr || src.sin_port != target.sin_port)
         return;
      int kind, id;
      uint32_t ack;
      if (!in.header(cfg.key, kind, id, ack) || id != cl.id || ack > seq)
         return;
      if (kind == PONG && id < 2 && !in.left && seq - ack < 256)
      {
         pings.add(seconds() - sent[ack % 256]);
         return;
      }
      if (kind == SHOT && id < 2 && !in.left)
      {
         confirm(ack);
         return;
      }
      if (kind != STATE)
         return;
      int online = in.u8();
      float remote = in.f32();
      Frame s;
      if (!in.snapshot(s) || s.tick <= cl.state.tick || !(remote >= 0 && remote < 60000) || online > N)
         return;
      if (cl.state.tick)
         cl.gaps += int((s.tick - cl.state.tick) / snapshotTicks) - 1;
      cl.snapshots++;
      if (id < 2)
      {
         if (online == N)
            allJoined = true;
         const auto &a = s.a[id];
         if (a.kills != cl.state.a[id].kills && a.victim == 1 - id)
            duels++;
         // Only time the hit when its actual firing sequence is still in the snapshot.
         if (a.hit && a.hit != cl.state.a[id].hit && a.hit == a.shot && seq - a.shotSeq < 256)
         {
            double elapsed = seconds() - sent[a.shotSeq % 256];
            hitTimes.add(elapsed);
            view.hitMs = float(elapsed * 1000);
         }
         confirm(a.shotSeq);
         double now = seconds();
         view.local.reconcile(cl.state.a[id], a, seq, ack, s.tick, pending, now);
         view.remote.push(s, now);
         view.gaps = cl.gaps;
         view.peers = online;
         view.peerRtt = remote;
         std::lock_guard<std::mutex> lock(shared.mutex);
         shared.view = view;
      }
      cl.state = s;
   }
   void send(double due)
   {
      seq++;
      if (seq % 15 == 0)
      {
         view.median = pings.p(.50f, 300);
         view.tail = pings.p(.95f, 300);
      }
      for (auto &cl : clients)
      {
         Input c;
         if (cl.id >= 2 || cfg.autoPlay)
         {
            c = cl.brain.think(cl.id, cl.state, seq, cl.id < 2 && seq < 300);
         }
         else
         {
            std::lock_guard<std::mutex> lock(shared.mutex);
            c = shared.controls;
            c.fire |= shared.held;
            shared.controls.fire = false;
            c.seq = seq;
         }
         if (cl.id < 2)
         {
            pending[seq % 256] = c;
            sent[seq % 256] = seconds();
            if (cl.state.a[cl.id].health)
               view.local.advance(c, due);
            std::lock_guard<std::mutex> lock(shared.mutex);
            shared.view.local = view.local;
         }
         Writer w;
         w.header(cfg.key, COMMAND, cl.id, seq);
         w.f32(view.median);
         w.input(c);
         cl.socket.sendTo(target, w);
      }
   }
   void pump(int timeout)
   {
      pollfd fds[1 + N / 2]{};
      fds[0] = {server.socket.fd, POLLIN, 0};
      for (int i = 0; i < N / 2; i++)
         fds[i + 1] = {clients[i].socket.fd, POLLIN, 0};
      int n = poll(fds, 1 + N / 2, timeout);
      if (n < 0 && errno != EINTR)
         check(n, "poll");
      if (n <= 0)
         return;
      for (int i = 0; i <= N / 2; i++)
         if (fds[i].revents & POLLIN)
         {
            for (int k = 0; k < 256; k++)
            {
               uint8_t data[1201];
               sockaddr_in src{};
               socklen_t len = sizeof src;
               int bytes = recvfrom(fds[i].fd, data, sizeof data, 0, (sockaddr *)&src, &len);
               if (bytes < 0)
                  break;
               Reader in{data, bytes};
               if (!i)
                  server.receive(cfg, in, src);
               else
                  receive(clients[i - 1], in, src);
            }
         }
   }
   bool run()
   {
      double due = start = seconds();
      double lastLog = start;
      printf("%s %s UDP %d\n", names[cfg.lane], cfg.host ? "hosting" : "joining", ntohs(target.sin_port));
      fflush(stdout);
      while (shared.running)
      {
         double now = seconds();
         if (cfg.duration && now - start >= cfg.duration)
            break;
         if (now >= due)
         {
            // The SSH launcher owns the remote window. Exit if its pipe closes.
            if (cfg.watch)
            {
               pollfd life{STDIN_FILENO, POLLIN, 0};
               if (poll(&life, 1, 0) > 0)
                  break;
            }
            send(due);
            if (cfg.host)
            {
               pump(0);
               server.step(cfg);
            }
            due += 1. / FW_TICK_RATE;
            if (now - due > .15)
               due = now;
            if (now - lastLog >= 5)
            {
               printf("t=%.0f peers=%d snapshots=%d gaps=%d RTT_ms=%.2f p95=%.2f shot_ms=%.2f\n", now - start,
                      view.peers, clients[0].snapshots, view.gaps, view.median, view.tail, view.confirmation);
               fflush(stdout);
               lastLog = now;
            }
         }
         pump(std::max(0, int(ceil((due - seconds()) * 1000))));
      }
      shared.running = false;
      if (cfg.host)
         server.report();
      bool ok = allJoined && confirmations.count > 0;
      for (auto &cl : clients)
      {
         printf("%s snapshots=%d gaps=%d\n", names[cl.id], cl.snapshots, cl.gaps);
         ok &= cl.snapshots > 0;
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
