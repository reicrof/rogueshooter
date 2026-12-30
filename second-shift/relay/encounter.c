#include "relay.h"
#include "fieldwork/random.h"

enum { PILOT_CATEGORY = 1u << 1 };

static fw_entity_id_t spawn(RelayEncounter *encounter, unsigned kind, void *record, fw_physics_collider_t collider)
{
   return fw_entity_create(encounter->entities, (fw_entity_desc_t){
       .group = encounter->run.group, .kind = kind, .object = record, .world = encounter->world, .collider = collider});
}

static fw_entity_id_t sensor(RelayEncounter *encounter, unsigned kind, RelayRoom *room, fw_box_geometry_t box)
{
   return spawn(encounter, kind, room, (fw_physics_collider_t){
       .center = box.center, .dimensions = box.size, .trigger = true, .contact_mask = PILOT_CATEGORY});
}

enum { GROUND_PROBE };

bool relay_spawn(RelayEncounter *encounter, uint64_t seed)
{
   return relay_populate(encounter, seed, (fw_entity_id_t){0}, encounter->map.navigation);
}

bool relay_populate(RelayEncounter *encounter, uint64_t seed, fw_entity_id_t player, fw_nav_mesh_t *navigation)
{
   RelayRun *r = &encounter->run;
   uint64_t session_ticks = r->time.session_ticks;
   *r = (RelayRun){.health = 100, .pitch = -.055f, .yaw = encounter->level.player_yaw, .room = encounter->level.start};
   r->time.session_ticks = session_ticks;
   r->group = fw_entity_group_create(encounter->entities);
   if (!r->group.value)
      return false;

   r->player = player;
   if (!player.value)
   {
      r->player = spawn(encounter, RELAY_PILOT, r, (fw_physics_collider_t){
          .center = encounter->level.player_spawn, .dimensions = {.72f, 1.8f, .72f}, .type = FW_COLLIDER_CHARACTER,
          .contact_categories = PILOT_CATEGORY});
      if (!fw_entity_attach_probe(encounter->entities, r->player, GROUND_PROBE, fw_vec3(0, -1, 0), .98f))
         return false;
   }

   for (unsigned i = 0; i < encounter->level.room_count; ++i)
   {
      RelayRoom *room = &encounter->level.rooms[i];
      room->living = 0;
      room->visited = room == r->room;
      room->at_entry = room->at_reward = false;
      if (room->entry.size.x && !sensor(encounter, RELAY_ENTRY_SENSOR, room, room->entry).value)
         return false;
      if (room->reward_kind != NO_REWARD)
      {
         room->reward_id = sensor(encounter, RELAY_REWARD_SENSOR, room, room->reward);
         if (!room->reward_id.value)
            return false;
      }
      if (room->gate.size.x)
      {
         room->gate_id = spawn(encounter, RELAY_BULKHEAD, room, (fw_physics_collider_t){.center = room->gate.center, .dimensions = room->gate.size});
         if (!room->gate_id.value)
            return false;
      }
   }

   fw_random_stream_t rng = fw_rng_stream(seed, 1);
   for (unsigned i = 0; i < encounter->level.warden_count; ++i)
   {
      Warden *w = &encounter->level.wardens[i];
      bool first = w->room == encounter->level.start;
      fw_vec3_t position = fw_add(w->spawn, fw_vec3((fw_rng_unit(&rng) - .5f) * 2, 0, 0));
      w->health = first ? 3 : 4;
      w->flash_until = 0;
      ++w->room->living;
      w->id = spawn(encounter, RELAY_WARDEN, w, (fw_physics_collider_t){.center = position, .dimensions = {1.08f, 1.8f, .86f}, .type = FW_COLLIDER_CHARACTER});
      w->agent = fw_entity_attach_nav_follower(encounter->entities, w->id, navigation, first ? 1.8f : 2.4f);
      if (!w->agent)
         return false;
   }

   return true;
}

void relay_contact(fw_game_t *g, const fw_physics_contact_t *e)
{
   relay_trigger(((Relay *)g->state)->encounter, e);
}

void relay_trigger(RelayEncounter *encounter, const fw_physics_contact_t *e)
{
   RelayRun *r = &encounter->run;
   if (!e->trigger || e->b.id.value != r->player.value)
      return;

   fw_entity_ref_t ref = fw_entity_lookup(encounter->entities, e->a.id);
   RelayRoom *room = ref.object;
   if (ref.kind == RELAY_ENTRY_SENSOR)
      room->at_entry = e->entered;
   else if (ref.kind == RELAY_REWARD_SENSOR)
      room->at_reward = e->entered;
}

static void open_passage(RelayEncounter *encounter)
{
   RelayRun *r = &encounter->run;
   if (r->room->gate_id.value)
      fw_entity_request_destroy(encounter->entities, r->room->gate_id);
   r->phase = ADVANCE;
}

void relay_upgrade(RelayEncounter *encounter, RelayUpgrade upgrade)
{
   RelayRun *r = &encounter->run;
   if (r->phase != FIT_CORE)
      return;

   r->upgrade = upgrade;
   fw_entity_request_destroy(encounter->entities, r->room->reward_id);
   open_passage(encounter);
}

void relay_fit(fw_game_t *g, RelayUpgrade upgrade)
{
   Relay *app = g->state;
   if (app->encounter->run.phase != FIT_CORE)
      return;
   relay_upgrade(app->encounter, upgrade);
   fw_game_set_paused(g, false);
   fw_window_capture(g->window, true);
   if (app->confirm)
      fw_audio_play(app->audio, app->audio_bus, app->confirm, .6f, false);
}

bool relay_defeat(RelayEncounter *encounter, Warden *w)
{
   if (w->health <= 0 || !fw_entity_request_destroy(encounter->entities, w->id))
      return false;
   w->health = 0;
   --w->room->living;
   w->agent = NULL;
   return true;
}

bool relay_shoot(RelayEncounter *encounter, fw_entity_id_t target)
{
   RelayRun *r = &encounter->run;
   ++r->shots;
   r->last_shot = r->time.game_ticks;
   r->next_shot = r->last_shot + relay_fire_interval(r->upgrade);
   fw_entity_ref_t ref = fw_entity_lookup(encounter->entities, target);
   if (ref.kind != RELAY_WARDEN)
      return false;

   Warden *w = ref.object;
   if (w->health <= 0)
      return false;

   ++r->hits;
   w->flash_until = r->time.game_ticks + FW_TICKS_MS(100);
   int damage = r->upgrade == OVERCHARGE ? 2 : 1;
   if (w->health <= damage)
      return relay_defeat(encounter, w);
   w->health -= damage;
   return true;
}

fw_entity_id_t relay_aim(const fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *scene)
{
   return relay_target(((const Relay *)g->state)->encounter, g->frame, view, scene, NULL);
}

fw_entity_id_t relay_target(const RelayEncounter *encounter, fw_alloc_t *frame, const fw_view_t *view,
                      const fw_scene_draw_t *scene, fw_surface_hit_t *wall)
{
   fw_scene_hit_t hit;
   fw_scene_ray_query_t ray = {scene, encounter->world, frame, {view->camera.eye, view->forward, 65}};
   bool found = fw_scene_ray_next(&ray, NULL, &hit, NULL);
   if (wall)
      *wall = found && hit.kind == FW_SCENE_FIXED && !hit.entity.value ? hit.surface : (fw_surface_hit_t){0};
   if (found && (hit.kind == FW_SCENE_BOX || hit.kind == FW_SCENE_PART || hit.kind == FW_SCENE_SKIN))
      return hit.entity;
   return (fw_entity_id_t){0};
}

fw_entity_id_t relay_sample_target(const fw_game_t *g, float alpha)
{
   fw_alloc_tmp_t tmp = fw_alloc_tmp_begin(g->frame);
   fw_view_t view = fw_game_play_view(g, alpha);
   fw_scene_draw_t scene = fw_game_build_scene(g, &view, alpha);
   fw_entity_id_t id = relay_aim(g, &view, &scene);
   fw_alloc_tmp_end(&tmp);
   return id;
}

void relay_update(fw_game_t *g, bool paused)
{
   Relay *app = g->state;
   RelayRun *r = &app->encounter->run;
   fw_game_time_step(&r->time, paused);
   if (paused)
      return;

   // A tap uses its captured pose. Automatic fire samples each due simulation tick.
   bool fire = r->pending_shot || fw_game_action_down(g, FIRE);
   if (fire && fw_window_captured(g->window) && r->time.game_ticks >= r->next_shot)
   {
      fw_entity_id_t target = r->pending_shot ? r->shot_target : relay_sample_target(g, 1);
      if (app->pulse)
         fw_audio_play(app->audio, app->audio_bus, app->pulse, .5f, false);
      if (relay_shoot(app->encounter, target) && app->confirm)
         fw_audio_play(app->audio, app->audio_bus, app->confirm, .35f, false);
   }
   r->pending_shot = false;

   relay_advance(app->encounter);
   if (r->phase == FIT_CORE || r->phase >= ESCAPED)
   {
      r->jump = false;
      fw_game_set_paused(g, true);
      fw_window_capture(g->window, false);
      return;
   }

   float forward = fw_game_action_down(g, FORWARD) - fw_game_action_down(g, BACK);
   float right = fw_game_action_down(g, RIGHT) - fw_game_action_down(g, LEFT);
   float speed = 5.8f / fmaxf(1, hypotf(forward, right));
   float s = sinf(r->yaw), c = cosf(r->yaw);
   float vy = fw_entity_velocity(g->entities, r->player).y;
   fw_ray_hit_t ground = fw_entity_probe_hit(g->entities, r->player, GROUND_PROBE);
   if (r->jump && ground.body && ground.normal.y > .65f && vy < .8f)
      vy = 5.4f;
   r->jump = false;
   fw_vec3_t velocity = fw_vec3(speed * (forward * s + right * c), vy, speed * (right * s - forward * c));
   fw_entity_set_velocity(g->entities, r->player, velocity);
}

void relay_advance(RelayEncounter *encounter)
{
   RelayRun *r = &encounter->run;
   if (r->phase == ADVANCE)
   {
      for (unsigned i = 0; i < encounter->level.room_count; ++i)
      {
         RelayRoom *room = &encounter->level.rooms[i];
         if (room->at_entry && !room->visited)
         {
            room->visited = true;
            r->room = room;
            r->phase = FIGHT;
            break;
         }
      }
   }

   if (r->phase == FIGHT && !r->room->living)
   {
      if (r->room->reward_kind == CORE_REWARD)
         r->phase = FIND_CORE;
      else if (r->room->reward_kind == EXIT_REWARD)
      {
         open_passage(encounter);
         r->phase = EXTRACTION;
      }
      else
         open_passage(encounter);
   }
   if (r->phase == FIND_CORE && r->room->at_reward)
   {
      r->phase = FIT_CORE;
      return;
   }
   if (r->phase == EXTRACTION && r->room->at_reward)
   {
      r->phase = ESCAPED;
      return;
   }

   fw_vec3_t player = fw_entity_pose(encounter->entities, r->player, 1).position;
   for (unsigned i = 0; i < encounter->level.warden_count; ++i)
   {
      Warden *w = &encounter->level.wardens[i];
      if (w->health <= 0 || w->room != r->room)
         continue;

      if (r->time.game_ticks % FW_TICKS_MS(250) == 1 || fw_nav_status(w->agent) == FW_NAV_IDLE)
         fw_nav_set_goal(w->agent, fw_add(player, fw_vec3(0, -.9f, 0)));

      fw_vec3_t delta = fw_sub(fw_entity_pose(encounter->entities, w->id, 1).position, player);
      if (fw_dot(delta, delta) < 2.25f && r->time.game_ticks >= r->hurt_until)
      {
         r->health -= 20;
         r->hurt_until = r->time.game_ticks + FW_TICKS_MS(750);
         if (r->health <= 0)
         {
            r->phase = DOWN;
            return;
         }
      }
   }
}
