#pragma once
#include "courier.h"

enum
{
   PILGRIM,
   MARSHAL,
   OUTRIDER,
   FRONTIER_FRAMES,
   MAX_CYLINDERS = 4,
   SECOND_CHAMBER = 1u << 3,
   THIRD_CHAMBER = 1u << 4,
   CYLINDER_BITS = CAPACITY_FITTING | SECOND_CHAMBER | THIRD_CHAMBER
};

typedef struct
{
   const fw_part_t *body, *action, *hammer, *trigger, *crane, *lever, *kit;
   const fw_part_t *drum[MAX_CYLINDERS], *tube[2], *spent;
   const fw_part_t *rounds[MAX_CYLINDERS], *loader[MAX_CYLINDERS];
   const fw_part_t *gate, *round;
   fw_vec3_t port, eject, round_hold;
   fw_vec3_t grip, support, hinge, hammer_pin, trigger_pin, lever_pin;
   fw_vec3_t tip[2], axis[MAX_CYLINDERS], chamber[MAX_CYLINDERS], hold[MAX_CYLINDERS];
} FrontierArt;

typedef struct
{
   fw_parts_t parts;
   fw_part_pose_t hand;
   fw_vec3_t support, load, muzzle;
   float cock, stroke;
} FrontierPose;

// Handgun inspection and Outrider reload landmarks on the 60 Hz game clock.
enum
{
   INSPECT_OPEN = 9,
   INSPECT_CLOSE = 91,
   GATE_IN = 13,
   GATE_FEED = 29,
   GATE_SEAT = 19,
   GATE_OUT = 12
};
static inline unsigned cylinder_rank(WeaponBuild c)
{
   return __builtin_popcount(c.fitted & CYLINDER_BITS);
}
static inline unsigned cylinder_fittings(unsigned rank)
{
   const unsigned masks[] = {0, CAPACITY_FITTING, CAPACITY_FITTING | SECOND_CHAMBER, CYLINDER_BITS};
   return masks[rank];
}
float frontier_feed_phase(float elapsed, float duration);
FrameSpec frontier_spec(WeaponBuild c);
bool frontier_bind(FrontierArt frames[FRONTIER_FRAMES], fw_renderer_t *renderer);
FrontierPose frontier_pose(
    const FrontierArt *art,
    WeaponBuild c,
    fw_part_pose_t root,
    unsigned ammo,
    float cycle,
    float reload,
    float inspect_open,
    fw_alloc_t *frame);
