#define _GNU_SOURCE
#define DHOP_ENABLED
#define DHOP_IMPLEMENTATION
#include <dhop.h>
#include <fieldwork/network.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "lz4_report.h"

static uint64_t nanos(void)
{
   struct timespec t;
   clock_gettime(CLOCK_MONOTONIC, &t);
   return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

void lz4_record(void *user, const uint8_t *payload, size_t size)
{
   Lz4Report *r = user;
   uint8_t encoded[FW_NET_PAYLOAD + FW_NET_PAYLOAD / 255 + 16], decoded[FW_NET_PAYLOAD];
   if (!r || !payload || !size || size > FW_NET_PAYLOAD)
   {
      fputs("Invalid replication payload for LZ4 benchmark\n", stderr);
      abort();
   }
   uint64_t start = nanos();
   size_t n = dhop_lz4_encode(payload, encoded, size, sizeof(encoded));
   r->nanos += nanos() - start;
   if (!n || dhop_lz4_decode(encoded, decoded, n, sizeof(decoded)) != (int)size ||
       memcmp(decoded, payload, size))
   {
      fputs("DHOP LZ4 failed to reproduce the replication payload\n", stderr);
      abort();
   }

   // Independent blocks survive packet loss. Charge one mode byte even for raw fallback.
   r->packets++;
   r->compressed += n < size;
   r->raw += size;
   r->packed += 1 + (n < size ? n : size);
}

void lz4_print(const Lz4Report *r)
{
   printf("lz4 packets=%" PRIu64 " compressed=%" PRIu64 " raw=%" PRIu64 " packed=%" PRIu64
          " saved=%" PRId64 " saved_pct=%.2f encode_ns_per_packet=%.1f\n",
          r->packets, r->compressed, r->raw, r->packed, (int64_t)r->raw - (int64_t)r->packed,
          r->raw ? 100.0 * (1.0 - (double)r->packed / r->raw) : 0,
          r->packets ? (double)r->nanos / r->packets : 0);
}
