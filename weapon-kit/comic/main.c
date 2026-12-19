#include "scene.h"
#include <string.h>

static bool start_lever(fw_game_t *g)
{
   if (!outpost_module().init(g))
      return false;
   Outpost *s = g->state;
   outpost_swap(s);
   s->inspect = true;
   outpost_reset(s);
   return true;
}

int main(int argc, char **argv)
{
   fw_game_config_t config = outpost_config();
   fw_game_module_t module = outpost_module();
   if (argc > 1 && !strcmp(argv[1], "--lever"))
      module.init = start_lever;
   return fw_game_run(&config, &module, NULL);
}
