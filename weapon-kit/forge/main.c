#include "forge.h"
#include <string.h>

static bool start_style(fw_game_t *g)
{
   fw_game_module_t forge = forge_module();
   if (!forge.init(g))
      return false;
   forge.event(g, &(fw_game_event_t){.type = FW_GAME_KEY_DOWN, .key = *(const fw_game_key_t *)g->launch});
   return true;
}

int main(int argc, char **argv)
{
   fw_game_config_t config = forge_config();
   fw_game_module_t module = forge_module();
   fw_game_key_t key = FW_KEY_NONE;
   if (argc > 1 && !strcmp(argv[1], "--storybook"))
      key = FW_KEY_9;
   if (argc > 1 && !strcmp(argv[1], "--astral"))
      key = FW_KEY_X;
   if (key)
      module.init = start_style;
   return fw_game_run(&config, &module, &key);
}
