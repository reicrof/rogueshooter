#pragma once
#include "burrlings/gibs.h"
#include "fieldwork/debris.h"

// A fast fragment can move several capsule diameters in one spray tick.
enum
{
   FRAGMENT_SUBSTEPS = 4,
   FRAGMENT_HZ = FRAGMENT_SUBSTEPS * GIB_HZ
};

// Only the nine solid visuals participate. Effects keep their own lifetimes.
typedef struct
{
   fw_vec3_t pivot[GIB_COUNT];
   fw_shape_t shapes[GIB_COUNT][FW_SHAPES_PER_BODY];
   unsigned count[GIB_COUNT];
} GibRig;

typedef struct
{
   GibBurst visual;
   fw_debris_burst_id_t id;
   bool active;
} FragmentBurst;

enum
{
   SAIL_L,
   SAIL_R,
   WING_HEART = GIB_EYE,
   MAW_L,
   MAW_R,
   SICKLE_L,
   SICKLE_R,
   WING_MASK,
   ABDOMEN
};
extern const char *const ragwing_names[GIB_COUNT];
bool fragments_rig(GibRig *rig, const fw_part_colliders_t *parts[GIB_COUNT], const char *const names[GIB_COUNT]);
fw_debris_t *fragments_create(const struct fw_map_collider_t *map, fw_vec3_t gravity, unsigned slots);
bool fragments_release(fw_debris_t *scene, FragmentBurst *effect, const GibRig *rig, float yaw);
void fragments_step(fw_debris_t *scene, fw_vec3_t gravity, FragmentBurst *effects, unsigned count);
