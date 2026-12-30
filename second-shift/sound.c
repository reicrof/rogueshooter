#include "sound.h"
#include "fieldwork/log.h"
#include <stdio.h>
#include <string.h>

static const char *const names[FX_COUNT] = {
    "pistol",   "wheel", "rifle", "long",  "auto",     "scatter", "patrol", "blast",        "flesh",  "hurt",
    "steel",    "stone", "wood",  "catch", "withdraw", "seat",    "bolt",   "open",         "shells", "close",
    "cylinder", "index", "pump",  "lever", "pin",      "swing",   "pouch",  "ragwing-burst"};

static unsigned takes(Cue cue)
{
   return cue <= FX_BLAST ? 3 : cue <= FX_WOOD ? 2 : 1;
}

static void clip_path(char path[100], Cue cue, unsigned i)
{
   if (takes(cue) > 1)
      snprintf(path, 100, "assets/audio/yard/%s%u.wav", names[cue], i);
   else
      snprintf(path, 100, "assets/audio/%s%s.wav", cue == FX_BURST ? "" : "yard/", names[cue]);
}

bool sound_init(SoundBank *bank, fw_audio_t *audio)
{
   bank->mixer = audio;
   if (!audio)
      return true;
   bool ok = true;
   for (Cue cue = 0; cue < FX_COUNT; cue++)
      for (unsigned i = 0; i < takes(cue); i++)
      {
         char path[100];
         clip_path(path, cue, i);
         bank->clips[cue][i] = fw_audio_load_wav(audio, path);
         if (!bank->clips[cue][i])
         {
            fw_log(FW_LOG_WARNING, "sound", "Cannot load %s", path);
            ok = false;
         }
      }
   return ok;
}

void sound_play(SoundBank *bank, Cue cue, float gain)
{
   unsigned n = bank->next[cue]++;
   const fw_audio_clip_t *clip = bank->clips[cue][n % takes(cue)];
   if (!clip || gain <= 0)
      return;
   // Budget the eight Relay voices. Rapid fire can replace old report tails
   // without drowning out a hit, the suit taking damage or a new reload.
   unsigned slot = cue < FX_BLAST    ? n % 3
                   : cue == FX_BLAST ? 3
                   : cue == FX_BURST ? 4
                   : cue == FX_HURT  ? 5
                   : cue <= FX_WOOD  ? 6
                                     : 7;
   if (bank->record)
   {
      char path[100];
      clip_path(path, cue, n % takes(cue));
      bank->record(path, slot, gain);
   }
   if (bank->voices[slot])
      fw_audio_stop(bank->mixer, bank->voices[slot]);
   bank->voices[slot] = fw_audio_play(bank->mixer, 0, clip, gain, false);
}

Cue shot_cue(const Loadout *k, const wk_result_t *v)
{
   Slot slot = k->slot;
   if (slot == FRONTIER)
      return k->frontier.stage == OUTRIDER ? FX_LONG : FX_WHEEL;
   if (slot == SIDEARM)
      return (Cue[]){FX_PISTOL, FX_PISTOL, FX_AUTO, FX_RIFLE}[k->courier.stage];
   const char *form = wk_form(v), *action = wk_action(v);
   if (slot == THROWABLE)
      return FX_PIN;
   if (slot == MELEE)
      return FX_SWING;
   if (slot == PATROL)
      return FX_PATROL;
   if (slot == SHOTGUN || strstr(form, "shotgun") || !strcmp(form, "double_barrel"))
      return FX_SCATTER;
   if (!strcmp(action, "index") || !strcmp(form, "heavy"))
      return FX_WHEEL;
   if (!strcmp(form, "marksman") || !strcmp(form, "sniper") || !strcmp(form, "slug_rifle"))
      return FX_LONG;
   if (!strcmp(form, "pistol"))
      return FX_PISTOL;
   if (!strcmp(action, "auto") || !strcmp(action, "sustain"))
      return FX_AUTO;
   return FX_RIFLE;
}

void mechanism_tick(SoundBank *bank, const Loadout *k, uint64_t tick)
{
   const wk_state_t *w = &k->weapons[k->slot].gun;
   if (k->reload_ticks)
   {
      if (k->feed == GATE)
      {
         unsigned elapsed = tick - k->reload;
         if (elapsed == 6)
            sound_play(bank, FX_POUCH, .32f);
         if (elapsed >= GATE_IN && elapsed < k->reload_ticks - GATE_OUT && (elapsed - GATE_IN) % GATE_FEED == GATE_SEAT)
            sound_play(bank, FX_SEAT, .37f);
         return;
      }
      // Match the four landmarks of the hand rig, even for different durations.
      static const Cue reload[][4] = {
          [BOX] = {FX_CATCH, FX_WITHDRAW, FX_SEAT, FX_BOLT},
          [CYLINDER] = {FX_CYLINDER, FX_SHELLS, FX_SEAT, FX_CLOSE},
          [BREAK] = {FX_OPEN, FX_SHELLS, FX_SHELLS, FX_CLOSE},
          [TUBE] = {FX_CATCH, FX_POUCH, FX_SHELLS, FX_BOLT},
          [POUCH] = {FX_POUCH, FX_CATCH, FX_POUCH, FX_SEAT}};
      static const unsigned timing[] = {13, 29, 66, 80};
      for (unsigned i = 0; i < 4; i++)
         if (tick == k->reload + (k->reload_ticks * timing[i] + 50) / 100)
            sound_play(bank, reload[k->feed][i], i < 2 ? .32f : .44f);
      return;
   }
   if (k->inspecting && k->slot == FRONTIER && k->frontier.stage != OUTRIDER)
   {
      unsigned elapsed = tick - k->inspection_start;
      if (elapsed == INSPECT_OPEN)
         sound_play(bank, FX_CYLINDER, .22f);
      if (elapsed == INSPECT_CLOSE)
         sound_play(bank, FX_CLOSE, .22f);
   }
   if (k->slot == SIDEARM || !w->action_ticks || tick <= w->action_start || tick >= w->action_start + w->action_ticks)
      return;
   unsigned age = tick - w->action_start;
   bool open = age == (w->action_ticks * 35u + 50) / 100;
   if (!open && age != (w->action_ticks * 68u + 50) / 100)
      return;
   if (k->slot == FRONTIER)
   {
      if (k->frontier.stage == OUTRIDER)
         sound_play(bank, open ? FX_LEVER : FX_CLOSE, .34f);
      else if (open == (k->frontier.stage == MARSHAL))
         sound_play(bank, FX_INDEX, .28f);
      return;
   }
   wk_result_t result;
   wk_resolve(w, &result);
   const char *action = wk_action(&result);
   if (!strcmp(action, "pump") || !strcmp(action, "lever_cycle"))
      sound_play(bank, open ? !strcmp(action, "pump") ? FX_PUMP : FX_LEVER : FX_CLOSE, .32f);
   else if (!open && !strcmp(action, "index"))
      sound_play(bank, FX_INDEX, .22f);
}
