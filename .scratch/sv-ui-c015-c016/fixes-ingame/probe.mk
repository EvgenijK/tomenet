INGAME_CHECK_DIR := ../.scratch/sv-ui-c015-c016/fixes-ingame
.PHONY: ingame-native-check
ingame-native-check: $(INGAME_CHECK_DIR)/probe
$(INGAME_CHECK_DIR)/probe: $(INGAME_CHECK_DIR)/probe.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_LINK) $^ $(SV_LIBS) -Wl,--wrap=sv_font_render_surface -Wl,--wrap=SDL_RenderRect -Wl,--wrap=SDL_RenderReadPixels -Wl,--wrap=SDL_RenderFillRect -o $@
