#ifndef SV_WIDGET_SETTINGS_UI_H
#define SV_WIDGET_SETTINGS_UI_H

#include "ui/widget-settings-config.h"

typedef enum {
    SV_WIDGET_SETTINGS_CLOSED,
    SV_WIDGET_SETTINGS_MENU,
    SV_WIDGET_SETTINGS_PANEL,
    SV_WIDGET_SETTINGS_DIRTY
} SvWidgetSettingsLayer;

typedef struct {
    SDL_FRect frame;
    SvUiControl controls[SV_WIDGET_COUNT + 3];
    size_t count;
} SvWidgetSettingsLayout;

typedef struct {
    SvWidgetSettingsLayer layer;
    SvWidgetSettingsLayout layout;
    uint64_t generation;
    unsigned opening, draft, file_opening;
    int focus;
    SDL_FPoint pointer;
    bool file_opening_valid, layout_valid, pointer_valid;
    const char *status;
} SvWidgetSettingsUi;

void sv_widget_settings_open(SvWidgetSettingsUi *, uint64_t generation);
void sv_widget_settings_reset(SvWidgetSettingsUi *);
void sv_widget_settings_invalidate_layout(SvWidgetSettingsUi *);
bool sv_widget_settings_active(const SvWidgetSettingsUi *);
unsigned sv_widget_settings_visibility(const SvWidgetSettingsUi *, unsigned committed);
/* Call only when this layer owns the event. Mouse coordinates use output pixels. */
void sv_widget_settings_event(SvWidgetSettingsUi *, unsigned *committed,
    const SvFilePath *target, const SvWidgetSettingsConfig *, const SDL_Event *);
bool sv_widget_settings_draw(SvWidgetSettingsUi *, const SvWidgetSettingsConfig *,
    SDL_Renderer *, SvFont *, float scale);

#endif
