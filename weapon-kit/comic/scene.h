#pragma once
#include "weapon.h"
#include <fieldwork/game.h>

enum
{
   RIDGE,
   GARAGE,
   YARD,
   COURIER,
   HELMET,
   LEFT_HAND,
   RIGHT_HAND,
   PIECES
};
enum
{
   CEL,
   PRINT,
   NOIR,
   KILN,
   DRYPOINT,
   NIGHT,
   FROST,
   FAULT,
   STORYBOOK,
   ASTRAL,
   LOOKS
};

typedef struct
{
   wk_state_t gun, stowed;
   wk_art_t shotgun, lever;
   const fw_part_t *pieces[2][PIECES];
   fw_post_shader_t press, smooth;
   fw_ui_canvas_t ui;
   unsigned mode, magnification;
   uint64_t tick;
   float angle, elevation, zoom, sun, pan_x, pan_y;
   bool dragging, inspect, spin, hide, no_lines, trigger, crossing;
} Outpost;

fw_game_module_t outpost_module(void);
fw_game_config_t outpost_config(void);
void outpost_reset(Outpost *s);
void outpost_swap(Outpost *s);
