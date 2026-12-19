#pragma once
#include "fieldwork/parts.h"

// No renderer pointers in the simulation. One instance per destroyed creature.
enum
{
   GIB_EYE = 2,
   GIB_COUNT = 9,
   GIB_BLOOD = GIB_COUNT,
   GIB_SPARK,
   GIB_SPURT,
   GIB_STAIN,
   GIB_MESHES,
   GIB_DROPS = 144,
   GIB_RAYS = 16,
   GIB_JETS = 22,
   GIB_PIECES = GIB_COUNT + GIB_DROPS + GIB_RAYS + GIB_JETS,
   GIB_CAPACITY = GIB_PIECES + GIB_DROPS + GIB_JETS,
   GIB_HZ = 120
};
typedef struct
{
   fw_part_pose_t pose;
   fw_vec3_t velocity, axis;
   float spin, size, lifetime;
   unsigned mesh, hits, landed;
} Gib;
typedef struct
{
   Gib pieces[GIB_CAPACITY];
   unsigned variant, tick, count;
   float ground;
} GibBurst;
#ifdef __cplusplus
extern "C"
{
#endif
   extern const char *const gib_names[GIB_MESHES];

   // Release on the last frame of Burst. Feet and ground are in world metres,
   // yaw in radians. Extra velocity carries the hit direction through the pieces.
   void gibs_spawn(
       GibBurst *burst,
       unsigned variant,
       fw_vec3_t feet,
       float yaw,
       float ground,
       fw_vec3_t velocity,
       uint32_t seed);
   // Apply once, immediately after spawning and before physics registration.
   void gibs_scale(GibBurst *burst, fw_vec3_t feet, float scale);
   // Optional second fan of blood, added after scaling the primary pieces.
   void gibs_splash(GibBurst *burst, fw_vec3_t impulse, uint32_t seed);
   void gibs_step(GibBurst *burst);
   bool gibs_pose(const GibBurst *burst, unsigned piece, fw_part_pose_t *out);

   void gibs_spawn_at(GibBurst *burst, unsigned variant, fw_vec3_t feet, float yaw, float ground,
                      fw_vec3_t velocity, uint32_t seed, const fw_vec3_t pivots[GIB_COUNT]);

   // The game advances the solids with Fieldwork, sweeping the lighter spray against
   // the same scenery. The standalone study keeps its flat stage via gibs_step.
   typedef bool (*GibTrace)(void *world, fw_vec3_t from, fw_vec3_t to, fw_vec3_t *point, fw_vec3_t *normal);
   void gibs_step_spray(GibBurst *burst, fw_vec3_t gravity, GibTrace trace, void *world);
#ifdef __cplusplus
}
#endif
