#pragma once

#include "fieldwork/renderer.h"

typedef struct MenuBackdrop
{
   fw_post_shader_t blur, grade;
} MenuBackdrop;

bool backdrop_init(MenuBackdrop *backdrop, fw_renderer_t *renderer);
fw_post_chain_t backdrop_update(MenuBackdrop *backdrop, fw_alloc_t *frame, float strength);
