#ifndef SV_FORM_MACROS_H
#define SV_FORM_MACROS_H
#include "settings/preferences.h"
/* Receive_various consumer calls only after a body-name change with
 * load_form_macros enabled. The effective caller-owned snapshot is untouched.
 * Player reloads character.prf; other forms load character^body.prf. Ordinary
 * shared-user -> bundled-user fallback and includes retain parser semantics.
 * Pending effects are copied: the app keeps its existing effect cursor and
 * consumes only new occurrences. A missing optional file is a clean no-op. */
SvPreferences *sv_preferences_form_macros(const SvPreferences *effective,
    const char *character, const char *body, const SvPreferenceContext *,
    SvPreferenceResult *);
#endif
