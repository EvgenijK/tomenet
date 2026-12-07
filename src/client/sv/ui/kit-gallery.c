#include "ui/kit-gallery.h"

#include "login/ui/scale.h"
#include "ui/cursor.h"
#include "ui/widget-settings-config.h"
#include "ui/window-icon.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    CONTROLS, LISTS, PANELS, STYLES, PAGE_COUNT,
    SEARCH_FOCUS = PAGE_COUNT
};
enum {
    POINTER_AND_KEYBOARD = SV_UI_STYLE_HOVER | SV_UI_STYLE_FOCUS,
    ALL_STATES = POINTER_AND_KEYBOARD | SV_UI_STYLE_DISABLED
};

typedef struct {
    const char *name, *key, *label;
    SvUiStyle style;
    unsigned states;
    int height, width, size;
    bool centered;
    SDL_Color band, selection, caret;
} Sample;

typedef struct {
    const Sample *samples;
    size_t count;
} Page;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SvFont *font;
    const SvUiStyleCatalog *styles;
    const SvKitGalleryUi *ui;
    Page pages[STYLES];
    bool fallback;
    char config_path[SV_FILE_PATH];
    int page, focus, first;
    char filter[96];
} Gallery;

typedef struct {
    float scale, width, height, label_width, column_width, nav_width;
    float tools_top, heading_top, table_end_gap;
    SDL_FRect table, filter, scroll;
    int visible;
} Layout;

static const char *const pages[] = {"Controls", "Rows & tabs", "Panels", "Named styles"};

static SvUiStyle as_style(SvUiPaint paint)
{
    return (SvUiStyle){paint, paint, paint, paint};
}

static Layout layout(const Gallery *g)
{
    const SvKitGalleryUi *ui = g->ui;
    int w, h;
    if (!SDL_GetRenderOutputSize(g->renderer, &w, &h)) return (Layout){0};
    float scale = sv_login_display_scale(g->window);
    float width = w / scale, height = h / scale;
    float room = width - 2 * ui->margin;
    float tools_top = ui->nav_top + ui->nav_height + ui->tools_gap;
    float heading_top = tools_top + ui->filter_height + ui->columns_gap;
    float content_top = heading_top + ui->columns_height + ui->header_gap;
    float table_height = SDL_max(0, height - content_top - ui->footer_height);
    float end_gap = 2 * ui->scrollbar_width;
    float label_width = SDL_clamp(room * .29f, 230.f, 320.f);
    float filter_width = SDL_min(ui->filter_width, room / 2);
    return (Layout){.scale = scale, .width = width, .height = height,
        .label_width = label_width, .column_width = (room - label_width - end_gap) / 4,
        .nav_width = SDL_min(room / PAGE_COUNT, ui->nav_max_width),
        .tools_top = tools_top, .heading_top = heading_top, .table_end_gap = end_gap,
        .table = {ui->margin, content_top, room, table_height},
        .filter = {width - ui->margin - filter_width, tools_top, filter_width, ui->filter_height},
        .scroll = {width - ui->margin - ui->scrollbar_width, content_top, ui->scrollbar_width, table_height},
        .visible = (int)SDL_max(1, table_height / ui->row_height)};
}

static SDL_FRect pixels(Layout l, SDL_FRect box)
{
    return (SDL_FRect){box.x * l.scale, box.y * l.scale, box.w * l.scale, box.h * l.scale};
}

static SDL_FRect tab(const SvKitGalleryUi *ui, Layout l, int index)
{
    return (SDL_FRect){ui->margin + l.nav_width * index, ui->nav_top, l.nav_width, ui->nav_height};
}

static bool label(Gallery *g, Layout l, SDL_FRect box, const char *text, int size,
    SDL_Color color, bool centered)
{
    return sv_ui_label(g->renderer, g->font, pixels(l, box), text, size, l.scale, color, centered);
}

static bool fill(Gallery *g, Layout l, SDL_FRect box, SDL_Color color)
{
    return sv_ui_fill(g->renderer, pixels(l, box), color);
}

static bool matches(const Gallery *g, const SvUiNamedStyle *entry)
{
    return SDL_strcasestr(entry->name, g->filter) != NULL;
}

static int entry_count(const Gallery *g)
{
    if (g->page != STYLES) return (int)g->pages[g->page].count;
    int count = 0;
    for (size_t i = 0; i < g->styles->count; ++i)
        if (matches(g, &g->styles->entries[i])) ++count;
    return count;
}

static bool sample_draw(Gallery *g, Layout l, const Sample *sample, SDL_FRect row)
{
    static const unsigned state[] = {0, SV_UI_STYLE_HOVER, SV_UI_STYLE_FOCUS, SV_UI_STYLE_DISABLED};
    if (!label(g, l, (SDL_FRect){row.x+16,row.y+13,l.label_width-30,24}, sample->name, 15, g->ui->frame.text, false) ||
        (sample->key && !label(g, l, (SDL_FRect){row.x+16,row.y+39,l.label_width-28,18}, sample->key, 11, g->ui->stripe.text, false)))
        return false;
    for (int i = 0; i < 4; ++i) {
        float height = SDL_clamp(sample->height, 22, 54);
        float width = sample->width ? SDL_min(sample->width,l.column_width-22) : l.column_width-22;
        SDL_FRect box = {row.x+l.label_width+i*l.column_width+(l.column_width-width)/2,
            row.y+(g->ui->row_height-height)/2,width,height};
        if (i && !(sample->states & state[i])) {
            if (!label(g, l, box, "-", 13, g->ui->stripe.border, true)) return false;
            continue;
        }
        SDL_Color color;
        if (!sv_ui_control_draw(g->renderer, (SvUiControl){.bounds = pixels(l, box), .enabled = i != 3},
                &sample->style, i == 1, i == 2, &color)) return false;
        if (sample->band.a) {
            if (!fill(g, l, (SDL_FRect){box.x+1,box.y+1,box.w-2,height*.44f}, sample->band)) return false;
            box.y += 1;
            box.h *= .44f;
        }
        SDL_FRect text = box;
        float inset = sample->centered ? 2 : 8;
        text.x += inset;
        text.w -= 2*inset;
        if (i == 2 && sample->caret.a) {
            if (!fill(g, l, (SDL_FRect){text.x,box.y+6,30,box.h-12},sample->selection) ||
                !fill(g, l, (SDL_FRect){text.x+30,box.y+6,1,box.h-12},sample->caret)) return false;
        }
        if (!label(g, l, text, sample->label, sample->size, color, sample->centered)) return false;
    }
    return true;
}

static bool rows_draw(Gallery *g, Layout l, int count)
{
    const SvKitGalleryUi *ui = g->ui;
    int visible = 0, index = 0;
    size_t end = g->page == STYLES ? g->styles->count : g->pages[g->page].count;
    for (size_t i = 0; i < end && visible < l.visible; ++i) {
        const Sample *sample;
        Sample named;
        if (g->page == STYLES) {
            const SvUiNamedStyle *style = &g->styles->entries[i];
            if (!matches(g, style)) continue;
            named = (Sample){.name = style->name, .label = "Aa", .style = style->style,
                .states = style->variants, .height = 38, .size = 15, .centered = true};
            sample = &named;
        } else {
            sample = &g->pages[g->page].samples[i];
        }
        if (index++ < g->first) continue;
        SDL_FRect row = {l.table.x, l.table.y + visible * ui->row_height,
            l.table.w - l.table_end_gap, ui->row_height - 1};
        if (!fill(g, l, row, (g->first + visible) % 2 ? ui->stripe.background : ui->row_background) ||
            !sample_draw(g, l, sample, row)) return false;
        ++visible;
    }
    if (!count && !label(g, l, (SDL_FRect){l.table.x+16,l.table.y+18,l.table.w-32,32},
            "No matching styles", 15, ui->stripe.text, false)) return false;
    if (count > l.visible && l.scroll.h > 0) {
        int last = count - l.visible;
        float thumb_height = SDL_clamp(l.scroll.h * l.visible / count, SDL_min(28.f, l.scroll.h), l.scroll.h);
        SDL_FRect thumb = l.scroll;
        thumb.y += (l.scroll.h-thumb_height) * g->first / last;
        thumb.h = thumb_height;
        return fill(g, l, l.scroll, ui->row_background) && fill(g, l, thumb, ui->stripe.border);
    }
    return true;
}

static bool draw(Gallery *g, Layout l, int count, float mx, float my)
{
    const SvKitGalleryUi *ui = g->ui;
    float margin = ui->margin;
    const char *source = g->fallback ? "BUILT-IN FALLBACK" : "CURRENT JSON";
    SDL_FRect source_box = {l.width-margin-ui->badge_width,27,ui->badge_width,32};
    SDL_FRect viewport = {0,0,l.width,l.height};
    SDL_Color source_color = g->fallback ? ui->fallback_text : ui->source.text;
    if (!fill(g, l, viewport, ui->frame.background) ||
        !label(g, l, (SDL_FRect){margin,20,410,40}, "SV UI Kit", 30, ui->frame.text, false) ||
        !label(g, l, (SDL_FRect){margin,63,l.table.w,24}, g->config_path, 13, ui->stripe.text, false) ||
        !sv_ui_box(g->renderer,pixels(l,source_box),ui->source.background,ui->source.border) ||
        !label(g, l, source_box, source, 13, source_color, true) ||
        !fill(g, l, (SDL_FRect){margin,ui->nav_top+ui->nav_height,l.table.w,1}, ui->frame.border)) return false;
    const SDL_FPoint pointer = {mx, my};
    for (int i = 0; i < PAGE_COUNT; ++i) {
        SDL_FRect box = tab(ui, l, i);
        bool selected = i == g->page;
        bool hover = SDL_PointInRectFloat(&pointer, &box);
        const SvUiPaint *paint = selected ? &ui->selected : sv_ui_control_paint(&ui->tab, true, hover, false);
        if (paint->background.a && !fill(g, l, box, paint->background)) return false;
        if (selected && !fill(g, l, (SDL_FRect){box.x,box.y+box.h-2,box.w,2}, paint->border)) return false;
        SDL_Color border = g->focus == i ? ui->tab.keyboard_focus.border : paint->border;
        if ((!selected || g->focus == i) && border.a &&
            !sv_ui_outline(g->renderer,pixels(l,box),border)) return false;
        if (!label(g, l, box, pages[i], 15, paint->text, true)) return false;
    }
    if (g->page == STYLES) {
        char status[80];
        SDL_snprintf(status, sizeof(status), "%d / %zu styles  |  - inherits Normal", count, g->styles->count);
        SDL_FRect field = l.filter;
        field.x += 12;
        field.w -= 24;
        char value[sizeof(g->filter)+3];
        bool focused = g->focus == SEARCH_FOCUS;
        const SvUiPaint *filter = sv_ui_control_paint(&ui->filter, true, false, focused);
        SDL_snprintf(value, sizeof(value), "%s%s", g->filter, focused ? "|" : "");
        const char *text = *g->filter ? value : "Filter by JSON style name";
        if (!label(g,l,(SDL_FRect){margin,l.tools_top,l.table.w-l.filter.w-32,ui->filter_height},status,13,ui->stripe.text,false) ||
            !sv_ui_box(g->renderer,pixels(l,l.filter),filter->background,filter->border) ||
            !label(g,l,field,text,14,*g->filter?filter->text:ui->stripe.text,false)) return false;
    } else {
        char status[80];
        SDL_snprintf(status, sizeof(status), "%d components  |  - state unused", count);
        if (!label(g,l,(SDL_FRect){margin,l.tools_top,l.table.w,ui->filter_height},status,13,ui->stripe.text,false)) return false;
    }
    const char *const headings[] = {"Normal", "Hover", "Keyboard focus", "Disabled"};
    if (!label(g,l,(SDL_FRect){margin+16,l.heading_top,l.label_width-28,ui->columns_height},
            g->page==STYLES?"JSON style":"Component",13,ui->stripe.text,false)) return false;
    for (int i = 0; i < 4; ++i)
        if (!label(g,l,(SDL_FRect){margin+l.label_width+i*l.column_width,l.heading_top,l.column_width,ui->columns_height},
                headings[i],13,ui->stripe.text,true)) return false;
    if (!rows_draw(g, l, count)) return false;
    const char *keys = g->page == STYLES ?
        "Left / Right  Pages     Wheel / PgUp / PgDn  Scroll     Ctrl+F  Filter" :
        "Left / Right  Pages     Wheel / PgUp / PgDn  Scroll     Tab  Focus";
    float footer_y = l.height - ui->footer_height + 8;
    char range[48];
    if (count) SDL_snprintf(range,sizeof(range),"%d-%d / %d",g->first+1,SDL_min(count,g->first+l.visible),count);
    else SDL_strlcpy(range,"0 / 0",sizeof(range));
    return fill(g,l,(SDL_FRect){margin,footer_y,l.table.w,1},ui->frame.border) &&
        label(g,l,(SDL_FRect){margin,footer_y+2,l.table.w-140,29},keys,12,ui->stripe.text,false) &&
        label(g,l,(SDL_FRect){l.width-margin-130,footer_y+2,130,29},range,12,ui->stripe.text,true) &&
        SDL_RenderPresent(g->renderer);
}

static void focus(Gallery *g, int index)
{
    if (g->focus == index) return;
    if (g->focus == SEARCH_FOCUS) SDL_StopTextInput(g->window);
    g->focus = index;
    if (index == SEARCH_FOCUS) SDL_StartTextInput(g->window);
}

static void show(Gallery *g, int page)
{
    if (g->page != page) {
        g->page = page;
        g->first = 0;
    }
    focus(g, page);
}

static bool event(Gallery *g, Layout l, const SDL_Event *e)
{
    int last = SDL_max(0, entry_count(g) - l.visible);
    if (e->type == SDL_EVENT_QUIT || e->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) return false;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT) {
        float factor = SDL_GetWindowPixelDensity(g->window) / l.scale;
        SDL_FPoint p = {e->button.x * factor, e->button.y * factor};
        for (int i = 0; i < PAGE_COUNT; ++i) {
            SDL_FRect bounds = tab(g->ui, l, i);
            if (SDL_PointInRectFloat(&p, &bounds)) {
                show(g, i);
                return true;
            }
        }
        if (g->page == STYLES && SDL_PointInRectFloat(&p, &l.filter)) focus(g, SEARCH_FOCUS);
        else focus(g, -1);
        if (last && SDL_PointInRectFloat(&p, &l.scroll))
            g->first = (int)SDL_roundf(last*(p.y-l.scroll.y)/l.scroll.h);
    } else if (e->type == SDL_EVENT_MOUSE_WHEEL) {
        float delta = e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e->wheel.y : e->wheel.y;
        g->first -= (int)SDL_roundf(delta * 2);
    } else if (e->type == SDL_EVENT_TEXT_INPUT && g->focus == SEARCH_FOCUS) {
        size_t used = SDL_strlen(g->filter);
        SDL_utf8strlcpy(g->filter+used,e->text.text,sizeof(g->filter)-used);
        g->first = 0;
    } else if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Keycode key = e->key.key;
        bool ctrl = (e->key.mod & SDL_KMOD_CTRL) != 0;
        if (key == SDLK_ESCAPE) {
            if (g->focus != SEARCH_FOCUS) return false;
            focus(g, STYLES);
        } else if (key == SDLK_F && ctrl) {
            show(g, STYLES);
            focus(g, SEARCH_FOCUS);
        } else if (key == SDLK_TAB) {
            int length = PAGE_COUNT + (g->page == STYLES);
            int step = (e->key.mod & SDL_KMOD_SHIFT) ? -1 : 1;
            focus(g, g->focus < 0 ? g->page : (g->focus + step + length) % length);
        } else if (g->focus == SEARCH_FOCUS && key == SDLK_BACKSPACE) {
            size_t end = SDL_strlen(g->filter);
            if (end) {
                size_t start = end - 1;
                while (start && ((unsigned char)g->filter[start] & 0xc0) == 0x80) --start;
                g->filter[ctrl?0:start] = 0;
                g->first = 0;
            }
        } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (g->focus == SEARCH_FOCUS) focus(g, STYLES);
            else if (g->focus >= 0) show(g, g->focus);
        } else if (g->focus != SEARCH_FOCUS && (key == SDLK_LEFT || key == SDLK_RIGHT)) {
            show(g, (g->page + (key == SDLK_LEFT ? PAGE_COUNT-1 : 1)) % PAGE_COUNT);
        } else if (key == SDLK_PAGEUP) g->first -= l.visible;
        else if (key == SDLK_PAGEDOWN) g->first += l.visible;
        else if (g->focus != SEARCH_FOCUS && key == SDLK_UP) --g->first;
        else if (g->focus != SEARCH_FOCUS && key == SDLK_DOWN) ++g->first;
        else if (g->focus != SEARCH_FOCUS && key == SDLK_HOME) g->first = 0;
        else if (g->focus != SEARCH_FOCUS && key == SDLK_END) g->first = last;
    }
    g->first = SDL_clamp(g->first, 0, last);
    return true;
}

static bool run(Gallery *g)
{
    for (;;) {
        Layout l = layout(g);
        if (!l.scale) return false;
        int count = entry_count(g);
        g->first = SDL_clamp(g->first, 0, SDL_max(0, count - l.visible));
        float mx = -1, my = -1;
        if (SDL_GetMouseFocus() == g->window) {
            SDL_GetMouseState(&mx, &my);
            float factor = SDL_GetWindowPixelDensity(g->window) / l.scale;
            mx *= factor;
            my *= factor;
        }
        if (!draw(g, l, count, mx, my)) return false;
        SDL_Event e;
        if (!SDL_WaitEvent(&e)) return false;
        do {
            if (e.type == SDL_EVENT_WINDOW_RESIZED || e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                l = layout(g);
                if (!l.scale) return false;
            }
            if (!event(g, l, &e)) return true;
        } while (SDL_PollEvent(&e));
    }
}

static int by_name(const void *a, const void *b)
{
    return SDL_strcmp(((const SvUiNamedStyle *)a)->name, ((const SvUiNamedStyle *)b)->name);
}

static bool show_gallery(Gallery *g, const SvWidgetSettingsConfig *c)
{
    const SvAccountLoginUi *account = &c->account_login;
    const SvCharacterCreationUi *creation = &c->character_creation;
    const SvCharacterSelectionUi *character = &c->character_selection;
    const SvGameplayDialogsUi *dialogs = &c->dialogs;
    const SvItemListUi *items = &c->item_lists;
    const SvMessageHistoryUi *history = &c->messages.history;
    const SvServerSelectionUi *servers = &c->server_selection;
    SvUiStyle field = as_style(account->field);
    field.keyboard_focus.border = account->field_focus;
    SvUiStyle account_actions = account->action.submit;
    account_actions.keyboard_focus.border = account->action.focus;
    account_actions.disabled = character->disabled_action;
    const Sample controls[] = {
        {.name = "Settings action", .key = "styles.dialogButton", .label = "Save", .style = c->button,
            .states = ALL_STATES, .height = c->panel.footer.height, .size = c->button_size, .centered = true},
        {.name = "Game menu entry", .key = "styles.menuEntry", .label = "Inventory", .style = c->menu_entry,
            .states = POINTER_AND_KEYBOARD, .height = (int)c->menu.entry.h, .size = c->label_size},
        {.name = "Widget switch / on", .key = "styles.toggleOn", .label = "On", .style = as_style(c->toggle_on),
            .states = 0, .height = (int)c->panel.toggle.h, .width = (int)c->panel.toggle.w, .size = c->small_size, .centered = true},
        {.name = "Widget switch / off", .key = "styles.toggleOff", .label = "Off", .style = as_style(c->toggle_off),
            .states = 0, .height = (int)c->panel.toggle.h, .width = (int)c->panel.toggle.w, .size = c->small_size, .centered = true},
        {.name = "Dialog action", .key = "gameplayDialogs.item", .label = "Continue", .style = dialogs->action,
            .states = SV_UI_STYLE_HOVER, .height = dialogs->button_height, .size = dialogs->button_size, .centered = true},
        {.name = "Destructive action", .key = "gameplayDialogs.item", .label = "Destroy", .style = dialogs->danger,
            .states = SV_UI_STYLE_HOVER, .height = dialogs->button_height, .size = dialogs->button_size, .centered = true},
        {.name = "Connection action", .key = "serverSelection.direct", .label = "Connect", .style = servers->direct.connect,
            .states = POINTER_AND_KEYBOARD, .height = servers->direct.action_height, .size = 12, .centered = true},
        {.name = "Account action", .key = "accountLogin.chrome", .label = "LOG IN", .style = account_actions,
            .states = ALL_STATES, .height = account->action_height, .size = account->action.size, .centered = true},
        {.name = "Account & name field",.key = "accountLogin.chrome",.label = "Velra",.style = field,
            .states = SV_UI_STYLE_FOCUS,.height = account->field_height,.size = 15,
            .selection = account->selection,.caret = account->caret},
        {.name = "Point-buy button", .key = "characterCreation.chrome", .label = "+", .style = creation->stat_button,
            .states = SV_UI_STYLE_DISABLED, .height = creation->layout.stat_button_size, .width = creation->layout.stat_button_size, .size = 15, .centered = true}
    };
    const Sample lists[] = {
        {.name = "Settings row", .key = "styles.settingRow", .label = "Messages", .style = c->row,
            .states = ALL_STATES, .height = (int)c->panel.row.h, .size = c->label_size},
        {.name = "Inventory row", .key = "itemSurfaces.list", .label = "a) Long Sword", .style = items->row,
            .states = POINTER_AND_KEYBOARD, .height = items->standard.row_height, .size = items->name_size},
        {.name = "Equipment slot", .key = "itemSurfaces.list.equipmentFigure", .label = "a", .style = items->figure.slot,
            .states = SV_UI_STYLE_HOVER | SV_UI_STYLE_DISABLED,
            .height = items->figure.slot_size_limit, .width = items->figure.slot_size_limit,
            .size = items->figure.shortcut_size, .centered = true},
        {.name = "Bags group", .key = "itemSurfaces.widgets", .label = "Potion belt", .style = c->item_widgets.bag_group,
            .states = SV_UI_STYLE_HOVER, .height = c->item_widgets.bag_header_height, .size = c->item_widgets.title_size},
        {.name = "Message tab", .key = "messages.history.modes", .label = "Chat", .style = history->modes.tab,
            .states = SV_UI_STYLE_HOVER, .height = history->control_height, .size = history->modes.text_size, .centered = true},
        {.name = "Selected message tab", .key = "messages.history.modes", .label = "All", .style = as_style(history->modes.selected),
            .states = 0, .height = history->control_height, .size = history->modes.text_size, .centered = true},
        {.name = "Map overview tab", .key = "mapOverview", .label = "Local", .style = c->overview.button,
            .states = POINTER_AND_KEYBOARD, .height = c->overview.mode_height, .size = c->overview.button_size, .centered = true},
        {.name = "Selected map tab", .key = "mapOverview", .label = "World", .style = c->overview.selected,
            .states = POINTER_AND_KEYBOARD, .height = c->overview.mode_height, .size = c->overview.button_size, .centered = true},
        {.name = "Server list card", .key = "serverSelection", .label = "Local TomeNET", .style = servers->card,
            .states = SV_UI_STYLE_HOVER, .height = servers->compact.row_height, .size = 14},
        {.name = "Selected server card", .key = "serverSelection", .label = "Local TomeNET", .style = as_style(servers->selected),
            .states = 0, .height = servers->compact.row_height, .size = 14},
        {.name = "Character row", .key = "characterSelection.chrome", .label = "Velra", .style = character->row,
            .states = SV_UI_STYLE_HOVER, .height = character->row_height, .size = character->row_name_size},
        {.name = "Empty character slot", .key = "characterSelection.chrome", .label = "Free slot", .style = as_style(character->slot),
            .states = 0, .height = character->slot_height, .size = character->row_text_size},
        {.name = "Creation option", .key = "characterCreation.chrome", .label = "Warrior", .style = creation->option,
            .states = SV_UI_STYLE_HOVER, .height = creation->layout.option_row_height, .size = 15},
        {.name = "Selected creation card", .key = "characterCreation.chrome", .label = "Normal body", .style = as_style(creation->card_selected),
            .states = 0, .height = creation->layout.card_min_height, .size = 15}
    };
    SDL_FColor dialog_top = dialogs->frame.header_top;
    SDL_Color dialog_band = {
        (Uint8)SDL_roundf(dialog_top.r*255),(Uint8)SDL_roundf(dialog_top.g*255),
        (Uint8)SDL_roundf(dialog_top.b*255),(Uint8)SDL_roundf(dialog_top.a*255)
    };
    const Sample panels[] = {
        {.name = "Settings frame",.key = "frame",.label = "Right panel",
            .style = as_style((SvUiPaint){c->frame,c->border,c->gold}),.height = 54,.size = c->title_size,.band = c->header},
        {.name = "Item widget header",.key = "itemSurfaces.widgets",.label = "Inventory",.style = c->item_widgets.header,
            .states = SV_UI_STYLE_HOVER,.height = c->item_widgets.header_height,.size = c->item_widgets.title_size},
        {.name = "Bag capacity", .key = "itemSurfaces.list.summaryStyle", .label = "2 / 10",
            .style = as_style(items->summary), .height = items->summary_height,
            .size = items->bag_summary.value_size, .centered = true},
        {.name = "Messages history",.key = "messages.history",.label = "Messages",
            .style = as_style(history->frame),.height = 54,.size = history->title_size,.band = history->band.background},
        {.name = "Dialog frame",.key = "gameplayDialogs.frame",.label = "Quantity",
            .style = as_style((SvUiPaint){dialogs->frame.body,dialogs->frame.border,dialogs->title}),
            .height = 54,.size = dialogs->title_size,.band = dialog_band},
        {.name = "Document viewer",.key = "serverDocuments.viewer",.label = "Server news",
            .style = as_style((SvUiPaint){c->frame,c->documents.viewer.rim[0],c->documents.viewer.layout.title}),
            .height = 54,.size = c->documents.viewer.title_size},
        {.name = "HUD widget",.key = "hud.chrome",.label = "Status effects",
            .style = as_style((SvUiPaint){c->hud.chrome.card_fill,c->hud.chrome.widget_border,c->hud.chrome.heading}),
            .height = 54,.size = c->hud.regular.effects_title_size,.band = c->hud.chrome.card_top},
        {.name = "Resource meter frame", .key = "hud.meters.enamel", .label = "36 / 40",
            .style = as_style(c->hud.meters.enamel.paint), .height = c->hud.meters.resources.height,
            .size = c->hud.meters.resources.value_size, .centered = true},
        {.name = "Ping meter frame", .key = "hud.meters.ping", .label = "24 ms",
            .style = as_style(c->hud.meters.ping.paint), .height = c->hud.meters.ping.height,
            .size = c->hud.meters.ping.value_size, .centered = true},
        {.name = "Server selection",.key = "serverSelection",.label = "Select server",
            .style = as_style(servers->panel),.height = 54,.size = 16},
        {.name = "Account panel",.key = "accountLogin.chrome",.label = "Account login",
            .style = as_style((SvUiPaint){account->panel.background,account->panel.border,account->heading.text}),
            .height = 54,.size = account->title_size,.band = account->heading.background},
        {.name = "Character summary",.key = "characterCreation.chrome",.label = "Velra",
            .style = as_style(creation->summary),.height = 54,.size = 16},
        {.name = "Creation notice",.key = "characterCreation.chrome",.label = "Unused points",
            .style = as_style(creation->notice),.height = 54,.size = 15}
    };
    g->pages[CONTROLS] = (Page){controls, SDL_arraysize(controls)};
    g->pages[LISTS] = (Page){lists, SDL_arraysize(lists)};
    g->pages[PANELS] = (Page){panels, SDL_arraysize(panels)};
    return run(g);
}

int sv_ui_kit_gallery_main(int argc, char **argv)
{
    const char *library = SDL_getenv("TOMENET_PATH");
    if (!library || !*library) library = "lib";
    if (argc == 3 && !SDL_strcmp(argv[1], "--library") && *argv[2]) library = argv[2];
    else if (argc != 1) {
        bool help = argc == 2 && !SDL_strcmp(argv[1], "--help");
        fputs("Usage: tomenet-sv --ui-kit [--library PATH]\n", help ? stdout : stderr);
        return help ? 0 : 2;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SV UI kit: %s\n", SDL_GetError());
        return 1;
    }
    bool ttf_ready = TTF_Init();
    SvUiStyleCatalog catalog = {0};
    SvWidgetSettingsConfig ui;
    Gallery gallery = {.styles = &catalog, .ui = &ui.kit_gallery, .focus = -1};
    int result = 1;
    if (!ttf_ready) goto done;
    char reason[SV_FILE_PATH + 256];
    SvWidgetUiConfigResult loaded = sv_widget_settings_config_load_catalog(&ui, &catalog, library, reason, sizeof(reason));
    if (loaded == SV_WIDGET_UI_CONFIG_ERROR) {
        SDL_SetError("%s", reason);
        goto done;
    }
    gallery.fallback = loaded == SV_WIDGET_UI_CONFIG_FALLBACK;
    if (gallery.fallback) fprintf(stderr, "SV UI: %s; using built-in interface settings\n", reason);
    SvFilePath path;
    bool has_path = sv_file_path(&path, library, SV_WIDGET_UI_CONFIG_PATH, SV_FILE_BUNDLED);
    SDL_strlcpy(gallery.config_path, has_path ? path.path : SV_WIDGET_UI_CONFIG_PATH, sizeof(gallery.config_path));
    qsort(catalog.entries, catalog.count, sizeof(*catalog.entries), by_name);
    gallery.font = sv_font_open(NULL, library);
    if (!gallery.font) {
        SDL_SetError("Cannot open a bundled SV font in %s", library);
        goto done;
    }
    const SvGalleryWindow *window = &gallery.ui->window;
    gallery.window = SDL_CreateWindow("TomeNET SV - UI Kit", window->width, window->height,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!gallery.window || !SDL_SetWindowMinimumSize(gallery.window, window->min_width, window->min_height))
        goto done;
    sv_window_set_icon(gallery.window);
    gallery.renderer = SDL_CreateRenderer(gallery.window, NULL);
    if (!gallery.renderer || !SDL_SetRenderDrawBlendMode(gallery.renderer, SDL_BLENDMODE_BLEND)) goto done;
    if (show_gallery(&gallery, &ui)) result = 0;
done:
    if (result) fprintf(stderr, "SV UI kit: %s\n", SDL_GetError());
    SDL_DestroyRenderer(gallery.renderer);
    SDL_DestroyWindow(gallery.window);
    sv_font_close(gallery.font);
    sv_ui_style_catalog_dispose(&catalog);
    if (ttf_ready) TTF_Quit();
    SDL_Quit();
    return result;
}
