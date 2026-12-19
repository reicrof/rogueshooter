ENGINE_DIR ?= ../../Fieldwork
SDK ?= $(ENGINE_DIR)/build/debug
OUT ?= build
CC ?= cc
LIB := $(SDK)/libfieldwork.a
SDL_LIBS ?= $(shell pkg-config --libs sdl3 2>/dev/null || echo "$(ENGINE_DIR)/.sdk/lib/libSDL3.a")
CPPFLAGS += -I$(OUT) -I$(SDK)/include -I$(ENGINE_DIR)/src
CFLAGS += -std=c11 -Wall -Wextra -Werror -O1 -g
LDLIBS += $(SDL_LIBS) -pthread -ldl -lm
RECIPES := $(sort $(wildcard recipes/*.json))

.PHONY: all test list run smoke export FORCE
all: $(OUT)/inspect

test: $(OUT)/check $(OUT)/inspect
	python3 -B test_catalog.py
	$(OUT)/check
	$(OUT)/inspect shotgun 4 4

list: $(OUT)/inspect
	$<

# Export a saved Blender library, preserving artist edits.
ART ?= shotgun
export:
	blender -b --factory-startup -noaudio art/$(ART).blend -t 4 --python-exit-code 1 -P art/export.py -- assets/$(ART).glb
	$(MAKE) $(OUT)/catalog.inc

RECIPE ?= shotgun
run: $(OUT)/preview
	$< "$(RECIPE)"

smoke: $(OUT)/preview
	DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 $< --smoke

$(OUT)/shaders: | $(OUT)
	ln -s "$(abspath $(SDK)/shaders)" "$@"

$(OUT)/assets/ui: | $(OUT)
	mkdir -p $(@D)
	ln -s "$(abspath $(SDK)/assets/ui)" "$@"

$(OUT)/assets/%.glb: assets/%.glb | $(OUT)
	mkdir -p $(@D)
	cp $< $@

$(OUT)/preview: $(OUT)/preview.o $(OUT)/weapon.o $(LIB) | $(OUT)/shaders $(OUT)/assets/ui $(patsubst assets/%,$(OUT)/assets/%,$(wildcard assets/*.glb))
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT):
	mkdir -p $@

# Re-scan paths so deleting a recipe also refreshes the table.
$(OUT)/catalog.inc: compile_catalog.py $(RECIPES) FORCE | $(OUT)
	python3 compile_catalog.py recipes $@ --assets assets

$(OUT)/weapon.o: $(OUT)/catalog.inc
$(OUT)/%.o: %.c weapon.h Makefile | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(OUT)/check: $(OUT)/test.o $(OUT)/weapon.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
$(OUT)/inspect: $(OUT)/inspect.o $(OUT)/weapon.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

-include $(wildcard $(OUT)/*.d)

# Internal readback only in the GPU test. The interactive app uses the public headers.
$(OUT)/gpu_test.o: CPPFLAGS := -I$(ENGINE_DIR)/src -I$(ENGINE_DIR)/.sdk/include -I$(OUT)
$(OUT)/gpu_test: $(OUT)/gpu_test.o $(OUT)/weapon.o $(LIB) | $(OUT)/preview
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

.PHONY: reel
reel: $(OUT)/gpu_test
	mkdir -p $(OUT)/roll
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./gpu_test --record
	python3 art/encode.py $(OUT)

.PHONY: gpu-test
gpu-test: $(OUT)/gpu_test
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./gpu_test

# This executable carries its own shader family. build/shaders is a link to the
# shared SDK and must never be the destination for the comic shaders.
INK := $(OUT)/outpost
GLSLC ?= $(if $(wildcard $(ENGINE_DIR)/.sdk/bin/glslc),$(ENGINE_DIR)/.sdk/bin/glslc,glslc)
INK_SHADERS := $(patsubst comic/%.frag,$(INK)/shaders/%.frag.spv,$(wildcard comic/*.frag))
STOCK_SHADERS := $(filter-out $(INK_SHADERS),$(patsubst $(SDK)/%,$(INK)/%,$(wildcard $(SDK)/shaders/*.spv)))
INK_WEAPONS := $(INK)/assets/shotgun.glb $(INK)/assets/lever.glb
INK_DATA := $(INK_SHADERS) $(STOCK_SHADERS) $(INK)/assets/ui/type.r8 $(INK_WEAPONS) $(INK)/assets/outpost.glb $(INK)/assets/crossing.glb
$(INK)/shaders/%.frag.spv: comic/%.frag Makefile
	@mkdir -p $(@D)
	$(GLSLC) -O -I$(ENGINE_DIR)/shaders -MD -MF $@.d -o $@ $<
$(INK)/shaders/%.spv: $(SDK)/shaders/%.spv
	@mkdir -p $(@D)
	@cp $< $@
$(INK)/assets/ui/type.r8: $(SDK)/assets/ui/type.r8
	@mkdir -p $(@D)
	cp $< $@
$(INK_WEAPONS): $(INK)/assets/%.glb: assets/%.glb
	@mkdir -p $(@D)
	cp $< $@
$(INK)/assets/%.glb: comic/%.glb
	@mkdir -p $(@D)
	cp $< $@
$(INK)/%.o: comic/%.c Makefile
	@mkdir -p $(@D)
	$(CC) -I. $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
$(INK)/capture.o: CPPFLAGS += -I$(ENGINE_DIR)/.sdk/include $(shell pkg-config --cflags sdl3 2>/dev/null)
$(INK)/outpost: $(INK)/main.o $(INK)/scene.o $(OUT)/weapon.o $(LIB) | $(INK_DATA)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
$(INK)/capture: $(INK)/capture.o $(INK)/scene.o $(OUT)/weapon.o $(LIB) | $(INK_DATA)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
-include $(wildcard $(INK)/*.d $(INK)/shaders/*.d)

.PHONY: comic comic-build comic-test comic-reel comic-art lever
comic-art:
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P "$(abspath art/create_outpost.py)" -- "$(abspath comic/outpost.glb)"
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P "$(abspath art/create_crossing.py)" -- "$(abspath comic/crossing.glb)"
comic-build: $(INK)/outpost
comic: $(INK)/outpost
	cd $(INK) && DHOP=0 ./outpost
lever: $(INK)/outpost
	cd $(INK) && DHOP=0 ./outpost --lever
comic-test: $(INK)/capture
	cd $(INK) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./capture
comic-reel: $(INK)/capture
	mkdir -p $(INK)/frames
	cd $(INK) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./capture --record
	ffmpeg -v error -y -framerate 30 -i $(INK)/frames/%04d.png -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart $(INK)/crossing.mp4

.PHONY: lever-reel
lever-reel: $(INK)/capture
	mkdir -p $(INK)/lever
	cd $(INK) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./capture --lever
	ffmpeg -v error -y -framerate 30 -i $(INK)/lever/%04d.png -an -c:v libx264 -crf 18 -pix_fmt yuv420p -movflags +faststart $(INK)/meridian.mp4

# One continuous weapon in the same private toon pipeline.
FORGE := $(INK)/forge
FORGE_OBJ := $(FORGE)/forge.o $(FORGE)/panel.o $(OUT)/weapon.o
FORGE_DATA := $(INK_SHADERS) $(STOCK_SHADERS) $(INK)/assets/ui/type.r8 $(INK)/assets/forge.glb
$(INK)/assets/forge.glb: assets/forge.glb
	@mkdir -p $(@D)
	cp $< $@
$(FORGE)/%.o: forge/%.c Makefile
	@mkdir -p $(@D)
	$(CC) -I. $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
$(INK)/workbench: $(FORGE)/main.o $(FORGE_OBJ) $(LIB) | $(FORGE_DATA)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
$(FORGE)/capture.o: CPPFLAGS += -I$(ENGINE_DIR)/.sdk/include $(shell pkg-config --cflags sdl3 2>/dev/null)
$(INK)/forge-capture: $(FORGE)/capture.o $(FORGE_OBJ) $(LIB) | $(FORGE_DATA)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
-include $(wildcard $(FORGE)/*.d)
.PHONY: forge forge-build forge-test forge-reel
forge-build: $(INK)/workbench
forge: $(INK)/workbench
	cd $(INK) && DHOP=0 ./workbench
forge-test: $(INK)/forge-capture
	cd $(INK) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./forge-capture
forge-reel: $(INK)/forge-capture
	mkdir -p $(INK)/forge/frames
	cd $(INK) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./forge-capture --record
	ffmpeg -v error -y -framerate 30 -i $(INK)/forge/frames/%04d.png -an -c:v libx264 -crf 17 -pix_fmt yuv420p -movflags +faststart $(INK)/forge.mp4

.PHONY: storybook storybook-reel astral astral-reel
storybook astral: $(INK)/workbench
	cd $(INK) && DHOP=0 ./workbench --$@

storybook-reel: STYLE = storybook
storybook-reel: FRAMES = story
astral-reel: STYLE = astral
astral-reel: FRAMES = astral
storybook-reel astral-reel: $(INK)/forge-capture $(INK)/capture
	mkdir -p $(INK)/forge/$(FRAMES) $(INK)/$(FRAMES)
	cd $(INK) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./forge-capture --$(STYLE)
	cd $(INK) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 ./capture --$(STYLE)
	ffmpeg -v error -y -framerate 30 -i $(INK)/forge/$(FRAMES)/%04d.png -framerate 30 -i $(INK)/$(FRAMES)/%04d.png \
		-filter_complex "[0:v][1:v]concat=n=2:v=1:a=0" -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart $(INK)/$(STYLE).mp4
