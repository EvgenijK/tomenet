#ifndef SV_LOGIN_PREPARATION_INTERNAL_H
#define SV_LOGIN_PREPARATION_INTERNAL_H
#include "login/preparation.h"
#include "ui/native-controls.h"
#include "protocol/lifecycle.h"
#include "files/message-sinks.h"
struct SvLoginFlow;
struct SvSessionPreparation {
    struct SvLoginFlow *owner;
    SvApp *app;
    SvMessageHistory *owned_message_history; /* Only for a moved native return. */
    SvLiveControl control;
    SvMessageFiles message_files;
    bool message_file_failed;
    SvMessages close_messages;
    SvPreparationResources resources;
    SvGraphics *graphics;
    SvPreferences *application;
    SvStartupIns *inscriptions;
    unsigned char *acked[2];
    size_t effect_count[2];
    bool borrowed_application_acked;
    size_t keymap_cursor;
    SvLuaReload *lua;
    bool owns_lua, moved, packet_active, identity_reported, native_bound, live_active, weather_audio_notice;
    SvPreparationView view;
    unsigned char input[128 * 1024];
    size_t input_size;
    unsigned char deferred[SV_PREPARATION_DEFERRED_BYTES];
    SvPreparationFrame frames[SV_PREPARATION_DEFERRED_FRAMES];
    size_t deferred_size, deferred_at, frame_count, frame_at;
    char *root, *library;
    SvNativeInput native_input;
    SvNativeControls controls;
    void *native_owner;
    void (*destroy_native)(void *);
};
SvSessionPreparation *sv_preparation_create(struct SvLoginFlow *);
SvResult sv_preparation_poll(SvSessionPreparation *);
#endif
