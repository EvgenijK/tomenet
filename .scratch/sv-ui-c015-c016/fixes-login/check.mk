LOGIN_FIX_DIR := ../.scratch/sv-ui-c015-c016/fixes-login
.PHONY: login-motd-trace login-motion-trace
login-motd-trace: $(LOGIN_FIX_DIR)/motd-trace
$(LOGIN_FIX_DIR)/motd-trace: $(LOGIN_FIX_DIR)/motd-trace.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -DSV_C011_TEST_WRAPPERS $(SV_LINK) -Wl,--gc-sections -Wl,--wrap=sv_endpoint_draw -Wl,--wrap=sv_native_controls_step -Wl,--wrap=sv_native_input -Wl,--wrap=SDL_RenderPresent -Wl,--wrap=sv_native_map_draw -Wl,--wrap=sv_native_map_create -Wl,--wrap=sv_login_flow_take_preparation -Wl,--wrap=send $^ $(SV_LIBS) -o $@
login-motion-trace: $(LOGIN_FIX_DIR)/motion-trace
$(LOGIN_FIX_DIR)/motion-trace: $(LOGIN_FIX_DIR)/motion-trace.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_LINK) -Wl,--wrap=SDL_GetTicks -Wl,--wrap=SDL_RenderTexture -Wl,--wrap=SDL_GetAtomicInt -Wl,--wrap=png_image_finish_read $^ $(SV_LIBS) -o $@
.PHONY: login-birth-motd
login-birth-motd: $(LOGIN_FIX_DIR)/birth-motd
$(LOGIN_FIX_DIR)/birth-motd: ../tests/sv/guide-motd.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) -D_DEFAULT_SOURCE $(SV_CORE_PLATFORM) $(SV_LINK) -Wl,--gc-sections -Wl,--wrap=SDL_GetKeyFromScancode -Wl,--wrap=SDL_RenderPresent -Wl,--wrap=TTF_RenderText_Blended $^ $(SV_LIBS) -o $@
.PHONY: login-motd-red
login-motd-red: $(LOGIN_FIX_DIR)/motd-red
$(LOGIN_FIX_DIR)/motd-red: $(LOGIN_FIX_DIR)/motd-trace.c $(LOGIN_FIX_DIR)/before/login-view.c $(LOGIN_FIX_DIR)/before/login-interaction.c $(filter-out $(SV_OUT)/main.o $(SV_OUT)/login/login-view.o $(SV_OUT)/login/characters/login-interaction.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -DSV_C011_TEST_WRAPPERS $(SV_LINK) -Wl,--gc-sections -Wl,--wrap=sv_endpoint_draw -Wl,--wrap=sv_native_controls_step -Wl,--wrap=sv_native_input -Wl,--wrap=SDL_RenderPresent -Wl,--wrap=sv_native_map_draw -Wl,--wrap=sv_native_map_create -Wl,--wrap=sv_login_flow_take_preparation -Wl,--wrap=send $^ $(SV_LIBS) -o $@
.PHONY: login-texture-observe
login-texture-observe: $(LOGIN_FIX_DIR)/motd-observe
$(LOGIN_FIX_DIR)/motd-observe: $(LOGIN_FIX_DIR)/motd-trace.c $(LOGIN_FIX_DIR)/texture-observe.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -DSV_C011_TEST_WRAPPERS $(SV_LINK) -no-pie -Wl,--gc-sections -Wl,--wrap=sv_endpoint_draw -Wl,--wrap=sv_native_controls_step -Wl,--wrap=sv_native_input -Wl,--wrap=SDL_RenderPresent -Wl,--wrap=sv_native_map_draw -Wl,--wrap=sv_native_map_create -Wl,--wrap=sv_login_flow_take_preparation -Wl,--wrap=send -Wl,--wrap=SDL_PollEvent -Wl,--wrap=SDL_GetError -Wl,--wrap=SDL_DestroyTexture -Wl,--wrap=SDL_RenderTexture -Wl,--wrap=SDL_SetTextureAlphaMod -Wl,--wrap=SDL_SetTextureBlendMode $^ $(SV_LIBS) -o $@
