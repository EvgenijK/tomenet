#ifndef SV_UI_KIT_H
#define SV_UI_KIT_H

#include "ui/font.h"

typedef struct {
    SDL_Color background, border, text;
} SvUiPaint;

typedef struct {
    SvUiPaint normal, hover, keyboard_focus, disabled;
} SvUiStyle;

typedef struct {
    int id;
    SDL_FRect bounds;
    bool enabled;
} SvUiControl;

bool sv_ui_fill(SDL_Renderer *, SDL_FRect, SDL_Color);
bool sv_ui_outline(SDL_Renderer *, SDL_FRect, SDL_Color);
bool sv_ui_box(SDL_Renderer *, SDL_FRect, SDL_Color background, SDL_Color border);
bool sv_ui_label(SDL_Renderer *, SvFont *, SDL_FRect, const char *,
    float points, float scale, SDL_Color, bool centered);
bool sv_ui_label_top(SDL_Renderer *, SvFont *, SDL_FRect, const char *,
    float points, float scale, SDL_Color);
const SvUiPaint *sv_ui_control_paint(const SvUiStyle *, bool enabled, bool hover, bool keyboard_focus);
bool sv_ui_control_draw(SDL_Renderer *, SvUiControl, const SvUiStyle *,
    bool hover, bool keyboard_focus, SDL_Color *text);

#endif
