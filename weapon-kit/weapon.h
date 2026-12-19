#pragma once
#include <fieldwork/renderer.h>
#include <fieldwork/memory.h>
#include <fieldwork/view.h>

enum
{
   WK_INPUTS = 4,
   WK_STATS = 8,
   WK_CHANNELS = 24,
   WK_NODES = 48,
   WK_RANK = 5
};
typedef struct
{
   uint8_t rank[WK_INPUTS];
} wk_levels_t;

// Value records. Store these in the game's simulation world.
typedef struct
{
   uint32_t recipe;
   wk_levels_t levels;
   float fraction[WK_INPUTS];  // Sub-rank offsets for continuous input. Zero for normal upgrades.
   float from[WK_CHANNELS];
   uint64_t morph_start, action_start;
   uint16_t action_ticks;
   uint8_t action_form;
} wk_state_t;

typedef struct
{
   uint32_t recipe;
   uint8_t form;
   float stats[WK_STATS];
} wk_result_t;

// A node grows from its base toward its tip in grip space.
// Local X points right, Y up and Z forward. Pitch is in radians.
typedef struct
{
   fw_vec3_t base, tip, size;
   float pitch, visibility;
   float keys[FW_PART_WEIGHTS];
} wk_node_t;
typedef struct
{
   uint32_t recipe;
   unsigned count;
   wk_node_t nodes[WK_NODES];
} wk_pose_t;

unsigned wk_count(void);
const char *wk_name(unsigned index);
const char *wk_axis(uint32_t recipe, unsigned index);
const char *wk_stat_name(uint32_t recipe, unsigned index);
bool wk_equip(wk_state_t *out, const char *name, wk_levels_t levels);
// Direct manipulation. Evaluate fractional ranks immediately, keeping any action in progress.
// The caller owns the animation of the input vector. Form minima remain inclusive.
bool wk_drive(wk_state_t *state, const float ranks[WK_INPUTS]);
bool wk_resolve(const wk_state_t *state, wk_result_t *result);
const char *wk_form(const wk_result_t *result);
const char *wk_action(const wk_result_t *result);
bool wk_stat(const wk_result_t *result, const char *name, float *value);

// Call at an unpaused simulation boundary. Deadlines are game ticks.
// The caller owns resources like ammo and charges. A use returns a value snapshot.
bool wk_retarget(wk_state_t *state, wk_levels_t levels, uint64_t tick);
bool wk_begin(wk_state_t *state, uint64_t tick, wk_result_t *event);

// Pure reads. Tick is the start of the interval and alpha is a fraction of it.
bool wk_sample(const wk_state_t *state, uint64_t tick, float alpha, wk_pose_t *pose);
const wk_node_t *wk_socket(const wk_pose_t *pose, const char *name);

// Host-only bindings. Resolve once per recipe and reuse across frames.
typedef struct
{
   uint32_t recipe;
   const fw_part_t *meshes[WK_NODES];
   int slots[WK_NODES][FW_PART_WEIGHTS];
   fw_part_pose_t mounts[WK_NODES];
} wk_art_t;
const char *wk_library(uint32_t recipe);
bool wk_bind(wk_art_t *art, uint32_t recipe, const fw_part_library_t *library);
bool wk_meshes(
    const wk_pose_t *pose,
    const wk_art_t *art,
    const fw_view_t *basis,
    fw_vec3_t origin,
    float scale,
    fw_alloc_t *frame,
    fw_parts_t *out);

// Append to an existing HUD. The caller supplies the hand offset in view space.
// For a world object, assign the batch to a slot already allocated by the game.
bool wk_overlay(
    const wk_pose_t *pose,
    const fw_view_t *view,
    fw_vec3_t hand,
    float scale,
    fw_alloc_t *frame,
    fw_frame_overlay_t *out);
bool wk_world_batch(
    const wk_pose_t *pose,
    fw_vec3_t origin,
    float heading,
    float scale,
    fw_alloc_t *frame,
    fw_rigid_batch_t *out);
