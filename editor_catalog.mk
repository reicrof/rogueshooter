# Include after the default goal. The target object contains only data.
HOSTCC ?= cc
CATALOG_INPUTS := $(ROGUE_ROOT)/editor_catalog.c $(ROGUE_ROOT)/editor_catalog.h $(GAME_ENTITIES) \
    $(addprefix $(SDK)/include/fieldwork/,editor_schema.h editor_builtins.inc reflection.h)
CATALOG_FLAGS := -std=c11 $(FW_INCLUDES) -DGAME_ENTITIES='"$(abspath $(GAME_ENTITIES))"'

$(OUT)/editor_catalog.o: $(CATALOG_INPUTS)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CATALOG_FLAGS) -c $< -o $@

$(OUT)/fieldwork.entities: $(CATALOG_INPUTS)
	@mkdir -p $(@D)
	$(HOSTCC) $(CATALOG_FLAGS) -DWRITE_CATALOG $< -o $@.host
	$@.host $@.tmp
	mv $@.tmp $@
