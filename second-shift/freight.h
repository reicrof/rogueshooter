#pragma once
#include "relay/relay.h"

enum
{
   STATION_FREIGHT = 201,
   FREIGHT_MAX = 64
};
typedef enum
{
   CRATE,
   DRUM,
   REEL,
   TOOLBOX,
   STOCK_TYPES
} Stock;
typedef struct
{
   Stock type;
   fw_entity_id_t id;
} Cargo;

typedef struct
{
   Cargo *items;
   fw_world_ref_t records;
   fw_vec3_t bases[FREIGHT_MAX];
   const fw_hull_t *hulls[STOCK_TYPES];
   unsigned count;
} Freight;

typedef struct
{
   Stock type;
   fw_body_pose_t pose;
   fw_vec3_t velocity, spin;
} CargoSave;

bool freight_load(fw_game_t *g);
bool freight_read(Freight *f, fw_game_map_t *map);
bool freight_spawn(Freight *f, RelayEncounter *e, const CargoSave *saved);
void freight_save(const Freight *f, fw_game_t *g, CargoSave *saved);
unsigned freight_draw(
    const fw_scene_context_t *ctx,
    fw_part_batch_t *parts,
    fw_rigid_batch_t *pick,
    fw_scene_draw_t *scene,
    fw_light_t *lights);
void freight_push(RelayEncounter *e, const Cargo *cargo, fw_vec3_t dir, float speed);
void freight_blast(fw_game_t *g, fw_vec3_t center, float radius);
