FOLLOWUP_DIR := ../.scratch/sv-ui-c015-c016/followup-account-window-icon
.PHONY: followup-check
followup-check: $(FOLLOWUP_DIR)/probe
$(FOLLOWUP_DIR)/probe: $(FOLLOWUP_DIR)/probe.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_LINK) $^ $(SV_LIBS) -lX11 -Wl,--wrap=sv_vault_lookup -Wl,--wrap=sv_vault_poll -Wl,--wrap=sv_vault_cancel -Wl,--wrap=SDL_SetWindowIcon -o $@

.PHONY: followup-flow
followup-flow: $(FOLLOWUP_DIR)/remember-flow
$(FOLLOWUP_DIR)/remember-flow: $(FOLLOWUP_DIR)/remember-flow.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -DSV_C011_TEST_WRAPPERS $(SV_LINK) -Wl,--gc-sections -Wl,--wrap=sv_endpoint_draw -Wl,--wrap=sv_native_controls_step -Wl,--wrap=sv_native_input -Wl,--wrap=SDL_RenderPresent -Wl,--wrap=sv_native_map_draw -Wl,--wrap=sv_native_map_create -Wl,--wrap=sv_login_flow_take_preparation -Wl,--wrap=send $^ $(SV_LIBS) -o $@

.PHONY: followup-auto-form
followup-auto-form: $(FOLLOWUP_DIR)/auto-form
$(FOLLOWUP_DIR)/auto-form: $(FOLLOWUP_DIR)/auto-form.c $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -DSV_C011_TEST_WRAPPERS $(SV_LINK) -Wl,--gc-sections -Wl,--wrap=sv_endpoint_draw -Wl,--wrap=sv_native_controls_step -Wl,--wrap=sv_native_input -Wl,--wrap=SDL_RenderPresent -Wl,--wrap=sv_native_map_draw -Wl,--wrap=sv_native_map_create -Wl,--wrap=sv_login_flow_take_preparation -Wl,--wrap=send -Wl,--wrap=sv_vault_lookup -Wl,--wrap=sv_vault_poll -Wl,--wrap=sv_vault_cancel $^ $(SV_LIBS) -o $@
