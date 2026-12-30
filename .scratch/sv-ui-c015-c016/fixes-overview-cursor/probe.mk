OVERVIEW_FIX_DIR := ../.scratch/sv-ui-c015-c016/fixes-overview-cursor
.PHONY: overview-fix-check
overview-fix-check: $(OVERVIEW_FIX_DIR)/probe
$(OVERVIEW_FIX_DIR)/probe: $(OVERVIEW_FIX_DIR)/probe.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_LINK) $^ $(SV_LIBS) -Wl,--wrap=SDL_CreateColorCursor -o $@

.PHONY: cursor-compat-check
cursor-compat-check: $(OVERVIEW_FIX_DIR)/native-probe-current
$(OVERVIEW_FIX_DIR)/native-probe-current: $(OVERVIEW_FIX_DIR)/native-probe-current.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_LINK) $^ $(SV_LIBS) -Wl,--wrap=SDL_CreateColorCursor -Wl,--wrap=SDL_GetWindowDisplayScale -Wl,--wrap=SDL_GetTicks -o $@
