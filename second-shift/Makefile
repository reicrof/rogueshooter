# Second Shift owns its gameplay and shader overrides.
include ../fieldwork.mk
KIT ?= ../weapon-kit
OUT ?= build
include gameplay.mk
CPPFLAGS += $(FW_INCLUDES) -I$(KIT) -I$(OUT)
CFLAGS += -std=gnu11 -g -O2 -Wall -Wextra -Werror
CC_TARGET := $(shell $(CC) -dumpmachine)
TARGET_OS ?= $(if $(or $(findstring windows,$(CC_TARGET)),$(findstring mingw,$(CC_TARGET))),Windows,$(shell uname -s))
LDLIBS += $(SDL_LIBS) $(if $(filter Windows,$(TARGET_OS)),-lws2_32,-pthread -ldl) -lm
COMMON := $(GAMEPLAY) $(addprefix $(OUT)/,station.o menu.o backdrop.o workshop.o arsenal.o sound.o hands.o handling.o pursuit.o freight.o ragwing.o fragments.o game-gibs.o) $(SDK)/libfieldwork.a
SHADER_EXT := $(if $(filter Darwin,$(TARGET_OS)),msl,spv)
SHADERS := $(patsubst $(SDK)/%,$(OUT)/%,$(wildcard $(SDK)/shaders/*.$(SHADER_EXT)))
SHADERS += $(addprefix $(OUT)/shaders/,$(addsuffix .frag.$(SHADER_EXT),grain smooth backdrop_blur backdrop_grade))
BREEDS := Briar Ripsaw Hoarfrost Nightbloom
BURR_ASSETS := $(foreach name,$(BREEDS),$(name).glb gibs/$(name).glb)
GUNS := $(addprefix $(OUT)/assets/,forge.glb lever.glb shotgun.glb sidearm.glb revolver.glb melee.glb throwable.glb)
ROGUELIKE ?= ../../Roguelike
PLANNER ?= $(ROGUELIKE)/build/debug/roguelike
DISTRICTS := saltworks kiln-row night-mail
YARD_SOUNDS := $(addprefix $(OUT)/,$(wildcard assets/audio/yard/*.wav))
DATA := $(YARD_SOUNDS) $(addprefix $(OUT)/assets/maps/,$(addsuffix .glb,$(DISTRICTS))) $(addprefix $(OUT)/assets/burrlings/,$(BURR_ASSETS)) $(SHADERS) $(OUT)/assets/ui/type.r8 $(GUNS) $(OUT)/assets/freight.glb $(OUT)/assets/ragwing.glb $(OUT)/assets/gloves.glb $(OUT)/assets/maps/second-shift.glb $(OUT)/assets/maps/test-shed.glb $(OUT)/assets/shift-actors.glb $(OUT)/assets/audio/tagger.wav $(OUT)/assets/audio/confirm.wav $(OUT)/assets/audio/ragwing-burst.wav

.PHONY: all run art check capture
all: $(OUT)/second-shift
# Use the staged asset lists for startup hints. The selected map comes from the launch options.
STATION_MODELS := $(addprefix assets/burrlings/,$(addsuffix .glb,$(BREEDS)))
STATION_PARTS := $(filter-out assets/maps/% $(STATION_MODELS),$(patsubst $(OUT)/%,%,$(filter %.glb,$(DATA))))
$(OUT)/station.o: CPPFLAGS += -DSTATION_PARTS='$(foreach file,$(STATION_PARTS),"$(file)",)' \
                            -DSTATION_MODELS='$(foreach file,$(STATION_MODELS),"$(file)",)'
GAME_ENTITIES := entities.inc
include ../editor_catalog.mk
$(OUT)/editor_catalog.o $(OUT)/fieldwork.entities: freight.inc
DATA += $(OUT)/fieldwork.entities
.PHONY: check-entities
check-entities: $(OUT)/fieldwork.entities
	python3 test_entities.py $<
check: check-entities
run: all
	cd $(OUT) && DHOP=0 ./second-shift $(ARGS)
.PHONY: districts
districts:
	@for map in $(DISTRICTS); do \
	  blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P art/districts.py -- "$$map" "$(PLANNER)" "$(ROGUELIKE)" || exit 1; \
	done
.PHONY: shed freight station
freight:
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P art/freight.py
station:
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P "$(abspath art/create_shift.py)" -- "$(abspath assets)" --station
shed:
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P "$(abspath art/create_shift.py)" -- "$(abspath assets)" --shed
.PHONY: gloves
gloves:
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P art/gloves.py
.PHONY: ragwing
ragwing:
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P art/ragwing.py
	python3 art/ragwing_sound.py
art: shed gloves ragwing sounds freight
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P art/equipment.py
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P "$(abspath art/create_shift.py)" -- "$(abspath assets)"
CHECK := DHOP=0 SDL_AUDIO_DRIVER=dummy ./check
check: $(OUT)/check physics-check check-routes
	cd $(OUT) && $(CHECK)
$(OUT)/second-shift: $(OUT)/main.o $(COMMON) | $(DATA)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
$(OUT)/check: $(OUT)/check.o $(COMMON) | $(DATA)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
$(OUT)/check.o: CPPFLAGS += $(SDL_CFLAGS)
$(OUT)/catalog.inc: $(KIT)/compile_catalog.py $(wildcard $(KIT)/recipes/*.json $(KIT)/assets/*.glb)
	@mkdir -p $(@D)
	python3 $< $(KIT)/recipes $@ --assets $(KIT)/assets
$(OUT)/weapon.o: $(OUT)/catalog.inc
$(OUT)/game-gibs.o: burrlings/gibs.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
$(OUT)/assets/burrlings/%.glb: burrlings/assets/%.glb
	@mkdir -p $(@D)
	cp $< $@
# Share the viewer's pigment and soft contact shadows with the playable level.
$(OUT)/base.glsl: shaders/pbr_map.frag Makefile
	@mkdir -p $(@D)
	sed -e '/^#version/d' -e 's/void main/void paintScene/' $< > $@
$(OUT)/closeup.glsl: underfoot/closeup.frag Makefile
	@mkdir -p $(@D)
	sed -e '/^#version/d' -e 's/void main/void backdrop/' $< > $@
$(OUT)/shaders/pbr_map.frag.spv: burrlings/debris.frag $(OUT)/base.glsl $(OUT)/closeup.glsl Makefile
	@mkdir -p $(@D)
	$(GLSLC) -O $(FW_GLSL) -Ishaders -I$(KIT)/comic -I$(OUT) -MD -MF $@.d -o $@ $<
$(OUT)/shaders/pbr_skinned.frag.spv: burrlings/skin.frag burrlings/pigment.glsl Makefile
	@mkdir -p $(@D)
	$(GLSLC) -O $(FW_GLSL) -I$(KIT)/comic -MD -MF $@.d -o $@ $<
vpath weapon.c $(KIT)
$(OUT)/%.o: %.c Makefile gameplay.mk ../fieldwork.mk
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
$(OUT)/shaders/%.frag.spv: shaders/%.frag Makefile
	@mkdir -p $(@D)
	$(GLSLC) -O $(FW_GLSL) -I$(KIT)/comic -MD -MF $@.d -o $@ $<
$(OUT)/shaders/%.frag.spv: $(KIT)/comic/%.frag Makefile
	@mkdir -p $(@D)
	$(GLSLC) -O $(FW_GLSL) -MD -MF $@.d -o $@ $<
$(OUT)/shaders/%.spv: $(SDK)/shaders/%.spv Makefile
	@mkdir -p $(@D)
	@cp $< $@
$(OUT)/assets/%.glb: assets/%.glb
	@mkdir -p $(@D)
	cp $< $@
$(GUNS): $(OUT)/assets/%.glb: $(KIT)/assets/%.glb
	@mkdir -p $(@D)
	cp $< $@
.PHONY: sounds
sounds:
	python3 art/sound.py --demo
$(OUT)/assets/audio/%.wav: assets/audio/%.wav
	@mkdir -p $(@D)
	cp $< $@
$(OUT)/assets/ui/%: $(SDK)/assets/ui/%
	@mkdir -p $(@D)
	cp $< $@
$(OUT)/assets/audio/CREDITS.md: assets/audio/CREDITS.md
	@mkdir -p $(@D)
	cp $< $@
# A shader can move from a game override to the SDK between builds.
# Only load dependency files for sources we still compile locally.
LOCAL_FRAGMENTS := $(notdir $(wildcard shaders/*.frag $(KIT)/comic/*.frag)) pbr_skinned.frag pbr_map.frag
ifeq ($(SHADER_EXT),msl)
# Compile the same local overrides for Metal. Copy all other native stages from Fieldwork.
SHADERCROSS ?= shadercross
METAL_OVERRIDES := $(filter $(SHADERS),$(addprefix $(OUT)/shaders/,$(addsuffix .msl,$(sort $(LOCAL_FRAGMENTS)))))
$(METAL_OVERRIDES): %.msl: %.spv
	$(SHADERCROSS) $< -d MSL --msl-version 2.2.0 -o $@
$(OUT)/shaders/%.msl: $(SDK)/shaders/%.msl Makefile
	@mkdir -p $(@D)
	@cp $< $@
endif
-include $(wildcard $(OUT)/*.d $(OUT)/relay/*.d) $(addprefix $(OUT)/shaders/,$(addsuffix .spv.d,$(sort $(LOCAL_FRAGMENTS))))

.PHONY: check-districts postcards district-tour district-video
check-districts: $(OUT)/check
	cd $(OUT) && for map in $(DISTRICTS); do \
	  $(CHECK) --district "$$map" || exit 1; \
	done
postcards: $(OUT)/check
	cd $(OUT) && for map in $(DISTRICTS); do \
	  DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./check --postcards "$$map" || exit 1; \
	done
district-tour: $(OUT)/check
	mkdir -p $(OUT)/district-tour
	cd $(OUT) && for map in $(DISTRICTS); do \
	  DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./check --district-tour "$$map" || exit 1; \
	done
	$(MAKE) district-video OUT="$(OUT)"
TITLE = drawtext=fontfile=/usr/share/fonts/truetype/ubuntu/Ubuntu-B.ttf:fontsize=24:fontcolor=0xffefdb:x=51:y=511
district-video:
	@test -f $(OUT)/district-tour/0575.png || { echo "Incomplete district tour"; exit 1; }
	mkdir -p examples
	ffmpeg -loglevel error -y -framerate 30 -i $(OUT)/district-tour/%04d.png -frames:v 576 \
	  -vf "drawbox=30:494:193:53:0x181423@0.88:t=fill,drawbox=30:494:4:53:0xffb764:t=fill,\
$(TITLE):text='SALTWORKS':enable='lt(n,192)',\
$(TITLE):text='KILN ROW':enable='between(n,192,383)',\
$(TITLE):text='NIGHT MAIL':enable='gte(n,384)'" \
	  -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart examples/districts.mp4
	ffmpeg -loglevel error -y -i examples/districts.mp4 \
	  -vf "select='eq(n,19)+eq(n,291)+eq(n,425)',scale=512:288,tile=3x1:padding=4:color=0x1e192b" \
	  -frames:v 1 -q:v 2 examples/districts.jpg

check-routes: $(OUT)/check check-districts
	cd $(OUT) && $(CHECK) --menu
	cd $(OUT) && $(CHECK) --freight
	cd $(OUT) && $(CHECK) --grain
	cd $(OUT) && $(CHECK) --ragwing
	cd $(OUT) && $(CHECK) --shed
	cd $(OUT) && $(CHECK) --weapons
	cd $(OUT) && $(CHECK) --ai
	cd $(OUT) && $(CHECK) --gibs
	cd $(OUT) && $(CHECK) --lower
	cd $(OUT) && $(CHECK) --upper
	cd $(OUT) && $(CHECK) --services

capture: $(OUT)/check
	mkdir -p $(OUT)/reel examples
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./check --tour
	$(MAKE) video OUT="$(OUT)"
video:
	@test -f $(OUT)/reel/0587.png || { echo "Incomplete camera tour"; exit 1; }
	ffmpeg -loglevel error -y -framerate 30 -i $(OUT)/reel/%04d.png -frames:v 588 -an -c:v libx264 -crf 17 -pix_fmt yuv420p -movflags +faststart examples/second-shift.mp4

.PHONY: package check-routes video
NOTICES := pcg/LICENSE.txt qu3e/LICENSE.txt recastnavigation/License.txt stb/LICENSE.txt ltc/LICENSE.txt cgltf.txt
$(OUT)/licenses/%: $(SDK)/licenses/%
	@mkdir -p $(@D)
	cp $< $@

package: all $(OUT)/assets/ui/FONT-LICENSE $(OUT)/assets/audio/CREDITS.md $(addprefix $(OUT)/licenses/,$(NOTICES))
	cp README.md $(OUT)/README.md
	tar -czf Second-Shift-linux-x86_64.tar.gz -C $(OUT) second-shift README.md licenses assets/ui/FONT-LICENSE assets/audio/CREDITS.md $(sort $(DATA:$(OUT)/%=%))

.PHONY: physics-check
$(OUT)/physics-check: $(OUT)/physics_check.o $(OUT)/fragments.o $(OUT)/game-gibs.o $(SDK)/libfieldwork.a
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
physics-check: $(OUT)/physics-check $(addprefix $(OUT)/assets/burrlings/,$(BURR_ASSETS))
	cd $(OUT) && ./physics-check

.PHONY: impacts impact-video
impacts: $(OUT)/check
	mkdir -p $(OUT)/impacts
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./check --impacts
	$(MAKE) impact-video OUT="$(OUT)"
impact-video:
	@test -f $(OUT)/impacts/0491.png || { echo "Incomplete impact capture"; exit 1; }
	mkdir -p examples
	ffmpeg -loglevel error -y -framerate 60 -i $(OUT)/impacts/%04d.png -vf "setpts='if(lt(N,72),N,72+2*(N-72))',fps=60" -an -c:v libx264 -crf 17 -pix_fmt yuv420p -movflags +faststart examples/burrling-physics.mp4

# A private asset root keeps the ordinary nine-body kit unchanged.
.PHONY: compound
compound: $(OUT)/check $(OUT)/physics-check
	mkdir -p $(OUT)/compound/colliders
	cp -r $(OUT)/assets $(OUT)/shaders $(OUT)/compound/
	blender -b --factory-startup -noaudio burrlings/burrlings.blend -t 4 --python-exit-code 1 -P "$(abspath burrlings/compound.py)" -- "$(abspath $(OUT)/compound)"
	cp $(OUT)/compound/assets/gibs/Briar.glb $(OUT)/compound/assets/burrlings/gibs/
	# Release builds resolve assets relative to the executable.
	cp $(OUT)/check $(OUT)/compound/
	cd $(OUT)/compound && ../physics-check --compound && DHOP=0 SDL_AUDIO_DRIVER=dummy ./check --collider-sheet
	grep -q '^ForeL capsule ' $(OUT)/compound/colliders/sheet0.txt
	grep -q '^ForeL hull ' $(OUT)/compound/colliders/sheet0.txt
	test "$$(grep -c '^ForeR box ' $(OUT)/compound/colliders/sheet0.txt)" = 2
	python3 art/collider_reel.py "$(OUT)/compound" "$(OUT)/compound" --sheets-only

.PHONY: colliders
colliders: $(OUT)/check
	mkdir -p $(OUT)/colliders
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./check --collider-sheet
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./check --colliders
	python3 art/collider_reel.py "$(OUT)"

.PHONY: showcase
showcase: $(OUT)/check
	mkdir -p $(OUT)/show examples
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./check --showcase
	ffmpeg -loglevel error -y -framerate 60 -i $(OUT)/show/%04d.png -frames:v 941 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart examples/second-shift-gameplay.mp4

.PHONY: flight flight-video
flight: $(OUT)/check
	mkdir -p $(OUT)/flight examples
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./check --flight
	$(MAKE) flight-video OUT="$(OUT)"

# GPU readback runs off the audio clock. Mix the game cues at the two hit
# frames verified in flight_check, 95 and 351 (339 after the shed edit).
flight-video:
	@test -f $(OUT)/flight/0617.png || { echo "Incomplete flight capture"; exit 1; }
	mkdir -p examples
	ffmpeg -loglevel error -y -framerate 60 -i $(OUT)/flight/%04d.png \
	  -i $(OUT)/assets/audio/ragwing-burst.wav -i $(OUT)/assets/audio/yard/rifle0.wav -i $(OUT)/assets/audio/yard/flesh0.wav \
	  -filter_complex "[1:a][2:a][3:a]amix=inputs=3:weights='0.52 0.52 0.25':normalize=0,asplit[a][b]; \
	    [a]adelay=76000S[first];[b]adelay=271200S[second];[first][second]amix=inputs=2:normalize=0,apad=whole_len=494400,asetpts=N/SR/TB[mix]" \
	  -map 0:v -map "[mix]" -t 10.3 -c:a aac -b:a 160k \
	  -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart examples/ragwing.mp4

.PHONY: freight-preview freight-video
freight-preview: $(OUT)/check
	mkdir -p $(OUT)/stock
	cd $(OUT) && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy SHIFT_STOCK_PREVIEW=1 ./check --freight
	$(MAKE) freight-video OUT="$(OUT)"
freight-video:
	@test -f $(OUT)/stock/0539.png || { echo "Incomplete stock capture"; exit 1; }
	mkdir -p examples
	python3 art/mix.py "$(OUT)"
	ffmpeg -loglevel error -y -framerate 60 -i $(OUT)/stock/%04d.png -i $(OUT)/stock/mix.wav \
	  -t 9 -c:v libx264 -crf 17 -pix_fmt yuv420p -c:a aac -b:a 160k -movflags +faststart examples/freight.mp4
