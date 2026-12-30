#pragma once
#include "station.h"

// Public value records for a complete offline authority baseline. Room links
// are stable indices; renderer, audio, navigation and allocation handles stay local.
typedef struct RogueRun
{
   fw_entity_id_t player, shot_target;
   unsigned room;
   fw_game_time_t time;
   RelayPhase phase;
   RelayUpgrade upgrade;
   int health;
   unsigned shots, hits;
   uint64_t next_shot, last_shot, hurt_until;
   float yaw, pitch;
   bool jump, pending_shot;
} RogueRun;
typedef struct RogueState
{
   RogueRun run;
   Scenery scenery;
   Loadout inventory;
   unsigned tickets, phone, shots;
   uint64_t notice_until;
   bool pacified;
} RogueState;
typedef struct RogueWarden
{
   fw_entity_id_t id;
   unsigned room;
   fw_vec3_t spawn;
   int health;
   uint64_t flash_until;
} RogueWarden;
typedef struct RogueMinion
{
   Behavior behavior, from_behavior;
   unsigned room;
   fw_vec3_t previous, velocity;
   uint64_t since, ready, from_since;
   bool bit;
   fw_entity_id_t id;
   unsigned breed;
   fw_vec3_t feet, impact;
   float yaw, previous_yaw;
   float stride, previous_stride, flight, previous_flight;
   WingMotion wing, previous_wing;
   uint64_t struck;
   bool released;
} RogueMinion;
typedef struct RogueBurst
{
   unsigned owner, variant, tick, count;
   bool has_ground;
   float ground;
} RogueBurst;
