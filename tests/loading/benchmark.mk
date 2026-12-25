# Include after either game's Makefile. Linux, GNU ld.
BENCH_DIR := $(dir $(lastword $(MAKEFILE_LIST)))
BENCH_FLAGS := -Wl,--wrap=SDL_CreateGPUDevice -Wl,--wrap=asset_startup_wait -Wl,--wrap=SDL_Vulkan_GetVkGetInstanceProcAddr_REAL
$(OUT)/startup-bench.o: $(BENCH_DIR)benchmark.c $(BENCH_DIR)benchmark.mk
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SDL_CFLAGS) -I. $(if $(FPS_OBJECTS),-DFOUNDRY_BENCH) -MMD -MP -c $< -o $@
-include $(OUT)/startup-bench.d
ifneq ($(FPS_OBJECTS),)
$(OUT)/startup-bench$(BENCH_SUFFIX): $(OUT)/startup-bench.o $(FPS_OBJECTS) $(ENGINE_LIB) | $(FPS_ASSETS) audit-rooms
	$(CC) $(THREAD_FLAGS) $(LDFLAGS) $(BENCH_FLAGS) $^ $(SDL_LIBS) $(SYS_LIBS) -o $@
else
$(OUT)/startup-bench$(BENCH_SUFFIX): $(OUT)/startup-bench.o $(COMMON) | $(DATA)
	$(CXX) $(LDFLAGS) $(BENCH_FLAGS) $^ $(LDLIBS) -o $@
endif
