#include "station.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
   RelayOptions options = {.seed = 1219, .map_path = SHIFT_MAP};
   if (argc > 1)
   {
      unsigned i = 0;
      if (argc == 3 && !strcmp(argv[1], "--map"))
         while (i < DISTRICTS && strcmp(destinations[i].slug, argv[2]))
            i++;
      else
         i = DISTRICTS;
      if (i == DISTRICTS)
      {
         fprintf(stderr, "Usage: second-shift [--map second-shift|saltworks|kiln-row|night-mail]\n");
         return argc == 2 && !strcmp(argv[1], "--help") ? 0 : 2;
      }
      options.map_path = destinations[i].path;
   }
   fw_game_config_t config = shift_config();
   fw_game_module_t module = station_module();
   return fw_game_run(&config, &module, &options);
}
