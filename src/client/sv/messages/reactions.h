#ifndef SV_MESSAGE_REACTIONS_H
#define SV_MESSAGE_REACTIONS_H
#include "session/session.h"
#include "settings/options.h"
#include <stdio.h>
#include <string.h>

/* Explicit optional C055 recipients. Absence is pending, never successful mute.
 * Callbacks run before the next input and must not re-enter app. */
typedef struct {
    void *context;
    bool (*page)(void *, uint64_t generation, uint64_t sequence);
    bool (*idle)(void *, uint64_t generation, uint64_t sequence, int idle, bool *muted_music);
} SvMessageReactions;
/* One owner per app/session; copied into public presentation snapshots. */
typedef struct {
    bool message_audio_pending, idle_audio_pending;
    uint64_t message_page_sequence, idle_audio_sequence;
    bool insanity_death;
} SvMessageReactionState;
/* Borrowed for one synchronous post-apply call, after mandatory message
 * delivery. emit_local uses the normal local ingress before the next input;
 * it may publish a snapshot, so state updates precede that callback. */
typedef struct {
    SvSession *session;
    uint64_t generation;
    const SvSettingsOptions *options;
    bool history_enabled;
    SvMessageReactions recipients;
    SvMessageReactionState *state;
    SvResult (*emit_local)(void *, const unsigned char *, size_t);
    void *emit_context;
} SvMessageReactionContext;

/* SV-local header implementation keeps existing standalone app link closures.
 * decoded has been successfully applied; wire is the original pre-formatting
 * message for non-local packet messages, NULL otherwise. No retained pointers,
 * history/file writes, decoding or public app re-entry belong to this module. */
static inline SvResult sv_message_reactions_apply(const SvMessageReactionContext *context,
    const SvChange *decoded,const SvMessage *wire,SvSessionChange applied,bool page)
{
    if(!context || !context->session || !context->options || !context->state || !decoded)
        return SV_INVALID;
    SvMessageReactionState *state=context->state;
    if(decoded->kind==SV_CHANGE_MESSAGE && !decoded->message.local) {
        if(!wire)return SV_INVALID;
        int slot=sv_settings_option_slot("no_light_fainting");
        bool no_light=slot>=0 && context->options->values[slot];
        if(wire->length>=2 && !no_light &&
           !strcmp((const char *)wire->bytes+2,"Your light is growing faint.")) {
            SvMapEffects *effects=sv_session_map_effects(context->session);
            if(effects)sv_map_effects_lamp(effects,30);
        }
        if(wire->length>=4 && !strcmp((const char *)wire->bytes+4,
            "You turn into an unthinking vegetable."))state->insanity_death=true;
        if(page) {
            state->message_page_sequence=wire->sequence?wire->sequence:
                sv_session_messages(context->session).revision;
            state->message_audio_pending=!context->recipients.page ||
                !context->recipients.page(context->recipients.context,
                    context->generation,state->message_page_sequence);
        }
    }
    if(!context->history_enabled || decoded->kind!=SV_CHANGE_HUD)return SV_OK;
    if(decoded->hud.field==SV_HUD_MARTYR) {
        unsigned char text[40];int length=snprintf((char *)text,sizeof(text),
            "martyr %d",decoded->hud.values.martyr);
        if(length<0 || (size_t)length>=sizeof(text) || !context->emit_local)return SV_INVALID;
        return context->emit_local(context->emit_context,text,(size_t)length);
    }
    if(decoded->hud.field==SV_HUD_IDLE) {
        bool muted_music=false;
        state->idle_audio_sequence=applied.status_occurrence;
        bool delivered=context->recipients.idle &&
            context->recipients.idle(context->recipients.context,context->generation,
                state->idle_audio_sequence,decoded->hud.values.idle,&muted_music);
        state->idle_audio_pending=!delivered;
        if(delivered) {
            const char *text=muted_music?
                "Auto-muted music and ambience due to being idle ('mute_when_idle').":
                "Auto-muted ambience due to being idle ('mute_when_idle').";
            if(!context->emit_local)return SV_INVALID;
            SvResult result=context->emit_local(context->emit_context,
                (const unsigned char *)text,strlen(text));
            if(result!=SV_OK)return result;
            return sv_session_ack_status_effect(context->session,applied.status_occurrence);
        }
    }
    return SV_OK;
}
#endif
