#include "ui/item-lists.h"
#include "session/items.h"
#include "session/map-effects.h"
#include "ui/cursor.h"
#include "ui/hud.h"
#include "messages/colours.h"
#include <stdio.h>
#include <string.h>

static const SDL_Color title_colour = {236, 208, 153, 255};
static const SDL_Color quiet_colour = {169, 169, 154, 255};

static bool fill(SDL_Renderer *renderer, SDL_FRect box, SDL_Color colour)
{
    return SDL_SetRenderDrawColor(renderer, colour.r, colour.g, colour.b, colour.a) &&
        SDL_RenderFillRect(renderer, &box);
}

static bool text(SDL_Renderer *renderer, SvFont *font, const char *value,
                 float x, SDL_FRect box, float size, float scale, SDL_Color colour)
{
    if (!value[0] || box.w <= 0 || box.h <= 0) return true;
    SDL_Surface *surface = sv_font_render_surface(font, value, size, scale, colour, false);
    if (!surface) return false;
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FRect dest = {x == -1 ? box.x + (box.w - surface->w) / 2 : x,
        box.y + (box.h - surface->h) / 2, surface->w, surface->h};
    SDL_DestroySurface(surface);
    SDL_Rect old, clip = {(int)box.x, (int)box.y, (int)SDL_ceilf(box.w), (int)SDL_ceilf(box.h)};
    bool clipped = SDL_RenderClipEnabled(renderer);
    if (clipped) {
        SDL_GetRenderClipRect(renderer, &old);
        if (!SDL_GetRectIntersection(&old, &clip, &clip)) {
            SDL_DestroyTexture(texture);
            return true;
        }
    }
    bool ok = texture && SDL_SetRenderClipRect(renderer, &clip) &&
        SDL_RenderTexture(renderer, texture, NULL, &dest);
    SDL_DestroyTexture(texture);
    return SDL_SetRenderClipRect(renderer, clipped ? &old : NULL) && ok;
}

static bool button(SDL_Renderer *renderer, SvFont *font, SDL_FRect box,
                   const char *label, float scale, bool enabled)
{
    if (enabled) sv_cursor_interactive(renderer, box);
    return fill(renderer, box, (SDL_Color){13, 16, 13, 255}) &&
        SDL_SetRenderDrawColor(renderer, 116, 94, 55, 255) && SDL_RenderRect(renderer, &box) &&
        text(renderer, font, label, -1, box, 11, scale, enabled ? title_colour : quiet_colour);
}

static SDL_Color item_colour(SvApp *app, int colour)
{
    SvMapColour value = sv_map_effects_colour(sv_app_map_effects(app), colour, 0, 0, SV_EFFECT_MAP);
    return (SDL_Color){value.r, value.g, value.b, 255};
}

static bool item_text(SvApp *app, SDL_Renderer *renderer, SvFont *font, const SvItem *item,
                      const char *value, SDL_FRect box, float scale)
{
    unsigned base = item && item->tval ? item->attr : 2;
    unsigned colour = base, previous = base, first_colour = base;
    bool first_visible = true;
    float x = box.x;
    const unsigned char *p = (const unsigned char *)value;
    while (*p && x < box.x + box.w) {
        char run[256];
        size_t length = 0;
        while (*p && length + 1 < sizeof(run)) {
            unsigned char byte = *p;
            if (byte == 0xff) {
                unsigned char token = p[1];
                if (!token || token == '-' || token == '.' || token == '%' || sv_message_colour(token) >= 0)
                    break;
                p += 2;
                byte = token == 0xff ? '{' : token;
            } else ++p;
            run[length++] = byte >= 32 && byte < 127 ? (char)byte : '?';
        }
        if (length) {
            int width, height;
            run[length] = 0;
            if (!sv_font_measure(font, run, 12, scale, &width, &height, false) ||
                !text(renderer, font, run, x, box, 12, scale, item_colour(app, (int)colour))) return false;
            x += width;
            first_visible = false;
        }
        if (*p != 0xff) continue;
        ++p;
        if (!*p) break;
        int next = *p == '-' ? (int)first_colour : *p == '.' ? (int)previous : sv_message_colour(*p);
        if (next >= 0) {
            previous = colour;
            colour = (unsigned)next;
            if (first_visible && *p != '-' && *p != '.') first_colour = colour;
        }
        ++p;
    }
    return true;
}

static void open_page(SvItemLists *items, SvItemListKind kind)
{
    items->page = (SvItemListPage){.kind = kind, .focus = -1, .top_slot = -1};
    items->layout_valid = false;
    items->scroll_pending = false;
}

static void close_page(SvItemLists *items)
{
    if (items->page.kind != SV_ITEM_LIST_BAG && items->page.kind != SV_ITEM_LIST_BROWSE) {
        open_page(items, SV_ITEM_LIST_CLOSED);
        return;
    }
    items->page = items->parent;
    items->parent = (SvItemListPage){0};
    items->bag = -1;
    items->layout_valid = false;
    items->scroll_pending = false;
}

static void open_bag(SvItemLists *items, const SvItems *state, int slot)
{
    if (items->page.kind != SV_ITEM_LIST_BROWSE) items->parent = items->page;
    items->bag = slot;
    items->bag_generation = sv_items_bag_generation(state, slot);
    open_page(items, SV_ITEM_LIST_BAG);
}

void sv_item_lists_sync(SvItemLists *items, SvApp *app, SvAppView view)
{
    if (items->generation != view.generation || !view.active) {
        bool weights = items->show_weights, newest = items->show_newest;
        *items = (SvItemLists){.generation = view.generation, .show_weights = weights,
            .show_newest = newest, .bag = -1};
    }
    if (items->page.kind == SV_ITEM_LIST_BAG &&
        items->bag_generation != sv_items_bag_generation(sv_app_items(app), items->bag)) close_page(items);
}

static int slots(const SvItemLists *lists, const SvItems *items, int *base)
{
    *base = 0;
    if (lists->page.kind == SV_ITEM_LIST_BAG) {
        *base = (lists->bag + 1) * SV_ITEM_BAG_MULTIPLIER;
        return (int)sv_items_bag_capacity(items, lists->bag);
    }
    if (lists->page.kind == SV_ITEM_LIST_EQUIPMENT) {
        *base = SV_ITEM_EQUIPMENT;
        return SV_ITEM_TOTAL - SV_ITEM_EQUIPMENT;
    }
    return SV_ITEM_PACK;
}

static unsigned long weight(const SvItem *item)
{
    return item && item->tval ? (unsigned long)item->weight * item->count : 0;
}

static void weight_label(char *out, size_t capacity, unsigned long value)
{
    if (value >= 10000000) snprintf(out, capacity, "%luM%lu lb", value / 10000000, (value / 1000000) % 10);
    else if (value >= 10000) snprintf(out, capacity, "%luk%lu lb", value / 10000, (value / 1000) % 10);
    else snprintf(out, capacity, "%lu.%lu lb", value / 10, value % 10);
}

static unsigned long bag_info(const SvItems *items, int bag, unsigned capacity, unsigned *used)
{
    unsigned long total = 0;
    *used = 0;
    for (unsigned index = 0; index < capacity; ++index) {
        const SvItem *item = sv_items_find(items, (bag + 1) * SV_ITEM_BAG_MULTIPLIER + (int)index);
        if (item) { ++*used; total += weight(item); }
    }
    return total;
}

static unsigned list_slots(SvItemLists *lists, const SvItems *items, int available[SV_ITEM_SLOT_COUNT])
{
    int base;
    int length = slots(lists, items, &base);
    unsigned count = 0;
    for (int i = 0; i < length; ++i) {
        int slot = base + i;
        if (lists->page.kind == SV_ITEM_LIST_BROWSE && !sv_items_bag_capacity(items, slot)) continue;
        if (lists->page.kind != SV_ITEM_LIST_EQUIPMENT && !sv_items_find(items, slot)) continue;
        available[count++] = slot;
    }
    return count;
}

static int focus_index(const SvItemListPage *page, const int *available, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) if (available[i] == page->focus) return (int)i;
    return -1;
}

enum { ITEM_FRAME_POINTS = 9 };

static void item_frame_outline(SDL_FPoint outline[ITEM_FRAME_POINTS], SDL_FRect row, float inset, float scale)
{
    float left = SDL_floorf(row.x) + inset;
    float top = SDL_floorf(row.y) + inset;
    float right = SDL_floorf(row.x + row.w) - 1 - inset;
    float bottom = SDL_floorf(row.y + row.h) - 1 - inset;
    float corner = SDL_roundf(6 * scale);
    const SDL_FPoint points[ITEM_FRAME_POINTS] = {
        {left + corner, top}, {right - corner, top},
        {right, top + corner}, {right, bottom - corner},
        {right - corner, bottom}, {left + corner, bottom},
        {left, bottom - corner}, {left, top + corner},
        {left + corner, top}
    };
    memcpy(outline, points, sizeof(points));
}

static bool newest_frame(SDL_Renderer *renderer, SDL_FRect row, float scale)
{
    SDL_FPoint outline[ITEM_FRAME_POINTS];
    item_frame_outline(outline, row, 0, scale);
    float gap = SDL_max(1.f, SDL_roundf(3 * scale));
    if (!SDL_SetRenderDrawColor(renderer, 153, 129, 83, 255)) return false;
    for (size_t i = 0; i + 1 < SDL_arraysize(outline); ++i) {
        SDL_FPoint a = outline[i], b = outline[i + 1];
        float dx = b.x - a.x, dy = b.y - a.y;
        float length = SDL_sqrtf(dx * dx + dy * dy);
        float dash = SDL_min(length, SDL_max(1.f, SDL_roundf((dx == 0 ? 4 : 6) * scale)));
        float step = dash + gap;
        int count = (int)((length + gap) / step);
        /* Center each run so there is a visible dash on the short diagonal edges. */
        float offset = (length - (count * step - gap)) / 2;
        for (int j = 0; j < count; ++j) {
            float start = (offset + j * step) / length;
            float end = start + dash / length;
            if (!SDL_RenderLine(renderer, SDL_roundf(a.x + start * dx), SDL_roundf(a.y + start * dy),
                SDL_roundf(a.x + end * dx), SDL_roundf(a.y + end * dy))) return false;
        }
    }
    return true;
}

static bool draw_selection(SDL_Renderer *renderer, SDL_FRect row, float scale)
{
    SDL_FPoint outline[ITEM_FRAME_POINTS];
    /* Leave room for the newest-item frame on the outside of the same row. */
    item_frame_outline(outline, row, SDL_max(2.f, SDL_roundf(2 * scale)), scale);
    static const int triangles[] = {0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5, 0, 5, 6, 0, 6, 7};
    const SDL_FColor shade = {47 / 255.f, 47 / 255.f, 28 / 255.f, 1.f};
    SDL_Vertex vertices[SDL_arraysize(outline) - 1];
    for (size_t i = 0; i < SDL_arraysize(vertices); ++i)
        vertices[i] = (SDL_Vertex){.position = outline[i], .color = shade};
    return SDL_RenderGeometry(renderer, NULL, vertices, SDL_arraysize(vertices), triangles, SDL_arraysize(triangles)) &&
        SDL_SetRenderDrawColor(renderer, 226, 186, 110, 255) &&
        SDL_RenderLines(renderer, outline, SDL_arraysize(outline));
}

static bool draw_row(SvItemLists *lists, const SvItems *items, SvApp *app, SDL_Renderer *renderer,
                     SvFont *font, SDL_FRect row, int slot, int base, float scale, bool enabled)
{
    const SvItem *item = sv_items_slot(items, slot);
    const char *name = item && item->name[0] ? (const char *)item->name : "(empty)";
    unsigned capacity = sv_items_bag_capacity(items, slot), used;
    unsigned long total = weight(item) + bag_info(items, slot, capacity, &used);
    bool newest = lists->show_newest && sv_items_newest(items) == slot;
    bool selected = lists->page.focus == slot;
    char label[] = {(char)('a' + slot - base), ')', '\0'};
    int label_width = 0, label_height;
    if (newest && !sv_font_measure(font, label, 12, scale, &label_width, &label_height, false)) return false;
    char bag[24] = "", load[32] = "";
    if (capacity) snprintf(bag, sizeof(bag), "[%u/%u] >", used, capacity);
    if (lists->show_weights && total) weight_label(load, sizeof(load), total);
    if (enabled) sv_cursor_interactive(renderer, row);
    float left = 34 * scale, tail = (load[0] ? 82 : 0) * scale, detail = (capacity ? 80 : 0) * scale;
    float label_x = row.x + 5 * scale;
    SDL_FRect label_box = {row.x, row.y, left, row.h};
    SDL_FRect name_box = {row.x + left, row.y, row.w - left - tail - detail - 5 * scale, row.h};
    SDL_FRect bag_box = {row.x + row.w - tail - detail, row.y, detail, row.h};
    SDL_FRect weight_box = {row.x + row.w - tail, row.y, tail, row.h};
    return fill(renderer, row, (SDL_Color){18, 22, 18, 255}) &&
        (!selected || draw_selection(renderer, row, scale)) &&
        text(renderer, font, label, label_x, label_box, 12, scale, title_colour) &&
        (!newest || text(renderer, font, "+", label_x + label_width + 3 * scale, label_box, 12, scale, title_colour)) &&
        item_text(app, renderer, font, item, name, name_box, scale) &&
        text(renderer, font, bag, -1, bag_box, 11, scale, title_colour) &&
        text(renderer, font, load, -1, weight_box, 11, scale, quiet_colour) &&
        (!newest || newest_frame(renderer, row, scale));
}

bool sv_item_lists_draw(SvItemLists *lists, SvApp *app, SvAppView view, SDL_Renderer *renderer,
                        SvFont *font, SDL_FRect shortcut, float scale, bool allow_open, bool suspended)
{
    sv_item_lists_sync(lists, app, view);
    lists->row_count = 0;
    lists->close = (SDL_FRect){0};
    lists->layout_valid = true;
    float gap = 4 * (shortcut.h / 42.f);
    lists->inventory = (SDL_FRect){shortcut.x - shortcut.w - gap, shortcut.y, shortcut.w, shortcut.h};
    lists->equipment = (SDL_FRect){shortcut.x + shortcut.w + gap, shortcut.y, shortcut.w, shortcut.h};
    if (view.active && shortcut.w > 0) {
        float button_scale = SDL_min(scale, shortcut.w / 46);
        if (!button(renderer, font, lists->inventory, "Inv i", button_scale, allow_open) ||
            !button(renderer, font, lists->equipment, "Eq e", button_scale, allow_open)) return false;
    }
    if (lists->page.kind == SV_ITEM_LIST_CLOSED || suspended) return true;

    int width, height;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) return false;
    const SvItems *items = sv_app_items(app);
    int available[SV_ITEM_SLOT_COUNT], base;
    unsigned count = list_slots(lists, items, available);
    slots(lists, items, &base);
    float row_height = 29 * scale, pad = 12 * scale;
    float w = SDL_min(width - 2 * pad, 720 * scale), header = 47 * scale, footer = 36 * scale;
    if (w < 150 * scale || height < 2 * pad + header + footer + row_height) return true;
    int shown = SDL_max(1, (int)((height - 2 * pad - header - footer) / row_height));
    int visible = SDL_min((int)count, shown), body_rows = SDL_max(2, visible);
    if (shown == 1) body_rows = 1;
    if (!lists->scroll_pending && lists->page.top_slot >= 0) {
        for (unsigned i = 0; i < count; ++i) if (available[i] >= lists->page.top_slot) {
            lists->page.first = (int)i;
            break;
        }
    }
    lists->scroll_pending = false;
    lists->page.first = SDL_clamp(lists->page.first, 0, SDL_max(0, (int)count - shown));
    lists->page.top_slot = count ? available[lists->page.first] : -1;
    float h = header + body_rows * row_height + footer;
    lists->panel = (SDL_FRect){(width - w) / 2, (height - h) / 2, w, h};
    SDL_FRect panel = lists->panel;
    lists->body = (SDL_FRect){panel.x + pad, panel.y + header, w - 2 * pad, body_rows * row_height};
    lists->close = (SDL_FRect){panel.x + w - 66 * scale, panel.y + 8 * scale, 54 * scale, 29 * scale};
    const char *title = lists->page.kind == SV_ITEM_LIST_INVENTORY ? "Inventory" :
        lists->page.kind == SV_ITEM_LIST_EQUIPMENT ? "Equipment" :
        lists->page.kind == SV_ITEM_LIST_BROWSE ? "Browse containers" : "Bag";
    SDL_FRect heading = {panel.x + pad, panel.y, w - 90 * scale, header};
    SDL_FRect hint = {panel.x + pad, panel.y + h - footer, w - 2 * pad, footer};
    if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) ||
        !fill(renderer, (SDL_FRect){0, 0, width, height}, (SDL_Color){0, 3, 1, 150}) ||
        !sv_hud_surface(renderer, panel, scale) ||
        !text(renderer, font, title, heading.x, heading, 17, scale, title_colour) ||
        !button(renderer, font, lists->close, "Close", scale, true)) return false;
    unsigned long total = 0;
    for (unsigned i = 0; i < count; ++i) {
        int slot = available[i];
        unsigned used;
        total += weight(sv_items_find(items, slot)) + bag_info(items, slot,
            sv_items_bag_capacity(items, slot), &used);
    }
    const char *hint_text = lists->page.kind == SV_ITEM_LIST_INVENTORY ?
        (sv_items_bags_supported(items) ? "Shift + letter or +: paste  |  b: browse" : "Shift + letter or +: paste") :
        lists->page.kind == SV_ITEM_LIST_BROWSE ? "Choose a container by letter or click" : "Shift + letter: paste";
    if (!text(renderer, font, hint_text, hint.x, hint, 11, scale, quiet_colour)) return false;
    if (lists->show_weights && total && lists->page.kind != SV_ITEM_LIST_BROWSE) {
        char load[32];
        weight_label(load, sizeof(load), total);
        SDL_FRect load_box = {hint.x + hint.w - 85 * scale, hint.y, 85 * scale, hint.h};
        if (!text(renderer, font, load, -1, load_box, 11, scale, title_colour)) return false;
    }
    if (!count) return text(renderer, font, lists->page.kind == SV_ITEM_LIST_BROWSE ?
        "No containers available" : "Empty", -1, lists->body, 12, scale, quiet_colour);
    for (int i = 0; i < visible; ++i) {
        int slot = available[lists->page.first + i];
        SDL_FRect row = {lists->body.x, lists->body.y + i * row_height, lists->body.w, row_height - 1};
        bool enabled = sv_items_bag_capacity(items, slot) || sv_items_find(items, slot);
        const SvItem *item = sv_items_slot(items, slot);
        lists->rows[lists->row_count++] = (SvItemListRow){row, slot, item ? item->revision : 0};
        if (!draw_row(lists, items, app, renderer, font, row, slot, base, scale, enabled)) return false;
    }
    return true;
}

static bool hit(SDL_FRect box, float x, float y)
{
    return SDL_PointInRectFloat(&(SDL_FPoint){x, y}, &box);
}

static void browse(SvItemLists *lists)
{
    lists->parent = lists->page;
    open_page(lists, SV_ITEM_LIST_BROWSE);
}

static void choose(SvItemLists *lists, SvApp *app, SvAppView view, int slot, bool paste)
{
    const SvItems *state = sv_app_items(app);
    if (!paste && sv_items_bag_capacity(state, slot)) {
        lists->page.focus = slot;
        open_bag(lists, state, slot);
    } else if (paste) {
        SvResult result = sv_app_item_paste(app, view.generation, slot);
        if (result != SV_BUSY && lists->page.kind != SV_ITEM_LIST_BAG) close_page(lists);
    } else lists->page.focus = slot;
}

static void move(SvItemLists *lists, const SvItems *items, int step)
{
    int available[SV_ITEM_SLOT_COUNT];
    unsigned count = list_slots(lists, items, available);
    if (!count) return;
    int index = focus_index(&lists->page, available, count);
    if (index < 0) index = step < 0 ? (int)count - 1 : 0;
    else index = SDL_clamp(index + step, 0, (int)count - 1);
    lists->page.focus = available[index];
    lists->scroll_pending = true;
    if (index < lists->page.first) lists->page.first = index;
    if (lists->row_count && index >= lists->page.first + (int)lists->row_count)
        lists->page.first = index - (int)lists->row_count + 1;
}

static void list_key(SvItemLists *lists, SvApp *app, SvAppView view, unsigned char key)
{
    const SvItems *items = sv_app_items(app);
    SvItemListKind kind = lists->page.kind;
    int base, count = slots(lists, items, &base);
    if (key == 27) close_page(lists);
    else if (kind == SV_ITEM_LIST_BROWSE) {
        int slot = key == '+' ? sv_items_newest(items) : key == 13 ? lists->page.focus : key - 'a';
        if (sv_items_bag_capacity(items, slot)) choose(lists, app, view, slot, false);
    } else if (key >= 'A' && key < 'A' + count) choose(lists, app, view, base + key - 'A', true);
    else if (key == '+' && kind == SV_ITEM_LIST_INVENTORY) choose(lists, app, view, sv_items_newest(items), true);
    else if (key == 'b' && kind == SV_ITEM_LIST_INVENTORY && sv_items_bags_supported(items)) browse(lists);
    else if (key == 13 && kind == SV_ITEM_LIST_INVENTORY && sv_items_bag_capacity(items, lists->page.focus))
        choose(lists, app, view, lists->page.focus, false);
    else if (kind != SV_ITEM_LIST_BAG) close_page(lists);
}

bool sv_item_lists_event(SvItemLists *lists, SvApp *app, SvAppView view, SDL_Renderer *renderer,
                         const SDL_Event *event, bool allow_open, bool suspended)
{
    sv_item_lists_sync(lists, app, view);
    bool open = lists->page.kind != SV_ITEM_LIST_CLOSED;
    if (suspended || (!open && !allow_open)) return false;
    if (event->type == SDL_EVENT_KEY_DOWN)
        lists->repeated_text = event->key.repeat && event->key.key >= 32 && event->key.key <= 126;
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        const char *text_input = event->text.text;
        unsigned char key = text_input && text_input[0] && !text_input[1] ? (unsigned char)text_input[0] : 0;
        bool repeated = lists->repeated_text;
        lists->repeated_text = false;
        unsigned char command = open ? 0 : sv_app_item_list_binding(app, key);
        if (repeated) return open || command != 0;
        if (open) list_key(lists, app, view, key);
        else if (command == 'i' || command == 'e')
            open_page(lists, command == 'i' ? SV_ITEM_LIST_INVENTORY : SV_ITEM_LIST_EQUIPMENT);
        else if (command == 'b' && sv_items_bags_supported(sv_app_items(app))) browse(lists);
        else return false;
    } else if (event->type == SDL_EVENT_KEY_DOWN && open) {
        SDL_Keycode key = event->key.key;
        unsigned modifiers = event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI);
        if (key == SDLK_ESCAPE) list_key(lists, app, view, 27);
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) list_key(lists, app, view, 13);
        else if (!modifiers && (key == SDLK_UP || key == SDLK_DOWN || key == SDLK_PAGEUP || key == SDLK_PAGEDOWN)) {
            int step = key == SDLK_UP || key == SDLK_DOWN ? 1 : SDL_max(1, (int)lists->row_count - 1);
            move(lists, sv_app_items(app), (key == SDLK_UP || key == SDLK_PAGEUP) ? -step : step);
        } else if (!event->key.repeat && (modifiers || key < 32 || key > 126) &&
                   key != SDLK_LSHIFT && key != SDLK_RSHIFT && key != SDLK_LCTRL && key != SDLK_RCTRL &&
                   key != SDLK_LALT && key != SDLK_RALT && key != SDLK_LGUI && key != SDLK_RGUI)
            list_key(lists, app, view, 0);
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_LEFT) {
        SDL_Window *window = SDL_GetRenderWindow(renderer);
        float density = SDL_GetWindowPixelDensity(window);
        float x = event->button.x * density, y = event->button.y * density;
        if (!lists->layout_valid) return open;
        if (!open) {
            if (hit(lists->inventory, x, y)) open_page(lists, SV_ITEM_LIST_INVENTORY);
            else if (hit(lists->equipment, x, y)) open_page(lists, SV_ITEM_LIST_EQUIPMENT);
            else return false;
        } else if (hit(lists->close, x, y)) close_page(lists);
        else for (unsigned i = 0; i < lists->row_count; ++i) if (hit(lists->rows[i].bounds, x, y)) {
            SvItemListRow row = lists->rows[i];
            const SvItem *current = sv_items_slot(sv_app_items(app), row.slot);
            if (!current || current->revision != row.revision) break;
            choose(lists, app, view, row.slot, (event->button.clicks >= 2 ||
                (SDL_GetModState() & SDL_KMOD_SHIFT)) && lists->page.kind != SV_ITEM_LIST_BROWSE);
            break;
        }
    } else if (event->type == SDL_EVENT_MOUSE_WHEEL && open) {
        lists->page.first = SDL_max(0, lists->page.first - (int)(3 * event->wheel.y));
        lists->scroll_pending = true;
    } else return open && (event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_MOUSE_BUTTON_UP ||
        event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_TEXT_EDITING);
    return true;
}

static const SvItemSource selector_sources[] = {
    SV_ITEM_SOURCE_INVENTORY, SV_ITEM_SOURCE_EQUIPMENT, SV_ITEM_SOURCE_BAG
};

static int selector_rows(SvApp *app, SvItemSelectorView selector, int *rows, int *base)
{
    const SvItems *items = sv_app_items(app);
    *base = 0;
    int size = SV_ITEM_PACK;
    if (selector.phase != SV_ITEM_SELECT_BAGS && selector.source == SV_ITEM_SOURCE_EQUIPMENT) {
        *base = SV_ITEM_EQUIPMENT;
        size = SV_ITEM_TOTAL - SV_ITEM_EQUIPMENT;
    } else if (selector.phase != SV_ITEM_SELECT_BAGS && selector.source == SV_ITEM_SOURCE_BAG) {
        *base = (selector.bag + 1) * SV_ITEM_BAG_MULTIPLIER;
        size = (int)sv_items_bag_capacity(items, selector.bag);
    }
    int count = 0;
    for (int i = 0; i < size; ++i) {
        int slot = *base + i;
        if (sv_app_item_eligible(app, slot)) rows[count++] = slot;
    }
    return count;
}

bool sv_item_selector_draw(SvNativeItemSelector *native, SvApp *app, SvAppView view,
                           SDL_Renderer *renderer, SvFont *font, float scale)
{
    SvItemSelectorView selector = view.item_selector;
    if (native->generation != view.generation || native->phase != selector.phase ||
        native->sequence != selector.sequence || native->bag != selector.bag || native->current != selector.source) {
        *native = (SvNativeItemSelector){.generation = view.generation, .phase = selector.phase,
            .sequence = selector.sequence, .bag = selector.bag, .current = selector.source, .focus = -1};
    }
    native->row_count = 0;
    native->item_revision = sv_items_revision(sv_app_items(app));
    native->close = native->yes = native->no = (SDL_FRect){0};
    memset(native->sources, 0, sizeof(native->sources));
    if (selector.phase == SV_ITEM_SELECT_CLOSED || view.paused || view.request.pending ||
        view.temporary.document_open) return true;

    int width, height;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) return false;
    bool pick = selector.phase == SV_ITEM_SELECT_PICK || selector.phase == SV_ITEM_SELECT_BAGS;
    bool edit = selector.phase == SV_ITEM_SELECT_NAME;
    int slots[SV_ITEM_SLOT_COUNT], base = 0;
    int count = pick && (selector.show_list || selector.phase == SV_ITEM_SELECT_BAGS) ?
        selector_rows(app, selector, slots, &base) : 0;
    float row_height = 29 * scale, gap = 9 * scale, pad = 12 * scale;
    float header = (pick ? 83 : 52) * scale, footer = 36 * scale;
    float w = SDL_min(width - 2 * pad, 720 * scale);
    int capacity = (int)((height - 2 * pad - header - footer) / row_height);
    if (capacity < 1 || w < 220 * scale) return true;
    int visible = SDL_min(capacity, count);
    native->first = SDL_clamp(native->first, 0, SDL_max(0, count - visible));
    if (native->focus != selector.focus_slot) {
        native->focus = selector.focus_slot;
        for (int i = 0; i < count; ++i) if (slots[i] == native->focus) {
            if (i < native->first) native->first = i;
            if (i >= native->first + visible) native->first = i - visible + 1;
            break;
        }
    }
    float h = header + row_height * SDL_max(1, visible) + footer;
    SDL_FRect panel = {(width - w) / 2, (height - h) / 2, w, h};
    SDL_FRect heading = {panel.x + pad, panel.y + 6 * scale, w - 106 * scale, 35 * scale};
    native->close = (SDL_FRect){panel.x + w - 72 * scale, panel.y + 8 * scale, 60 * scale, 29 * scale};
    if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) ||
        !fill(renderer, (SDL_FRect){0, 0, width, height}, (SDL_Color){0, 3, 1, 150}) ||
        !sv_hud_surface(renderer, panel, scale) ||
        !(selector.phase == SV_ITEM_SELECT_VERIFY ?
            item_text(app, renderer, font, NULL, selector.prompt, heading, scale) :
            text(renderer, font, selector.prompt, heading.x, heading, 15, scale, title_colour)) ||
        !button(renderer, font, native->close, "Cancel", scale, !selector.answer_waiting)) return false;
    if (pick) {
        const char *names[] = {"Inventory", "Equipment", "Bags"};
        float button_width = SDL_min(104 * scale, (w - 2 * pad - 2 * gap) / 3);
        float x = panel.x + pad;
        for (size_t i = 0; i < sizeof(selector_sources) / sizeof(*selector_sources); ++i) {
            if (!(selector.sources & selector_sources[i])) continue;
            bool current = selector.phase == SV_ITEM_SELECT_BAGS ? i == 2 : selector.source == selector_sources[i];
            SDL_FRect box = {x, panel.y + 43 * scale, button_width, 29 * scale};
            native->sources[i] = box;
            if (!button(renderer, font, box, names[i], scale, !selector.answer_waiting)) return false;
            SDL_FRect line = {box.x, box.y + box.h - 2 * scale, box.w, 2 * scale};
            if (current && !fill(renderer, line, title_colour)) return false;
            x += button_width + gap;
        }
    }
    if (edit) {
        SDL_FRect box = {panel.x + pad, panel.y + header, w - 2 * pad, row_height};
        if (!fill(renderer, box, (SDL_Color){9, 14, 11, 255})) return false;
        sv_cursor_text(renderer, box);
        box.x += 6 * scale;
        box.w -= 12 * scale;
        char prefix[SV_TEXT_CAPACITY + 1];
        size_t cursor = SDL_min(selector.cursor, selector.length);
        memcpy(prefix, selector.text, cursor);
        prefix[cursor] = 0;
        int caret = 0, line_height = 0;
        if (cursor && !sv_font_measure(font, prefix, 13, scale, &caret, &line_height, false)) return false;
        float start = box.x - SDL_max(0.f, caret - box.w + 3 * scale);
        if (!text(renderer, font, selector.text, start, box, 13, scale, title_colour) ||
            !fill(renderer, (SDL_FRect){start + caret, box.y + 6 * scale, SDL_max(1.f, scale),
                box.h - 12 * scale}, title_colour)) return false;
    } else if (selector.phase == SV_ITEM_SELECT_VERIFY) {
        native->yes = (SDL_FRect){panel.x + pad, panel.y + header, 64 * scale, row_height};
        native->no = (SDL_FRect){native->yes.x + native->yes.w + gap, native->yes.y, native->yes.w, row_height};
        if (!button(renderer, font, native->yes, "Yes", scale, true) ||
            !button(renderer, font, native->no, "No", scale, true)) return false;
    }
    SvItemLists styling = {.show_weights = selector.show_weights, .show_newest = true,
        .page = {.focus = selector.focus_slot}};
    const SvItems *items = sv_app_items(app);
    for (int i = 0; i < visible; ++i) {
        int slot = slots[native->first + i];
        SDL_FRect row = {panel.x + pad, panel.y + header + i * row_height, w - 2 * pad, row_height - 1};
        native->rows[native->row_count++] = (SvItemListRow){.bounds = row, .slot = slot};
        if (!draw_row(&styling, items, app, renderer, font, row, slot, base, scale, !selector.answer_waiting)) return false;
    }
    SDL_FRect hint = {panel.x + pad, panel.y + h - footer, w - 2 * pad, footer};
    return text(renderer, font, selector.hint, hint.x, hint, 11, scale, quiet_colour);
}

bool sv_item_selector_pointer(SvNativeItemSelector *native, SvApp *app, SvAppView view,
                              SDL_Renderer *renderer, const SDL_Event *event)
{
    if (view.item_selector.phase == SV_ITEM_SELECT_CLOSED || view.paused || view.request.pending ||
        view.temporary.document_open) return false;
    if (event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_MOUSE_BUTTON_UP) return true;
    if (event->type != SDL_EVENT_MOUSE_WHEEL && event->type != SDL_EVENT_MOUSE_BUTTON_DOWN) return false;
    if (native->generation != view.generation || native->phase != view.item_selector.phase ||
        native->sequence != view.item_selector.sequence || native->current != view.item_selector.source ||
        native->bag != view.item_selector.bag ||
        view.item_selector.answer_waiting) return true;
    if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        native->first = SDL_max(0, native->first - (int)(3 * event->wheel.y));
        return true;
    }
    if (event->button.button != SDL_BUTTON_LEFT) return true;
    float density = SDL_GetWindowPixelDensity(SDL_GetRenderWindow(renderer));
    float x = event->button.x * density, y = event->button.y * density;
    if (hit(native->close, x, y)) {
        const unsigned char escape = 27;
        (void)sv_app_physical(app, view.generation, &escape, 1);
    } else if (hit(native->yes, x, y) || hit(native->no, x, y))
        (void)sv_app_item_selector_confirm(app, view.generation, hit(native->yes, x, y));
    else {
        for (unsigned i = 0; i < sizeof(selector_sources) / sizeof(*selector_sources); ++i)
            if (hit(native->sources[i], x, y)) {
                (void)sv_app_item_select_source(app, view.generation, selector_sources[i]);
                return true;
            }
        if (native->item_revision != sv_items_revision(sv_app_items(app))) return true;
        for (unsigned i = 0; i < native->row_count; ++i)
            if (hit(native->rows[i].bounds, x, y)) {
                (void)sv_app_item_select_slot(app, view.generation, native->rows[i].slot);
                break;
            }
    }
    return true;
}
