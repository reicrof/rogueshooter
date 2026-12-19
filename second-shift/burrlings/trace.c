// Exercise the live simulation at 120 Hz. Dump its poses for the portable
// GLB version, with the creature at the origin and a flat floor at y=0.
#include "gibs.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

int main(int argc, char **argv)
{
   if (argc != 2)
      return 2;
   unsigned breed = (unsigned)atoi(argv[1]);
   assert(breed < 4);
   GibBurst sim, copy;
   fw_vec3_t zero = fw_vec3(0, 0, 0);
   fw_vec3_t impulse = fw_vec3(.058f, .03f, -.117f);
   gibs_spawn(&sim, breed, zero, 0, 0, impulse, 1219 + 43 * breed);
   gibs_spawn(&copy, breed, zero, 0, 0, impulse, 1219 + 43 * breed);
   unsigned max_marks = 0;
   printf("%d\n", GIB_PIECES);
   for (unsigned tick = 0; tick <= GIB_HZ * 2; tick++)
   {
      unsigned marks = 0, active = 0;
      for (unsigned i = 0; i < GIB_PIECES; i++)
      {
         const Gib *g = &sim.pieces[i];
         fw_part_pose_t p, reference;
         bool visible = gibs_pose(&sim, i, &p);
         assert(visible == gibs_pose(&copy, i, &reference));
         assert(!memcmp(&p, &reference, sizeof(p)));
         assert(g->mesh < GIB_MESHES);
         if (visible)
         {
            active++;
            assert(p.origin.y >= -.0001f);
            for (int j = 0; j < 3; j++)
            {
               fw_vec3_t axis = ((fw_vec3_t[]){p.x, p.y, p.z})[j];
               assert(fw_dot(axis, axis) > 1.e-10f);
            }
            if (g->mesh == GIB_STAIN)
            {
               marks++;
               assert(p.origin.y < .002f);
            }
         }
         if (tick % 4 == 0)
            printf(
                "%s %d %.8f %.8f %.8f %.8f %.8f %.8f %.8f %.8f %.8f %.8f %.8f %.8f\n",
                gib_names[g->mesh],
                visible,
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
      if (marks > max_marks)
         max_marks = marks;
      if (!tick)
         assert(active == GIB_PIECES);
      if (tick == 2 * GIB_HZ)
         assert(!active);
      gibs_step(&sim);
      gibs_step(&copy);
   }
   assert(max_marks > 20);
   for (unsigned i = 0; i < GIB_COUNT; i++)
      assert(sim.pieces[i].hits == 4);
   return 0;
}
