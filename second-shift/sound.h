#pragma once
#include "arsenal.h"

typedef enum
{
   FX_PISTOL,
   FX_WHEEL,
   FX_RIFLE,
   FX_LONG,
   FX_AUTO,
   FX_SCATTER,
   FX_PATROL,
   FX_BLAST,
   FX_FLESH,
   FX_HURT,
   FX_STEEL,
   FX_STONE,
   FX_WOOD,
   FX_CATCH,
   FX_WITHDRAW,
   FX_SEAT,
   FX_BOLT,
   FX_OPEN,
   FX_SHELLS,
   FX_CLOSE,
   FX_CYLINDER,
   FX_INDEX,
   FX_PUMP,
   FX_LEVER,
   FX_PIN,
   FX_SWING,
   FX_POUCH,
   FX_BURST,
   FX_COUNT
} Cue;

typedef struct
{
   fw_game_t *game;
   fw_audio_t *mixer;
   const fw_physics_t *bound_world;
   const fw_audio_clip_t *clips[FX_COUNT][3];
   unsigned next[FX_COUNT];
   bool hrtf, equip_pending;
   unsigned failed_emissions;
   // Optional fixed-frame recorder. Gameplay never depends on the wall clock.
   void (*record)(const char *path, unsigned slot, float gain);
} SoundBank;

fw_effect_catalog_t sound_catalog(void);
bool sound_init(SoundBank *bank, fw_game_t *game);
bool sound_bind(SoundBank *bank, const fw_physics_t *world, const fw_acoustics_t *rooms);
void sound_unbind(SoundBank *bank, const fw_physics_t *world);
void sound_play_at(SoundBank *bank, Cue cue, float gain, fw_vec3_t position);
void sound_play(SoundBank *bank, Cue cue, float gain);
void sound_explosion(SoundBank *bank, fw_vec3_t position, float scale, bool repeat);
void sound_impact(SoundBank *bank, fw_vec3_t position, fw_vec3_t normal);
void sound_muzzle(SoundBank *bank, fw_vec3_t position);
Cue shot_cue(const Loadout *k, const wk_result_t *result);
void mechanism_tick(SoundBank *bank, const Loadout *kit, uint64_t tick);
