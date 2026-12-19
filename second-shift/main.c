#include "station.h"

int main(void)
{
   RelayOptions options = {.seed = 1219, .map_path = SHIFT_MAP};
   fw_game_config_t config = shift_config();
   fw_game_module_t module = station_module();
   return fw_game_run(&config, &module, &options);
}
