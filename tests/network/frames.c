// Generate the same test workload on each CPU. These records are test data,
// independent of the engine's native checkpoint and replay layouts.
#include <arpa/inet.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fieldwork/random.h"
#include "weapon.h"

_Static_assert(sizeof(float) == 4 && FLT_RADIX == 2 && FLT_MANT_DIG == 24, "requires binary32 floats");

static void put32(unsigned char *out, uint32_t value)
{
   value = htonl(value);
   memcpy(out, &value, 4);
}

static void put64(unsigned char *out, uint64_t value)
{
   put32(out, (uint32_t)(value >> 32));
   put32(out + 4, (uint32_t)value);
}

static void put_float(unsigned char *out, float value)
{
   uint32_t bits;
   memcpy(&bits, &value, 4);
   put32(out, bits);
}

int main(int argc, char **argv)
{
   unsigned long seconds = argc > 1 ? strtoul(argv[1], NULL, 10) : 10;
   if (!seconds || seconds > 600) return 1;
   enum { ACTORS = 25, BYTES = 48 };
   fw_game_time_t clock = {.game_ticks = UINT32_MAX - 30u};
   fw_random_stream_t rng = fw_rng_stream(UINT64_C(0x8755432176532410), 7);
   wk_state_t guns[ACTORS];
   for (unsigned i = 0; i < ACTORS; ++i)
      if (!wk_equip(&guns[i], "shotgun", (wk_levels_t){{0}}))
         return 1;

   // Each full snapshot contains 25 records. The first
   // record also serves as a short message at the simulation rate.
   for (unsigned frame = 0; frame < seconds * FW_TICK_RATE; ++frame)
   {
      fw_game_time_step(&clock, false);
      for (unsigned i = 0; i < ACTORS; ++i)
      {
         fw_entity_id_t id = {.value = UINT64_C(0x89abcdef00000001) + i};
         wk_state_t *gun = &guns[i];
         wk_levels_t levels = {{(i + frame / 60) % 6, (i + frame / 90) % 6}};
         if (!wk_retarget(gun, levels, clock.game_ticks))
            return 1;
         wk_result_t event;
         bool fired = wk_begin(gun, clock.game_ticks, &event);
         unsigned char record[BYTES];
         memcpy(record, "FWN1", 4);
         put32(record + 4, frame);
         put64(record + 8, clock.game_ticks);
         put64(record + 16, id.value);
         put32(record + 24, gun->recipe);
         uint16_t duration = htons(gun->action_ticks);
         memcpy(record + 28, &duration, 2);
         record[30] = gun->action_form;
         record[31] = fired;
         put_float(record + 32, fw_rng_unit(&rng) * 128.f - 64.f);
         put_float(record + 36, fw_rng_unit(&rng) * 32.f - 16.f);
         put_float(record + 40, fw_rng_unit(&rng) * 128.f - 64.f);
         put32(record + 44, fw_rng_u32(&rng));
         if (fwrite(record, 1, BYTES, stdout) != BYTES)
            return 1;
      }
   }
   return fflush(stdout) != 0;
}
