# Installed Fieldwork engine and toolchain. SDK, SDL_CFLAGS, SDL_LIBS and
# GLSLC can all point outside the default sibling checkout.
ROGUE_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
ENGINE_DIR ?= $(ROGUE_ROOT)/../Fieldwork
SDK ?= $(ENGINE_DIR)/build/debug
SDL_CFLAGS ?= $(shell pkg-config --cflags sdl3 2>/dev/null || echo "-I$(ENGINE_DIR)/.sdk/include")
SDL_LIBS ?= $(shell pkg-config --libs sdl3 2>/dev/null || echo "$(ENGINE_DIR)/.sdk/lib/libSDL3.a")
GLSLC ?= $(if $(wildcard $(ENGINE_DIR)/.sdk/bin/glslc),$(ENGINE_DIR)/.sdk/bin/glslc,glslc)
FW_INCLUDES := -I$(SDK)/include
FW_GLSL := -I$(SDK)/include/fieldwork
