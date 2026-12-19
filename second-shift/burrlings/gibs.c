#include "gibs.h"
#include <assert.h>
#include <stddef.h>

const char *const gib_names[GIB_MESHES] = {
   "CrownL", "CrownR", "Eye", "FangL", "FangR", "ForeL", "ForeR", "Husk0", "Husk1", "Blood", "Spark", "Spurt", "Stain"};

#ifdef GIB_STUDY
typedef struct
{
   fw_vec3_t pivot;
   unsigned count;
   fw_vec3_t points[48];
} Shape;
#include "gib_shapes.inc"

void gibs_spawn(GibBurst *b, unsigned variant, fw_vec3_t feet, float yaw, float ground, fw_vec3_t velocity, uint32_t seed)
{
   assert(variant < 4);
   fw_vec3_t pivots[GIB_COUNT];
   for (unsigned i = 0; i < GIB_COUNT; ++i)
      pivots[i] = geometry[variant][i].pivot;
   gibs_spawn_at(b, variant, feet, yaw, ground, velocity, seed, pivots);
}
#endif

static float random01(uint32_t *seed)
{
   *seed = 1664525u * *seed + 1013904223u;
   return (*seed >> 8) * (1.f / 16777216.f);
}
static fw_vec3_t cross(fw_vec3_t a, fw_vec3_t b)
{
   return fw_vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static fw_vec3_t normal(fw_vec3_t v)
{
   float n = fw_dot(v, v);
   return n > 1e-12f ? fw_scale(v, 1.f / sqrtf(n)) : fw_vec3(0, 1, 0);
}
static fw_vec3_t rotate(fw_vec3_t v, fw_vec3_t axis, float theta)
{
   float c = cosf(theta);
   return fw_add(
       fw_add(fw_scale(v, c), fw_scale(cross(axis, v), sinf(theta))), fw_scale(axis, (1 - c) * fw_dot(axis, v)));
}
static float ease(float v)
{
   v = fminf(1, fmaxf(0, v));
   return v * v * (3 - 2 * v);
}
#ifdef GIB_STUDY
// Measure along world down after rotation. A long twig can tip onto an
// endpoint without resting a whole bounding sphere above the platform.
static float support(const GibBurst *burst, const Gib *g)
{
   if (g->mesh >= GIB_COUNT)
      return g->size;
   const Shape *s = &geometry[burst->variant][g->mesh];
   fw_vec3_t down = fw_vec3(-g->pose.x.y, -g->pose.y.y, -g->pose.z.y);
   float height = 0;
   for (unsigned i = 0; i < s->count; i++)
      height = fmaxf(height, fw_dot(down, s->points[i]));
   return height * g->size;
}
#else
// Only the standalone flat-stage study approximates support from vertices.
// In the game solids are posed by Fieldwork and only spray uses advance().
static float support(const GibBurst *burst, const Gib *g)
{
   (void)burst;
   return g->size;
}
#endif

void gibs_scale(GibBurst *b, fw_vec3_t feet, float scale)
{
   for (unsigned i = 0; i < b->count; ++i)
   {
      Gib *g = &b->pieces[i];
      g->pose.origin = fw_lerp(feet, g->pose.origin, scale);
      g->size *= i < GIB_COUNT ? scale : sqrtf(scale);
   }
}

void gibs_spawn_at(
    GibBurst *b,
    unsigned variant,
    fw_vec3_t feet,
    float yaw,
    float ground,
    fw_vec3_t velocity,
    uint32_t seed,
    const fw_vec3_t pivots[GIB_COUNT])
{
#ifdef GIB_STUDY
   assert(variant < 4);
#endif
   float fan = 6.2831853f * ((seed * 2654435761u) >> 8) / 16777216.f;
   *b = (GibBurst){.variant = variant, .ground = ground, .count = GIB_PIECES};
   fw_vec3_t center = fw_add(feet, fw_vec3(0, .095f, 0));
   for (unsigned i = 0; i < b->count; i++)
   {
      Gib *g = b->pieces + i;
      g->mesh = i < GIB_COUNT                          ? i
                : i < GIB_COUNT + GIB_DROPS            ? GIB_BLOOD
                : i < GIB_COUNT + GIB_DROPS + GIB_RAYS ? GIB_SPARK
                                                       : GIB_SPURT;
      g->pose = fw_part_identity();
      g->pose.x = fw_vec3(cosf(yaw), 0, -sinf(yaw));
      g->pose.z = fw_vec3(sinf(yaw), 0, cosf(yaw));
      float az = yaw + i * 2.399963f + random01(&seed) * .65f;
      float elev = 2 * random01(&seed) - 1;
      float ring = sqrtf(1 - elev * elev);
      g->axis = fw_vec3(ring * cosf(az), elev, ring * sinf(az));
      g->spin = 8 + 17 * random01(&seed);
      float speed, lift;
      if (i < GIB_COUNT)
      {
         g->pose.origin = feet;
         g->pose.origin = fw_part_point(g->pose, pivots[i]);
         fw_vec3_t arm = fw_sub(g->pose.origin, center);
         az = atan2f(arm.x, arm.z) + .94f * (random01(&seed) - .5f);
         speed = .48f + .67f * random01(&seed);
         lift = .56f + 1.12f * random01(&seed) + 4 * arm.y;
         g->size = 1;
         g->lifetime = 1.38f + .48f * random01(&seed);
         if (i == GIB_EYE)
         {
            // A readable, heavier core comes out in front of the shell.
            az = yaw + .61f;
            speed = .513f;
            lift = 1.64f;
            g->axis = normal(fw_vec3(.21f, .58f, 1));
            g->spin = 4.3f;
            g->lifetime = 1.96f;
         }
      }
      else
      {
         // Several drops share each jet direction but travel at different
         // speeds. This makes tapered fans instead of a uniform sphere.
         bool spark = g->mesh == GIB_SPARK, jet = g->mesh == GIB_SPURT;
         unsigned ray = (i - GIB_COUNT) % GIB_JETS;
         float twist = (seed >> 24) / 255.f;
         az = yaw + fan + ray * 2.399963f + .27f * (twist - .5f);
         float variation = random01(&seed);
         float power = .57f + 1.69f * variation;
         if (jet)
            power = 1.09f + .86f * variation;
         speed = power * (.63f + .36f * fabsf(cosf(3.1f * ray + .3f)));
         lift = (.83f + .98f * sinf(5.27f * ray + .51f * fan)) * (.55f + .51f * power) + .56f * (random01(&seed) - .5f);
         if (ray % 4 == 1)
            lift = -.16f - random01(&seed) * 1.13f;
         g->pose.origin = fw_add(center, fw_scale(g->axis, .009f + .035f * random01(&seed)));
         g->size = (jet ? .0095f : .0025f) + random01(&seed) * (jet ? .0115f : .0083f);
         g->lifetime = 1.51f + .48f * random01(&seed);
         if (spark)
         {
            speed = 2.1f + 2.7f * random01(&seed);
            lift = -.85f + random01(&seed) * 4.8f;
            g->size = .0018f + .0015f * random01(&seed);
            g->lifetime = .087f + .087f * random01(&seed);
         }
      }
      g->velocity = fw_add(velocity, fw_vec3(sinf(az) * speed, lift, cosf(az) * speed));
   }
}

// A thin sheet of fast blood tears into uneven streamers across the impact
// direction. Give each jet its own speed and let smaller drops overtake it.
void gibs_splash(GibBurst *b, fw_vec3_t impulse, uint32_t seed)
{
   assert(b->count == GIB_PIECES);
   fw_vec3_t center = b->pieces[GIB_EYE].pose.origin;
   fw_vec3_t forward = normal(impulse);
   fw_vec3_t up = fabsf(forward.y) < .95f ? fw_vec3(0, 1, 0) : fw_vec3(1, 0, 0);
   fw_vec3_t side = normal(cross(up, forward));
   float phase = 6.2831853f * random01(&seed);
   for (unsigned j = 0; j < GIB_JETS; ++j)
   {
      float angle = phase + j * 2.399963f + .35f * random01(&seed);
      fw_vec3_t ray = rotate(side, forward, angle);
      ray = fw_add(ray, fw_scale(forward, .95f * random01(&seed) - .53f));
      float speed = 7 + 8 * random01(&seed);
      for (unsigned k = j; k < GIB_DROPS + GIB_JETS; k += GIB_JETS)
      {
         bool jet = k < GIB_JETS;
         Gib *g = &b->pieces[b->count++];
         fw_vec3_t jitter = b->pieces[GIB_COUNT + k].axis;
         g->mesh = jet ? GIB_SPURT : GIB_BLOOD;
         g->pose.origin = fw_add(center, fw_scale(ray, .05f));
         g->spin = random01(&seed) * 6.2831853f;
         g->size = jet ? .010f + .018f * random01(&seed) : .003f + .011f * random01(&seed);
         g->lifetime = .24f + .22f * random01(&seed);
         float power = speed * (jet ? .84f : .48f + .89f * random01(&seed));
         g->velocity = fw_add(impulse, fw_add(fw_scale(ray, power), fw_scale(jitter, 1.6f)));
      }
   }
}

static void advance(GibBurst *b, fw_vec3_t gravity, GibTrace trace, void *world)
{
   const float dt = 1.f / GIB_HZ;
   ++b->tick;
   for (unsigned i = trace ? GIB_COUNT : 0; i < b->count; i++)
   {
      Gib *g = &b->pieces[i];
      if (g->hits >= 4 || b->tick * dt > g->lifetime)
         continue;
      fw_part_pose_t *p = &g->pose;
      if (i >= GIB_COUNT)
      {
         // Air resistance slows the spray before the heavier fragments.
         float drag = i >= GIB_PIECES ? .92f : g->mesh == GIB_SPARK ? .995f : .988f;
         g->velocity = fw_scale(g->velocity, drag);
      }
      else
      {
         float a = g->spin * dt;
         p->x = rotate(p->x, g->axis, a);
         p->y = rotate(p->y, g->axis, a);
         p->z = rotate(p->z, g->axis, a);
      }
      fw_vec3_t from = p->origin, n = fw_vec3(0, 1, 0);
      g->velocity = fw_add(g->velocity, fw_scale(gravity, dt));
      p->origin = fw_add(from, fw_scale(g->velocity, dt));
      if (trace)
      {
         if (!trace(world, from, p->origin, &p->origin, &n))
            continue;
      }
      else
      {
         float floor = b->ground + support(b, g);
         if (p->origin.y >= floor)
            continue;
         p->origin.y = floor;
         if (g->velocity.y >= 0)
            continue;
         if (i >= GIB_COUNT)
            p->origin.y = b->ground;
      }

      if (i >= GIB_COUNT)
      {
         // Lay the long axis of a substantial drop along its approach
         // projected onto the struck surface, including vertical walls.
         if (g->mesh == GIB_SPARK || g->size < .0078f || fw_dot(n, n) < .5f)
            g->lifetime = 0;
         else
         {
            fw_vec3_t side = cross(n, g->velocity);
            if (fw_dot(side, side) < 1e-8f)
               side = cross(n, fabsf(n.z) < .9f ? fw_vec3(0, 0, 1) : fw_vec3(1, 0, 0));
            p->origin = fw_add(p->origin, fw_scale(n, .0008f + i * .000004f));
            p->y = n;
            p->x = normal(side);
            p->z = cross(p->x, n);
            g->mesh = GIB_STAIN;
            g->landed = b->tick;
            g->size *= 2.42f;
         }
         g->hits = 4;
      }
      else
      {
         g->velocity = fw_scale(g->velocity, .55f);
         g->velocity.y *= i == GIB_EYE ? -.91f : -.65f;
         g->spin *= -.44f;
         if (++g->hits >= 4 || g->velocity.y < .135f)
         {
            g->hits = 4;
            g->velocity = fw_vec3(0, 0, 0);
            g->spin = 0;
         }
      }
   }
}

#ifdef GIB_STUDY
void gibs_step(GibBurst *b)
{
   advance(b, fw_vec3(0, -9.81f, 0), NULL, NULL);
}

#endif

void gibs_step_spray(GibBurst *b, fw_vec3_t gravity, GibTrace trace, void *world)
{
   assert(trace);
   advance(b, gravity, trace, world);
}

bool gibs_pose(const GibBurst *b, unsigned i, fw_part_pose_t *out)
{
   const Gib *g = &b->pieces[i];
   float t = b->tick / (float)GIB_HZ;
   *out = g->pose;
   float scale = g->size * ease((g->lifetime - t) / fminf(g->lifetime * .64f + .0001f, .32f));
   if (scale < .00005f)
      return false;
   float stretch = 1;
   if (g->mesh == GIB_STAIN)
   {
      float spread = .21f + .79f * ease((b->tick - g->landed) / 8.f);
      out->x = fw_scale(out->x, scale * spread);
      out->z = fw_scale(out->z, scale * spread * 1.52f);
      out->y = fw_scale(out->y, .001f);
      return true;
   }
   if (i >= GIB_COUNT)
   {
      out->y = normal(g->velocity);
      fw_vec3_t across = fabsf(out->y.x) < .9f ? fw_vec3(1, 0, 0) : fw_vec3(0, 0, 1);
      out->z = normal(cross(across, out->y));
      out->x = cross(out->y, out->z);
      stretch = g->mesh == GIB_SPARK ? 14.f : 1 + (g->mesh == GIB_SPURT ? 6.31f : 1.87f) * (1 - ease(t / .32f));
      if (i >= GIB_PIECES)
      {
         out->x = rotate(out->x, out->y, g->spin);
         out->z = cross(out->x, out->y);
         stretch = 1 + (g->mesh == GIB_SPURT ? 7.f : 1.35f) * (1 - ease(t / .105f));
      }
      else if (g->mesh == GIB_SPURT)
         stretch *= .33f + .67f * ease(t / .068f);
      if (out->y.y < 0)
         stretch = fminf(stretch, (out->origin.y - b->ground) / scale);
   }
   if (g->hits)
      out->origin.y -= support(b, g) * (1 - scale / g->size);
   out->x = fw_scale(out->x, scale);
   out->y = fw_scale(out->y, scale * stretch);
   out->z = fw_scale(out->z, scale);
   return true;
}
