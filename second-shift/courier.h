#pragma once
#include "fieldwork/renderer.h"
#include "fieldwork/memory.h"

enum
{
   WREN,
   KESTREL,
   SHRIKE,
   OSPREY,
   COURIER_FRAMES
};
enum
{
   CAPACITY_FITTING = 1,
   LONG_BARREL = 2,
   FITTING = 4,
   FITTED = 7
};

// Player-owned state. The three fitting types are independent. Capacity may have multiple ranks.
typedef struct
{
   unsigned stage, fitted;
} WeaponBuild;
typedef struct
{
   const char *name, *kit;
   unsigned rounds, extra, damage, cycle, reload;
   float spread, weight, recoil;
} FrameSpec;

FrameSpec courier_spec(WeaponBuild c);

typedef struct
{
   const fw_part_t *body, *action, *mag[2], *tube[2], *kit;
   fw_vec3_t grip, support, hold[2], tip[2], exit;
} CourierArt;

typedef struct
{
   fw_parts_t parts;
   fw_vec3_t grip, support, mag, muzzle;
} CourierPose;

bool courier_bind(CourierArt frames[COURIER_FRAMES], fw_renderer_t *renderer);
CourierPose courier_pose(
    const CourierArt *art,
    WeaponBuild c,
    fw_part_pose_t root,
    float rack,
    float pull,
    float arc,
    fw_alloc_t *frame);

// The two part libraries follow the same part and child socket naming rules.
const fw_part_t *frame_piece(const fw_part_library_t *lib, const char *name, const char *suffix);
bool frame_contact(const fw_part_t *part, const char *suffix, fw_vec3_t *out);
