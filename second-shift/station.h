#pragma once
#include "shift.h"
#include "fragments.h"

enum
{
   BURRLINGS = 4, ROOSTS = 6
};
typedef struct
{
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
   fw_vec3_t aim;
   bool show_colliders;
   fw_post_shader_t collider_shader;
   const fw_animated_model_t *model[BURRLINGS];
   const fw_animation_clip_t *watch[BURRLINGS], *burst[BURRLINGS];
   const fw_part_t *parts[BURRLINGS][GIB_MESHES];
} Station;

fw_game_module_t station_module(void);
