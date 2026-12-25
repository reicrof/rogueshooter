#include "station.h"
#include <stdio.h>
#include <string.h>

static bool start_grain(fw_game_t *g)
{
   return station_module().init(g) && workshop_enter(g, true);
}

int main(int argc, char **argv)
{
   RelayOptions options = {.seed = 1219, .map_path = SHIFT_MAP};
   fw_game_module_t module = station_module();
   if (argc == 1)
      module.init = menu_title;
   else if (argc == 2 && !strcmp(argv[1], "--grain"))
      module.init = start_grain;
   else if (argc > 1)
   {
      unsigned i = 0;
      if (argc == 3 && !strcmp(argv[1], "--map"))
         while (i < DISTRICTS && strcmp(destinations[i].slug, argv[2]))
            i++;
      else
         i = DISTRICTS;
      if (i == DISTRICTS)
      {
         fprintf(stderr, "Usage: second-shift [--grain | --map second-shift|saltworks|kiln-row|night-mail]\n");
         return argc == 2 && !strcmp(argv[1], "--help") ? 0 : 2;
      }
      options.map_path = destinations[i].path;
   }
   fw_game_config_t config = station_config(options.map_path);
   return fw_game_run(&config, &module, &options);
}
