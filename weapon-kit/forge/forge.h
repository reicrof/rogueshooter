#pragma once
#include "weapon.h"
#include <fieldwork/game.h>

typedef struct
{
   float ranks[WK_INPUTS];
} Build;
typedef struct
{
   const char *name;
   Build build;
} Landmark;

enum
{
   LANDMARKS = 9,
   PANEL = 436,
   FOOT = 180
};
extern const Landmark landmarks[LANDMARKS];

typedef struct
{
   wk_state_t gun;
   wk_art_t art;
   Build live, ends[2], start, goal;
   float mix, travel, yaw, pitch, zoom, sun;
   int direction, hover, drag;
   bool linked, playing, hide, spin;
   unsigned mode;
   uint64_t tick;
   fw_post_shader_t press, smooth;
   fw_ui_canvas_t ui;
} Forge;

typedef struct
{
   float scale, w, h, cx, cy, radius;
   fw_ui_rect_t presets[LANDMARKS], save[2], load[2], bar, play, style, reset;
} Layout;

enum
{
   NONE,
   AXIS,
   PRESET = AXIS + WK_INPUTS,
   SAVE = PRESET + LANDMARKS,
   LOAD = SAVE + 2,
   BAR = LOAD + 2,
   PLAY,
   STYLE,
   RESET,
   ORBIT
};

Layout forge_layout(fw_viewport_t v);
int forge_hit(const Layout *l, float x, float y);
void forge_panel(Forge *s, fw_alloc_t *frame, const Layout *l);
void forge_mix(Forge *s, float t);
fw_game_module_t forge_module(void);
fw_game_config_t forge_config(void);
