#pragma once
#include "relay/relay.h"
#include "weapon.h"

typedef enum
{
   SECOND_SHIFT,
   SALTWORKS,
   KILN_ROW,
   NIGHT_MAIL,
   DISTRICTS
} District;

typedef struct
{
   District district;
   fw_vec3_t phone, repair, track;
} Scenery;

typedef struct
{
   // Relay owns the controller, map, sensors, combat, audio and menus.
   Relay relay;
   Scenery scenery;
   fw_post_shader_t print, smooth;
   const fw_part_t *electric, *coat, *boot;
   bool custom;  // The playable station supplies its own arsenal.
   bool quiet_use;
   wk_art_t carbine;
   wk_state_t gun;
   unsigned shots;
   RelayUpgrade upgrade;
   unsigned tickets;
   enum
   {
      IDLE_PHONE,
      CALL_PLACED,
      CALL_USED
   } phone;
   uint64_t notice_until;
   const char *notice;
} Shift;

fw_game_module_t shift_module(void);
fw_game_config_t shift_config(void);
#define SHIFT_MAP "assets/maps/second-shift.glb"
