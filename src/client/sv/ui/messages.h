#ifndef SV_MESSAGES_UI_H
#define SV_MESSAGES_UI_H
#include "ui/hud.h"
#include "ui/messages-config.h"
#include "ui/hud-config.h"
typedef struct SvMessagesUi SvMessagesUi;
typedef struct {
    SDL_FRect panel, filters[SV_MESSAGES_KIND_COUNT], history, close, find, mark, regex, query, latest;
    SDL_FRect modes[SV_MESSAGES_KIND_COUNT];
    SDL_FRect head, body, footer, source, scrollbar, scroll_thumb;
    SDL_FRect topline, search, message_input;
    size_t unread, panel_age;
    SvMessageKind panel_kind;
    bool open, editing, suspended;
    SDL_FRect panel_title;
} SvMessagesLayout;
SvMessagesUi *sv_messages_ui_create(const SvMessagesUiConfig *);
void sv_messages_ui_destroy(SvMessagesUi *);
void sv_messages_ui_reset(SvMessagesUi *);
bool sv_messages_ui_draw(SvMessagesUi *,SvApp *,SDL_Renderer *,SvFont *,SvAppView,
                         SDL_FRect panel,SDL_FRect topline,float scale,bool obscured,const SvHudChromeUi *);
/* The map composer keeps its position while a primary surface is suspended. */
static inline bool sv_messages_ui_composing(const SvAppView *v)
{
    return v->message_input.active && !v->paused && !v->request.pending &&
        !v->temporary.document_open && (!v->temporary.store_open || v->store_chat);
}
/* SvRecall.open/query are explicit native input owners. This recipient runs
 * before overview/HUD/gameplay routing when Character is closed, consumes all history/query gestures,
 * and suspends for server request/pause while retaining the live parent. */
bool sv_messages_ui_event(SvMessagesUi *,SvApp *,SDL_Renderer *,const SDL_Event *);
bool sv_messages_ui_open(const SvMessagesUi *);
bool sv_messages_ui_editing(const SvMessagesUi *);
const SvMessagesLayout *sv_messages_ui_layout(const SvMessagesUi *);
const SvRecall *sv_messages_ui_recall(const SvMessagesUi *);
#endif
