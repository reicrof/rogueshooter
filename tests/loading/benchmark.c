// Release games with their ordinary asset loaders and the selected SDL build. Linux, GNU ld.
#ifdef FOUNDRY_BENCH
#include "rooms.h"
#else
#include "station.h"
#endif
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vulkan/vulkan_core.h>

typedef struct
{
   fw_game_config_t config;
   fw_game_module_t module;
   const void *launch;
} Run;

// Count actual Vulkan instances created inside the timed SDL call. SDL
// resolves Vulkan dynamically, so wrapping the ELF symbol alone misses them.
static PFN_vkGetInstanceProcAddr resolve;
static PFN_vkCreateInstance create_instance;
static unsigned instances;

static VkResult VKAPI_CALL create(const VkInstanceCreateInfo *info, const VkAllocationCallbacks *alloc, VkInstance *out)
{
   ++instances;
   return create_instance(info, alloc, out);
}

static PFN_vkVoidFunction VKAPI_CALL lookup(VkInstance instance, const char *name)
{
   PFN_vkVoidFunction fn = resolve(instance, name);
   if (fn && !strcmp(name, "vkCreateInstance"))
   {
      create_instance = (PFN_vkCreateInstance)fn;
      return (PFN_vkVoidFunction)create;
   }
   return fn;
}

extern SDL_FunctionPointer __real_SDL_Vulkan_GetVkGetInstanceProcAddr_REAL(void);
SDL_FunctionPointer __wrap_SDL_Vulkan_GetVkGetInstanceProcAddr_REAL(void)
{
   resolve = (PFN_vkGetInstanceProcAddr)__real_SDL_Vulkan_GetVkGetInstanceProcAddr_REAL();
   return resolve ? (SDL_FunctionPointer)lookup : NULL;
}

static SDL_GPUDevice *gpu;
static bool (*game_init)(fw_game_t *);
static const char *capture;
static double origin, device, wait, display, init, submitted, complete;

static double now(void)
{
   struct timespec t;
   clock_gettime(CLOCK_MONOTONIC, &t);
   return 1000. * t.tv_sec + t.tv_nsec / 1e6;
}

extern __typeof(SDL_CreateGPUDevice) __real_SDL_CreateGPUDevice;
SDL_GPUDevice *__wrap_SDL_CreateGPUDevice(SDL_GPUShaderFormat format, bool debug, const char *name)
{
   double start = now();
   gpu = __real_SDL_CreateGPUDevice(format, debug, name);
   device = now() - start;
   return gpu;
}

struct AssetStartup;
extern void __real_asset_startup_wait(struct AssetStartup *);
void __wrap_asset_startup_wait(struct AssetStartup *batch)
{
   double start = now();
   __real_asset_startup_wait(batch);
   wait = now() - start;
}

static bool initialize(fw_game_t *game)
{
   double start = now();
   bool ok = game_init(game);
   init = now() - start;
   if (ok && capture)
      fw_renderer_capture_next(game->renderer, true);
   return ok && fw_game_physics_threaded(game);
}

static void first_frame(fw_game_t *game, fw_frame_info_t info)
{
   submitted = now() - origin;
   bool ok = info.draws && SDL_WaitForGPUIdle(gpu);
   complete = now() - origin;
   if (ok && capture)
   {
      size_t bytes = (size_t)info.width * info.height * 4;
      void *pixels = SDL_malloc(bytes);
      ok = pixels && fw_renderer_read_capture(game->renderer, info.width, info.height, pixels, bytes) &&
           SDL_SaveFile(capture, pixels, bytes);
      SDL_free(pixels);
   }
   fw_game_exit(game, ok ? 0 : 1);
}

static int ready(fw_game_display_t *screen, void *context)
{
   display = now() - origin;
   Run *run = context;
   int status = fw_game_run_on_display(screen, &run->config, &run->module, run->launch);
   SDL_PropertiesID props = SDL_GetGPUDeviceProperties(gpu);
   fprintf(stderr, "GPU %s %s\n", SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"),
           SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, "?"));
   return status;
}

int main(int argc, char **argv)
{
   if (argc < 2 || argc > 3 || (strcmp(argv[1], "serial") && strcmp(argv[1], "parallel")))
      return 2;
   capture = argc == 3 ? argv[2] : NULL;
#ifdef FOUNDRY_BENCH
   RoomOptions launch = {.first = FOUNDRY, .probes = true};
   launch.foundry = (FoundryOptions){.seed = FOUNDRY_DEFAULT_SEED, .threaded = true, .fixed_frame = true,
                                    .hdr = true, .shadows = true, .local_shadows = true, .lights = 32,
                                    .color = foundry_hdr(true)};
   launch.foundry.color.pbr = true;
   fw_game_config_t config = rooms_config(&launch);
   Run run = {config, launch.module, &launch};
#else
   RelayOptions launch = {.seed = 1219, .map_path = SHIFT_MAP};
   Run run = {station_config(launch.map_path), station_module(), &launch};
   run.module.init = menu_title;
#endif
   if (!strcmp(argv[1], "serial"))
      run.config.preload = (fw_preload_t){0};
   run.config.offscreen = run.config.fixed_frame = true;
   run.config.input.file = NULL;
   game_init = run.module.init;
   run.module.init = initialize;
   run.module.presented = first_frame;
   origin = now();
   int status = fw_game_with_display(&run.config, ready, &run);
   if (status || !complete || !gpu)
      return 1;
   printf("INSTANCES %u\n", instances);
   printf("TIMES %.3f %.3f %.3f %.3f %.3f %.3f\n", device, wait, display, init, submitted, complete);
   return 0;
}
