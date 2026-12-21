# Optional study. Reuses the game's build products and never changes the level.
OUT := ../build
FW := ../../../Fieldwork
SDL_LIBS := $(shell pkg-config --libs sdl3 2>/dev/null || echo "$(FW)/.sdk/lib/libSDL3.a")
SDL_INCLUDE := -I$(FW)/.sdk/include $(shell pkg-config --cflags sdl3 2>/dev/null)
.PHONY: all base art run poses movie export tissue verify
all: base
	$(MAKE) $(OUT)/burr/burrlings
base:
	$(MAKE) -C .. all
art:
	blender -b --factory-startup -noaudio -t 4 --python-exit-code 1 -P "$(abspath build.py)"
	$(MAKE) verify
export:
	blender -b --factory-startup -noaudio burrlings.blend -t 4 --python-exit-code 1 -P "$(abspath export.py)"
	$(MAKE) verify
tissue:
	blender -b --factory-startup -noaudio burrlings.blend -t 4 --python-exit-code 1 -P "$(abspath export.py)" -- "$(abspath assets)" --gibs-only
	$(MAKE) verify
verify: bake
	mkdir -p $(OUT)
	python3 contacts.py $(OUT)/eye_contacts.inc
$(OUT)/eye_contacts.inc: contacts.py $(wildcard assets/*.glb)
	python3 $< $@
$(OUT)/gib_shapes.inc: gib_shapes.py $(wildcard assets/gibs/*.glb)
	mkdir -p $(OUT)
	python3 $< $@
$(OUT)/gibs.o: gibs.c gibs.h $(OUT)/gib_shapes.inc Makefile
	$(CC) -DGIB_STUDY -std=gnu11 -O2 -Wall -Wextra -Werror -I$(OUT) -I$(FW)/src -c $< -o $@
$(OUT)/burrlings.o: study.c gibs.h ../shift.h Makefile $(OUT)/eye_contacts.inc
	$(CC) -std=gnu11 -O2 -g -Wall -Wextra -Werror -I$(OUT) -I.. -I../../weapon-kit -I$(FW)/src $(SDL_INCLUDE) -c $< -o $@
$(OUT)/burr/burrlings: $(addprefix $(OUT)/,burrlings.o gibs.o play.o encounter.o level.o view.o weapon.o shift.o) $(FW)/build/debug/libfieldwork.a | stage
	$(CXX) $^ $(SDL_LIBS) -pthread -ldl -lm -o $@
run: all
	cd $(OUT)/burr && DHOP=0 ./burrlings
poses: all
	cd $(OUT)/burr && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./burrlings --poses
movie: poses
	mkdir -p $(OUT)/burr/eye-reel
	cd $(OUT)/burr && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./burrlings --film
	python3 reel.py

.PHONY: stage
stage:
	mkdir -p $(OUT)/burr/shaders
	ln -sfn ../assets $(OUT)/burr/assets
	cp $(OUT)/shaders/*.spv $(OUT)/burr/shaders/
	sed -e '/^#version/d' -e 's/void main/void paintScene/' ../shaders/pbr_map.frag > $(OUT)/burr/base.glsl
	sed -e '/^#version/d' -e 's/void main/void backdrop/' ../underfoot/closeup.frag > $(OUT)/burr/closeup.glsl
	$(FW)/.sdk/bin/glslc -O -I$(FW)/shaders -I../shaders -I../../weapon-kit/comic -I$(OUT)/burr debris.frag -o $(OUT)/burr/shaders/pbr_map.frag.spv
	$(FW)/.sdk/bin/glslc -O -I$(FW)/shaders -I../shaders -I../../weapon-kit/comic skin.frag -o $(OUT)/burr/shaders/pbr_skinned.frag.spv

.PHONY: effects bake
$(OUT)/gib-trace: trace.c gibs.h $(OUT)/gibs.o
	$(CC) -std=gnu11 -O2 -Wall -Wextra -Werror -I$(FW)/src $< $(OUT)/gibs.o -lm -o $@
bake: $(OUT)/gib-trace
	python3 gib_bake.py $<
effects: all
	mkdir -p $(OUT)/burr/ends
	cd $(OUT)/burr && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./burrlings --finishes
	python3 effects.py
