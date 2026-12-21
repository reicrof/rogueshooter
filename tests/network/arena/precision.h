#pragma once
#include <fieldwork/network.h>
#include <cstring>
#include <limits>
#include <stdexcept>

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

// The game and the TCP probe share the same big-endian IEEE representation.
struct FloatBlock
{
   fw_net_buffer_t bytes;
   FloatBlock(uint8_t *data, size_t size) : bytes{data, size, 0, false} {}
   void f32(float v) { fw_net_put(&bytes, bits<uint32_t>(v), 4); }
   void f64(double v) { fw_net_put(&bytes, bits<uint64_t>(v), 8); }
   float f32() { return bits<float>(uint32_t(fw_net_get(&bytes, 4))); }
   double f64() { return bits<double>(fw_net_get(&bytes, 8)); }
   void finish() const
   {
      if (!fw_net_done(bytes))
         throw std::length_error("invalid precision block");
   }
};
} // namespace relay
