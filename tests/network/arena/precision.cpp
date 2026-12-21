#include "precision.h"
#include "world.h"
#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <csignal>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
using namespace relay;

static sockaddr_in address(const char *ip, int port)
{
   sockaddr_in s{};
   s.sin_family = AF_INET;
   s.sin_port = htons(port);
   if (inet_pton(AF_INET, ip, &s.sin_addr) != 1)
      throw std::runtime_error("expected IPv4 address");
   return s;
}
static void check(int code, const char *op)
{
   if (code < 0)
      throw std::runtime_error(std::string(op) + ": " + strerror(errno));
}
static int bound(sockaddr_in addr)
{
   int fd = socket(AF_INET, SOCK_STREAM, 0);
   check(fd, "socket");
   check(bind(fd, (sockaddr *)&addr, sizeof addr), "bind");
   return fd;
}

// Compare decoded bits to a locally generated reference, including NaN payloads.
// Then compare computations independently of the serialization check.
struct Delta
{
   int different = 0;
   double maximum = 0;
   void add(float here, float there)
   {
      if (!std::isfinite(here) || !std::isfinite(there))
         throw std::runtime_error("nonfinite trajectory");
      different += bits<uint32_t>(here) != bits<uint32_t>(there);
      maximum = std::max(maximum, fabs(double(here) - there));
   }
};
static int probe(int fd, bool host)
{
   timeval timeout{8, 0};
   check(setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout), "receive timeout");
   check(setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout), "send timeout");
   uint8_t outgoing[1200], incoming[sizeof outgoing];
   auto exchange = [&](const FloatBlock &w)
   {
      if (w.bytes.bad)
         throw std::length_error("precision block overflow");
      size_t size = w.bytes.pos;
      for (int pass = 0; pass < 2; pass++)
      {
         bool sending = (pass == int(host));
         size_t n = 0;
         while (n < size)
         {
            ssize_t k = sending ? send(fd, w.bytes.data + n, size - n, 0) : recv(fd, incoming + n, size - n, 0);
            check(k, "exchange");
            if (!k)
               throw std::runtime_error("early disconnect");
            n += k;
         }
      }
      return FloatBlock(incoming, size);
   };
   const uint32_t edges32[] = {0,          0x80000000, 1,          0x80000001, 0x007fffff,
                               0x00800000, 0x7f7fffff, 0xff7fffff, 0x7f800000, 0xff800000,
                               0x7fc12345, 0x7f800001, 0x3dcccccd};
   const uint64_t edges64[] = {0,
                               0x8000000000000000ull,
                               1,
                               0x8000000000000001ull,
                               0xfffffffffffffull,
                               0x10000000000000ull,
                               0x7fefffffffffffffull,
                               0xffefffffffffffffull,
                               0x7ff0000000000000ull,
                               0xfff0000000000000ull,
                               0x7ff8123456789abcull,
                               0x7ff0000000000001ull,
                               0x3fb999999999999aull};
   fw_random_stream_t rng = fw_rng_stream(149, 101);
   int bad32 = 0, bad64 = 0;
   for (int i = 0; i < 1024; ++i)
   {
      FloatBlock out(outgoing, sizeof outgoing);
      uint32_t f[64];
      uint64_t d[64];
      for (int j = 0; j < 64; j++)
      {
         bool edge = i == 0 && j < 13;
         f[j] = edge ? edges32[j] : fw_rng_u32(&rng);
         if (edge)
            d[j] = edges64[j];
         else
         {
            d[j] = uint64_t(fw_rng_u32(&rng)) << 32;
            d[j] |= fw_rng_u32(&rng);
         }
         out.f32(bits<float>(f[j]));
         out.f64(bits<double>(d[j]));
      }
      auto in = exchange(out);
      for (int j = 0; j < 64; j++)
      {
         bad32 += bits<uint32_t>(in.f32()) != f[j];
         bad64 += bits<uint64_t>(in.f64()) != d[j];
      }
      in.finish();
   }
   V p{};
   Delta direction, position;
   for (int i = 0; i < 600; i++)
   {
      FloatBlock out(outgoing, sizeof outgoing);
      // 36,000 60 Hz steps. Curving inputs exercise trig, normalization,
      // accumulation and the same wall collisions as the live clients.
      for (int j = 0; j < 60; j++)
      {
         int tick = i * 60 + j;
         Input c;
         c.yaw = ((tick * 7) % 4096 - 2048) * .0015f;
         c.f = 1;
         c.r = (tick / 240) % 2 ? .65f : -.65f;
         V dir = forward(c.yaw);
         move(p, c);
         out.f32(dir.x);
         out.f32(dir.z);
         out.f32(p.x);
         out.f32(p.z);
      }
      FloatBlock here(outgoing, out.bytes.pos), there = exchange(out);
      for (int j = 0; j < 240; j++)
         (j % 4 < 2 ? direction : position).add(here.f32(), there.f32());
      here.finish();
      there.finish();
   }
   printf("binary32_errors=%d/65536 binary64_errors=%d/65536 direction_different=%d/72000 max_abs=%.10g "
          "position_different=%d/72000 max_axis_m=%.10g\n",
          bad32, bad64, direction.different, direction.maximum, position.different, position.maximum);
   return (bad32 || bad64) ? 1 : 0;
}
int main(int argc, char **argv)
try
{
   if (argc != 5)
      return 2;
   signal(SIGPIPE, SIG_IGN);
   bool host = std::string(argv[1]) == "host";
   int port = atoi(argv[4]);
   sockaddr_in peer = address(argv[3], port);
   int fd = bound(address(argv[2], host ? port : 0));
   if (host)
   {
      check(listen(fd, 1), "listen");
      puts("READY");
      fflush(stdout);
      pollfd p{fd, POLLIN, 0};
      if (poll(&p, 1, 12000) != 1)
         throw std::runtime_error("no peer");
      sockaddr_in from{};
      socklen_t len = sizeof from;
      int client = accept(fd, (sockaddr *)&from, &len);
      check(client, "accept");
      close(fd);
      fd = client;
      if (from.sin_addr.s_addr != peer.sin_addr.s_addr)
         throw std::runtime_error("unexpected peer");
   }
   else
      check(connect(fd, (sockaddr *)&peer, sizeof peer), "connect");
   int result = probe(fd, host);
   close(fd);
   return result;
}
catch (std::exception &e)
{
   fprintf(stderr, "%s\n", e.what());
   return 2;
}
