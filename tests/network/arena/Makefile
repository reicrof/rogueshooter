ENGINE ?= ../../../../Fieldwork
OUT ?= ../../../build/network/arena
FW ?= $(ENGINE)/src
CPPFLAGS += -I$(FW)
CXXFLAGS += -O2 -std=c++17 -ffp-contract=off -Wall -Wextra -Wpedantic
ifeq ($(shell uname -s),Darwin)
  MEDIA := $(shell pkg-config --cflags --libs sdl3) -framework OpenGL -DGL_SILENCE_DEPRECATION
else
  MEDIA := -DRELAY_SDL2 $(shell pkg-config --cflags --libs sdl2) -lGL -pthread -lm
endif
.PHONY: all test
all: $(OUT)/relay $(OUT)/precision
$(OUT):
	mkdir -p $@
$(OUT)/random.o: $(FW)/fieldwork/random.c $(FW)/fieldwork/random.h | $(OUT)
	$(CC) -std=c11 -O2 -c $< -o $@
$(OUT)/precision: precision.cpp wire.h world.h $(OUT)/random.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(OUT)/random.o -o $@
$(OUT)/relay: main.cpp media.h render.h session.h motion.h wire.h world.h $(OUT)/random.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(OUT)/random.o $(MEDIA) -o $@
$(OUT)/unit: unit.cpp session.h motion.h wire.h world.h $(OUT)/random.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(OUT)/random.o -o $@
test: $(OUT)/unit
	$(OUT)/unit
