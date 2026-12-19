#pragma once
// Test-only GPU readback. The interactive modules depend only on the public SDK.
#include "fieldwork/renderer_internal.h"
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
static uint64_t readback(fw_renderer_t *r, fw_frame_info_t info, unsigned target, const char *path)
{
   SDL_GPUTransferBufferCreateInfo create = {
       .usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = 4 * info.width * info.height};
   SDL_GPUTransferBuffer *data = SDL_CreateGPUTransferBuffer(r->gpu, &create);
   SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(r->gpu);
   CHECK(data && cmd);
   SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
   SDL_GPUTextureRegion region = {.texture = r->post_targets[target], .w = info.width, .h = info.height, .d = 1};
   SDL_DownloadFromGPUTexture(copy, &region, &(SDL_GPUTextureTransferInfo){.transfer_buffer = data});
   SDL_EndGPUCopyPass(copy);
   CHECK(SDL_SubmitGPUCommandBuffer(cmd) && SDL_WaitForGPUIdle(r->gpu));
   void *rgba = SDL_MapGPUTransferBuffer(r->gpu, data, false);
   CHECK(rgba);
   uint64_t hash = fw_replay_hash_bytes(0, rgba, create.size);
   if (path)
   {
      bool bgr = SDL_GetGPUSwapchainTextureFormat(r->gpu, r->window) == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
      SDL_Surface *s = SDL_CreateSurfaceFrom(
          info.width, info.height, bgr ? SDL_PIXELFORMAT_BGRA32 : SDL_PIXELFORMAT_RGBA32, rgba, info.width * 4);
      CHECK(s && SDL_SavePNG(s, path));
      SDL_DestroySurface(s);
   }
   SDL_UnmapGPUTransferBuffer(r->gpu, data);
   SDL_ReleaseGPUTransferBuffer(r->gpu, data);
   return hash;
}
