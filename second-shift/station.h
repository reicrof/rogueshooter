#pragma once
#include "arsenal.h"
#include "fragments.h"

enum
{
   EYE_CREATURE = 200,
   BURRLINGS = 4,
   ROOSTS = 6
};
typedef enum
{
   WATCHING,
   CHASING,
   WINDUP,
   VAULT,
   LEAP,
   RECOVER,
   BEHAVIORS
} Behavior;
void pursuit_step(fw_game_t *game);
typedef struct
{
   Behavior behavior, from_behavior;
   const RelayRoom *room;
   fw_vec3_t previous, velocity;
   uint64_t since, ready, from_since;
   bool bit;
   fw_entity_id_t id;
   unsigned breed;
   fw_vec3_t feet, impact;
   float yaw, previous_yaw;
   float stride, previous_stride, flight, previous_flight;
   uint64_t struck;
   bool released;
} Burrling;

typedef struct
{
   fw_debris_t *physics;
   FragmentBurst effects[ROOSTS];
   Burrling *animals;
   fw_world_ref_t animal_records;
} Habitat;

// Host-owned so replacing the live map never loses the return point.
typedef struct
{
   RelayRun run;
   unsigned room, tickets, phone, rooms, wardens;
   bool paused, menu, colliders, quiet_use;
   fw_vec3_t position, velocity;
   Loadout kit;
   struct
   {
      bool visited, gate, reward;
   } doors[RELAY_ENTITY_CAPACITY];
   struct
   {
      int health;
      fw_vec3_t at, velocity;
      uint64_t flash;
   } guards[RELAY_ENTITY_CAPACITY];
   Burrling pack[ROOSTS];
} ReturnPoint;

typedef struct
{
   ReturnPoint saved;
   bool active, hidden;
   unsigned row, choice[6], map, formation;
   unsigned rings, bulls;
   float distance;
   const char *notice;
} Workshop;

bool workshop_event(fw_game_t *g, const fw_game_event_t *ev);
bool workshop_score(fw_game_t *g, fw_vec3_t eye, fw_vec3_t dir);
void workshop_overlay(fw_game_t *g);
void workshop_setup(fw_game_t *g);
#define SHED_MAP "assets/maps/test-shed.glb"

typedef struct
{
   Shift shift;
   Workshop lab;
   Habitat *habitat;
   Arsenal arsenal;
   bool show_colliders, pacified;
   GibRig rigs[BURRLINGS];
   const fw_animated_model_t *model[BURRLINGS];
   const fw_animation_clip_t *motion[BURRLINGS][BEHAVIORS], *burst[BURRLINGS];
   const fw_part_t *parts[BURRLINGS][GIB_MESHES];
} Station;

fw_game_module_t station_module(void);
