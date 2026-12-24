#include "editor_catalog.h"
#include <fieldwork/editor_schema.h>

const char rogue_editor_catalog[] = FW_ENTITY_CATALOG_VERSION
#include <fieldwork/editor_builtins.inc>
#include GAME_ENTITIES
   "\nend\n";

#ifdef WRITE_CATALOG
#include <stdio.h>

int main(int argc, char **argv)
{
   FILE *file = argc == 2 ? fopen(argv[1], "wb") : NULL;
   if (!file)
      return 1;
   size_t n = sizeof(rogue_editor_catalog) - 1;
   size_t written = fwrite(rogue_editor_catalog, 1, n, file);
   return fclose(file) || written != n;
}
#endif
