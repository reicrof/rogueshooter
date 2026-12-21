#pragma once
#include "world.h"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>
#include <string>

namespace relay
{
static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559);
template <class D, class S> D bits(S s)
{
   static_assert(sizeof(D) == sizeof(S));
   D d;
   memcpy(&d, &s, sizeof(d));
   return d;
}
// No host layout or padding on the network.
struct Writer
{
   uint8_t data[1200];
   int n = 0;
   void u8(uint8_t v)
   {
      if (n >= 1200)
         throw std::length_error("packet overflow");
      data[n++] = v;
   }
   void u16(uint16_t v)
   {
      u8(v >> 8);
      u8(v);
   }
   void u32(uint32_t v)
   {
      u16(v >> 16);
      u16(v);
   }
   void u64(uint64_t v)
   {
      u32(v >> 32);
      u32(v);
   }
   void f32(float v) { u32(bits<uint32_t>(v)); }
   void f64(double v) { u64(bits<uint64_t>(v)); }
   void header(uint64_t token, int type, int id, uint32_t seq)
   {
      u32(0x52313439);
      u64(token);
      u8(type);
      u8(id);
      u32(seq);
   }
   void input(const Input &c)
   {
      u32(c.view);
      f32(c.yaw);
      f32(c.pitch);
      f32(c.f);
      f32(c.r);
      u8(c.fire);
      u8(c.active);
   }
   void snapshot(const Frame &s)
   {
      u32(s.tick);
      for (auto &a : s.a)
      {
         f32(a.pos.x);
         f32(a.pos.z);
         f32(a.yaw);
         f32(a.pitch);
         u32(a.shot);
         u32(a.hit);
         u32(a.hurt);
         u32(a.shotSeq);
         u16(a.kills);
         u16(a.deaths);
         u8(a.health);
         u8(a.dead);
         u8(a.shield);
         u8(a.attacker);
         u8(a.victim);
         u8(a.active);
      }
   }
};
struct Reader
{
   const uint8_t *data;
   int left;
   uint8_t u8()
   {
      if (--left < 0)
         return 0;
      return *data++;
   }
   uint16_t u16()
   {
      unsigned v = u8();
      return (v << 8) | u8();
   }
   uint32_t u32()
   {
      uint32_t v = u16();
      return (v << 16) | u16();
   }
   uint64_t u64()
   {
      uint64_t v = u32();
      return (v << 32) | u32();
   }
   float f32() { return bits<float>(u32()); }
   double f64() { return bits<double>(u64()); }
   bool header(uint64_t token, int &type, int &id, uint32_t &seq)
   {
      if (u32() != 0x52313439 || u64() != token)
         return false;
      type = u8();
      id = u8();
      seq = u32();
      return left >= 0 && id < N && seq;
   }
   bool input(Input &c)
   {
      c.view = u32();
      c.yaw = f32();
      c.pitch = f32();
      c.f = f32();
      c.r = f32();
      c.fire = u8();
      c.active = u8();
      return !left && fabsf(c.yaw) <= 8 && fabsf(c.pitch) <= 1.2f && fabsf(c.f) <= 1 && fabsf(c.r) <= 1;
   }
   bool snapshot(Frame &s)
   {
      s.tick = u32();
      for (auto &a : s.a)
      {
         a.pos = {f32(), f32()};
         a.yaw = f32();
         a.pitch = f32();
         a.shot = u32();
         a.hit = u32();
         a.hurt = u32();
         a.shotSeq = u32();
         a.kills = u16();
         a.deaths = u16();
         a.health = u8();
         a.dead = u8();
         a.shield = u8();
         a.attacker = u8();
         a.victim = u8();
         a.active = u8();
         if (!(fabsf(a.pos.x) <= WALL && fabsf(a.pos.z) <= WALL && fabsf(a.yaw) <= 8 &&
               fabsf(a.pitch) <= 1.2f) ||
             (a.attacker >= N && a.attacker != 255) || (a.victim >= N && a.victim != 255) || a.health > 100)
            return false;
      }
      return !left && s.tick;
   }
};
inline sockaddr_in address(const char *ip, int port)
{
   sockaddr_in s{};
   s.sin_family = AF_INET;
   s.sin_port = htons(port);
   if (inet_pton(AF_INET, ip, &s.sin_addr) != 1)
      throw std::runtime_error("expected IPv4 address");
   return s;
}
inline void check(int code, const char *op)
{
   if (code < 0)
      throw std::runtime_error(std::string(op) + ": " + strerror(errno));
}
inline int bound(sockaddr_in addr, int type)
{
   int fd = socket(AF_INET, type, 0);
   check(fd, "socket");
   check(bind(fd, (sockaddr *)&addr, sizeof addr), "bind");
   return fd;
}
} // namespace relay
