#pragma once
#include "shift.h"

typedef enum
{
   FORGE,
   SHOTGUN,
   LEVER,
   REVOLVER,
   SIDEARM,
   PATROL,
   MELEE,
   THROWABLE,
   SLOTS
} Slot;
typedef enum
{
   NONE,
   BOX,
   CYLINDER,
   BREAK,
   TUBE,
   POUCH
} Feed;
Feed weapon_feed(Slot slot, const wk_pose_t *p, const char *action, const wk_node_t **magazine);

enum
{
   GRIP,
   CRADLE,
   SLEEVE,
   UPPER,
   LOAD,
   CARRIER,
   FLASH,
   HAND_PARTS
};
typedef struct
{
   wk_state_t gun;
   unsigned ammo;
} Weapon;

typedef struct
{
   wk_state_t model;
   fw_vec3_t position, velocity;
   fw_view_t launch;
   uint64_t born, detonate;
   bool active, hit;
} Charge;

typedef struct
{
   float previous, x, v;
} Spring;
typedef struct
{
   Spring walk, side, pan, look, air, bounce, rear, rise, twist;
   float step, previous_step, yaw, pitch, vy;
   bool sampled;
} Handling;

typedef struct
{
   Weapon weapons[SLOTS];
   Slot slot;
   unsigned axis;
   RelayUpgrade core;
   uint64_t ready, reload, draw, impact;
   unsigned reload_ticks;
   Feed feed;
   Handling motion;
   Slot stowed;
   float stowed_reload;
   bool grounded;
   Charge charge;
} Loadout;

typedef struct
{
   wk_art_t art[SLOTS];
   const fw_part_t *hands[HAND_PARTS];
   int open, pull, fist, release, pinch;
   Loadout kit;
   fw_view_t tap;
} Arsenal;

extern const char *const weapon_names[SLOTS];
bool arsenal_init(fw_game_t *g);
bool arsenal_reset(Arsenal *a);
void arsenal_event(fw_game_t *g, const fw_game_event_t *ev);
void arsenal_tick(fw_game_t *g);
void handling_tick(Loadout *k, const RelayRun *r, fw_vec3_t velocity, bool grounded, bool fired);
fw_vec3_t release_point(const Loadout *k, fw_view_t *view, uint64_t tick);
void arsenal_overlay(fw_game_t *g, const fw_view_t *view, fw_frame_overlay_t *out);
void arsenal_world(const fw_scene_context_t *ctx, fw_scene_draw_t *scene);
void arsenal_select(Loadout *k, Slot slot, uint64_t tick);
bool arsenal_tune(Loadout *k, wk_levels_t levels, uint64_t tick);
unsigned weapon_capacity(const wk_state_t *gun);
