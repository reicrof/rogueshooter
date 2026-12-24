# Optional study. Reuses the game's build products and never changes the level.
OUT := ../build
include ../../fieldwork.mk
include ../gameplay.mk
.PHONY: all base art run poses movie export tissue verify
all: base
	$(MAKE) $(OUT)/burr/burrlings
base:
	$(MAKE) -C .. all OUT="$(abspath $(OUT))" SDK="$(abspath $(SDK))"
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
	$(CC) -DGIB_STUDY -std=gnu11 -O2 -Wall -Wextra -Werror -I$(OUT) $(FW_INCLUDES) -c $< -o $@
$(OUT)/burrlings.o: study.c gibs.h ../shift.h Makefile $(OUT)/eye_contacts.inc
	$(CC) -std=gnu11 -O2 -g -Wall -Wextra -Werror -I$(OUT) -I.. -I../../weapon-kit $(FW_INCLUDES) $(SDL_CFLAGS) -c $< -o $@
$(OUT)/burr/burrlings: $(addprefix $(OUT)/,burrlings.o gibs.o) $(GAMEPLAY) $(SDK)/libfieldwork.a | stage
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
	$(GLSLC) -O $(FW_GLSL) -I../shaders -I../../weapon-kit/comic -I$(OUT)/burr debris.frag -o $(OUT)/burr/shaders/pbr_map.frag.spv
	$(GLSLC) -O $(FW_GLSL) -I../shaders -I../../weapon-kit/comic skin.frag -o $(OUT)/burr/shaders/pbr_skinned.frag.spv

.PHONY: effects bake
$(OUT)/gib-trace: trace.c gibs.h $(OUT)/gibs.o
	$(CC) -std=gnu11 -O2 -Wall -Wextra -Werror $(FW_INCLUDES) $< $(OUT)/gibs.o -lm -o $@
bake: $(OUT)/gib-trace
	python3 gib_bake.py $<
effects: all
	mkdir -p $(OUT)/burr/ends
	cd $(OUT)/burr && DHOP=0 SDL_X11_FORCE_OVERRIDE_REDIRECT=1 SDL_AUDIO_DRIVER=dummy ./burrlings --finishes
	python3 effects.py
