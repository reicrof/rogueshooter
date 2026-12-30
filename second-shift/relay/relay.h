#pragma once

#include "fieldwork/audio.h"
#include "encounter.h"
#include "fieldwork/game_time.h"
#include "fieldwork/map.h"

typedef struct RelayOptions
{
   uint64_t seed;
   const char *map_path;
} RelayOptions;

enum RelayAction
{
   FORWARD, BACK, LEFT, RIGHT, JUMP, FIRE, POWER, CYCLE, PAUSE, RESTART, QUIT, ACTION_COUNT
};

typedef struct Relay
{
   RelayEncounter *encounter;
   fw_map_draw_t drawing;
   fw_ui_canvas_t hud;
   fw_audio_t *audio;
   unsigned audio_bus;
   bool owns_audio;
   const fw_audio_clip_t *pulse, *confirm;
   uint64_t seed;
   bool menu;
} Relay;

extern const fw_box_mesh_t relay_warden_mesh;
extern const fw_rigid_palette_t warden_palette;
extern const fw_game_module_t relay_module;

fw_game_config_t relay_config(void);
bool relay_spawn(RelayEncounter *encounter, uint64_t seed);
void relay_contact(fw_game_t *game, const fw_physics_contact_t *contact);
void relay_update(fw_game_t *game, bool paused);
void relay_fit(fw_game_t *game, RelayUpgrade upgrade);
fw_camera_t relay_camera(const fw_game_t *game, float alpha);
fw_entity_id_t relay_aim(const fw_game_t *game, const fw_view_t *view, const fw_scene_draw_t *scene);
fw_entity_id_t relay_sample_target(const fw_game_t *game, float alpha);
void relay_scene(const fw_scene_context_t *ctx, fw_scene_draw_t *scene);
void relay_overlay(fw_game_t *game, const fw_view_t *view, const fw_scene_draw_t *scene, fw_frame_overlay_t *out);
