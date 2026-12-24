#include "relay.h"
#include "fieldwork/world.h"

#include <string.h>

enum { TRIM = 1, LIGHT, PLATE };
static const fw_rigid_material_t colors[] = {
    {{.14f, .20f, .22f}, FW_PANEL},
    {{.20f, 1.28f, 1.08f}, FW_SIGNAL},
    {{.92f, .77f, .52f}, FW_PANEL}};
const fw_rigid_palette_t warden_palette = {colors, sizeof(colors) / sizeof(*colors)};

static const fw_box_part_t warden[] = {
    {{0, .03f, 0}, {1.08f, .86f, .74f}, 0, 0},
    {{0, .65f, 0}, {.80f, .40f, .63f}, 0, 0},
    {{0, .67f, -.33f}, {.64f, .10f, .06f}, LIGHT, 0},
    {{-.64f, .06f, 0}, {.24f, .70f, .54f}, TRIM, 0},
    {{.64f, .06f, 0}, {.24f, .70f, .54f}, TRIM, 0},
    {{-.30f, -.60f, 0}, {.35f, .58f, .49f}, PLATE, 0},
    {{.30f, -.60f, 0}, {.35f, .58f, .49f}, PLATE, 0}};
const fw_box_mesh_t relay_warden_mesh = {warden, sizeof(warden) / sizeof(*warden)};

static RelayRoom *room_named(RelayLevel *level, const char *name)
{
   for (unsigned i = 0; i < level->room_count; ++i)
      if (!strcmp(level->rooms[i].name, name))
         return &level->rooms[i];

   RelayRoom *room = &level->rooms[level->room_count++];
   strcpy(room->name, name);
   return room;
}

// Gameplay volumes use axis-aligned physics boxes. Include inherited Blender transforms.
static bool marker_box(const fw_map_marker_t *marker, fw_vec3_t center, fw_box_geometry_t *box)
{
   const float *m = marker->transform;
   unsigned used = 0;
   float size[3] = {0};
   for (unsigned col = 0; col < 3; ++col)
   {
      const float *v = m + col * 4;
      unsigned axis = fabsf(v[1]) > fabsf(v[0]) ? 1 : 0;
      if (fabsf(v[2]) > fabsf(v[axis]))
         axis = 2;
      float length = fabsf(v[axis]);
      if (!length || (used & (1u << axis)) ||
          fabsf(v[(axis + 1) % 3]) > length * .0001f || fabsf(v[(axis + 2) % 3]) > length * .0001f)
         return false;
      used |= 1u << axis;
      size[axis] = length;
   }
   *box = (fw_box_geometry_t){center, {size[0], size[1], size[2]}, 0};
   return true;
}

static const char *read_marker(RelayLevel *level, const fw_map_marker_t *m, const char **field)
{
   *field = "relay_kind";
   char kind[24], name[sizeof(level->rooms->name)];
   fw_map_property_t property = fw_map_marker_string(m, "relay_kind", kind, sizeof(kind));
   if (property == FW_MAP_ABSENT)
      return NULL;
   if (property != FW_MAP_STRING || !*kind)
      return "expected a short relay_kind string";
   if (fw_map_marker_string(m, "relay_room", name, sizeof(name)) != FW_MAP_STRING || !*name)
   {
      *field = "relay_room";
      return "expected a relay_room string of 1 to 47 bytes";
   }

   RelayRoom *room = room_named(level, name);
   const float *transform = m->transform;
   fw_vec3_t pos = fw_vec3(transform[12], transform[13], transform[14]);
   if (!strcmp(kind, "player"))
   {
      if (level->start)
         return "duplicate player start";
      level->start = room;
      level->player_spawn = pos;
      level->player_yaw = atan2f(-transform[8], transform[10]);
      return NULL;
   }
   if (!strcmp(kind, "warden"))
   {
      level->wardens[level->warden_count++] = (Warden){.room = room, .spawn = pos};
      return NULL;
   }

   fw_box_geometry_t *box;
   if (!strcmp(kind, "entry"))
      box = &room->entry;
   else if (!strcmp(kind, "gate"))
      box = &room->gate;
   else if (!strcmp(kind, "core") || !strcmp(kind, "exit"))
   {
      box = &room->reward;
      room->reward_kind = !strcmp(kind, "exit") ? EXIT_REWARD : CORE_REWARD;
      if (room->reward_kind == EXIT_REWARD)
      {
         if (level->exit)
            return "duplicate extraction marker";
         level->exit = room;
      }
   }
   else
      return "unknown relay_kind";

   if (box->size.x)
      return "duplicate entry, gate or reward in room";
   *field = NULL;
   return marker_box(m, pos, box) ? NULL : "volume must have positive dimensions and stay axis-aligned";
}

static bool diagnose(fw_map_review_t *review, const fw_map_marker_t *marker, const char *key, const char *error)
{
   if (review)
      fw_map_review_issue(review, FW_MAP_ERROR, marker, key, error);
   else
      fw_log(FW_LOG_ERROR, "Relay", "%s: %s", marker ? marker->name : "Map", error);
   return false;
}

static bool read_level(RelayLevel *level, const fw_map_marker_t *markers, fw_alloc_t *arena, fw_map_review_t *review)
{
   unsigned count = 0;
   for (const fw_map_marker_t *m = markers; m; m = m->next)
   {
      char kind[24];
      count += fw_map_marker_string(m, "relay_kind", kind, sizeof(kind)) != FW_MAP_ABSENT;
   }
   if (!count)
      return diagnose(review, NULL, NULL, "Missing Relay markers");
   level->rooms = review ? fw_alloc_push_struct_array(arena, RelayRoom, count) : fw_world_array(arena, RelayRoom, count);
   level->wardens = review ? fw_alloc_push_struct_array(arena, Warden, count) : fw_world_array(arena, Warden, count);
   const fw_map_marker_t **room_markers = review ? fw_alloc_push_struct_array(arena, const fw_map_marker_t *, count) : NULL;

   bool valid = true;
   for (const fw_map_marker_t *m = markers; m; m = m->next)
   {
      unsigned rooms = level->room_count;
      const char *field;
      const char *error = read_marker(level, m, &field);
      if (review && level->room_count > rooms)
         room_markers[rooms] = m;
      if (error)
         valid = diagnose(review, m, field, error);
   }

   if (!level->start || !level->exit)
      valid = diagnose(review, NULL, NULL, "Map needs one player start and one extraction marker");

   unsigned entities = 1 + level->warden_count;
   for (unsigned i = 0; i < level->room_count; ++i)
   {
      RelayRoom *room = &level->rooms[i];
      if ((room != level->start) != (room->entry.size.x > 0))
         valid = diagnose(review, review ? room_markers[i] : NULL, "relay_room", "Room needs exactly one player start or entry");
      entities += (room->entry.size.x > 0) + (room->gate.size.x > 0) + (room->reward_kind != NO_REWARD);
   }
   if (entities > RELAY_ENTITY_CAPACITY)
      valid = diagnose(review, NULL, NULL, "Map exceeds Relay entity capacity");
   return valid;
}

bool relay_read_level(RelayLevel *level, const fw_map_asset_t *asset, fw_alloc_t *arena)
{
   return read_level(level, fw_map_markers(asset), arena, NULL);
}

void relay_review(fw_game_t *g, fw_map_review_t *review)
{
   (void)g;
   RelayLevel level = {0};
   read_level(&level, review->markers, review->scratch, review);
}
