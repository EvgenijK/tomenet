#include "ui/kit.h"
#include "ui/cursor.h"

static bool colour(SDL_Renderer *renderer, SDL_Color value)
{
    return SDL_SetRenderDrawColor(renderer, value.r, value.g, value.b, value.a);
}

bool sv_ui_fill(SDL_Renderer *renderer, SDL_FRect bounds, SDL_Color value)
{
    return colour(renderer, value) && SDL_RenderFillRect(renderer, &bounds);
}

bool sv_ui_outline(SDL_Renderer *renderer, SDL_FRect bounds, SDL_Color border)
{
    return colour(renderer, border) && SDL_RenderRect(renderer, &bounds);
}

bool sv_ui_box(SDL_Renderer *renderer, SDL_FRect bounds, SDL_Color background, SDL_Color border)
{
    return sv_ui_fill(renderer, bounds, background) &&
        sv_ui_outline(renderer, bounds, border);
}

static bool label_draw(SDL_Renderer *renderer, SvFont *font, SDL_FRect bounds,
    const char *label, float points, float scale, SDL_Color value, bool centered, bool middle)
{
    SDL_Surface *surface = sv_font_render_surface(font, label, points, scale, value, false);
    if (!surface) return false;
    SDL_FRect source = {0, 0, SDL_min((float)surface->w, bounds.w),
        SDL_min((float)surface->h, bounds.h)};
    SDL_FRect dest = {bounds.x + (centered ? (bounds.w - source.w) / 2 : 0),
        bounds.y + (middle ? (bounds.h - source.h) / 2 : 0), source.w, source.h};
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    bool ok = texture && SDL_RenderTexture(renderer, texture, &source, &dest);
    SDL_DestroyTexture(texture);
    return ok;
}

bool sv_ui_label(SDL_Renderer *renderer, SvFont *font, SDL_FRect bounds,
    const char *label, float points, float scale, SDL_Color value, bool centered)
{
    return label_draw(renderer, font, bounds, label, points, scale, value, centered, true);
}

bool sv_ui_label_top(SDL_Renderer *renderer, SvFont *font, SDL_FRect bounds,
    const char *label, float points, float scale, SDL_Color value)
{
    if (bounds.w <= 0 || bounds.h <= 0) return true;
    return label_draw(renderer, font, bounds, label, points, scale, value, false, false);
}

const SvUiPaint *sv_ui_control_paint(const SvUiStyle *style, bool enabled, bool hover, bool keyboard_focus)
{
    if (!enabled) return &style->disabled;
    if (keyboard_focus) return &style->keyboard_focus;
    if (hover) return &style->hover;
    return &style->normal;
}

bool sv_ui_control_draw(SDL_Renderer *renderer, SvUiControl control, const SvUiStyle *style,
    bool hover, bool keyboard_focus, SDL_Color *text)
{
    const SvUiPaint *paint = sv_ui_control_paint(style, control.enabled, hover, keyboard_focus);
    if (control.enabled) sv_cursor_interactive(renderer, control.bounds);
    *text = paint->text;
    return sv_ui_box(renderer, control.bounds, paint->background, paint->border);
}
