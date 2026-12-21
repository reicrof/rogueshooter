#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Zero-initialize per run. The observer measures plaintext without changing the wire.
typedef struct Lz4Report
{
   uint64_t packets, compressed, raw, packed, nanos;
} Lz4Report;

void lz4_record(void *user, const uint8_t *payload, size_t size);
void lz4_print(const Lz4Report *report);

#ifdef __cplusplus
}
#endif
