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
   Behavior behavior;
   const RelayRoom *room;
   fw_vec3_t previous, velocity;
   uint64_t since, ready;
   bool bit;
   fw_entity_id_t id;
   unsigned breed;
   fw_vec3_t feet, impact;
   float yaw;
   uint64_t struck;
   bool released;
   GibBurst burst;
} Burrling;

typedef struct
{
   FragmentWorld *physics;
   Burrling *animals;
} Habitat;

typedef struct
{
   Shift shift;
   Habitat *habitat;
   Arsenal arsenal;
   bool show_colliders, pacified;
   fw_post_shader_t collider_shader;
   const fw_animated_model_t *model[BURRLINGS];
   const fw_animation_clip_t *motion[BURRLINGS][BEHAVIORS], *burst[BURRLINGS];
   const fw_part_t *parts[BURRLINGS][GIB_MESHES];
} Station;

fw_game_module_t station_module(void);
