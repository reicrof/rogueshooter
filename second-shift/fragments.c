#include "fragments.h"
#include <string.h>

// Slot 2 is the heavy, spherical core in both rigs.
const char *const ragwing_names[GIB_COUNT] =
    {"SailL", "SailR", "Heart", "MawL", "MawR", "SickleL", "SickleR", "Mask", "Abdomen"};

bool fragments_rig(GibRig *rig, const fw_part_colliders_t *parts[GIB_COUNT], const char *const names[GIB_COUNT])
{
   for (unsigned i = 0; i < GIB_COUNT; ++i)
   {
      const fw_part_colliders_t *p = parts[i];
      if (!p || strcmp(p->name, names[i]) || p->count > FW_SHAPES_PER_BODY)
         return false;
      rig->pivot[i] = p->placement.origin;
      if (p->count)
      {
         rig->count[i] = p->count;
         memcpy(rig->shapes[i], p->shapes, p->count * sizeof(*p->shapes));
         continue;
      }
      bool eye = i == GIB_EYE;
      rig->count[i] = 1;
      if (!fw_collider_fit(rig->shapes[i], eye ? FW_COLLIDER_SPHERE : FW_COLLIDER_BOX, p->min, p->max, eye ? 1 : .87f))
         return false;
   }
   return true;
}

fw_debris_t *fragments_create(const struct fw_map_collider_t *map, fw_vec3_t gravity, unsigned slots)
{
   fw_debris_t *scene = fw_debris_create((fw_debris_config_t){
       .gravity = gravity,
       .hz = FRAGMENT_HZ,
       .iterations = 5,
       .units_per_meter = 16,
       .max_bursts = slots,
       .max_bodies = slots * GIB_COUNT,
       .max_shapes = slots * GIB_COUNT * FW_SHAPES_PER_BODY,
       .max_static = FW_DEBRIS_MAX_STATIC});
   if (!fw_debris_add_map(scene, map, (fw_vec3_t){0}, .63f))
   {
      fw_debris_destroy(scene);
      return NULL;
   }
   return scene;
}

// Convert the pose's unit basis columns to the axis-angle used by Fieldwork.
// Each row is proportional to the same quaternion (x,y,z,w). Take the largest
// diagonal to avoid losing the axis on poses near a half turn.
static void set_rotation(fw_debris_body_t *body, const fw_part_pose_t *p)
{
   fw_vec3_t x = p->x, y = p->y, z = p->z;
   const float q[4][4] = {
       {1 + x.x - y.y - z.z, x.y + y.x, x.z + z.x, y.z - z.y},
       {x.y + y.x, 1 - x.x + y.y - z.z, y.z + z.y, z.x - x.z},
       {x.z + z.x, y.z + z.y, 1 - x.x - y.y + z.z, x.y - y.x},
       {y.z - z.y, z.x - x.z, x.y - y.x, 1 + x.x + y.y + z.z}};
   unsigned k = 0;
   for (unsigned i = 1; i < 4; ++i)
      if (q[i][i] > q[k][k])
         k = i;
   fw_vec3_t v = fw_vec3(q[k][0], q[k][1], q[k][2]);
   float n = sqrtf(fw_dot(v, v));
   if (n > 1e-6f)
   {
      body->axis = fw_scale(v, 1 / n);
      body->angle = 2 * atan2f(n, q[k][3]);
   }
}

bool fragments_release(fw_debris_t *scene, FragmentBurst *effect, const GibRig *rig)
{
   fw_debris_body_t bodies[GIB_COUNT];
   fw_shape_t shapes[GIB_COUNT][FW_SHAPES_PER_BODY];
   GibBurst *burst = &effect->visual;
   burst->ground = -INFINITY;
   effect->active = true;
   for (unsigned i = 0; i < GIB_COUNT; ++i)
   {
      const Gib *g = &burst->pieces[i];
      for (unsigned j = 0; j < rig->count[i]; ++j)
      {
         fw_shape_t *s = &shapes[i][j];
         *s = rig->shapes[i][j];
         s->center = fw_scale(s->center, g->size);
         if (s->type == FW_COLLIDER_SPHERE)
            s->radius *= g->size;
         else if (s->type == FW_COLLIDER_CAPSULE)
         {
            s->capsule.radius *= g->size;
            s->capsule.height *= g->size;
         }
         else if (s->type == FW_COLLIDER_CONVEX)
            s->convex.scale = (s->convex.scale ? s->convex.scale : 1) * g->size;
         else
            s->size = fw_scale(s->size, g->size);
      }
      bodies[i] = (fw_debris_body_t){
          .key = i,
          .position = g->pose.origin,
          .spin = fw_scale(g->axis, g->spin),
          .velocity = g->velocity,
          .shapes = shapes[i],
          .shape_count = rig->count[i],
          .angular_damping = .68f,
          .restitution = i == GIB_EYE ? .55f : .32f,
          .friction = i == GIB_EYE ? .36f : .75f,
          .lifetime = FRAGMENT_SUBSTEPS * (unsigned)ceilf(g->lifetime * GIB_HZ)};
      set_rotation(&bodies[i], &g->pose);
   }
   if (fw_debris_spawn(scene, bodies, GIB_COUNT, FRAGMENT_HZ / 10, &effect->id) == FW_DEBRIS_OK)
      return true;
   // Capacity should only affect the solids. Preserve the spray and gameplay.
   for (unsigned i = 0; i < GIB_COUNT; ++i)
      burst->pieces[i].lifetime = 0;
   return false;
}

static bool sweep(void *scene, fw_vec3_t from, fw_vec3_t to, fw_vec3_t *point, fw_vec3_t *normal)
{
   fw_debris_hit_t hit;
   if (!fw_debris_trace_static(scene, from, to, &hit))
      return false;
   *point = hit.position;
   *normal = hit.normal;
   return true;
}

void fragments_step(fw_debris_t *scene, fw_vec3_t gravity, FragmentBurst *effects, unsigned count)
{
   for (unsigned step = 0; step < FRAGMENT_SUBSTEPS; ++step)
      fw_debris_step(scene);
   for (unsigned i = 0; i < count; ++i)
   {
      FragmentBurst *effect = &effects[i];
      if (!effect->active)
         continue;
      GibBurst *burst = &effect->visual;
      gibs_step_spray(burst, gravity, sweep, scene);
      for (unsigned j = 0; effect->id.value && j < GIB_COUNT; ++j)
      {
         fw_debris_sample_t sample;
         if (!fw_debris_sample(scene, effect->id, j, &sample))
            continue;
         Gib *g = &burst->pieces[j];
         fw_debris_pose_t p = sample.current;
         // Let wing and jaw flex relax after separation.
         g->pose = (fw_part_pose_t){p.origin, p.x, p.y, p.z, {.85f * g->pose.weights[0]}};
         g->velocity = sample.velocity;
      }
      effect->active = burst->tick < 2 * GIB_HZ;
   }
}
