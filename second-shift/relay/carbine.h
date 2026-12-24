#pragma once

#include "fieldwork/game.h"

#define CARBINE_SHOT "assets/audio/tagger.wav"
#define CARBINE_HIT "assets/audio/confirm.wav"

// Camera-space model for the stock carbine.
// Age is measured in fixed ticks since firing. UINT64_MAX is the resting pose.
void carbine_draw(bool upgraded, uint64_t age, fw_alloc_t *frame, const fw_view_t *view, fw_frame_overlay_t *out);
