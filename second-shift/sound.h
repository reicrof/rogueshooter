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
   fw_audio_t *mixer;
   const fw_audio_clip_t *clips[FX_COUNT][3];
   unsigned next[FX_COUNT];
   fw_audio_playback_t voices[8];
   // Optional fixed-frame recorder. Gameplay never depends on the wall clock.
   void (*record)(const char *path, unsigned slot, float gain);
} SoundBank;

bool sound_init(SoundBank *bank, fw_audio_t *audio);
void sound_play(SoundBank *bank, Cue cue, float gain);
Cue shot_cue(const Loadout *k, const wk_result_t *result);
void mechanism_tick(SoundBank *bank, const Loadout *kit, uint64_t tick);
