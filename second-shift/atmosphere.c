#include "station.h"
#include "fieldwork/particles.h"
#include <stdio.h>
#include <string.h>

static void room(fw_acoustics_t *rooms, const char *name, fw_vec3_t center, fw_vec3_t size, fw_reverb_preset_t preset)
{
   if (rooms->count == FW_ACOUSTIC_VOLUMES)
      return;
   fw_acoustic_volume_t *v = &rooms->volumes[rooms->count++];
   *v = (fw_acoustic_volume_t){
       .center = center, .size = size, .priority = 10, .fade = .35f, .reverb = fw_reverb_preset(preset)};
   snprintf(v->name, sizeof v->name, "%s", name);
}

void atmosphere_prepare(Habitat *h, const RelayEncounter *e)
{
   fw_acoustics_t *a = &h->acoustics;
   if (!strcmp(e->level.start->name, "Test shed"))
      room(a, "Test shed", fw_vec3(0, 2.5f, -1), fw_vec3(24, 5, 28), FW_REVERB_ROOM);
   else if (!h->scenery.district)
   {
      room(a, "Canteen", fw_vec3(-7.2f, 1.8f, -10.1f), fw_vec3(6, 3.6f, 13), FW_REVERB_ROOM);
      room(a, "Turbine Hall", fw_vec3(0, 2.8f, -32), fw_vec3(24, 5.6f, 28), FW_REVERB_HALL);
      room(a, "Platform canopy", fw_vec3(0, 2.7f, -3), fw_vec3(9, 5.4f, 29), FW_REVERB_CORRIDOR);
   }
   else
      for (unsigned i = 0; i < e->level.room_count; ++i)
      {
         const RelayRoom *r = &e->level.rooms[i];
         fw_vec3_t in = r == e->level.start ? e->level.player_spawn : r->entry.center;
         fw_vec3_t out = r->gate.size.x ? r->gate.center : r->reward.center;
         fw_vec3_t lo = {fminf(in.x, out.x), in.y - .93f, fminf(in.z, out.z)};
         fw_vec3_t hi = {fmaxf(in.x, out.x), lo.y + 5.6f, fmaxf(in.z, out.z)};
         for (unsigned j = 0; j < e->level.warden_count; ++j)
            if (e->level.wardens[j].room == r)
            {
               fw_vec3_t p = e->level.wardens[j].spawn;
               lo.x = fminf(lo.x, p.x - 2);
               lo.z = fminf(lo.z, p.z - 2);
               hi.x = fmaxf(hi.x, p.x + 2);
               hi.z = fmaxf(hi.z, p.z + 2);
            }
         fw_vec3_t size = fw_sub(hi, lo);
         size.x = fmaxf(size.x, 9);
         size.z = fmaxf(size.z, 9);
         room(
             a,
             r->name,
             fw_scale(fw_add(lo, hi), .5f),
             size,
             h->scenery.district == KILN_ROW ? FW_REVERB_CHAMBER : FW_REVERB_HALL);
         // Open dam reaches and bridges keep only short, quiet reflections.
         if (h->scenery.district == SALTWORKS || strstr(r->name, "Bridge"))
         {
            fw_reverb_t *v = &a->volumes[a->count - 1].reverb;
            v->reflections *= .35f;
            v->tail *= .2f;
            v->decay = .5f;
         }
      }
}

void atmosphere_draw(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Station *s = ctx->state;
   const RelayRun *run = &s->shift.relay.encounter->run;
   const fw_acoustics_t *rooms = &s->habitat->acoustics;
   fw_volume_t *volumes = fw_alloc_push_struct_array(ctx->frame, fw_volume_t, FW_MAX_VISIBLE_VOLUMES);
   unsigned count = 0;
   const Charge *charge = &s->arsenal.kit.charge;
   float age = ((double)run->time.game_ticks + ctx->alpha - charge->detonate) * FW_TICK_DT;
   if (charge->detonate && age >= 0 && age < 2.2f)
   {
      fw_vec3_t center = fw_add(charge->position, fw_vec3(0, .35f + age * .8f, 0));
      fw_volume_t *v = &volumes[count++];
      *v = fw_volume_smoke(center, fw_vec3(.7f + age * .45f, .65f + age * .6f, .7f + age * .45f));
      v->name = "Charge smoke";
      v->extinction = .5f * (1 - age / 2.2f);
      v->emission = fw_scale(fw_vec3(1, .25f, .035f), fmaxf(0, 1 - age * 4));
      v->params[3] = -(float)charge->detonate * FW_TICK_DT;
   }
   static const fw_vec3_t tint[DISTRICTS] = {
       {.34f, .29f, .4f}, {.35f, .48f, .52f}, {.43f, .23f, .2f}, {.22f, .25f, .39f}};
   unsigned district = s->shift.scenery.district;
   for (unsigned i = 0; i < rooms->count && count < FW_MAX_VISIBLE_VOLUMES - 1; ++i)
   {
      const fw_acoustic_volume_t *r = &rooms->volumes[i];
      fw_volume_t *v = &volumes[count++];
      *v = fw_volume_fog(r->center, fw_scale(r->size, .5f));
      v->shape = FW_VOLUME_BOX;
      v->name = r->name;
      v->tint = tint[district];
      v->extinction = district == SALTWORKS ? .018f : .012f;
      v->sun_scattering = .025f;
      v->spot_scattering = .65f;
      v->sampling = (fw_volume_sampling_t){.min_samples = 4, .max_samples = 12, .step_metres = 1.4f};
   }
   if (rooms->count && count < FW_MAX_VISIBLE_VOLUMES)
   {
      const fw_acoustic_volume_t *r = &rooms->volumes[rooms->count > 1 ? 1 : 0];
      fw_vec3_t vent = fw_add(r->center, fw_vec3(r->size.x * .35f, -r->size.y * .3f, 0));
      fw_volume_t *v = &volumes[count++];
      *v = fw_volume_steam(vent, fw_vec3(.7f, 1.8f, .7f));
      v->name = "Service vent";
      v->extinction = .09f;
      v->tint = tint[district];
      v->spot_scattering = .6f;
      v->params[0] = .7f;
   }
   scene->volumes = (fw_volume_draw_t){volumes, count, (run->time.game_ticks + ctx->alpha) * FW_TICK_DT};

   // The nearest three fixtures retain stable identities across camera changes.
   unsigned selected[3] = {UINT32_MAX, UINT32_MAX, UINT32_MAX};
   float distance[3] = {INFINITY, INFINITY, INFINITY};
   for (unsigned i = 0; i < rooms->count; ++i)
   {
      fw_vec3_t d = fw_sub(rooms->volumes[i].center, ctx->view->camera.eye);
      float ds = fw_dot(d, d);
      for (unsigned j = 0; j < 3; ++j)
         if (ds < distance[j])
         {
            for (unsigned k = 2; k > j; --k)
            {
               distance[k] = distance[k - 1];
               selected[k] = selected[k - 1];
            }
            distance[j] = ds;
            selected[j] = i;
            break;
         }
   }
   fw_light_t *lights = fw_alloc_push_struct_array(ctx->frame, fw_light_t, scene->light_count + 3);
   memcpy(lights, scene->lights, scene->light_count * sizeof *lights);
   for (unsigned j = 0; j < 3 && selected[j] != UINT32_MAX; ++j)
   {
      const fw_acoustic_volume_t *r = &rooms->volumes[selected[j]];
      lights[scene->light_count++] = (fw_light_t){
          .type = FW_LIGHT_SPOT,
          .position = fw_add(r->center, fw_vec3(0, r->size.y * .44f, 0)),
          .direction = {0, -1, 0},
          .color = district == NIGHT_MAIL ? fw_vec3(.48f, .7f, 1) : fw_vec3(1, .67f, .35f),
          .intensity = 18,
          .radius = 15,
          .inner_angle = .35f,
          .outer_angle = .8f,
          .cast_shadows = true,
          .volumetric = true,
          .shadow_key = 1001 + selected[j]};
   }
   scene->lights = lights;
   scene->local_shadow_resolution = 512;
}

void impact_mark(fw_game_t *g, const fw_scene_hit_t *hit, unsigned sprite, float radius)
{
   Station *s = g->state;
   const RelayRun *r = &s->shift.relay.encounter->run;
   fw_decal_t mark = {
       .position = hit->surface.point,
       .normal = hit->surface.normal,
       .sprite = sprite,
       .radius = radius,
       .depth = .16f,
       .rotation = r->shots * 2.399963f,
       .lifetime_ms = 30000,
       .fade_ms = 5000};
   if (!fw_decals_emit_hit(g->level, hit->receiver, mark))
      fw_log(FW_LOG_WARNING, "effects", "Impact receiver retired before decal emission");
   sound_impact(&s->sounds, mark.position, mark.normal);
}

void spray_marks(fw_game_t *g)
{
   const Station *s = g->state;
   for (unsigned i = 0; i < ROOSTS; ++i)
   {
      GibBurst *b = &s->habitat->effects[i].visual;
      for (unsigned j = GIB_COUNT; j < b->count; ++j)
      {
         Gib *drop = &b->pieces[j];
         if (drop->mesh != GIB_STAIN || drop->lifetime <= 0)
            continue;
         fw_decal_t mark = {
             .position = drop->pose.origin,
             .normal = drop->pose.y,
             .sprite = 5 + b->variant,
             .radius = fmaxf(.025f, drop->size * 1.3f),
             .depth = .12f,
             .rotation = j * 2.399963f,
             .lifetime_ms = 20000,
             .fade_ms = 4000,
             .grow_ms = 80};
         if (fw_decals_emit(g->level, mark))
            drop->lifetime = 0;
      }
   }
}
