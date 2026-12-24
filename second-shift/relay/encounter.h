#pragma once

#include "fieldwork/game.h"

typedef enum RelayPhase
{
   FIGHT,
   FIND_CORE,
   FIT_CORE,
   ADVANCE,
   EXTRACTION,
   ESCAPED,
   DOWN
} RelayPhase;

typedef enum RelayUpgrade
{
   STOCK,
   OVERCHARGE,
   QUICK_CYCLE
} RelayUpgrade;

typedef enum RoomReward
{
   NO_REWARD,
   CORE_REWARD,
   EXIT_REWARD
} RoomReward;

typedef struct RelayRoom
{
   char name[48];
   fw_box_geometry_t entry, gate, reward;
   RoomReward reward_kind;

   fw_entity_id_t gate_id, reward_id;
   unsigned living;
   bool visited, at_entry, at_reward;
} RelayRoom;

typedef struct Warden
{
   fw_entity_id_t id;
   fw_nav_agent_t *agent;
   RelayRoom *room;
   fw_vec3_t spawn;
   int health;
   uint64_t flash_until;
} Warden;

enum
{
   RELAY_PILOT = 16,
   RELAY_WARDEN,
   RELAY_BULKHEAD,
   RELAY_ENTRY_SENSOR,
   RELAY_REWARD_SENSOR,
   RELAY_ENTITY_CAPACITY = 512
};

typedef struct RelayLevel
{
   fw_vec3_t player_spawn;
   float player_yaw;
   RelayRoom *rooms, *start, *exit;
   unsigned room_count;
   Warden *wardens;
   unsigned warden_count;
} RelayLevel;

typedef struct RelayRun
{
   fw_entity_group_id_t group;
   fw_entity_id_t player;
   RelayRoom *room;

   fw_game_time_t time;
   RelayPhase phase;
   RelayUpgrade upgrade;
   int health;
   unsigned shots, hits;
   uint64_t next_shot, last_shot, hurt_until;
   float yaw, pitch;
   bool jump, pending_shot;
   fw_entity_id_t shot_target;
} RelayRun;

typedef struct RelayEncounter
{
   fw_entity_registry_t *entities;
   fw_physics_t *world;
   fw_map_placement_t map;
   RelayLevel level;
   RelayRun run;
} RelayEncounter;

bool relay_read_level(RelayLevel *level, const fw_map_asset_t *asset, fw_alloc_t *arena);
bool relay_populate(RelayEncounter *encounter, uint64_t seed, fw_entity_id_t player, fw_nav_mesh_t *navigation);
void relay_trigger(RelayEncounter *encounter, const fw_physics_contact_t *contact);
void relay_upgrade(RelayEncounter *encounter, RelayUpgrade upgrade);
bool relay_shoot(RelayEncounter *encounter, fw_entity_id_t target);
bool relay_defeat(RelayEncounter *encounter, Warden *warden);
void relay_advance(RelayEncounter *encounter);
void relay_draw(const RelayEncounter *encounter, const fw_scene_context_t *ctx, fw_scene_draw_t *scene);
void relay_review(fw_game_t *g, fw_map_review_t *review);
fw_entity_id_t relay_target(const RelayEncounter *encounter, fw_alloc_t *frame, const fw_view_t *view,
                            const fw_scene_draw_t *scene, fw_surface_hit_t *wall);
static inline unsigned relay_fire_interval(RelayUpgrade upgrade)
{
   return upgrade == QUICK_CYCLE ? FW_TICKS_MS(117) : FW_TICKS_MS(233);
}
