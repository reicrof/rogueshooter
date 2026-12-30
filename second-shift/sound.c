#include "sound.h"
#include "sound_defs.h"
#include "fieldwork_effects.h"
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

static const uint32_t sound_ids[FX_COUNT][3] = {
    {SND_RS_PISTOL0, SND_RS_PISTOL1, SND_RS_PISTOL2},
    {SND_RS_WHEEL0, SND_RS_WHEEL1, SND_RS_WHEEL2},
    {SND_RS_RIFLE0, SND_RS_RIFLE1, SND_RS_RIFLE2},
    {SND_RS_LONG0, SND_RS_LONG1, SND_RS_LONG2},
    {SND_RS_AUTO0, SND_RS_AUTO1, SND_RS_AUTO2},
    {SND_RS_SCATTER0, SND_RS_SCATTER1, SND_RS_SCATTER2},
    {SND_RS_PATROL0, SND_RS_PATROL1, SND_RS_PATROL2},
    {SND_RS_BLAST0, SND_RS_BLAST1, SND_RS_BLAST2},
    {SND_RS_FLESH0, SND_RS_FLESH1},
    {SND_RS_HURT0, SND_RS_HURT1},
    {SND_RS_STEEL0, SND_RS_STEEL1},
    {SND_RS_STONE0, SND_RS_STONE1},
    {SND_RS_WOOD0, SND_RS_WOOD1},
    {SND_RS_CATCH0},
    {SND_RS_WITHDRAW0},
    {SND_RS_SEAT0},
    {SND_RS_BOLT0},
    {SND_RS_OPEN0},
    {SND_RS_SHELLS0},
    {SND_RS_CLOSE0},
    {SND_RS_CYLINDER0},
    {SND_RS_INDEX0},
    {SND_RS_PUMP0},
    {SND_RS_LEVER0},
    {SND_RS_PIN0},
    {SND_RS_SWING0},
    {SND_RS_POUCH0},
    {SND_RS_RAGWING_BURST0},
};

fw_effect_catalog_t sound_catalog(void)
{
   return fw_generated_effects;
}

bool sound_init(SoundBank *bank, fw_game_t *game)
{
   bank->game = game;
   bank->mixer = fw_game_effect_audio(game);
   if (!bank->mixer)
      return true;
   bank->hrtf = fw_audio_configure_spatial(bank->mixer,
       &(fw_audio_spatial_config_t){.mode = FW_AUDIO_HRTF, .max_hrtf_voices = 32});
   if (!bank->hrtf)
      fw_log(FW_LOG_WARNING, "sound", "HRTF unavailable; using stereo: %s", fw_audio_error());
   for (Cue cue = 0; cue < FX_COUNT; ++cue)
      for (unsigned i = 0; i < takes(cue); ++i)
         if (!(bank->clips[cue][i] = fw_game_effect_clip(game, sound_ids[cue][i])))
            return false;
   return fw_audio_bus_reverb(bank->mixer, 0, .55f) && fw_audio_bus_reverb(bank->mixer, 1, 0);
}

bool sound_bind(SoundBank *bank, const fw_physics_t *world, const fw_acoustics_t *rooms)
{
   if (!bank->mixer)
      return true;
   if (!fw_audio_configure_occlusion(bank->mixer, world, &(fw_audio_occlusion_config_t){.max_rays = 32}))
      return false;
   bank->bound_world = world;
   if (!fw_audio_configure_acoustics(bank->mixer, rooms, NULL))
   {
      sound_unbind(bank, world);
      return false;
   }
   fw_audio_reset_reverb(bank->mixer);
   return true;
}

void sound_unbind(SoundBank *bank, const fw_physics_t *world)
{
   if (bank->mixer && bank->bound_world == world)
   {
      fw_audio_configure_occlusion(bank->mixer, NULL, NULL);
      fw_audio_configure_acoustics(bank->mixer, NULL, NULL);
      bank->bound_world = NULL;
   }
}

void sound_play_at(SoundBank *bank, Cue cue, float gain, fw_vec3_t position)
{
   if (!bank->game || cue >= FX_COUNT || gain <= 0)
      return;
   unsigned n = bank->next[cue]++;
   if (bank->record)
   {
      char path[100];
      clip_path(path, cue, n % takes(cue));
      unsigned slot = cue < FX_BLAST ? n % 3 : cue == FX_BLAST ? 3 : cue == FX_BURST ? 4 :
                      cue == FX_HURT ? 5 : cue <= FX_WOOD ? 6 : 7;
      bank->record(path, slot, gain);
   }
   if (!fw_sound_emit_ex(bank->game, sound_ids[cue][n % takes(cue)], position,
                        (fw_effect_params_t){.volume = gain}))
      ++bank->failed_emissions;
}

void sound_play(SoundBank *bank, Cue cue, float gain)
{
   if (!bank->game)
      return;
   fw_view_t view = fw_game_play_view(bank->game, 1);
   fw_vec3_t muzzle = fw_add(view.camera.eye, fw_add(fw_scale(view.forward, .6f), fw_scale(view.right, .18f)));
   sound_play_at(bank, cue, gain, muzzle);
}

void sound_explosion(SoundBank *bank, fw_vec3_t position, float scale, bool repeat)
{
   sound_play_at(bank, FX_BLAST, repeat ? .37f : .66f, position);
   if (!fw_effect_emit_ex(bank->game, FX_RS_EXPLOSION, position,
                         (fw_effect_params_t){.scale = scale, .intensity = repeat ? .5f : 1}))
      ++bank->failed_emissions;
}

void sound_impact(SoundBank *bank, fw_vec3_t position, fw_vec3_t normal)
{
   if (!fw_effect_emit_ex(bank->game, FX_RS_IMPACT, position, (fw_effect_params_t){.direction = normal}))
      ++bank->failed_emissions;
}

void sound_muzzle(SoundBank *bank, fw_vec3_t position)
{
   if (!fw_effect_emit(bank->game, FX_RS_MUZZLE, position))
      ++bank->failed_emissions;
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
