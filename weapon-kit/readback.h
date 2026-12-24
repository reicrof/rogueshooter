#pragma once
// SDL handles test input and PNG encoding. Fieldwork owns the GPU resources.
#include <fieldwork/renderer.h>
#include <fieldwork/replay.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(e)                                                                        \
   do                                                                                   \
   {                                                                                    \
      if (!(e))                                                                         \
      {                                                                                 \
         fprintf(stderr, "GPU test %d failed %s (%s)\n", __LINE__, #e, SDL_GetError()); \
         exit(1);                                                                       \
      }                                                                                 \
   } while (0)
static uint64_t readback(fw_renderer_t *r, fw_frame_info_t info, const char *path)
{
   size_t bytes = (size_t)info.width * info.height * 4;
   void *rgba = malloc(bytes);
   CHECK(rgba && fw_renderer_read_capture(r, info.width, info.height, rgba, bytes));
   uint64_t hash = fw_replay_hash_bytes(0, rgba, bytes);
   if (path)
   {
      SDL_Surface *s = SDL_CreateSurfaceFrom(
          info.width, info.height, SDL_PIXELFORMAT_RGBA32, rgba, info.width * 4);
      CHECK(s && SDL_SavePNG(s, path));
      SDL_DestroySurface(s);
   }
   free(rgba);
   return hash;
}
