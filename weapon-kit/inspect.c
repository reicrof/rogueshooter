#include "weapon.h"
#include <stdio.h>

int main(int argc, char **argv)
{
   wk_state_t s;
   wk_levels_t levels = {0};
   if (argc == 1)
   {
      for (unsigned i = 0; i < wk_count(); i++)
      {
         const char *name = wk_name(i);
         if (!wk_equip(&s, name, levels))
            return 1;
         printf("%-14s", name);
         for (unsigned j = 0; wk_axis(s.recipe, j); j++)
            printf(" %s", wk_axis(s.recipe, j));
         puts("");
      }
      return 0;
   }
   if (!wk_equip(&s, argv[1], levels))
   {
      fprintf(stderr, "Unknown recipe %s. Run without arguments for a list.\n", argv[1]);
      return 2;
   }
   unsigned n = 0;
   while (wk_axis(s.recipe, n))
      n++;
   if (argc != 2 + (int)n)
   {
      fprintf(stderr, "%s needs %u ranks. Run without arguments for input order.\n", argv[1], n);
      return 2;
   }
   for (unsigned i = 0; i < n; ++i)
   {
      const char *v = argv[i + 2];
      if (*v < '0' || *v > '5' || v[1])
      {
         fprintf(stderr, "Expected 0 to 5 for %s\n", wk_axis(s.recipe, i));
         return 2;
      }
      levels.rank[i] = *v - '0';
   }
   wk_result_t v;
   if (!wk_retarget(&s, levels, 0) || !wk_resolve(&s, &v))
      return 1;
   printf("%s / %s / %s\n", argv[1], wk_form(&v), wk_action(&v));
   for (unsigned i = 0; wk_stat_name(s.recipe, i); i++)
      printf("  %s = %g\n", wk_stat_name(s.recipe, i), v.stats[i]);
   puts("Morph from rank zero in grip space");
   const char *sockets[] = {"muzzle", "secondary", "tip", "release"};
   for (unsigned tick = 0; tick <= 32; tick += 4)
   {
      wk_pose_t p;
      if (!wk_sample(&s, tick, 0, &p))
         return 1;
      printf("%3u", tick);
      for (unsigned i = 0; i < sizeof sockets / sizeof *sockets; i++)
      {
         const wk_node_t *node = wk_socket(&p, sockets[i]);
         if (node && node->visibility > 0)
            printf("  %s (%+.3f %+.3f %+.3f)", sockets[i], node->base.x, node->base.y, node->base.z);
      }
      puts("");
   }
   return 0;
}
