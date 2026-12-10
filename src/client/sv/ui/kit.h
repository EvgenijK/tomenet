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

/* A single fixed help band. Content comes from the current input context;
 * key caps are labels, never focus stops or input handlers. */
typedef struct {
    int height, inset, padding, key_height, key_padding, key_gap, group_gap;
    int text_size, key_size, line_height;
    SDL_Color background_start, background_end, text, key_background, key_border, key_text;
    SDL_Color rule, notice_background, notice_text, notice_rule;
} SvUiHelpStyle;
typedef struct { const char *key, *action; } SvUiHelpBinding;
typedef struct {
    const char *instruction, *notice;
    SvUiHelpBinding bindings[5];
    size_t count;
} SvUiHelp;
bool sv_ui_help_draw(SDL_Renderer *, SvFont *, SDL_FRect, float scale,
    const SvUiHelpStyle *, const SvUiHelp *);
bool sv_ui_help_search_label(SDL_Renderer *, SvFont *, SDL_FRect, const char *,
    float scale, const SvUiHelpStyle *);

/* Controls are in focus order with unique IDs. Hits use half-open output
 * bounds and, like keyboard activation, skip disabled controls. A focus-only
 * stop can have empty bounds. */
const SvUiControl *sv_ui_control_at(const SvUiControl *, size_t count, SDL_FPoint point);
bool sv_ui_control_enabled(const SvUiControl *, size_t count, int id);
int sv_ui_control_step(const SvUiControl *, size_t count, int focus, bool backwards);

/* Pixel scrolling shared by native lists and readable detail panes. */
int sv_ui_scroll_set(int value, int maximum);
SDL_FRect sv_ui_scroll_thumb(SDL_FRect track, int offset, int content, int viewport,
    float minimum);
int sv_ui_scroll_drag(SDL_FRect track, SDL_FRect thumb, float pointer, float grab,
    int maximum);

bool sv_ui_fill(SDL_Renderer *, SDL_FRect, SDL_Color);
bool sv_ui_outline(SDL_Renderer *, SDL_FRect, SDL_Color);
bool sv_ui_box(SDL_Renderer *, SDL_FRect, SDL_Color background, SDL_Color border);
bool sv_ui_gradient_horizontal(SDL_Renderer *, SDL_FRect, SDL_Color left, SDL_Color right);
bool sv_ui_gradient_vertical(SDL_Renderer *, SDL_FRect, SDL_Color top, SDL_Color bottom);
/* Coverage-AA circle with an outside background halo and optional soft shadow.
 * body is the logical mark's output bounds, independent of halo/shadow. */
bool sv_ui_circle_draw(SDL_Renderer *, SDL_FRect body, float outline_pixels,
    float halo_pixels, float glow_pixels, SDL_Color ink, SDL_Color background,
    SDL_Color shadow, bool filled);
void sv_ui_circle_reset(SDL_Renderer *);
bool sv_ui_label(SDL_Renderer *, SvFont *, SDL_FRect, const char *,
    float points, float scale, SDL_Color, bool centered);
bool sv_ui_label_top(SDL_Renderer *, SvFont *, SDL_FRect, const char *,
    float points, float scale, SDL_Color);
bool sv_ui_label_right(SDL_Renderer *, SvFont *, SDL_FRect, const char *,
    float points, float scale, SDL_Color);
const SvUiPaint *sv_ui_control_paint(const SvUiStyle *, bool enabled, bool hover, bool keyboard_focus);
bool sv_ui_control_draw(SDL_Renderer *, SvUiControl, const SvUiStyle *,
    bool hover, bool keyboard_focus, SDL_Color *text);

#endif
