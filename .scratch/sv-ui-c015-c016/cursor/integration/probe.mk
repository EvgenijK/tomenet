CURSOR_CHECK_DIR := ../.scratch/sv-ui-c015-c016/cursor/integration
.PHONY: cursor-native-check
cursor-native-check: $(CURSOR_CHECK_DIR)/native-probe
$(CURSOR_CHECK_DIR)/native-probe: $(CURSOR_CHECK_DIR)/native-probe.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_LINK) $^ $(SV_LIBS) -Wl,--wrap=SDL_CreateColorCursor -Wl,--wrap=SDL_GetWindowDisplayScale -Wl,--wrap=SDL_GetTicks -o $@
