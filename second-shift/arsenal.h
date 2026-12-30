#pragma once
#include "shift.h"
#include "frontier.h"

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
   FRONTIER,
   SLOTS
} Slot;
typedef enum
{
   NONE,
   BOX,
   CYLINDER,
   BREAK,
   TUBE,
   POUCH,
   GATE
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
   COURIER_GRIP,
   COURIER_SUPPORT,
   COURIER_SLEEVE,
   PILGRIM_GRIP,
   OUTRIDER_GRIP,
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
   Spring walk, side, pan, look, air, bounce, rear, rise, twist, inspection;
   float step, previous_step, yaw, pitch, vy;
   bool sampled;
} Handling;

typedef struct
{
   Weapon weapons[SLOTS];
   WeaponBuild courier, frontier;
   unsigned salvage;
   Slot slot;
   unsigned axis;
   RelayUpgrade core;
   uint64_t ready, reload, draw, impact, inspection_start;
   unsigned reload_ticks;
   Feed feed;
   Handling motion;
   Slot stowed;
   float stowed_reload;
   bool grounded, inspecting;
   Charge charge;
} Loadout;

typedef struct
{
   wk_art_t art[SLOTS];
   CourierArt courier[COURIER_FRAMES];
   FrontierArt frontier[FRONTIER_FRAMES];
   const fw_part_t *hands[HAND_PARTS];
   int open, pull, fist, release, pinch;
   int cock;
   int squeeze, clear, lift, deep, brace, reach, clasp;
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
unsigned weapon_capacity(const Loadout *k, Slot slot);
static inline bool stepped(Slot slot)
{
   return slot == SIDEARM || slot == FRONTIER;
}
static inline bool hand_weapon(Slot slot)
{
   return slot == MELEE || slot == THROWABLE;
}
static inline WeaponBuild weapon_build(const Loadout *k, Slot slot)
{
   return slot == FRONTIER ? k->frontier : k->courier;
}
static inline FrameSpec frame_spec(Slot slot, WeaponBuild c)
{
   return slot == FRONTIER ? frontier_spec(c) : courier_spec(c);
}
static inline unsigned frame_count(Slot slot)
{
   return slot == FRONTIER ? FRONTIER_FRAMES : COURIER_FRAMES;
}
static inline unsigned frame_max(Slot slot, unsigned stage)
{
   if (slot != FRONTIER)
      return FITTED;
   unsigned ranks = frontier_spec((WeaponBuild){.stage = stage}).extra;
   return cylinder_fittings(ranks) | LONG_BARREL | FITTING;
}
static inline unsigned frame_next(Slot slot, WeaponBuild c, unsigned axis)
{
   unsigned mask = axis ? 1u << axis : frame_max(slot, c.stage) & CYLINDER_BITS;
   unsigned remaining = mask & ~c.fitted;
   return remaining & -remaining;
}
static inline bool frame_ready(Slot slot, WeaponBuild c)
{
   return c.fitted == frame_max(slot, c.stage) && c.stage + 1 < frame_count(slot);
}
bool frame_set(Loadout *k, unsigned stage, unsigned fitted);
