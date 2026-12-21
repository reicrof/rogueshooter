# Prefer a sibling checkout with networking, or use the networking worktree.
SIBLING := ../../../../Fieldwork
ENGINE ?= $(if $(wildcard $(SIBLING)/network.mk),$(SIBLING),$(HOME)/.codex/worktrees/networking/Fieldwork)
OUT ?= ../../../build/network/arena
FW := $(abspath $(OUT))/fieldwork
CORE := $(FW)/libfieldwork.a
NET := $(FW)/libfieldwork_net.a
GAME := $(OUT)/props.o $(OUT)/bridge.o $(OUT)/lz4_report.o $(NET) $(CORE)

CPPFLAGS += -I$(FW)/include
CFLAGS += -O2 -std=c11 -Wall -Wextra
CXXFLAGS += -O2 -std=c++17 -ffp-contract=off -Wall -Wextra -Wpedantic
LDLIBS += -pthread -lm
ifeq ($(shell uname -s),Darwin)
  export PKG_CONFIG_PATH := $(shell brew --prefix openssl@3)/lib/pkgconfig:$(PKG_CONFIG_PATH)
  MEDIA_FLAGS := $(shell pkg-config --cflags sdl3) -DGL_SILENCE_DEPRECATION
  MEDIA_LIBS := $(shell pkg-config --libs sdl3) -framework OpenGL
else
  MEDIA_FLAGS := -DRELAY_SDL2 $(shell pkg-config --cflags sdl2)
  MEDIA_LIBS := $(shell pkg-config --libs sdl2) -lGL
endif
SSL_LIBS := $(shell PKG_CONFIG_PATH="$(PKG_CONFIG_PATH)" pkg-config --libs openssl)

.PHONY: all test test-network test-reconnect benchmarks fieldwork engine-path
all: $(OUT)/relay $(OUT)/precision
test: $(OUT)/unit $(OUT)/server_tests
	$(OUT)/unit
	$(OUT)/server_tests
test-network:
	ENGINE="$(abspath $(ENGINE))" python3 play.py --mode bench --loopback --port 24120 --seconds 5 --props 24 256 --lz4-report --motion-report
	ENGINE="$(abspath $(ENGINE))" python3 play.py --mode bench --loopback --port 24121 --seconds 5 --props 256 --raw-poses
	ENGINE="$(abspath $(ENGINE))" python3 play.py --mode bench --loopback --port 24131 --seconds 5 --props 256 --round-robin
	ENGINE="$(abspath $(ENGINE))" python3 play.py --mode bench --loopback --port 24132 --seconds 5 --props 256 --fixed-radius --no-prediction
test-reconnect: $(OUT)/relay
	python3 compare.py $(OUT)/relay --cases outage --port 24134
benchmarks: $(OUT)/stress $(OUT)/render_stress
engine-path:
	@echo "$(abspath $(ENGINE))"

# Let Fieldwork track its own dependencies. The network target exports its public headers.
fieldwork:
	$(MAKE) -s -C "$(ENGINE)" MODE=release DHOP=0 OUT="$(FW)" network "$(CORE)"
$(NET) $(CORE): fieldwork ;
$(FW)/include/fieldwork/%: fieldwork ;

$(OUT)/props.o: CPPFLAGS += -isystem $(ENGINE)/vendor/qu3e/src
$(OUT)/lz4_report.o: CPPFLAGS += -isystem $(ENGINE)/vendor/dhop
$(OUT)/main.o $(OUT)/render_stress.o: CPPFLAGS += $(MEDIA_FLAGS)
$(OUT)/%.o: %.cpp Makefile | fieldwork
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MD -MP -c $< -o $@
$(OUT)/%.o: %.c Makefile | fieldwork
	$(CC) $(CPPFLAGS) $(CFLAGS) -MD -MP -c $< -o $@
-include $(wildcard $(OUT)/*.d)

$(OUT)/relay $(OUT)/unit $(OUT)/render_stress: LDLIBS += $(SSL_LIBS)
$(OUT)/relay $(OUT)/render_stress: LDLIBS += $(MEDIA_LIBS)
$(OUT)/relay: $(OUT)/main.o $(GAME)
$(OUT)/unit: $(OUT)/unit.o $(GAME)
$(OUT)/server_tests: $(OUT)/server_tests.o $(OUT)/props.o $(CORE)
$(OUT)/precision: $(OUT)/precision.o $(CORE)
$(OUT)/stress: $(OUT)/stress.o $(OUT)/props.o $(CORE)
$(OUT)/render_stress: $(OUT)/render_stress.o $(GAME)
$(OUT)/relay $(OUT)/unit $(OUT)/server_tests $(OUT)/precision $(OUT)/stress $(OUT)/render_stress:
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
