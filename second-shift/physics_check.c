#include "fragments.h"
#include "fieldwork/map.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(test)                                                       \
   do                                                                       \
   {                                                                        \
      if (!(test))                                                          \
      {                                                                     \
         fprintf(stderr, "Physics check %d failed: %s\n", __LINE__, #test); \
         exit(1);                                                           \
      }                                                                     \
   } while (0)

static fw_map_collider_t box(fw_vec3_t center, fw_vec3_t size, const fw_map_collider_t *next)
{
   return (fw_map_collider_t){.center = center, .size = size, .next = next, .axes = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
}

static void load_rig(GibRig *rig, unsigned index, fw_alloc_t *assets)
{
   const char *names[] = {"Briar", "Ripsaw", "Hoarfrost", "Nightbloom"};
   char path[128];
   snprintf(path, sizeof path, "assets/burrlings/gibs/%s.glb", names[index]);
   FILE *file = fopen(path, "rb");
   REQUIRE(file && !fseek(file, 0, SEEK_END));
   long size = ftell(file);
   REQUIRE(size > 0 && !fseek(file, 0, SEEK_SET));
   void *bytes = fw_alloc_push_uninit(assets, size);
   REQUIRE(fread(bytes, 1, size, file) == (size_t)size && !fclose(file));
   const fw_part_colliders_t *parts, *solids[GIB_COUNT] = {0};
   unsigned n;
   const char *error = fw_part_decode_colliders(bytes, size, assets, &parts, &n);
   if (error)
      fprintf(stderr, "%s: %s\n", path, error);
   REQUIRE(!error && n == GIB_MESHES);
   for (unsigned i = 0; i < n; ++i)
      for (unsigned j = 0; j < GIB_COUNT; ++j)
         if (!strcmp(parts[i].name, gib_names[j]))
            solids[j] = &parts[i];
   REQUIRE(fragments_rig(rig, solids, gib_names));
}

int main(int argc, char **argv)
{
   bool trace = argc > 1 && !strcmp(argv[1], "--trace");
   bool inspect = argc < 3 || strcmp(argv[2], "--no-inspect");
   GibRig rigs[4];
   // Like the renderer's part library, retain cooked hulls while rigs refer to them.
   fw_alloc_t *assets = fw_alloc_create("rigs", 128u << 20, 0);
   for (unsigned i = 0; i < 4; ++i)
      load_rig(&rigs[i], i, assets);
   bool compound = argc > 1 && !strcmp(argv[1], "--compound");
   // The optional Blender comparison replaces Briar's two foreleg rigs.
   for (unsigned breed = 0; breed < 4; ++breed)
      for (unsigned j = 0; j < GIB_COUNT; ++j)
      {
         bool leg = !strncmp(gib_names[j], "Fore", 4);
         bool crown = !strncmp(gib_names[j], "Crown", 5);
         if ((!leg && !crown) || (compound && breed == 0 && leg))
            continue;
         const fw_shape_t *pair = rigs[breed].shapes[j];
         REQUIRE(rigs[breed].count[j] == 2);
         for (unsigned k = 0; k < 2; ++k)
            REQUIRE(pair[k].type == FW_COLLIDER_CAPSULE && pair[k].capsule.height > 2 * pair[k].capsule.radius);
      }
   if (compound)
   {
      REQUIRE(rigs[0].count[5] == 2);
      const fw_shape_t *parts = rigs[0].shapes[5];
      unsigned hull = parts[0].type == FW_COLLIDER_CONVEX ? 0 : 1;
      REQUIRE(parts[hull].type == FW_COLLIDER_CONVEX && fw_hull_vertices(parts[hull].convex.hull, NULL) == 12);
      REQUIRE(parts[1 - hull].type == FW_COLLIDER_CAPSULE && parts[1 - hull].capsule.height > .07f);
      REQUIRE(rigs[0].count[6] == 2);
      REQUIRE(rigs[0].shapes[6][0].type == FW_COLLIDER_BOX && rigs[0].shapes[6][1].type == FW_COLLIDER_BOX);
   }
   fw_vec3_t gravity = {0, -18, 0};
   fw_physics_memory_t before = fw_physics_memory();
   fw_map_collider_t floor = box(fw_vec3(0, -.1f, 0), fw_vec3(10, .2f, 10), NULL);
   fw_map_collider_t wall = box(fw_vec3(0, 1.5f, .42f), fw_vec3(10, 3, .2f), &floor);
   fw_map_collider_t ledge = box(fw_vec3(-1, .95f, 0), fw_vec3(2, .1f, 2), &wall);
   fw_debris_t *world = fragments_create(&ledge, gravity, 4);
   REQUIRE(world);
   FragmentBurst effects[4] = {0};
   for (unsigned i = 0; i < 4; ++i)
   {
      GibBurst *burst = &effects[i].visual;
      gibs_spawn_at(burst, i, fw_vec3(-.14f, 1, 0), 0, 1, fw_vec3(1.71f, .35f, 1.2f), 91 + i, rigs[i].pivot);
      REQUIRE(fragments_release(world, &effects[i], &rigs[i]));
      fw_debris_shape_t shapes[GIB_COUNT * FW_SHAPES_PER_BODY];
      unsigned expected = 0;
      for (unsigned j = 0; j < GIB_COUNT; ++j)
         expected += rigs[i].count[j];
      REQUIRE(fw_debris_stats(world).shapes == expected && fw_debris_stats(world).bodies == GIB_COUNT);
      if (inspect)
      {
         REQUIRE(fw_debris_shapes(world, effects[i].id, shapes, expected) == expected);
         unsigned spheres = 0;
         for (unsigned k = 0; k < expected; ++k)
         {
            unsigned j = shapes[k].key;
            REQUIRE(j < GIB_COUNT && shapes[k].child < rigs[i].count[j]);
            const fw_shape_t *s = &shapes[k].shape, *local = &rigs[i].shapes[j][shapes[k].child];
            REQUIRE(s->type == local->type);
            if (s->type == FW_COLLIDER_SPHERE)
            {
               ++spheres;
               REQUIRE(j == GIB_EYE && fabsf(s->radius - .0555f) < .002f);
            }
            else if (s->type == FW_COLLIDER_CONVEX)
            {
               REQUIRE(fw_hull_vertices(s->convex.hull, NULL) == fw_hull_vertices(local->convex.hull, NULL));
               REQUIRE(fabsf(s->convex.scale - local->convex.scale) < .00001f);
            }
            else if (s->type == FW_COLLIDER_CAPSULE)
            {
               REQUIRE(fabsf(s->capsule.radius - local->capsule.radius) < .00001f);
               REQUIRE(fabsf(s->capsule.height - local->capsule.height) < .00001f);
            }
            else
            {
               fw_vec3_t diff = fw_sub(s->size, local->size);
               REQUIRE(fw_dot(diff, diff) < 1.e-10f);
            }
         }
         REQUIRE(spheres == 1);
      }
      for (unsigned tick = 1; tick <= 2 * GIB_HZ; tick++)
      {
         fragments_step(world, gravity, effects, 4);
         REQUIRE(burst->tick == tick);
         unsigned n = inspect ? fw_debris_shapes(world, effects[i].id, shapes, expected) : 0;
         for (unsigned j = 0; j < GIB_COUNT; ++j)
         {
            Gib *g = &burst->pieces[j];
            fw_debris_sample_t sample = {0};
            bool alive = fw_debris_sample(world, effects[i].id, j, &sample);
            REQUIRE(alive == (tick < g->lifetime * GIB_HZ));
            REQUIRE(!alive || sample.age == tick * FRAGMENT_SUBSTEPS);
            if (trace && tick <= ceilf(g->lifetime * GIB_HZ))
            {
               fw_part_pose_t p = g->pose;
               printf(
                   "TRACE %u %u %u %u %d %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g\n",
                   i,
                   j,
                   tick,
                   (sample.first_static_contact + FRAGMENT_SUBSTEPS - 1) / FRAGMENT_SUBSTEPS,
                   !alive,
                   p.origin.x,
                   p.origin.y,
                   p.origin.z,
                   p.x.x,
                   p.x.y,
                   p.x.z,
                   p.y.x,
                   p.y.y,
                   p.y.z,
                   p.z.x,
                   p.z.y,
                   p.z.z);
            }
            unsigned children = 0;
            for (unsigned k = 0; k < n; ++k)
               if (shapes[k].key == j)
               {
                  const fw_shape_t *local = &rigs[i].shapes[j][shapes[k].child];
                  fw_vec3_t diff = fw_sub(fw_part_point(g->pose, local->center), shapes[k].shape.center);
                  REQUIRE(fw_dot(diff, diff) < 1.e-10f);
                  fw_vec3_t axis = local->axes[0];
                  if (fw_dot(axis, axis) == 0)
                     axis = fw_vec3(1, 0, 0);
                  fw_vec3_t x = fw_sub(fw_part_point(g->pose, axis), g->pose.origin);
                  REQUIRE(fw_dot(shapes[k].shape.axes[0], x) > .999f);
                  ++children;
               }
            REQUIRE(!inspect || children == (alive ? rigs[i].count[j] : 0));
            REQUIRE(fabsf(fw_dot(g->pose.y, g->pose.y) - 1) < .002f);
            REQUIRE(g->pose.origin.z < .33f && g->pose.origin.y > -.01f);
         }
      }
      unsigned wall_marks = 0, floor_marks = 0, fell = 0;
      for (unsigned j = 0; j < GIB_PIECES; j++)
      {
         fw_part_pose_t pose;
         REQUIRE(!gibs_pose(burst, j, &pose));
         Gib *g = &burst->pieces[j];
         if (j < GIB_COUNT && g->pose.origin.y < .17f)
            fell++;
         if (g->mesh == GIB_STAIN)
         {
            wall_marks += g->pose.z.z < .01f && g->pose.y.z < -.99f;
            floor_marks += g->pose.origin.y < .01f && g->pose.y.y > .99f;
         }
      }
      printf("Variant %u: %u pieces off ledge, %u wall and %u floor splashes\n", i, fell, wall_marks, floor_marks);
      REQUIRE(fell && wall_marks && floor_marks);
   }
   // The initial rotations of articulated pieces must survive the physics
   // handoff, including a half turn and rotations out of the yaw plane.
   GibBurst *b = &effects[0].visual;
   gibs_spawn_at(b, 0, fw_vec3(0, 2, 0), .66f, 0, (fw_vec3_t){0}, 42, rigs[0].pivot);
   b->pieces[0].pose = (fw_part_pose_t){.x = {0, 1, 0}, .y = {1, 0, 0}, .z = {0, 0, -1}};
   b->pieces[1].pose = (fw_part_pose_t){.x = {0, 0, 1}, .y = {1, 0, 0}, .z = {0, 1, 0}};
   REQUIRE(fragments_release(world, &effects[0], &rigs[0]));
   for (unsigned j = 0; j < GIB_COUNT; ++j)
   {
      fw_debris_sample_t sample;
      REQUIRE(fw_debris_sample(world, effects[0].id, j, &sample));
      fw_part_pose_t p = b->pieces[j].pose;
      REQUIRE(fw_dot(sample.current.x, p.x) > .99999f);
      REQUIRE(fw_dot(sample.current.y, p.y) > .99999f);
      REQUIRE(fw_dot(sample.current.z, p.z) > .99999f);
   }
   fw_debris_clear(world);
   // Isolate the eye to verify that it rebounds from a wall and the floor,
   // spins freely, and eventually rests at its radius.
   gibs_spawn_at(b, 0, fw_vec3(1, .3f, 0), 0, 0, fw_vec3(0, 0, 1.2f), 42, rigs[0].pivot);
   unsigned core = GIB_EYE;
   Gib *eye = b->pieces + core;
   for (unsigned i = 0; i < GIB_COUNT; i++)
      if (i != core)
         b->pieces[i].pose.origin.x = -2;
   REQUIRE(fragments_release(world, &effects[0], &rigs[0]));
   bool bounced = false, turned = false, down = false, reflected = false;
   for (unsigned tick = 0; tick < 200; tick++)
   {
      fragments_step(world, gravity, effects, 4);
      turned |= eye->pose.y.y < .96f;
      reflected |= eye->velocity.z < -.1f;
      down |= eye->velocity.y < -1;
      bounced |= down && eye->velocity.y > .1f;
   }
   REQUIRE(turned && reflected && bounced);
   REQUIRE(fabsf(eye->pose.origin.y - rigs[0].shapes[core][0].radius) < .006f);
   fw_debris_clear(world);
   fw_debris_step(world);
   REQUIRE(b->tick == 200);
   fw_debris_destroy(world);
   // Two overlapping lifetimes on an inclined deck. The oldest set expires
   // while the second still needs both gravity and the original slope.
   fw_map_collider_t slope = box(fw_vec3(0, 0, 0), fw_vec3(20, .2f, 20), NULL);
   slope.axes[0] = fw_vec3(.96f, .28f, 0);
   slope.axes[1] = fw_vec3(-.28f, .96f, 0);
   world = fragments_create(&slope, gravity, 4);
   memset(effects, 0, sizeof effects);
   for (unsigned i = 0; i < 2; ++i)
   {
      GibBurst *burst = &effects[i].visual;
      gibs_spawn_at(burst, i, fw_vec3(0, .25f, i * 3.f), .66f, 0, fw_vec3(0, 0, 0), 42, rigs[i].pivot);
      REQUIRE(fragments_release(world, &effects[i], &rigs[i]));
      for (unsigned step = 0; step < 140; step++)
         fragments_step(world, gravity, effects, 4);
      unsigned stains = 0;
      for (unsigned j = GIB_COUNT; j < GIB_PIECES; j++)
      {
         const Gib *g = burst->pieces + j;
         if (g->mesh != GIB_STAIN)
            continue;
         REQUIRE(fw_dot(g->pose.y, slope.axes[1]) > .999f);
         REQUIRE(fabsf(fw_dot(g->pose.origin, slope.axes[1]) - .101f) < .001f);
         ++stains;
      }
      REQUIRE(stains > 0);
      REQUIRE(fw_dot(burst->pieces[core].pose.origin, slope.axes[1]) > .14f);
   }
   REQUIRE(effects[0].visual.tick == 2 * GIB_HZ && effects[1].visual.tick == 140);
   fw_debris_destroy(world);
   // Saturating the scene leaves the shot accepted and the spray alive.
   world = fragments_create(&floor, gravity, 1);
   memset(effects, 0, sizeof effects);
   for (unsigned i = 0; i < 2; ++i)
   {
      gibs_spawn_at(&effects[i].visual, i, fw_vec3(0, 1, 0), 0, 0, (fw_vec3_t){0}, 17, rigs[i].pivot);
      REQUIRE(fragments_release(world, &effects[i], &rigs[i]) == (i == 0));
   }
   REQUIRE(!effects[1].id.value && fw_debris_stats(world).bodies == GIB_COUNT);
   fragments_step(world, gravity, effects, 2);
   fw_part_pose_t pose;
   REQUIRE(effects[1].visual.tick == 1 && !gibs_pose(&effects[1].visual, 0, &pose));
   REQUIRE(gibs_pose(&effects[1].visual, GIB_COUNT, &pose));
   fw_debris_destroy(world);
   fw_physics_memory_t after = fw_physics_memory();
   fw_alloc_release(assets);
   REQUIRE(after.allocations - before.allocations == after.frees - before.frees);
   puts("PASS  Pose handoff, free rotation, bounces, slopes, overlapping bursts, settling, expiry and cleanup");
}
