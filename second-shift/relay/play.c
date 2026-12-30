#include "relay.h"
#include "../../editor_catalog.h"
#include "carbine.h"

#include <stdio.h>

static const fw_binding_t actions[ACTION_COUNT] = {
    [FORWARD] = {"forward", "Move forward", .key = FW_KEY_W},
    [BACK] = {"back", "Move back", .key = FW_KEY_S},
    [LEFT] = {"left", "Move left", .key = FW_KEY_A},
    [RIGHT] = {"right", "Move right", .key = FW_KEY_D},
    [FIRE] = {"fire", "Fire carbine", .key = FW_MOUSE_LEFT},
    [JUMP] = {"jump", "Jump", .key = FW_KEY_SPACE},
    [POWER] = {"overcharge", "Fit overcharge", .key = FW_KEY_LEFT},
    [CYCLE] = {"quick_cycle", "Fit quick cycle", .key = FW_KEY_RIGHT},
    [PAUSE] = {"pause", "Pause or resume", .key = FW_KEY_ESCAPE},
    [RESTART] = {"restart", "Restart run", .key = FW_KEY_R},
    [QUIT] = {"quit", "Quit from menu", .key = FW_KEY_RETURN}};

fw_game_config_t relay_config(void)
{
   return (fw_game_config_t){
       .title = "Rogue Shooter / Stock", .width = 1280, .height = 720, .resizable = true,
       .threaded_physics = true, .instance_capacity = RELAY_ENTITY_CAPACITY + 8,
       .entity_capacity = RELAY_ENTITY_CAPACITY, .group_capacity = 2, .level_bytes = 32 << 20,
       .input = {.actions = actions, .count = ACTION_COUNT, .file = "relay-bindings.cfg",
                 .organization = "RogueShooter", .preferences_app = "Second Shift"}};
}

static void release_map(fw_game_map_t *map)
{
   RelayEncounter *encounter = map->data;
   if (!encounter)
      return;
   fw_map_remove(&encounter->map);
   if (encounter->world)
      fw_physics_destroy(encounter->world);
}

static bool prepare_map(const fw_game_t *g, fw_game_map_t *candidate)
{
   const Relay *app = g->state;
   RelayEncounter *encounter = fw_world_new(candidate->level, RelayEncounter);
   candidate->data = encounter;
   encounter->entities = candidate->entities;
   encounter->world = fw_physics_create(candidate->level);

   fw_nav_profile_t profile = {1.8f, .55f, .25f, 40};
   if (!encounter->world || !relay_read_level(&encounter->level, candidate->asset, candidate->level) ||
       !fw_map_place(&encounter->map, candidate->asset, (fw_vec3_t){0}, encounter->world, &profile, 4) ||
       !encounter->map.navigation)
      return false;

   if (app->encounter)
      encounter->run.time.session_ticks = app->encounter->run.time.session_ticks;
   return relay_spawn(encounter, app->seed);
}

static void activate_map(fw_game_t *g, const fw_game_map_t *ready)
{
   Relay *app = g->state;
   app->encounter = ready->data;
   app->drawing = ready->drawing;
   app->drawing.geometry = fw_geometry_static();
   app->menu = false;
   fw_game_set_paused(g, false);
}

static const fw_game_map_ops_t maps = {prepare_map, activate_map, release_map};

static bool start(fw_game_t *g)
{
   Relay *app = g->state;
   const RelayOptions *options = g->launch;
   app->seed = options->seed;
   if (!options->map_path || !fw_game_load_map(g, options->map_path))
      return false;

   const unsigned slots = 8;
   app->audio = fw_game_effect_audio(g);
   app->owns_audio = !app->audio;
   app->audio_bus = app->owns_audio ? 0 : 1;
   if (app->owns_audio)
      app->audio = fw_audio_open(&slots, 1);
   if (app->audio)
   {
      app->pulse = fw_audio_load(app->audio, CARBINE_SHOT);
      app->confirm = fw_audio_load(app->audio, CARBINE_HIT);
   }
   if (!app->pulse || !app->confirm)
      fw_log(FW_LOG_WARNING, "Relay", "Carbine audio unavailable: %s", fw_audio_error());

   return fw_window_capture(g->window, true);
}

static void shutdown(fw_game_t *g)
{
   Relay *app = g->state;
   if (app->owns_audio)
      fw_audio_close(app->audio);
}

static void set_menu(fw_game_t *g, bool menu)
{
   Relay *app = g->state;
   app->menu = menu;
   app->encounter->run.jump = app->encounter->run.pending_shot = false;
   fw_game_set_paused(g, menu || app->encounter->run.phase == FIT_CORE || app->encounter->run.phase >= ESCAPED);
   fw_window_capture(g->window, !fw_game_paused(g));
}

static void event(fw_game_t *g, const fw_game_event_t *e)
{
   Relay *app = g->state;
   RelayRun *r = &app->encounter->run;
   if (e->type == FW_GAME_FOCUS_LOST)
   {
      if (!fw_game_paused(g))
         set_menu(g, true);
      return;
   }
   if (e->type == FW_GAME_POINTER_MOVE && !fw_game_paused(g) && fw_window_captured(g->window))
   {
      r->yaw = remainderf(r->yaw + .0023f * e->dx, 6.2831853f);
      r->pitch = fmaxf(-1.48f, fminf(1.48f, r->pitch - .0023f * e->dy));
   }
   if (!fw_game_event_pressed(e))
      return;

   if (e->action == PAUSE)
      set_menu(g, !app->menu);
   else if (fw_game_paused(g) && e->action == QUIT)
      fw_game_exit(g, 0);
   else if (fw_game_paused(g) && e->action == RESTART)
   {
      fw_entity_group_request_destroy(g->entities, r->group);
      fw_game_drain_entities(g);
      if (!relay_spawn(app->encounter, app->seed))
         fw_game_exit(g, 1);
      else
      {
         app->menu = false;
         fw_game_set_paused(g, false);
         fw_game_reset_timing(g);
         fw_window_capture(g->window, true);
      }
   }
   else if (!app->menu && r->phase == FIT_CORE && (e->action == POWER || e->action == CYCLE))
      relay_fit(g, e->action == POWER ? OVERCHARGE : QUICK_CYCLE);
   else if (!fw_game_paused(g) && fw_window_captured(g->window))
   {
      if (e->action == FIRE && !r->pending_shot)
      {
         r->shot_target = relay_sample_target(g, fw_game_alpha(g));
         r->pending_shot = true;
      }
      if (e->action == JUMP)
         r->jump = true;
   }
}

static fw_physics_t *physics(fw_game_t *g)
{
   return ((Relay *)g->state)->encounter->world;
}

static const char *relay_entity_name(uint16_t kind)
{
   static const char *const names[] = {
       [RELAY_PILOT] = "Pilot", [RELAY_WARDEN] = "Warden", [RELAY_BULKHEAD] = "Bulkhead",
       [RELAY_ENTRY_SENSOR] = "Entry sensor", [RELAY_REWARD_SENSOR] = "Reward sensor"};
   return kind < sizeof(names) / sizeof(*names) ? names[kind] : NULL;
}

static const fw_game_timeline_ops_t timeline = {.name = relay_entity_name};

const fw_game_module_t relay_module = {
    .timeline = &timeline,
    .editor_groups = "Relay",
    .editor_catalog = rogue_editor_catalog,
    .state_size = sizeof(Relay),
    .init = start,
    .review_map = relay_review,
    .maps = &maps,
    .event = event,
    .fixed_update = relay_update,
    .contact = relay_contact,
    .physics_tick = physics,
    .camera = relay_camera,
    .build_scene = relay_scene,
    .overlay = relay_overlay,
    .shutdown = shutdown};
