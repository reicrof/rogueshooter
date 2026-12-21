#include "station.h"
#include "fieldwork/log.h"
#include <stdio.h>
#include <string.h>

static const char *const breeds[BURRLINGS] = {"Briar", "Ripsaw", "Hoarfrost", "Nightbloom"};
static const float scale = 2.f;
const Destination destinations[DISTRICTS] = {
    {"Second Shift", "second-shift", SHIFT_MAP},
    {"Saltworks", "saltworks", "assets/maps/saltworks.glb"},
    {"Kiln Row", "kiln-row", "assets/maps/kiln-row.glb"},
    {"Night Mail", "night-mail", "assets/maps/night-mail.glb"}};

static const Roost platform[ROOSTS] = {
    {0, {-.43f, 0, 6.18f}, .14f, ""},
    {1, {-6.05f, .8575f, -13.81f}, 1.02f, ""},
    {2, {-11.28f, 0, -24.94f}, 1.09f, "Turbine Hall"},
    {3, {.31f, 0, -53.8f}, -.1f, "Freight Quay"},
    {2, {-1.19f, 0, 3.20f}, .21f, ""},
    {1, {.83f, 0, 2.62f}, -.16f, ""},
    {RAGWING, {1.38f, 1.82f, -4.4f}, -.19f, ""},
    {RAGWING, {-1.7f, 2.38f, -51.82f}, .32f, "Freight Quay"},
    {RAGWING, {2.31f, 1.97f, -57.76f}, -.38f, "Freight Quay"},
};

// Keep marker values in the map host. The source GLB can go away after activation.
static bool read_scenery(Habitat *h, const fw_map_asset_t *asset)
{
   const fw_map_marker_t *m = fw_map_marker(asset, "District");
   if (!m)
   {
      memcpy(h->roosts, platform, sizeof platform);
      h->scenery = (Scenery){.phone = {3.21f, 0, -3.42f}, .repair = {-5.12f, 0, -4.97f}};
      return true;
   }
   char slug[48];
   if (fw_map_marker_string(m, "district", slug, sizeof slug) != FW_MAP_STRING)
      return false;
   for (unsigned j = 1; j < DISTRICTS; j++)
      if (!strcmp(destinations[j].slug, slug))
         h->scenery.district = j;
   if (!h->scenery.district || !fw_map_marker_position(asset, "Night Call", &h->scenery.phone) ||
       !fw_map_marker_position(asset, "Repair", &h->scenery.repair) ||
       (h->scenery.district == NIGHT_MAIL && !fw_map_marker_position(asset, "High line", &h->scenery.track)))
      return false;
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      char name[32], breed[24];
      snprintf(name, sizeof name, "Roost %u", i);
      m = fw_map_marker(asset, name);
      Roost *r = &h->roosts[i];
      if (!m || !fw_map_marker_position(asset, name, &r->feet) ||
          fw_map_marker_string(m, "room", r->room, sizeof r->room) != FW_MAP_STRING || !r->room[0] ||
          fw_map_marker_string(m, "breed", breed, sizeof breed) != FW_MAP_STRING)
         return false;
      r->breed = 0;
      while (r->breed < BURRLINGS && strcmp(breeds[r->breed], breed))
         r->breed++;
      if (r->breed == RAGWING && strcmp(breed, "Ragwing"))
         return false;
   }
   return true;
}

static void clear_effects(Habitat *h)
{
   fw_debris_clear(h->physics);
   memset(h->effects, 0, sizeof h->effects);
}

static void restored(fw_game_t *g, void *root)
{
   (void)root;
   Station *s = g->state;
   Habitat *h = s->habitat;
   h->animals = fw_world_resolve(g->level, h->animal_records);
   clear_effects(h);
}

static bool populate(Habitat *h, RelayEncounter *e)
{
   clear_effects(h);
   const Roost *roosts = h->roosts;
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      Minion *b = &h->animals[i];
      *b = (Minion){.breed = roosts[i].breed, .feet = roosts[i].feet, .yaw = roosts[i].yaw};
      b->previous = b->feet;
      b->previous_yaw = b->yaw;
      b->ready = 72 + i * 5;
      b->room = e->level.start;
      if (roosts[i].room[0])
      {
         unsigned j = 0;
         while (j < e->level.room_count && strcmp(e->level.rooms[j].name, roosts[i].room))
            j++;
         if (j == e->level.room_count)
         {
            if (h->scenery.district)
               return false;
         }
         else
            b->room = &e->level.rooms[j];
      }
      if (h->scenery.district)
      {
         fw_vec3_t at = b->room == e->level.start ? e->level.player_spawn : b->room->entry.center;
         b->previous_yaw = b->yaw = atan2f(at.x - b->feet.x, at.z - b->feet.z);
      }
      b->id = fw_entity_register_in(e->entities, e->run.group, b, STATION_MINION);
      if (!b->id.value)
         return false;
   }
   return true;
}

static bool prepare(const fw_game_t *g, fw_game_map_t *map)
{
   if (!relay_module.maps->prepare(g, map))
      return false;
   RelayEncounter *e = map->data;
   Habitat *h = map->host = fw_alloc_push_struct(map->storage, Habitat);
   if (!read_scenery(h, map->asset))
   {
      fw_log(FW_LOG_ERROR, "station", "Invalid district, service or enemy markers");
      return false;
   }
   h->animals = fw_world_array(map->level, Minion, ROOSTS);
   h->animal_records = fw_world_ref(map->level, h->animals);
   // The walking colliders stop at the masonry. Include the visible trim
   // at the two roosts from canteen() and engine_room() in create_shift.py.
   fw_map_collider_t panel = {
       .next = fw_map_colliders(map->asset),
       .center = {-11.763f, .838f, -25.966f},
       .size = {.223f, 1.675f, 3.723f},
       .axes = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
   fw_map_collider_t top = {
       .next = &panel,
       .center = {-7.17f, .818f, -13.98f},
       .size = {3.012f, .079f, 1.013f},
       .axes = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
   const fw_map_collider_t *solids = !strcmp(e->level.start->name, "Platform 12") ? &top : fw_map_colliders(map->asset);
   h->physics = fragments_create(solids, fw_physics_gravity(e->world), ROOSTS);
   return h->physics && populate(h, e);
}

static void activate(fw_game_t *g, const fw_game_map_t *map)
{
   relay_module.maps->activate(g, map);
   Station *s = g->state;
   s->habitat = map->host;
   s->shift.scenery = s->habitat->scenery;
   s->selection = s->shift.scenery.district;
   if (!strcmp(s->shift.relay.encounter->level.start->name, "Test shed"))
      workshop_setup(g);
}

static void release(fw_game_map_t *map)
{
   Habitat *h = map->host;
   if (h)
      fw_debris_destroy(h->physics);
   relay_module.maps->release(map);
}

static bool start(fw_game_t *g)
{
   Station *s = g->state;
   s->shift.custom = true;
   if (!shift_module().init(g) || !arsenal_init(g))
      return false;
   if (s->shift.relay.audio)
   {
      s->wing_burst = fw_audio_load_wav(s->shift.relay.audio, "assets/audio/ragwing-burst.wav");
      if (!s->wing_burst)
         fw_log(FW_LOG_WARNING, "station", "Ragwing audio unavailable: %s", fw_audio_error());
   }
   for (unsigned i = 0; i < MINION_TYPES; i++)
   {
      char path[96];
      const char *const *names = i == RAGWING ? ragwing_names : gib_names;
      if (i == RAGWING)
         snprintf(path, sizeof path, "assets/ragwing.glb");
      else
      {
         snprintf(path, sizeof path, "assets/burrlings/%s.glb", breeds[i]);
         s->model[i] = fw_renderer_load_model(g->renderer, path);
         if (!s->model[i])
            return false;
         static const char *const clips[BEHAVIORS] = {"Watch", "Sprint", "Pounce", "Pounce", "Pounce", "Pounce"};
         for (unsigned j = 0; j < BEHAVIORS; j++)
            if (!(s->motion[i][j] = fw_model_clip(s->model[i], clips[j])))
               return false;
         s->burst[i] = fw_model_clip(s->model[i], "Burst");
         if (!s->burst[i])
            return false;
         snprintf(path, sizeof path, "assets/burrlings/gibs/%s.glb", breeds[i]);
      }
      const fw_part_library_t *lib = fw_renderer_load_parts(g->renderer, path);
      if (!lib)
         return false;
      for (unsigned j = 0; j < GIB_MESHES; j++)
         if (!(s->parts[i][j] = fw_part_find(lib, j < GIB_COUNT ? names[j] : gib_names[j])))
            return false;
      const fw_part_colliders_t *solids[GIB_COUNT];
      for (unsigned j = 0; j < GIB_COUNT; ++j)
         solids[j] = fw_part_colliders(s->parts[i][j]);
      if (!fragments_rig(&s->rigs[i], solids, names))
      {
         fw_log(FW_LOG_ERROR, "station", "Invalid fragment dimensions in %s", path);
         return false;
      }
   }
   const unsigned flexible[] = {SAIL_L, SAIL_R, MAW_L, MAW_R, ABDOMEN};
   for (unsigned j = 0; j < sizeof flexible / sizeof *flexible; j++)
      if (fw_part_weight(s->parts[RAGWING][flexible[j]], "Flex") != 0)
      {
         fw_log(FW_LOG_ERROR, "station", "Missing Flex target on %s", ragwing_names[flexible[j]]);
         return false;
      }
   return true;
}

static void event(fw_game_t *g, const fw_game_event_t *ev)
{
   Station *s = g->state;
   RelayEncounter *e = s->shift.relay.encounter;
   if (workshop_event(g, ev))
      return;
   if (ev->type == FW_GAME_KEY_DOWN && !ev->repeat && ev->key == FW_KEY_B && ev->action < 0)
      s->show_colliders = !s->show_colliders;
   bool restart = fw_game_event_pressed(ev) && ev->action == RESTART && fw_game_paused(g);
   if (!s->lab.active && s->shift.relay.menu && fw_game_event_pressed(ev))
   {
      if (ev->action == POWER || ev->action == CYCLE)
      {
         s->selection = (s->selection + (ev->action == POWER ? DISTRICTS - 1 : 1)) % DISTRICTS;
         return;
      }
      if (restart && s->selection != s->shift.scenery.district)
      {
         if (!fw_game_load_map(g, destinations[s->selection].path))
         {
            fw_log(FW_LOG_ERROR, "station", "Could not load %s", destinations[s->selection].name);
            return;
         }
         s->shift.tickets = 0;
         s->shift.phone = IDLE_PHONE;
         s->shift.notice = NULL;
         s->shift.quiet_use = false;
         if (!arsenal_reset(&s->arsenal) || !fw_window_capture(g->window, true))
            fw_game_exit(g, 1);
         return;
      }
   }
   arsenal_event(g, ev);
   bool pending = e->run.pending_shot;
   shift_module().event(g, ev);
   if (!s->shift.relay.menu)
      s->selection = s->shift.scenery.district;
   if (restart && !fw_game_paused(g) && (!populate(s->habitat, e) || !arsenal_reset(&s->arsenal)))
      fw_game_exit(g, 1);
   if (restart && !fw_game_paused(g) && s->lab.active && s->lab.map == 0)
      workshop_setup(g);
   if (!pending && e->run.pending_shot)
      s->arsenal.tap = fw_game_play_view(g, fw_game_alpha(g));
}

static void burst(Station *s, unsigned i)
{
   Habitat *h = s->habitat;
   Minion *b = &h->animals[i];
   FragmentBurst *effect = &h->effects[i];
   const GibRig *rig = &s->rigs[b->breed];
   uint32_t seed = (uint32_t)(s->shift.relay.seed + b->struck * 7919 + i);
   b->released = true;
   gibs_spawn_at(&effect->visual, b->breed, b->feet, b->yaw, b->feet.y, b->impact, seed, rig->pivot);
   gibs_scale(&effect->visual, b->feet, scale);
   if (b->breed == RAGWING)
   {
      ragwing_burst(s, b, i, scale, &effect->visual);
      gibs_splash(&effect->visual, b->impact, seed);
   }
   if (!fragments_release(h->physics, effect, rig))
      fw_log(FW_LOG_WARNING, "station", "Debris unavailable, continuing with spray only");
}

static void update(fw_game_t *g, bool paused)
{
   Station *s = g->state;
   Relay *relay = &s->shift.relay;
   RelayRun *r = &relay->encounter->run;
   if (!paused)
   {
      unsigned shots = r->shots;
      arsenal_tick(g);
      fw_vec3_t velocity = fw_entity_velocity(g->entities, r->player);
      bool grounded = fw_entity_probe_hit(g->entities, r->player, 0).body && velocity.y < .8f;
      handling_tick(&s->arsenal.kit, r, velocity, grounded, r->shots != shots);
   }
   shift_module().fixed_update(g, paused);
   if (!paused && fw_game_paused(g))
      s->lab.tuning = false;
   if (paused)
      return;

   Habitat *h = s->habitat;
   // Release flyers before this tick's physics so even the first hit frame shows separation.
   float gain = 0;
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      const Minion *b = &h->animals[i];
      if (b->breed != RAGWING || !b->struck || b->released)
         continue;
      burst(s, i);
      // One voice for simultaneous kills. Fade beyond eight metres.
      fw_vec3_t offset = fw_sub(b->feet, fw_game_play_view(g, 1).camera.eye);
      gain = fmaxf(gain, .72f * 8 / fmaxf(8, sqrtf(fw_dot(offset, offset))));
   }
   if (gain > 0 && s->wing_burst)
      fw_audio_play(relay->audio, 0, s->wing_burst, gain, false);

   _Static_assert(GIB_HZ % FW_TICK_RATE == 0, "whole physics substeps required");
   for (unsigned i = 0; i < GIB_HZ / FW_TICK_RATE; i++)
      fragments_step(h->physics, fw_physics_gravity(relay->encounter->world), h->effects, ROOSTS);

   // Ground creatures still hand off at the end of their authored Burst clip.
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      const Minion *b = &h->animals[i];
      if (b->breed < BURRLINGS && b->struck && !b->released &&
          (r->time.game_ticks - b->struck) * FW_TICK_DT >= s->burst[b->breed]->duration)
         burst(s, i);
   }
   pursuit_step(g);
}

// The pounce clip includes its own vertical arc. Remove that displacement
// while airborne, since the controller has already advanced the feet.
static fw_model_instance_t stance(
    const Station *s,
    const Minion *b,
    unsigned index,
    Behavior state,
    float age,
    float alpha,
    fw_vec3_t feet,
    float yaw)
{
   const fw_animation_clip_t *clip = s->motion[b->breed][state];
   float seconds = age * FW_TICK_DT;
   switch (state)
   {
      case WATCHING:
         seconds += index * .37f;
         break;
      case CHASING:
         seconds = clip->duration * (b->previous_stride + (b->stride - b->previous_stride) * alpha);
         break;
      case WINDUP:
         seconds = .35f * clip->duration * fminf(1, age / 21);
         break;
      case LEAP:
      case VAULT:
      {
         float air = b->previous_flight + (b->flight - b->previous_flight) * alpha;
         seconds = clip->duration * (.35f + .42f * air);
         feet.y -= scale * .69f * .195f * 4 * air * (1 - air);
         break;
      }
      case RECOVER:
         seconds = clip->duration * .77f + seconds;
         break;
      case BEHAVIORS:
         break;
   }
   fw_animation_player_t player;
   fw_animation_play(&player, clip, 1, state <= CHASING);
   return fw_animation_pose(&player, seconds, feet, yaw, scale);
}

static fw_model_instance_t
animal_pose(const Station *s, const Minion *b, unsigned index, uint64_t tick, float alpha, fw_vec3_t feet, float yaw)
{
   float age = tick - b->since + alpha;
   fw_model_instance_t pose = stance(s, b, index, b->behavior, age, alpha, feet, yaw);
   if (b->struck)
   {
      fw_animation_player_t player;
      const fw_animation_clip_t *clip = s->burst[b->breed];
      fw_animation_play(&player, clip, 1, false);
      float t = (tick - b->struck + alpha) * FW_TICK_DT;
      pose = fw_animation_pose(&player, t, feet, yaw, scale);
      pose.highlight = .81f * fminf(1, t / clip->duration);
      return pose;
   }
   if (b->behavior == WINDUP)
      pose.highlight = -fminf(1, age / 13);
   if (b->behavior == LEAP)
      pose.highlight = -fmaxf(0, 1 - age / 5);
   // Fieldwork blends two sampled joint frames. Bridge unrelated clips for
   // three ticks. Windup, flight and landing already share one timeline.
   if (b->since && age < 3 && s->motion[b->breed][b->from_behavior] != s->motion[b->breed][b->behavior])
   {
      fw_model_instance_t old = stance(s, b, index, b->from_behavior, b->since - b->from_since, 1, feet, yaw);
      float f = age / 3;
      pose.second = pose.blend < .5f ? pose.first : pose.second;
      pose.first = old.blend < .5f ? old.first : old.second;
      pose.blend = f * f * (3 - 2 * f);
      pose.position = fw_lerp(old.position, pose.position, pose.blend);
   }
   return pose;
}

static void draw(const fw_scene_context_t *ctx, fw_scene_draw_t *scene)
{
   const Station *s = ctx->state;
   shift_module().build_scene(ctx, scene);
   uint64_t tick = s->shift.relay.encounter->run.time.game_ticks;
   fw_model_batch_t *models = fw_alloc_push_struct_array(ctx->frame, fw_model_batch_t, ROOSTS);
   fw_rigid_batch_t *rigid = fw_alloc_push_struct_array(ctx->frame, fw_rigid_batch_t, scene->rigid_count + ROOSTS);
   memcpy(rigid, scene->rigid, sizeof(*rigid) * scene->rigid_count);
   scene->rigid = rigid;
   scene->models = models;
   scene->model_batch_count = 0;
   // The study shader uses these local lights for soft contact shadows.
   // Keep them close to the camera and out of the gameplay collision scene.
   fw_light_t *lights = fw_alloc_push_struct_array(ctx->frame, fw_light_t, FW_MAX_VISIBLE_LIGHTS);
   scene->lights = lights;
   scene->light_count = 0;
   unsigned count = scene->parts.count;
   fw_part_batch_t *parts = fw_alloc_push_struct_array(ctx->frame, fw_part_batch_t, count + ROOSTS * GIB_MESHES);
   memcpy(parts, scene->parts.batches, count * sizeof(*parts));
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      const Minion *b = &s->habitat->animals[i];
      fw_vec3_t feet = b->struck ? b->feet : fw_lerp(b->previous, b->feet, ctx->alpha);
      fw_vec3_t offset = fw_sub(ctx->view->camera.eye, feet);
      bool nearby = fw_dot(offset, offset) < 36.f;
      if (b->released)
      {
         const FragmentBurst *effect = &s->habitat->effects[i];
         if (!effect->active)
            continue;
         fw_part_pose_t *poses = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, effect->visual.count);
         unsigned n = 0;
         for (unsigned mesh = 0; mesh < GIB_MESHES; mesh++)
         {
            unsigned first = n;
            for (unsigned j = 0; j < effect->visual.count; j++)
               if (effect->visual.pieces[j].mesh == mesh && gibs_pose(&effect->visual, j, &poses[n]))
                  ++n;
            if (n > first && nearby && mesh < GIB_COUNT && scene->light_count < FW_MAX_VISIBLE_LIGHTS)
            {
               const fw_part_pose_t *p = &poses[first];
               lights[scene->light_count++] = (fw_light_t){
                   .type = FW_LIGHT_POINT,
                   .position = p->origin,
                   .color = {.001f, .001f, .001f},
                   .intensity = 1,
                   .radius = .19f * sqrtf(fw_dot(p->x, p->x))};
            }
            if (n > first)
               parts[count++] =
                   (fw_part_batch_t){.part = s->parts[b->breed][mesh], .poses = poses + first, .count = n - first};
         }
         continue;
      }

      float yaw = b->struck ? b->yaw : b->previous_yaw + (b->yaw - b->previous_yaw) * ctx->alpha;
      if (b->breed == RAGWING)
      {
         fw_part_pose_t *poses = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, GIB_COUNT);
         ragwing_pose(s, b, i, tick, ctx->alpha, feet, yaw, scale, poses);
         for (unsigned j = 0; j < GIB_COUNT; j++)
            parts[count++] = (fw_part_batch_t){.part = s->parts[RAGWING][j], .poses = poses + j, .count = 1};
      }
      else
      {
         if (nearby && scene->light_count < FW_MAX_VISIBLE_LIGHTS)
            lights[scene->light_count++] = (fw_light_t){
                .type = FW_LIGHT_POINT,
                .position = fw_add(feet, fw_vec3(0, .045f * scale, 0)),
                .color = {.001f, .001f, .001f},
                .intensity = 1,
                .radius = .32f * scale};
         fw_model_instance_t *pose = fw_alloc_push_struct(ctx->frame, fw_model_instance_t);
         *pose = animal_pose(s, b, i, tick, ctx->alpha, feet, yaw);
         models[scene->model_batch_count++] =
             (fw_model_batch_t){.model = s->model[b->breed], .instances = pose, .count = 1};
      }
      if (b->struck)
      {
         continue;
      }
      fw_instance_t *box = fw_alloc_push_struct(ctx->frame, fw_instance_t);
      *box = (fw_instance_t){
          .center = fw_add(feet, fw_vec3(0, .115f * scale, 0)),
          .size = fw_scale(b->breed == RAGWING ? fw_vec3(.29f, .229f, .29f) : fw_vec3(.32f, .23f, .29f), scale),
          .yaw = yaw};
      fw_rigid_batch_t *pick = &rigid[scene->rigid_count++];
      *pick = fw_rigid_boxes(box, 1);
      pick->flags = FW_RIGID_PICK;
      pick->entities = &b->id;
   }
   scene->parts = (fw_parts_t){parts, count};
   arsenal_world(ctx, scene);
}

static void overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *scene, fw_frame_overlay_t *out)
{
   Station *s = g->state;
   shift_module().overlay(g, view, scene, out);
   arsenal_overlay(g, view, out);
   workshop_overlay(g);
   if (s->shift.relay.menu && !s->lab.active)
   {
      fw_ui_canvas_t *ui = &s->shift.relay.hud;
      fw_ui_rect_t rect = {ui->width * .5f - 243, ui->height * .5f + 110, 486, 47};
      fw_ui_rounded_rect(ui, rect, 5, 0x151e2dfc);
      char keys[64];
      snprintf(keys, sizeof keys, "%s / %s", fw_bindings_hint(g->input, POWER), fw_bindings_hint(g->input, CYCLE));
      fw_ui_key_hint(ui, (fw_ui_rect_t){rect.x + 25, rect.y + 8, 256, 31}, keys, "Map for restart");
      fw_ui_label(
          ui,
          (fw_ui_rect_t){rect.x + 288, rect.y + 8, 173, 31},
          FW_UI_BODY,
          18,
          0xffbd72ff,
          destinations[s->selection].name);
   }
   if (s->show_colliders)
   {
      fw_ui_canvas_t *hud = &s->shift.relay.hud;
      fw_ui_text(hud, 26, s->lab.active ? hud->height - 105 : 96, FW_UI_BODY, 16, 1, 0x73ffe1ff, "B  /  Gib colliders");
      fw_debris_t *physics = s->habitat->physics;
      unsigned count = fw_debris_stats(physics).shapes;
      if (!count)
         return;
      fw_debris_shape_t *items = fw_alloc_push_struct_array(g->frame, fw_debris_shape_t, count);
      if (fw_debris_shapes(physics, (fw_debris_burst_id_t){0}, items, count) != count ||
          !fw_renderer_collider_overlay(g->renderer, g->frame, view, out, items, count))
      {
         s->show_colliders = false;
         fw_log(FW_LOG_ERROR, "station", "Cannot show all %u fragment colliders", count);
      }
   }
}

fw_game_module_t station_module(void)
{
   static const fw_game_map_ops_t maps = {prepare, activate, release};
   fw_game_module_t m = shift_module();
   m.state_size = sizeof(Station);
   m.maps = &maps;
   m.checkpoint_restored = restored;
   m.init = start;
   m.event = event;
   m.fixed_update = update;
   m.build_scene = draw;
   m.overlay = overlay;
   return m;
}
