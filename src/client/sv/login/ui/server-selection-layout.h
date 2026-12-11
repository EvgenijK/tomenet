#ifndef SV_SERVER_SELECTION_LAYOUT_H
#define SV_SERVER_SELECTION_LAYOUT_H

#include "login/ui/login-layout.h"
#include "login/ui/server-selection-config.h"

enum {
    SV_SERVER_HINT_COUNT = 12, SV_SERVER_HINT_WRAP = 8, SV_SERVER_HINT_DIRECT = 10,
    SV_SERVER_HINT_HEIGHT = 15, SV_SERVER_HINT_TEXT_SIZE = 10, SV_SERVER_HINT_TEXT_INSET = 6
};

typedef struct {
    SvLoginLayout shell;
    SvLoginRect hints[SV_SERVER_HINT_COUNT];
} SvServerSelectionLayout;

typedef struct {
    SvLoginRect frame, address, cancel, connect;
} SvServerDirectLayout;

/* Use the published host identities. Keep the metaserver slot order, even
 * when official and unofficial servers are interleaved. */
static inline bool sv_login_server_official(const SvServer *server)
{
    return !strcmp(server->host, "europe.tomenet.eu") ||
           !strcmp(server->host, "na.tomenet.eu") ||
           !strcmp(server->host, "apac.tomenet.eu");
}

static inline bool sv_server_hint_key(unsigned index) { return index % 2 == 0; }

static inline SvLoginRect sv_login_row(const SvServerSelectionUi *ui, SvLoginLayout l, size_t row)
{
    float y = l.list.y;
    for (size_t i = l.first; i <= row; ++i) {
        if (l.group_headers & (UINT32_C(1) << i)) y += ui->group_height;
        if (i < row) y += l.row_height + ui->row_gap;
    }
    return (SvLoginRect){l.list.x, y, l.list.w, l.row_height};
}

static inline SvLoginLayout sv_login_server_shell(const SvLoginShellUi *shell,
    const SvServerSelectionUi *ui, float width, float height)
{
    float panel_width = SDL_clamp(width - ui->panel_width_offset, ui->panel_min_width, ui->panel_max_width);
    return sv_login_shell_layout(shell, width, height, panel_width, true);
}

static inline SvLoginRect sv_login_server_row_hit(SvLoginLayout layout, SvLoginRect row)
{
    row.h = SDL_clamp(layout.list.y + layout.list.h - row.y, 0, row.h);
    return row;
}

static inline SvServerSelectionLayout sv_login_server_layout(const SvLoginShellUi *shell, const SvServerSelectionUi *ui,
    float width, float height, const SvEndpoint *endpoint)
{
    const SvServerListDensity *density = height <= ui->compact_max_height ? &ui->compact : &ui->regular;
    SvServerSelectionLayout layout = {.shell = sv_login_server_shell(shell, ui, width, height)};
    SvLoginLayout *l = &layout.shell;
    float panel_width = l->panel.w;
    l->list = (SvLoginRect){l->panel.x + ui->list_inset, l->panel.y + density->list_top,
        panel_width - 2 * ui->list_inset, l->panel.h - density->list_top - ui->list_bottom};
    l->row_height = density->row_height;

    /* Fixed logical glyph advances keep wrapping and hits independent of
     * raster font hinting at fractional DPI. */
    static const unsigned lengths[SV_SERVER_HINT_COUNT] = {1,1,1,10,1,1,1,19,5,17,1,22};
    float total = 0, first = 0;
    for (unsigned i = 0; i < SV_SERVER_HINT_COUNT; ++i) {
        layout.hints[i].w = lengths[i] * 6 + (sv_server_hint_key(i) ? 2 * SV_SERVER_HINT_TEXT_INSET : 0);
        total += layout.hints[i].w;
        if (i < SV_SERVER_HINT_WRAP) first += layout.hints[i].w;
    }
    bool wrap = total > panel_width - 2 * ui->hint_inset;
    float x = l->panel.x + (panel_width - (wrap ? first : total)) / 2;
    float y = l->panel.y + density->hint_top - 2;
    for (unsigned i = 0; i < SV_SERVER_HINT_COUNT; ++i) {
        if (wrap && i == SV_SERVER_HINT_WRAP) {
            x = l->panel.x + (panel_width - (total - first)) / 2;
            y += ui->hint_line_gap;
        }
        layout.hints[i].x = x;
        layout.hints[i].y = y;
        layout.hints[i].h = SV_SERVER_HINT_HEIGHT;
        x += layout.hints[i].w;
    }
    l->manual = layout.hints[SV_SERVER_HINT_DIRECT];
    l->manual.w += layout.hints[SV_SERVER_HINT_DIRECT + 1].w;

    for (size_t i = 0; i < endpoint->server_count; ++i)
        if (!i || sv_login_server_official(&endpoint->servers[i]) != sv_login_server_official(&endpoint->servers[i - 1]))
            l->group_headers |= UINT32_C(1) << i;
    for (;;) {
        l->group_headers |= UINT32_C(1) << l->first;
        l->rows = 0;
        for (size_t i = l->first; i < endpoint->server_count; ++i) {
            SvLoginRect row = sv_login_row(ui, *l, i);
            if (row.y + row.h > l->list.y + l->list.h && l->rows) break;
            ++l->rows;
        }
        if (!l->rows) l->rows = 1;
        if (endpoint->selected >= endpoint->server_count || endpoint->selected < l->first + l->rows ||
            l->first + 1 >= endpoint->server_count) break;
        ++l->first;
    }
    return layout;
}

static inline SvLoginRect sv_login_server_door(const SvServerSelectionUi *ui, SvLoginRect row)
{
    return (SvLoginRect){row.x + row.w - ui->door_inset - ui->door_size,
        row.y + (row.h - ui->door_size) / 2, ui->door_size, ui->door_size};
}

static inline SvServerDirectLayout sv_login_server_direct_layout(const SvServerDirectUi *ui,
    SvLoginRect panel)
{
    SvLoginRect frame = {panel.x + (panel.w - ui->width) / 2,
        panel.y + panel.h / 2 - ui->center_offset, ui->width, ui->height};
    float x = frame.x + ui->inset;
    float y = frame.y + frame.h - ui->action_bottom - ui->action_height;
    return (SvServerDirectLayout){
        .frame = frame,
        .address = {x, frame.y + ui->address_top, frame.w - 2 * ui->inset, ui->address_height},
        .cancel = {x, y, ui->cancel_width, ui->action_height},
        .connect = {frame.x + frame.w - ui->inset - ui->connect_width, y, ui->connect_width, ui->action_height}
    };
}

#endif
