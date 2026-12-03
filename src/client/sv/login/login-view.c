#include "login/login-view.h"
#include <string.h>

void sv_login_view_prepare_overview(SvLoginView *view, const SvPregame *pregame)
{
    *view = (SvLoginView){.overview = true, .count = pregame->character_count};
    for (size_t i = 0; i < view->count; ++i) {
        const SvPregameCharacter *source = &pregame->characters[i];
        SvLoginRowView *row = &view->rows[i];
        memcpy(row->name, source->name, sizeof(row->name));
        memcpy(row->location, source->location, sizeof(row->location));
        row->level = source->level;
        row->mode = source->mode;
        memcpy(row->race, source->race, sizeof(row->race));
        memcpy(row->class_title, source->class_title, sizeof(row->class_title));
    }
}

void sv_login_view_prepare(SvLoginView *view, const SvPregame *pregame)
{
    *view = (SvLoginView){0};
    if (!pregame) return;
    if (pregame->phase == SV_PREGAME_OVERVIEW ||
        pregame->phase == SV_PREGAME_CHARACTER_PENDING) {
        sv_login_view_prepare_overview(view, pregame);
    } else if (pregame->phase == SV_PREGAME_BIRTH) {
        view->birth = true;
    } else if (pregame->phase == SV_PREGAME_MOTD) {
        view->motd = pregame->motd;
        view->motd_size = pregame->motd_size;
    } else if (pregame->phase == SV_PREGAME_LIVE_HANDOFF) {
        view->live_handoff = true;
    }
}
