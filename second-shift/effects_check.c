#include "station.h"
#include "readback.h"

typedef struct
{
   Station station;
   unsigned frame, emissions, marks;
   uint64_t paused_tick;
   uint64_t visible_hash;
   float paused_seconds;
   fw_entity_id_t cargo;
   fw_vec3_t before;
} EffectCheck;

static bool start(fw_game_t *g)
{
   if (!station_module().init(g))
      return false;
   EffectCheck *t = g->state;
   t->station.pacified = true;
   CHECK(t->station.sounds.mixer && t->station.sounds.hrtf);
   CHECK(t->station.sounds.bound_world == t->station.shift.relay.encounter->world);
   CHECK(t->station.habitat->acoustics.count >= 2);
   return true;
}

static void update(fw_game_t *g, bool paused)
{
   station_module().fixed_update(g, paused);
   EffectCheck *t = g->state;
   if (paused || t->emissions)
      return;
   Station *s = &t->station;
   fw_view_t view = fw_game_play_view(g, 1);
   fw_vec3_t ground = fw_add(view.camera.eye, fw_vec3(0, 0, -3));
   fw_ray_hit_t floor = fw_physics_ray_fixed(s->shift.relay.encounter->world, ground, fw_vec3(0, -1, 0), 8);
   CHECK(floor.body);
   fw_scene_hit_t hit = {.surface = {.point = fw_add(ground, fw_vec3(0, -floor.distance, 0)), .normal = floor.normal}};
   impact_mark(g, &hit, 1, .35f);
   sound_play_at(&s->sounds, FX_BURST, .5f, fw_add(view.camera.eye, fw_vec3(-4, 0, -3)));
   sound_play_at(&s->sounds, FX_STEEL, .4f, fw_add(view.camera.eye, fw_vec3(4, 0, -3)));
   sound_explosion(&s->sounds, hit.surface.point, 1, false);
   s->arsenal.kit.charge.position = hit.surface.point;
   s->arsenal.kit.charge.detonate = s->shift.relay.encounter->run.time.game_ticks;

   const Freight *freight = &s->habitat->freight;
   CHECK(freight->count);
   t->cargo = freight->items[0].id;
   t->before = fw_entity_position(g->entities, t->cargo);
   fw_alloc_tmp_t tmp = fw_alloc_tmp_begin(g->frame);
   fw_scene_draw_t scene = fw_game_build_scene(g, &view, 1);
   fw_scene_ray_query_t query = {
       .scene = &scene,
       .scratch = g->frame,
       .ray = {.origin = fw_add(t->before, fw_vec3(0, 2, 0)), .direction = {0, -1, 0}, .range = 3}};
   fw_scene_hit_t cargo_hit;
   CHECK(fw_scene_ray_next(&query, NULL, &cargo_hit, NULL));
   CHECK(cargo_hit.kind == FW_SCENE_PART && cargo_hit.entity.value == t->cargo.value);
   CHECK(cargo_hit.receiver.entity.value == t->cargo.value);
   impact_mark(g, &cargo_hit, 3, .25f);
   fw_alloc_tmp_end(&tmp);
   CHECK(fw_entity_set_velocity(g->entities, t->cargo, fw_vec3(2, 1, 0)));
   t->marks = fw_decals_count(g->level);
   CHECK(t->marks >= 3 && fw_particles_count(g->level) >= 50);
   ++t->emissions;
}

static void overlay(fw_game_t *g, const fw_view_t *view, const fw_scene_draw_t *scene, fw_frame_overlay_t *out)
{
   station_module().overlay(g, view, scene, out);
   fw_renderer_capture_next(g->renderer, false);
}

static void presented(fw_game_t *g, fw_frame_info_t info)
{
   EffectCheck *t = g->state;
   Station *s = &t->station;
   unsigned frame = ++t->frame;
   CHECK(info.draws && !info.volumes_dropped);
   if (frame == 5)
   {
      CHECK(info.volumes_drawn && s->sounds.failed_emissions == 0);
      CHECK(readback(g->renderer, info, "effects-port.png"));
      fw_view_t view = fw_game_play_view(g, 1);
      unsigned marks = fw_decals_count(g->level), particles = fw_particles_count(g->level);
      for (unsigned i = 0; i < 3; ++i)
      {
         fw_alloc_tmp_t tmp = fw_alloc_tmp_begin(g->frame);
         fw_scene_draw_t scene = fw_game_build_scene(g, &view, 1);
         CHECK(scene.volumes.count && scene.light_count >= 3);
         fw_alloc_tmp_end(&tmp);
      }
      CHECK(fw_decals_count(g->level) == marks && fw_particles_count(g->level) == particles);
   }
   if (frame == 10)
   {
      fw_vec3_t moved = fw_sub(fw_entity_position(g->entities, t->cargo), t->before);
      CHECK(fw_dot(moved, moved) > .001f && fw_decals_count(g->level) >= t->marks);
      fw_game_set_paused(g, true);
      t->paused_tick = fw_decals_tick(g->level);
      fw_view_t view = fw_game_play_view(g, 1);
      t->paused_seconds = fw_game_build_scene(g, &view, 1).volumes.seconds;
   }
   // Let presentation-time local-shadow fades finish before exact image checks.
   if (frame == 11)
      SDL_Delay(120);
   if (frame == 12)
   {
      t->visible_hash = readback(g->renderer, info, "effects-on.png");
      CHECK(fw_renderer_set_feature(g->renderer, FW_RENDER_DECALS, false));
   }
   if (frame == 13)
   {
      CHECK(readback(g->renderer, info, "effects-no-decals.png") != t->visible_hash);
      CHECK(fw_renderer_set_feature(g->renderer, FW_RENDER_DECALS, true));
   }
   if (frame == 14)
   {
      CHECK(readback(g->renderer, info, NULL) == t->visible_hash);
      CHECK(fw_renderer_set_feature(g->renderer, FW_RENDER_VOLUMES, false));
   }
   if (frame == 15)
   {
      CHECK(!info.volumes_drawn);
      CHECK(readback(g->renderer, info, "effects-no-volumes.png") != t->visible_hash);
      CHECK(fw_renderer_set_feature(g->renderer, FW_RENDER_VOLUMES, true));
   }
   if (frame == 16)
      CHECK(readback(g->renderer, info, NULL) == t->visible_hash);
   if (frame == 20)
   {
      CHECK(fw_decals_tick(g->level) == t->paused_tick);
      fw_view_t view = fw_game_play_view(g, 1);
      CHECK(fw_game_build_scene(g, &view, 1).volumes.seconds == t->paused_seconds);
      fw_game_event_t restart = {.type = FW_GAME_KEY_DOWN, .action = RESTART, .key = FW_KEY_R};
      station_module().event(g, &restart);
      CHECK(!fw_game_paused(g) && fw_decals_count(g->level) == 0 && fw_particles_count(g->level) == 0);
   }
   if (frame == 30 || frame == 40 || frame == 50)
   {
      unsigned district = frame / 10 - 2;
      CHECK(fw_game_load_map(g, destinations[district].path));
      CHECK(s->sounds.bound_world == s->shift.relay.encounter->world);
      CHECK(s->habitat->acoustics.count && !fw_decals_count(g->level) && !fw_particles_count(g->level));
   }
   if (frame == 60)
   {
      CHECK(s->sounds.failed_emissions == 0);
      puts(
          "PASS HRTF, occlusion rebinding, room acoustics, moving decals, particles, volumes, pause, restart and four "
          "maps");
      fw_game_exit(g, 0);
   }
}

int main(void)
{
   RelayOptions options = {.seed = 1219, .map_path = SHIFT_MAP};
   fw_game_config_t config = station_config(options.map_path);
   config.width = 800;
   config.height = 450;
   config.offscreen = true;
   config.fixed_frame = true;
   config.immediate_present = true;
   config.input.file = NULL;
   fw_game_module_t module = station_module();
   module.state_size = sizeof(EffectCheck);
   module.init = start;
   module.fixed_update = update;
   module.overlay = overlay;
   module.presented = presented;
   return fw_game_run(&config, &module, &options);
}
