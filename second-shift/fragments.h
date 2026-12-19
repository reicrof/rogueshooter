#pragma once
#include "burrlings/gibs.h"

typedef struct FragmentWorld FragmentWorld;
struct fw_map_collider_t;
typedef struct
{
   fw_part_pose_t pose;
   fw_vec3_t half_size;
   bool sphere;
} FragmentCollider;

#ifdef __cplusplus
extern "C"
{
#endif
   FragmentWorld *fragments_create(const struct fw_map_collider_t *map, fw_vec3_t gravity);
   void fragments_destroy(FragmentWorld *world);
   void fragments_clear(FragmentWorld *world);
   // Burst storage belongs to the caller and must survive until expiry or clear.
   void fragments_release(FragmentWorld *world, GibBurst *burst, float yaw);
   void fragments_step(FragmentWorld *world);
   // Read a live solver shape. Part meshes shrink independently near expiry.
   bool fragment_collider(const FragmentWorld *world, const GibBurst *burst, unsigned piece, FragmentCollider *out);
#ifdef __cplusplus
}
#endif
