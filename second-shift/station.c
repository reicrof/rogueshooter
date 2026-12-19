#include "station.h"
#include "collider_overlay.h"
#include <stdio.h>
#include <string.h>

enum
{
   EYE_CREATURE = 200
};
static const char *const breeds[BURRLINGS] = {"Briar", "Ripsaw", "Hoarfrost", "Nightbloom"};
static const float scale = 2.f;
static const struct
{
   unsigned breed;
   fw_vec3_t feet;
   float yaw;
} roosts[ROOSTS] = {
    {0, {-.43f, 0, 6.18f}, .14f},
    {1, {-6.05f, .8575f, -13.81f}, 1.02f},
    {2, {-11.28f, 0, -24.94f}, 1.09f},
    {3, {.31f, 0, -53.8f}, -.1f},
    {2, {-1.19f, 0, 3.20f}, .21f},
    {1, {.83f, 0, 2.62f}, -.16f},
};

static bool populate(Habitat *h, RelayEncounter *e)
{
   fragments_clear(h->physics);
   for (unsigned i = 0; i < ROOSTS; i++)
   {
      Burrling *b = &h->animals[i];
      *b = (Burrling){.breed = roosts[i].breed, .feet = roosts[i].feet, .yaw = roosts[i].yaw};
      b->previous = b->feet;
      b->ready = 72 + i * 5;
      b->room = e->level.start;
      if (i == 3)
         b->room = e->level.exit;
      if (i == 2)
         for (unsigned j = 0; j < e->level.room_count; j++)
            if (!strcmp(e->level.rooms[j].name, "Turbine Hall"))
               b->room = &e->level.rooms[j];
      b->id = fw_entity_register_in(e->entities, e->run.group, b, EYE_CREATURE);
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
   h->animals = fw_world_array(map->level, Burrling, ROOSTS);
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
   h->physics = fragments_create(&top, fw_physics_gravity(e->world));
   return populate(h, e);
}

static void activate(fw_game_t *g, const fw_game_map_t *map)
{
   relay_module.maps->activate(g, map);
   ((Station *)g->state)->habitat = map->host;
}

static void release(fw_game_map_t *map)
{
   Habitat *h = map->host;
   if (h)
      fragments_destroy(h->physics);
   relay_module.maps->release(map);
}

static bool start(fw_game_t *g)
{
   Station *s = g->state;
   if (!shift_module().init(g))
      return false;
   for (unsigned i = 0; i < BURRLINGS; i++)
   {
      char path[96];
      snprintf(path, sizeof path, "assets/burrlings/%s.glb", breeds[i]);
      s->model[i] = fw_renderer_load_model(g->renderer, path);
      if (!s->model[i])
         return false;
      static const char *const clips[BEHAVIORS] = {"Watch", "Sprint", "Glare", "Pounce", "Pounce", "Snap"};
      for (unsigned j = 0; j < BEHAVIORS; j++)
         if (!(s->motion[i][j] = fw_model_clip(s->model[i], clips[j])))
            return false;
      s->burst[i] = fw_model_clip(s->model[i], "Burst");
      if (!s->burst[i])
         return false;
      snprintf(path, sizeof path, "assets/burrlings/gibs/%s.glb", breeds[i]);
      const fw_part_library_t *lib = fw_renderer_load_parts(g->renderer, path);
      if (!lib)
         return false;
      for (unsigned j = 0; j < GIB_MESHES; j++)
         if (!(s->parts[i][j] = fw_part_find(lib, gib_names[j])))
            return false;
   }
   return true;
}

static void event(fw_game_t *g, const fw_game_event_t *ev)
{
   Station *s = g->state;
   RelayEncounter *e = s->shift.relay.encounter;
   if (ev->type == FW_GAME_KEY_DOWN && !ev->repeat && ev->key == FW_KEY_B && ev->action < 0)
      s->show_colliders = !s->show_colliders;
   bool restart = fw_game_event_pressed(ev) && ev->action == RESTART && fw_game_paused(g);
   bool pending = e->run.pending_shot;
   shift_module().event(g, ev);
   if (restart && !fw_game_paused(g) && !populate(s->habitat, e))
      fw_game_exit(g, 1);
   if (!pending && e->run.pending_shot)
      s->aim = fw_game_play_view(g, fw_game_alpha(g)).forward;
}

static void update(fw_game_t *g, bool paused)
{
   Station *s = g->state;
   Relay *relay = &s->shift.relay;
   RelayRun *r = &relay->encounter->run;
   // A click already has a captured target. For held fire queue the same
   // ray Relay would sample on this tick, so walls and Inspectors occlude it.
   if (!paused && !r->pending_shot && fw_game_action_down(g, FIRE) && fw_window_captured(g->window) &&
       r->time.game_ticks + 1 >= r->next_shot)
   {
      r->pending_shot = true;
      r->shot_target = relay_sample_target(g, 1);
      s->aim = fw_game_play_view(g, 1).forward;
   }
   unsigned shots = r->shots;
   fw_entity_id_t target = r->shot_target;
   shift_module().fixed_update(g, paused);
   if (paused)
      return;

   Habitat *h = s->habitat;
   _Static_assert(GIB_HZ % FW_TICK_RATE == 0, "whole physics substeps required");
   for (unsigned i = 0; i < GIB_HZ / FW_TICK_RATE; i++)
      fragments_step(h->physics);

   for (unsigned i = 0; i < ROOSTS; i++)
   {
      Burrling *b = &h->animals[i];
      if (b->released)
         continue;
      if (!b->struck && r->shots > shots && b->id.value == target.value)
      {
         b->struck = r->time.game_ticks;
         // Carry the carbine's direction through the blast. Limit downward
         // travel so a close shot still throws a readable fan of fragments.
         b->impact = fw_scale(s->aim, r->upgrade == OVERCHARGE ? 2.2f : 1.23f);
         b->impact.y = fmaxf(-.35f, b->impact.y) + .72f;
         ++r->hits;
         fw_entity_request_destroy(g->entities, b->id);
         if (relay->confirm)
            fw_audio_play(relay->audio, 0, relay->confirm, .35f, false);
      }
      if (b->struck && (r->time.game_ticks - b->struck) * FW_TICK_DT >= s->burst[b->breed]->duration)
      {
         b->released = true;
         gibs_spawn(
             &b->burst,
             b->breed,
             b->feet,
             b->yaw,
             b->feet.y,
             b->impact,
             (uint32_t)(relay->seed + b->struck * 7919 + i));
         gibs_scale(&b->burst, b->feet, scale);
         fragments_release(h->physics, &b->burst, b->yaw);
      }
   }
   pursuit_step(g);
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
      const Burrling *b = &s->habitat->animals[i];
      fw_vec3_t feet = b->struck ? b->feet : fw_lerp(b->previous, b->feet, ctx->alpha);
      fw_vec3_t offset = fw_sub(ctx->view->camera.eye, feet);
      bool nearby = fw_dot(offset, offset) < 36.f;
      if (b->released)
      {
         if (b->burst.tick >= 2 * GIB_HZ)
            continue;
         fw_part_pose_t *poses = fw_alloc_push_struct_array(ctx->frame, fw_part_pose_t, GIB_PIECES);
         unsigned n = 0;
         for (unsigned mesh = 0; mesh < GIB_MESHES; mesh++)
         {
            unsigned first = n;
            for (unsigned j = 0; j < GIB_PIECES; j++)
               if (b->burst.pieces[j].mesh == mesh && gibs_pose(&b->burst, j, &poses[n]))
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

      if (nearby && scene->light_count < FW_MAX_VISIBLE_LIGHTS)
         lights[scene->light_count++] = (fw_light_t){
             .type = FW_LIGHT_POINT,
             .position = fw_add(feet, fw_vec3(0, .045f * scale, 0)),
             .color = {.001f, .001f, .001f},
             .intensity = 1,
             .radius = .32f * scale};
      fw_animation_player_t player;
      const fw_animation_clip_t *clip = b->struck ? s->burst[b->breed] : s->motion[b->breed][b->behavior];
      fw_animation_play(&player, clip, 1, !b->struck && b->behavior <= CHASING);
      float t = (tick - (b->struck ? b->struck : b->since) + ctx->alpha) * FW_TICK_DT;
      if (!b->struck)
      {
         if (b->behavior == WATCHING)
            t += i * .37f;
         if (b->behavior == CHASING)
            t *= 1.75f;
         if (b->behavior == WINDUP)
            t *= 2.8f;
         if (b->behavior == LEAP || b->behavior == VAULT)
            t += .36f;
         if (b->behavior == RECOVER)
            t *= .88f;
      }
      fw_model_instance_t *pose = fw_alloc_push_struct(ctx->frame, fw_model_instance_t);
      *pose = fw_animation_pose(&player, t, feet, b->yaw, scale);
      if (b->behavior == WINDUP)
         pose->highlight = -fminf(1, t * 2.5f);
      models[scene->model_batch_count++] =
          (fw_model_batch_t){.model = s->model[b->breed], .instances = pose, .count = 1};
      if (b->struck)
      {
         pose->highlight = .81f * fminf(1, t / s->burst[b->breed]->duration);
         continue;
      }
      fw_instance_t *box = fw_alloc_push_struct(ctx->frame, fw_instance_t);
      *box = (fw_instance_t){
          .center = fw_add(feet, fw_vec3(0, .115f * scale, 0)),
          .size = fw_scale(fw_vec3(.32f, .23f, .29f), scale),
          .yaw = b->yaw};
      fw_rigid_batch_t *pick = &rigid[scene->rigid_count++];
      *pick = fw_rigid_boxes(box, 1);
      pick->flags = FW_RIGID_PICK;
      pick->entities = &b->id;
   }
   scene->parts = (fw_parts_t){parts, count};
}

static void overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *scene, fw_frame_overlay_t *out)
{
   Station *s = g->state;
   shift_module().overlay(g, view, scene, out);
   if (s->show_colliders)
   {
      fw_ui_canvas_t *hud = &s->shift.relay.hud;
      fw_ui_text(hud, 26, 96, FW_UI_BODY, 16, 1, 0x73ffe1ff, "B  /  Gib colliders");
      collider_overlay(g, view, out);
   }
}

fw_game_module_t station_module(void)
{
   static const fw_game_map_ops_t maps = {prepare, activate, release};
   fw_game_module_t m = shift_module();
   m.state_size = sizeof(Station);
   m.maps = &maps;
   m.init = start;
   m.event = event;
   m.fixed_update = update;
   m.build_scene = draw;
   m.overlay = overlay;
   return m;
}
