#include "station.h"
#include <string.h>

static const char *const names[STOCK_TYPES] = {
#define STOCK(type, name) [type] = #name,
#include "freight.inc"
#undef STOCK
};
// Full local dimensions in metres, pivot at the centre of the load.
static const fw_vec3_t sizes[STOCK_TYPES] = {
    {.76f, .76f, .76f},
    {.618f, .9f, .618f},
    {.802f, .658f, .802f},
    {.542f, .302f, .311f}};

bool freight_load(fw_game_t *g)
{
   Station *s = g->state;
   const fw_part_library_t *lib = fw_renderer_load_parts(g->renderer, "assets/freight.glb");
   for (int i = 0; i < STOCK_TYPES; i++)
      if (!lib || !(s->stock[i] = fw_part_find(lib, names[i])))
         return false;
   return true;
}

static const fw_hull_t *spool(fw_alloc_t *storage, fw_vec3_t size)
{
   // Both circular edges support the shell. Flat caps let a drum stand,
   // and the twelve facets give a rolling reel a little resistance.
   fw_vec3_t ring[24];
   for (unsigned i = 0; i < 24; i++)
   {
      float a = (i % 12) * 6.2831853f / 12;
      ring[i] = fw_vec3(.5f * size.x * cosf(a), (i < 12 ? -.5f : .5f) * size.y, .5f * size.z * sinf(a));
   }
   return fw_hull_create(storage, ring, 24);
}

static bool read_stock(Freight *f, const fw_map_asset_t *asset)
{
   for (const fw_map_marker_t *m = fw_map_markers(asset); m; m = m->next)
   {
      char name[32];
      fw_map_property_t prop = fw_map_marker_string(m, "freight", name, sizeof name);
      if (prop == FW_MAP_ABSENT)
         continue;
      if (prop != FW_MAP_STRING || f->count == FREIGHT_MAX)
         return false;
      Stock k = 0;
      while (k < STOCK_TYPES && strcmp(name, names[k]))
         k++;
      if (k == STOCK_TYPES)
         return false;
      f->bases[f->count] = fw_vec3(m->transform[12], m->transform[13], m->transform[14]);
      f->items[f->count++].type = k;
   }
   return true;
}

bool freight_read(Freight *f, fw_game_map_t *map)
{
   f->items = fw_world_array(map->level, Cargo, FREIGHT_MAX);
   f->records = fw_world_ref(map->level, f->items);
   if (!read_stock(f, map->asset))
      return false;
   for (unsigned i = 0; i < f->count; ++i)
   {
      Stock k = f->items[i].type;
      if ((k == DRUM || k == REEL) && !f->hulls[k] && !(f->hulls[k] = spool(map->storage, sizes[k])))
         return false;
   }
   return true;
}

static fw_vec3_t center_of(fw_vec3_t base, Stock k)
{
   base.y += .006f + .5f * (k == REEL ? sizes[k].x : sizes[k].y);
   return base;
}

void freight_save(const Freight *f, fw_game_t *g, CargoSave *saved)
{
   for (unsigned i = 0; i < f->count; i++)
   {
      fw_entity_id_t id = f->items[i].id;
      saved[i] = (CargoSave){
          f->items[i].type,
          fw_entity_pose(g->entities, id, 1),
          fw_entity_velocity(g->entities, id),
          fw_entity_angular_velocity(g->entities, id)};
   }
}

bool freight_spawn(Freight *f, RelayEncounter *e, const CargoSave *saved)
{
   for (unsigned i = 0; i < f->count; i++)
   {
      Cargo *c = &f->items[i];
      Stock k = c->type;
      fw_shape_t shape = {.type = FW_COLLIDER_BOX, .size = sizes[k]};
      if (f->hulls[k])
         shape = (fw_shape_t){.type = FW_COLLIDER_CONVEX, .convex = {f->hulls[k], 1}};
      fw_rigid_t body = {.shapes = &shape, .count = 1, .free_rotation = true};
      fw_vec3_t center = center_of(f->bases[i], k);
      if (k == REEL)
      {
         body.axis = fw_vec3(0, 0, 1);
         body.angle = 1.5707963f;
      }
      bool restore = saved && saved[i].type == k;
      if (restore)
      {
         center = saved[i].pose.position;
         const float *q = saved[i].pose.rotation;
         fw_vec3_t v = fw_vec3(q[0], q[1], q[2]);
         float n = sqrtf(fw_dot(v, v));
         body.axis = n > .00001f ? fw_scale(v, 1 / n) : fw_vec3(0, 1, 0);
         body.angle = n > .00001f ? 2 * atan2f(n, q[3]) : 0;
      }
      c->id = fw_entity_create(
          e->entities,
          (fw_entity_desc_t){
              .object = c,
              .kind = STATION_FREIGHT,
              .group = e->run.group,
              .world = e->world,
              .collider = {.center = center, .dynamic = true, .rigid = &body}});
      if (!c->id.value)
         return false;
      if (restore && (!fw_entity_set_velocity(e->entities, c->id, saved[i].velocity) ||
                      !fw_entity_set_angular_velocity(e->entities, c->id, saved[i].spin)))
         return false;
   }
   return true;
}

static fw_part_pose_t transform(fw_body_pose_t p)
{
   float x = p.rotation[0], y = p.rotation[1], z = p.rotation[2], w = p.rotation[3];
   return (fw_part_pose_t){
       .origin = p.position,
       .x = {1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)},
       .y = {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)},
       .z = {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)}};
}

unsigned freight_draw(
    const fw_scene_context_t *ctx,
    fw_part_batch_t *parts,
    fw_rigid_batch_t *pick,
    fw_scene_draw_t *scene,
    fw_light_t *lights)
{
   const Station *s = ctx->state;
   const Freight *f = &s->habitat->freight;
   if (ctx->editor_map)
   {
      Freight *draft = fw_alloc_push_struct(ctx->frame, Freight);
      draft->items = fw_alloc_push_struct_array(ctx->frame, Cargo, FREIGHT_MAX);
      if (read_stock(draft, ctx->editor_map))
         f = draft;
   }
   if (!f->count)
      return 0;
   fw_part_pose_t *poses = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, f->count);
   fw_instance_t *boxes = fw_alloc_push_struct_array(ctx->frame, fw_instance_t, f->count);
   fw_entity_id_t *ids = fw_alloc_push_struct_array(ctx->frame, fw_entity_id_t, f->count);
   unsigned n = 0, batches = 0;
   for (Stock k = 0; k < STOCK_TYPES; k++)
   {
      unsigned first = n;
      for (unsigned i = 0; i < f->count; i++)
      {
         const Cargo *c = &f->items[i];
         if (c->type != k)
            continue;
         fw_part_pose_t p;
         if (c->id.value)
            p = transform(fw_entity_pose(ctx->entities, c->id, ctx->alpha));
         else
         {
            p = fw_part_identity();
            p.origin = center_of(f->bases[i], k);
            if (k == REEL)
            {
               p.x = fw_vec3(0, 1, 0);
               p.y = fw_vec3(-1, 0, 0);
            }
         }
         poses[n] = p;
         fw_vec3_t d = fw_sub(ctx->view->camera.eye, p.origin);
         if (fw_dot(d, d) < 42 && scene->light_count < FW_MAX_VISIBLE_LIGHTS)
            lights[scene->light_count++] = (fw_light_t){
                .type = FW_LIGHT_POINT,
                .position = p.origin,
                .color = {.001f, .001f, .001f},
                .intensity = 1,
                .radius = 1.6f * sizes[k].x};

         ids[n] = c->id;
         // Relay picking uses yaw and tilt. Align round stock with its axle.
         bool round = k == DRUM || k == REEL;
         boxes[n++] = (fw_instance_t){
             .center = p.origin,
             .size = sizes[k],
             .yaw = round ? atan2f(p.y.x, p.y.z) : atan2f(-p.x.z, p.x.x),
             .tilt = round ? atan2f(hypotf(p.y.x, p.y.z), p.y.y) : atan2f(-p.z.y, p.y.y)};
      }
      if (n > first)
         parts[batches++] = (fw_part_batch_t){.part = s->stock[k], .poses = poses + first, .count = n - first};
   }
   *pick = fw_rigid_boxes(boxes, n);
   pick->flags = FW_RIGID_PICK;
   pick->entities = ids;
   return batches;
}

void freight_push(RelayEncounter *e, const Cargo *cargo, fw_vec3_t dir, float speed)
{
   static const float response[STOCK_TYPES] = {.76f, 1, 1.12f, 1.6f};
   float force = speed * response[cargo->type];
   fw_vec3_t v = fw_scale(dir, force);
   v.y = force * (.34f + fmaxf(0, dir.y) * .42f);
   fw_vec3_t spin = fw_scale(fw_vec3(dir.z, .12f, -dir.x), force * 1.7f);
   fw_entity_registry_t *reg = e->entities;
   fw_entity_id_t id = cargo->id;
   fw_entity_set_velocity(reg, id, fw_add(v, fw_scale(fw_entity_velocity(reg, id), .48f)));
   fw_entity_set_angular_velocity(reg, id, fw_add(spin, fw_scale(fw_entity_angular_velocity(reg, id), .37f)));
}

void freight_blast(fw_game_t *g, fw_vec3_t center, float radius)
{
   Station *s = g->state;
   Freight *f = &s->habitat->freight;
   RelayEncounter *e = s->shift.relay.encounter;
   for (unsigned i = 0; i < f->count; i++)
   {
      Cargo *c = &f->items[i];
      fw_vec3_t d = fw_sub(fw_entity_position(g->entities, c->id), center);
      float dist = sqrtf(fw_dot(d, d));
      if (dist >= radius)
         continue;
      d = fw_scale(d, 1 / fmaxf(.001f, dist));
      if (dist > .01f && fw_physics_ray_fixed(e->world, center, d, dist).body)
         continue;
      freight_push(e, c, d, 7 * (1 - dist / radius));
   }
}
