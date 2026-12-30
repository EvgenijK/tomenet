# Standalone SV shell and Stage B endpoint scene. Shared core stays isolated.
# Invoke from src: make -f makefile.sv tomenet-sv [or tomenet-sv.exe].
.DEFAULT_GOAL := tomenet-sv
PLATFORM ?= linux
CC_LINUX ?= clang
CC_MINGW ?= i686-w64-mingw32-gcc
PKG_CONFIG_LINUX ?= pkg-config
PKG_CONFIG_MINGW ?= i686-w64-mingw32-pkg-config
CFLAGS ?= -O2 -g
CPPFLAGS ?=
LDFLAGS ?=
SV_CLASS_BEFORE_RACE ?= 1
ifneq ($(filter $(SV_CLASS_BEFORE_RACE),0 1),$(SV_CLASS_BEFORE_RACE))
$(error SV_CLASS_BEFORE_RACE must be 0 or 1)
endif
ifeq ($(PLATFORM),linux)
SV_CC := $(CC_LINUX)
SV_PKG := $(PKG_CONFIG_LINUX)
SV_NAME := tomenet-sv
SV_LINK := -Wl,-z,relro,-z,now -Wl,-rpath,'$$ORIGIN'
else ifeq ($(PLATFORM),mingw)
SV_CC := $(CC_MINGW)
SV_PKG := $(PKG_CONFIG_MINGW)
SV_NAME := tomenet-sv.exe
SV_LINK :=
SV_CORE_PLATFORM := -DMINGW -DWIN32 -DDUMB_WIN
else
$(error PLATFORM must be linux or mingw)
endif
SV_MODULES := sdl3 sdl3-ttf sdl3-mixer freetype2 libpng libcurl jansson
ifeq ($(PLATFORM),linux)
SV_MODULES += libsecret-1
endif
SV_DEPS := $(shell $(SV_PKG) --modversion $(SV_MODULES) 2>/dev/null)
SV_CFLAGS := -Iclient/sv -I../tests/sv -I../tests/sv/scenarios -std=c99 -Wall -Wextra -Werror -fstack-protector-strong -DSV_CLASS_BEFORE_RACE=$(SV_CLASS_BEFORE_RACE) $(CPPFLAGS) $(CFLAGS) $(shell $(SV_PKG) --cflags $(SV_MODULES) 2>/dev/null)
SV_LIBS := $(shell $(SV_PKG) --libs $(SV_MODULES) 2>/dev/null) -lm
ifeq ($(PLATFORM),mingw)
SV_LIBS += -lws2_32 -ladvapi32
endif
# Toolchain, dependency versions and all switches participate in the cache key.
SV_KEY := $(shell printf '%s\n' '$(SV_CC)' '$(shell $(SV_CC) --version | head -1)' '$(SV_CFLAGS)' '$(SV_CORE_PLATFORM)' '$(LDFLAGS)' '$(SV_LIBS)' '$(SV_DEPS)' | sha256sum | cut -c1-20)
SV_OUT := .sv-build/$(PLATFORM)/$(SV_KEY)
# Keep production and check-only sources explicit.
SV_CLIENT_OBJECTS := main.o login/native-run.o login/flow.o credential/vault.o ui/font.o login/ui/endpoint-scene.o login/ui/login-shell.o ui/message-text.o input/input.o input/native-input.o login/servers/endpoint.o input/text-field.o input/confirm.o input/key-encoding.o login/ui/native-endpoint.o login/account/credentials.o login/characters/login-interaction.o login/characters/native-login.o login/characters/native-name.o login/creation/native-birth.o login/servers/metaserver.o login/chronicle.o app.o protocol/protocol.o protocol/contact.o protocol/contact-socket.o protocol/login.o protocol/login-identity.o session/session.o login/pregame.o login/login-view.o login/creation/birth.o session/alerts.o result.o ui/status.o protocol/version.o
SV_CLIENT_OBJECTS += files/files.o files/history.o files/dna.o files/message-sinks.o
SV_CLIENT_OBJECTS += settings/config.o settings/options.o settings/preferences.o settings/startup.o settings/audio.o
SV_CLIENT_OBJECTS += input/keymap.o input/quantity.o
SV_CLIENT_OBJECTS += ui/font-selection.o ui/resource-preparation.o ui/font-editor.o settings/config-save.o settings/map-font.o
SV_CLIENT_OBJECTS += settings/graphics.o session/map.o ui/map-renderer.o session/map-effects.o protocol/rendering.o
SV_CLIENT_OBJECTS += ui/native-controls.o ui/cursor.o ui/cursor-gallery.o
SV_CLIENT_OBJECTS += lua/runtime.o lua/constants.o lua/reload.o
SV_CLIENT_OBJECTS += transfer/transfer.o transfer/startup.o
SV_CLIENT_OBJECTS += login/close.o login/preparation.o settings/startup-ins.o
SV_CLIENT_OBJECTS += protocol/startup-prefix.o protocol/lifecycle.o
SV_CLIENT_OBJECTS += protocol/status-update.o protocol/map-update.o
SV_CLIENT_OBJECTS += protocol/temporary-passive.o protocol/temporary-collections.o protocol/server-request.o input/server-request.o
SV_CLIENT_OBJECTS += ui/hud.o ui/hud-icons.o ui/native-map.o
SV_CLIENT_OBJECTS += ui/sidebar-items.o ui/widget-settings.o ui/widget-settings-config.o ui/kit.o ui/frame.o ui/kit-gallery.o
SV_CLIENT_OBJECTS += protocol/overview.o session/overview.o input/map-interaction.o input/map-route.o ui/overview.o
SV_CLIENT_OBJECTS += messages/history.o messages/recall.o ui/messages.o
SV_CLIENT_OBJECTS += session/items.o protocol/items.o settings/item-inscription.o
SV_CLIENT_OBJECTS += input/item-inscription.o
SV_CLIENT_OBJECTS += input/item-selector.o input/item-paste.o ui/item-lists.o
SV_CLIENT_OBJECTS += input/item-action.o input/item-use.o
SV_CLIENT_OBJECTS += session/document.o input/document.o ui/document.o
SV_CLIENT_OBJECTS += store/store.o ui/store.o
SV_CLIENT_OBJECTS += session/skills.o protocol/skills-update.o input/skills.o ui/skills.o
SV_CLIENT_OBJECTS += session/spells.o protocol/spells-update.o input/spells.o ui/spells.o
SV_CLIENT_OBJECTS += settings/form-macros.o
# Existing Lua 4 engine, compiled into this SV build directory only.
SV_LUA_NAMES := lapi lcode ldebug ldo lfunc lgc llex lmem lobject lparser lstate lstring ltable ltm lundump lvm lzio lauxlib lbaselib ldblib lstrlib
SV_LUA_OBJECTS := $(addprefix $(SV_OUT)/lua-engine/,$(addsuffix .o,$(SV_LUA_NAMES)))
SV_DIAGNOSTIC_OBJECTS := diagnostics/timing.o diagnostics/runtime.o diagnostics/launcher.o diagnostics/ui.o diagnostics/capture.o diagnostics/peer.o diagnostics/synthetic.o
SV_SCENARIO_OBJECTS := scenarios/timing-scenario.o scenarios/geometry-scenario.o scenarios/lifecycle-scenario.o scenarios/request-scenario.o scenarios/message-scenario.o scenarios/hp-scenario.o scenarios/arch-scenario.o scenarios/native-frame.o
SV_CORE_OBJECTS := common/sockbuf.o common/z-util.o common/z-form.o common/z-virt.o common/md5.o
SV_OBJECTS := $(addprefix $(SV_OUT)/,$(SV_CLIENT_OBJECTS) $(SV_DIAGNOSTIC_OBJECTS) $(SV_SCENARIO_OBJECTS) $(SV_CORE_OBJECTS)) $(SV_LUA_OBJECTS)

.PHONY: tomenet-sv tomenet-sv.exe shell check-deps
tomenet-sv:
	$(MAKE) -f makefile.sv PLATFORM=linux shell
tomenet-sv.exe:
	$(MAKE) -f makefile.sv PLATFORM=mingw shell
shell: $(SV_OUT)/$(SV_NAME)
	cp $< $(SV_NAME)
	@echo "SV shell: $(SV_OUT)/build.txt"
check-deps:
	@$(SV_PKG) --exists 'sdl3 >= 3.2.0' 'sdl3-ttf >= 3.2.0' sdl3-mixer freetype2 libpng 'libcurl >= 7.85.0' 'jansson >= 2.5' $(filter libsecret-1,$(SV_MODULES)) || { echo 'Missing SV platform development dependencies' >&2; exit 1; }
ifeq ($(PLATFORM),linux)
	@$(SV_CC) -dumpmachine | grep -Eq '^x86_64.*linux' || { echo 'SV Linux target must be amd64' >&2; exit 1; }
else
	@$(SV_CC) -dumpmachine | grep -Eq '^i[3-6]86.*mingw32' || { echo 'SV Windows target must be i686 MinGW32' >&2; exit 1; }
endif
$(SV_OUT)/%.o: client/sv/%.c client/sv/ui/font.h makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -Wno-deprecated-non-prototype -DSV_BUILD_ID='"$(PLATFORM)-$(SV_KEY)"' -MMD -MP -c $< -o $@
$(SV_OUT)/widget-settings-default.inc: ../lib/xtra/sv/ui/widget-settings.json makefile.sv
	@mkdir -p $(dir $@)
	@od -v -An -tu1 $< | awk '{ for (i=1; i<=NF; i++) printf "%s,", $$i; print "" }' > $@.tmp
	@mv $@.tmp $@
$(SV_OUT)/ui/widget-settings-config.o: $(SV_OUT)/widget-settings-default.inc
$(SV_OUT)/ui/widget-settings-config.o: private SV_CFLAGS += -I$(SV_OUT)
$(SV_OUT)/diagnostics/%.o: ../tests/sv/diagnostics/%.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -Wno-deprecated-non-prototype -DSV_BUILD_ID='"$(PLATFORM)-$(SV_KEY)"' -MMD -MP -c $< -o $@
$(SV_OUT)/scenarios/%.o: ../tests/sv/scenarios/%.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -Wno-deprecated-non-prototype -MMD -MP -c $< -o $@
$(SV_OUT)/common/%.o: common/%.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(filter-out -Werror,$(SV_CFLAGS)) $(SV_CORE_PLATFORM) -DCLIENT -D_DEFAULT_SOURCE -ffunction-sections -fdata-sections -MMD -MP -c $< -o $@
$(SV_OUT)/lua-engine/%.o: server/lua/%.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(filter-out -Werror,$(SV_CFLAGS)) -Wno-deprecated-non-prototype -MMD -MP -c $< -o $@
$(SV_OUT)/$(SV_NAME): $(SV_OBJECTS)
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections $^ $(SV_LIBS) -o $@
	@printf '%s\n' 'build=$(PLATFORM)-$(SV_KEY)' 'compiler=$(SV_CC)' '$(shell $(SV_CC) --version | head -1)' 'cflags=$(SV_CFLAGS)' 'ldflags=$(LDFLAGS)' 'libs=$(SV_LIBS)' 'dependencies=$(SV_DEPS)' 'core_platform=$(SV_CORE_PLATFORM)' 'features=synthetic-peer,hp,messages,text,endpoint-input,metaserver,physical-route;game-contact=credential-stdin,credential-ui;gameplay=map,walk,run,tunnel,open,close,bash,disarm;late-commands=absent;audio=startup-only;terminal=absent' > $(SV_OUT)/build.txt
# Endpoint scene check drives the production application with native input events.
.PHONY: sv-endpoint-scene-check
sv-endpoint-scene-check: $(SV_OUT)/checks/endpoint-scene
	@echo "SV_ENDPOINT_SCENE_CHECK=$(abspath $<)"
$(SV_OUT)/checks/endpoint-scene.o: ../tests/sv/scene.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -MMD -MP -c $< -o $@
$(SV_OUT)/checks/endpoint-scene: $(SV_OUT)/checks/endpoint-scene.o $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections $^ $(SV_LIBS) -o $@
-include $(SV_OUT)/checks/endpoint-scene.d
# Focused native check reuses the actual production closure, with its own main.
.PHONY: sv-first-session-check
sv-first-session-check: $(SV_OUT)/checks/first-session
	@echo "SV_FIRST_SESSION_CHECK=$(abspath $<)"
$(SV_OUT)/checks/first-session.o: ../tests/sv/first-session.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -DSV_C011_TEST_WRAPPERS -Wno-deprecated-non-prototype -MMD -MP -c $< -o $@
$(SV_OUT)/checks/first-session: $(SV_OUT)/checks/first-session.o $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections -Wl,--wrap=sv_endpoint_draw -Wl,--wrap=sv_native_controls_step -Wl,--wrap=sv_native_input -Wl,--wrap=SDL_RenderPresent -Wl,--wrap=sv_native_map_draw -Wl,--wrap=sv_native_map_create -Wl,--wrap=sv_login_flow_take_preparation $^ $(SV_LIBS) -o $@
-include $(SV_OUT)/checks/first-session.d
# C012 focused core check links the production app/model/decoder closure.
.PHONY: sv-status-check
sv-status-check: $(SV_OUT)/checks/status
	@echo "SV_STATUS_CHECK=$(abspath $<)"
$(SV_OUT)/checks/status.o: ../tests/sv/status.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -Wno-deprecated-non-prototype -MMD -MP -c $< -o $@
$(SV_OUT)/checks/status: $(SV_OUT)/checks/status.o $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections $^ $(SV_LIBS) -o $@
-include $(SV_OUT)/checks/status.d
-include $(SV_OBJECTS:.o=.d)
# C013 focused production decode -> app/session/map/effects check.
.PHONY: sv-map-ingress-check
sv-map-ingress-check: $(SV_OUT)/checks/map-ingress
	@echo "SV_MAP_INGRESS_CHECK=$(abspath $<)"
$(SV_OUT)/checks/map-ingress.o: ../tests/sv/map-ingress.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -Wno-deprecated-non-prototype -MMD -MP -c $< -o $@
$(SV_OUT)/checks/map-ingress: $(SV_OUT)/checks/map-ingress.o $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections $^ $(SV_LIBS) -o $@
-include $(SV_OUT)/checks/map-ingress.d

# C024 focused check reuses the linked production decoder/model/interaction.
.PHONY: sv-spells-check
sv-spells-check: $(SV_OUT)/checks/spells
	@echo "SV_SPELLS_CHECK=$(abspath $<)"
$(SV_OUT)/checks/spells.o: ../tests/sv/spells.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -Wno-deprecated-non-prototype -MMD -MP -c $< -o $@
$(SV_OUT)/checks/spells: $(SV_OUT)/checks/spells.o $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections $^ $(SV_LIBS) -o $@
-include $(SV_OUT)/checks/spells.d
# C015 focused checks share the actual production decoder/model/input closure.
.PHONY: sv-overview-check sv-map-interaction-check
sv-overview-check: $(SV_OUT)/checks/overview
	@echo "SV_OVERVIEW_CHECK=$(abspath $<)"
sv-map-interaction-check: $(SV_OUT)/checks/map-interaction
	@echo "SV_MAP_INTERACTION_CHECK=$(abspath $<)"
$(SV_OUT)/checks/overview.o: ../tests/sv/overview.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -Wno-deprecated-non-prototype -MMD -MP -c $< -o $@
$(SV_OUT)/checks/map-interaction.o: ../tests/sv/map-interaction.c makefile.sv | check-deps
	@mkdir -p $(dir $@)
	$(SV_CC) $(SV_CFLAGS) $(SV_CORE_PLATFORM) -Wno-deprecated-non-prototype -MMD -MP -c $< -o $@
$(SV_OUT)/checks/overview: $(SV_OUT)/checks/overview.o $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections $^ $(SV_LIBS) -o $@
$(SV_OUT)/checks/map-interaction: $(SV_OUT)/checks/map-interaction.o $(filter-out $(SV_OUT)/main.o,$(SV_OBJECTS))
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections $^ $(SV_LIBS) -o $@
-include $(SV_OUT)/checks/overview.d $(SV_OUT)/checks/map-interaction.d
