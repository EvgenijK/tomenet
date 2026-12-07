#ifndef SV_UI_LOGIN_LAYOUT_H
#define SV_UI_LOGIN_LAYOUT_H

/* B2 rectangles are recomputed from current logical dimensions on each use.
 * Render output = logical * display scale; window events additionally include
 * pixel density. No stored rectangles survive geometry or model changes. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "login/servers/endpoint.h"
#include "login/ui/login-shell-config.h"

typedef struct { float x, y, w, h; } SvLoginRect;
typedef struct {
    SvLoginRect panel, logo, list, manual;
    float row_height, bottom_margin;
    size_t first, rows;
    uint32_t group_headers;
    bool compact, short_height;
} SvLoginLayout;

static inline SvLoginLayout sv_login_shell_layout(const SvLoginShellUi *shell,
    float width, float height, float panel_width, bool show_links)
{
    const SvLoginShellLayoutUi *ui = &shell->layout;
    SvLoginLayout l = {0};
    l.compact = width <= ui->compact_width;
    l.short_height = height <= ui->short_height;
    const SvLoginShellDensityUi *density = l.short_height ? &ui->short_window : &ui->regular;
    float hero = l.compact ? SDL_min(width * ui->compact_hero_width_ratio + ui->compact_hero_base,
        ui->compact_hero_max) : density->hero_height;
    float y = density->top + hero + density->hero_gap;
    float links = l.compact && show_links ? ui->compact_links_reserve + density->hero_gap : 0;
    l.bottom_margin = density->bottom;
    l.panel = (SvLoginRect){(width-panel_width)/2, y, panel_width, height-y-l.bottom_margin-links};
    float logo_width = width < ui->logo_breakpoint ? width-ui->logo_width_offset : ui->logo_wide_width;
    /* Logo artwork uses a 1280 by 144 logical canvas. */
    float logo_height = logo_width*144/1280;
    l.logo = (SvLoginRect){(width-logo_width)/2,density->top+(hero-logo_height)/2,logo_width,logo_height};
    return l;
}

static inline SvLoginLayout sv_login_layout(const SvLoginShellUi *shell, float width, float height)
{
    const SvLoginShellLayoutUi *ui = &shell->layout;
    float panel_width = SDL_clamp(width-ui->panel_width_offset,ui->panel_min_width,ui->panel_max_width);
    return sv_login_shell_layout(shell,width,height,panel_width,true);
}
typedef struct {
    SvLoginRect list, ordinary, exclusive, enter, quit, summary, name, random, back;
    SvLoginRect footer, status, hint;
    size_t first, rows, characters;
    float character_height, slot_height, row_gap, row_gutter, name_text_inset;
    bool compact_rows;
} SvCharacterLayout;
static inline int sv_login_contains(SvLoginRect r,float x,float y)
{ return x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h; }

#endif
