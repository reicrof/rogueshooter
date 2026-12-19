#include "fragments.h"
#include "fieldwork/map.h"
#include <stdio.h>
#include <stdlib.h>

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

int main(void)
{
   fw_physics_memory_t before = fw_physics_memory();
   fw_map_collider_t floor = box(fw_vec3(0, -.1f, 0), fw_vec3(10, .2f, 10), NULL);
   fw_map_collider_t wall = box(fw_vec3(0, 1.5f, .42f), fw_vec3(10, 3, .2f), &floor);
   fw_map_collider_t ledge = box(fw_vec3(-1, .95f, 0), fw_vec3(2, .1f, 2), &wall);
   FragmentWorld *world = fragments_create(&ledge, fw_vec3(0, -18, 0));
   GibBurst burst[4];
   for (unsigned i = 0; i < 4; ++i)
   {
      gibs_spawn(&burst[i], i, fw_vec3(-.14f, 1, 0), 0, 1, fw_vec3(1.71f, .35f, 1.2f), 91 + i);
      fragments_release(world, &burst[i], 0);
      unsigned spheres = 0;
      FragmentCollider c;
      for (unsigned j = 0; j < GIB_COUNT; j++)
      {
         fw_vec3_t size;
         REQUIRE(fragment_collider(world, &burst[i], j, &c));
         REQUIRE(gib_bounds(i, j, &size) == c.sphere);
         spheres += c.sphere;
         fw_vec3_t expected = c.sphere ? fw_vec3(size.x, size.x, size.x) : fw_scale(size, .87f);
         fw_vec3_t diff = fw_sub(fw_scale(c.half_size, 2), expected);
         REQUIRE(fw_dot(diff, diff) < 1.e-10f);
      }
      REQUIRE(spheres == 1 && !fragment_collider(world, &burst[i], GIB_BLOOD, &c));
      for (unsigned tick = 1; tick <= 2 * GIB_HZ; tick++)
      {
         fragments_step(world);
         REQUIRE(burst[i].tick == tick);
         for (unsigned j = 0; j < GIB_COUNT; ++j)
         {
            Gib *g = &burst[i].pieces[j];
            bool alive = fragment_collider(world, &burst[i], j, &c);
            REQUIRE(alive == (tick < g->lifetime * GIB_HZ));
            if (alive)
            {
               fw_vec3_t delta = fw_sub(g->pose.origin, c.pose.origin);
               REQUIRE(fw_dot(delta, delta) < 1.e-10f);
               REQUIRE(fw_dot(c.pose.x, g->pose.x) > .999f && fw_dot(c.pose.y, g->pose.y) > .999f);
            }
            REQUIRE(fabsf(fw_dot(g->pose.y, g->pose.y) - 1) < .002f);
            REQUIRE(g->pose.origin.z < .33f && g->pose.origin.y > -.01f);
         }
      }
      unsigned wall_marks = 0, floor_marks = 0, fell = 0;
      for (unsigned j = 0; j < GIB_PIECES; j++)
      {
         fw_part_pose_t pose;
         REQUIRE(!gibs_pose(&burst[i], j, &pose));
         Gib *g = &burst[i].pieces[j];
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
   // Isolate the eye to verify that it rebounds from a wall and the floor,
   // spins freely, and eventually rests at its radius.
   GibBurst *b = &burst[0];
   gibs_spawn(b, 0, fw_vec3(1, .3f, 0), 0, 0, fw_vec3(0, 0, 1.2f), 42);
   fw_vec3_t size;
   unsigned core = 0;
   while (core < GIB_COUNT && !gib_bounds(0, core, &size))
      core++;
   REQUIRE(core < GIB_COUNT);
   Gib *eye = b->pieces + core;
   for (unsigned i = 0; i < GIB_COUNT; i++)
      if (i != core)
         b->pieces[i].pose.origin.x = -2;
   fragments_release(world, b, 0);
   bool bounced = false, turned = false, down = false, reflected = false;
   for (unsigned tick = 0; tick < 200; tick++)
   {
      fragments_step(world);
      turned |= eye->pose.y.y < .96f;
      reflected |= eye->velocity.z < -.1f;
      down |= eye->velocity.y < -1;
      bounced |= down && eye->velocity.y > .1f;
   }
   REQUIRE(turned && reflected && bounced);
   REQUIRE(fabsf(eye->pose.origin.y - size.x * .5f) < .006f);
   fragments_clear(world);
   fragments_step(world);
   REQUIRE(b->tick == 200);
   fragments_destroy(world);
   // Two overlapping lifetimes on an inclined deck. The oldest set expires
   // while the second still needs both gravity and the original slope.
   fw_map_collider_t slope = box(fw_vec3(0, 0, 0), fw_vec3(20, .2f, 20), NULL);
   slope.axes[0] = fw_vec3(.96f, .28f, 0);
   slope.axes[1] = fw_vec3(-.28f, .96f, 0);
   world = fragments_create(&slope, fw_vec3(0, -18, 0));
   for (unsigned i = 0; i < 2; ++i)
   {
      gibs_spawn(&burst[i], i, fw_vec3(0, .25f, i * 3.f), .66f, 0, fw_vec3(0, 0, 0), 42);
      fragments_release(world, &burst[i], .66f);
      for (unsigned step = 0; step < 140; step++)
         fragments_step(world);
      unsigned stains = 0;
      for (unsigned j = GIB_COUNT; j < GIB_PIECES; j++)
      {
         const Gib *g = burst[i].pieces + j;
         if (g->mesh != GIB_STAIN)
            continue;
         REQUIRE(fw_dot(g->pose.y, slope.axes[1]) > .999f);
         REQUIRE(fabsf(fw_dot(g->pose.origin, slope.axes[1]) - .101f) < .001f);
         ++stains;
      }
      REQUIRE(stains > 0);
      REQUIRE(fw_dot(burst[i].pieces[core].pose.origin, slope.axes[1]) > .14f);
   }
   REQUIRE(burst[0].tick == 2 * GIB_HZ && burst[1].tick == 140);
   fragments_destroy(world);
   fw_physics_memory_t after = fw_physics_memory();
   REQUIRE(after.allocations - before.allocations == after.frees - before.frees);
   puts("PASS  Free rotation, bounces, slopes, overlapping bursts, settling, expiry and cleanup");
}
