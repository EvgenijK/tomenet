#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "ui/item-lists.h"
#include "session/items.h"
#include "session/map-effects.h"
#include "ui/cursor.h"
#include "ui/hud.h"
#include "ui/message-text.h"
#include "messages/colours.h"
#include <stdio.h>
#include <string.h>

static const SDL_Color title_colour = {236, 208, 153, 255};
static const SDL_Color quiet_colour = {169, 169, 154, 255};

SvHudIcon sv_equipment_slot_icon(int position, const SvItem *item)
{
    static const SvHudIcon icons[] = {
        SV_HUD_ICON_SOURCE_WEAPON, SV_HUD_ICON_SOURCE_SHIELD, SV_HUD_ICON_SOURCE_SHOOTER,
        SV_HUD_ICON_SOURCE_RING, SV_HUD_ICON_SOURCE_RING, SV_HUD_ICON_SOURCE_AMULET,
        SV_HUD_ICON_SOURCE_LIGHT, SV_HUD_ICON_SOURCE_BODY, SV_HUD_ICON_SOURCE_CLOAK,
        SV_HUD_ICON_SOURCE_HAT, SV_HUD_ICON_SOURCE_GLOVES, SV_HUD_ICON_SOURCE_BOOTS,
        SV_HUD_ICON_SOURCE_QUIVER, SV_HUD_ICON_SOURCE_TOOL
    };
    if (position == 1 && item && item->tval && item->tval != TV_SHIELD) return SV_HUD_ICON_SOURCE_WEAPON;
    return icons[position];
}

static SvHudIcon inventory_icon(int tval)
{
    switch (tval) {
    case TV_MSTAFF: case TV_SWORD: case TV_AXE: case TV_BLUNT: case TV_POLEARM:
        return SV_HUD_ICON_SOURCE_WEAPON;
    case TV_BOW: case TV_BOOMERANG: return SV_HUD_ICON_SOURCE_SHOOTER;
    case TV_ARROW: case TV_SHOT: case TV_BOLT: return SV_HUD_ICON_SOURCE_QUIVER;
    case TV_RING: return SV_HUD_ICON_SOURCE_RING;
    case TV_AMULET: return SV_HUD_ICON_SOURCE_AMULET;
    case TV_LITE: return SV_HUD_ICON_SOURCE_LIGHT;
    case TV_SOFT_ARMOR: case TV_HARD_ARMOR: case TV_DRAG_ARMOR: return SV_HUD_ICON_SOURCE_BODY;
    case TV_CLOAK: return SV_HUD_ICON_SOURCE_CLOAK;
    case TV_SHIELD: return SV_HUD_ICON_SOURCE_SHIELD;
    case TV_HELM: case TV_CROWN: return SV_HUD_ICON_SOURCE_HAT;
    case TV_GLOVES: return SV_HUD_ICON_SOURCE_GLOVES;
    case TV_BOOTS: return SV_HUD_ICON_SOURCE_BOOTS;
    case TV_TOOL: case TV_DIGGING: return SV_HUD_ICON_SOURCE_TOOL;
    case TV_FOOD: return SV_HUD_ICON_STATUS_FOOD;
    default: return SV_HUD_ICON_INVENTORY;
    }
}

SvHudIcon sv_item_list_icon(const SvItem *item)
{
    switch (item->tval) {
    case TV_SUBINVEN: return SV_HUD_ICON_ITEM_BAG;
    case TV_POTION: case TV_POTION2: case TV_BOTTLE: return SV_HUD_ICON_ITEM_POTION;
    case TV_FLASK: return SV_HUD_ICON_ITEM_OIL;
    case TV_SCROLL: case TV_PARCHMENT: case TV_RUNE: return SV_HUD_ICON_ITEM_SCROLL;
    case TV_BOOK: return SV_HUD_ICON_ITEM_BOOK;
    case TV_WAND: return SV_HUD_ICON_ITEM_WAND;
    case TV_ROD: case TV_ROD_MAIN: return SV_HUD_ICON_ITEM_ROD;
    case TV_STAFF: return SV_HUD_ICON_ITEM_STAFF;
    case TV_FOOD: return SV_HUD_ICON_ITEM_FOOD;
    case TV_CHEMICAL: return SV_HUD_ICON_ITEM_INGREDIENT;
    case TV_TRAPKIT: return SV_HUD_ICON_ITEM_TRAP;
    case TV_SHOT: case TV_ARROW: case TV_BOLT: return SV_HUD_ICON_ITEM_AMMO;
    default: return inventory_icon(item->tval);
    }
}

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

static bool hit(SDL_FRect box, float x, float y)
{
    return SDL_PointInRectFloat(&(SDL_FPoint){x, y}, &box);
}

static SDL_FPoint pointer(SDL_Renderer *renderer)
{
    SDL_Window *window = SDL_GetRenderWindow(renderer);
    SDL_FPoint point = {-1, -1};
    if (SDL_GetMouseFocus() == window) {
        float density = SDL_GetWindowPixelDensity(window);
        SDL_GetMouseState(&point.x, &point.y);
        point.x *= density;
        point.y *= density;
    }
    return point;
}

static bool outline(SDL_Renderer *renderer, SDL_FRect box, SDL_Color colour)
{
    return SDL_SetRenderDrawColor(renderer, colour.r, colour.g, colour.b, colour.a) &&
        SDL_RenderRect(renderer, &box);
}

static bool shortcut_button(SDL_Renderer *renderer, SvFont *font, SDL_FRect box,
                            SvHudIcon symbol, const char *key, bool enabled, bool hover)
{
    float scale = box.h / 42, size = 22 * scale;
    if (enabled) sv_cursor_interactive(renderer, box);
    SDL_FRect inner = {box.x + scale, box.y + scale, box.w - 2*scale, box.h - 2*scale};
    SDL_FRect icon = {box.x + (box.w - size)/2, box.y + (box.h - size)/2, size, size};
    float badge_width = (key[1] ? 18 : 10)*scale;
    SDL_FRect badge = {box.x + box.w - badge_width - 2*scale,
        box.y + box.h - 11*scale, badge_width, 10*scale};
    return fill(renderer, box, hover ? (SDL_Color){27, 27, 19, 255} : (SDL_Color){11, 14, 12, 255}) &&
        outline(renderer, box, hover ? (SDL_Color){177, 140, 67, 255} : (SDL_Color){103, 85, 47, 255}) &&
        outline(renderer, inner, hover ? (SDL_Color){52, 58, 48, 255} : (SDL_Color){32, 37, 31, 255}) &&
        sv_hud_icon_draw(renderer, symbol, icon, hover ? (SDL_Color){238, 228, 202, 255} :
                         (SDL_Color){185, 183, 170, 255}) &&
        fill(renderer, badge, (SDL_Color){4, 5, 4, 255}) &&
        text(renderer, font, key, -1, badge, 8, scale, (SDL_Color){212, 183, 88, 255});
}

static bool shortcut_tooltip(SDL_Renderer *renderer, SvFont *font, SDL_FRect box,
                             const char *label, bool centered)
{
    float scale = box.h / 42;
    int w, h;
    if (!sv_font_measure(font, label, 10, scale, &w, &h, false)) return false;
    SDL_FRect tip = {box.x, box.y - h - 15*scale, w + 12*scale, h + 8*scale};
    if (centered) tip.x += (box.w - tip.w)/2;
    return fill(renderer, tip, (SDL_Color){5, 7, 6, 255}) &&
        outline(renderer, tip, (SDL_Color){104, 85, 46, 255}) &&
        text(renderer, font, label, -1, tip, 10, scale, (SDL_Color){213, 203, 181, 255});
}

static size_t editor_utf8(char *out, const char *bytes, size_t count)
{
    size_t written=0;
    for (size_t i=0;i<count;++i) {
        unsigned char byte=(unsigned char)bytes[i];
        if (byte>=0x80) out[written++]=(char)(0xc0 | (byte >> 6));
        out[written++]=(char)(byte>=0x80 ? 0x80 | (byte & 63) : byte);
    }
    out[written]=0;
    return written;
}

static SDL_Color item_colour(SvApp *app, int colour)
{
    SvMapColour value = sv_map_effects_colour(sv_app_map_effects(app), colour, 0, 0, SV_EFFECT_MAP);
    return (SDL_Color){value.r, value.g, value.b, 255};
}

bool sv_item_list_name(SvApp *app, SDL_Renderer *renderer, SvFont *font, const SvItem *item,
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

void sv_item_lists_open(SvItemLists *items, SvItemListKind kind)
{
    items->page = (SvItemListPage){.kind = kind, .focus = -1, .top_slot = -1};
    items->layout_valid = false;
    items->scroll_pending = false;
    items->menu.open = false;
}

static void close_page(SvItemLists *items)
{
    if (items->page.kind != SV_ITEM_LIST_BAG && items->page.kind != SV_ITEM_LIST_BROWSE) {
        sv_item_lists_open(items, SV_ITEM_LIST_CLOSED);
        return;
    }
    items->page = items->parent;
    items->parent = (SvItemListPage){0};
    items->bag = -1;
    items->layout_valid = false;
    items->scroll_pending = false;
    items->menu.open = false;
}

static void open_bag(SvItemLists *items, const SvItems *state, int slot)
{
    if (items->page.kind != SV_ITEM_LIST_BROWSE) items->parent = items->page;
    items->bag = slot;
    items->bag_generation = sv_items_bag_generation(state, slot);
    sv_item_lists_open(items, SV_ITEM_LIST_BAG);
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

unsigned long sv_item_list_weight(const SvItem *item)
{
    return item && item->tval ? (unsigned long)item->weight * item->count : 0;
}

void sv_item_list_weight_label(char *out, size_t capacity, unsigned long value)
{
    if (value >= 10000000) snprintf(out, capacity, "%luM%lu lb", value / 10000000, (value / 1000000) % 10);
    else if (value >= 10000) snprintf(out, capacity, "%luk%lu lb", value / 10000, (value / 1000) % 10);
    else snprintf(out, capacity, "%lu.%lu lb", value / 10, value % 10);
}

unsigned long sv_item_list_bag_info(const SvItems *items, int bag, unsigned capacity, unsigned *used)
{
    unsigned long total = 0;
    *used = 0;
    for (unsigned index = 0; index < capacity; ++index) {
        const SvItem *item = sv_items_find(items, (bag + 1) * SV_ITEM_BAG_MULTIPLIER + (int)index);
        if (item) { ++*used; total += sv_item_list_weight(item); }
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

static bool panel_button(SDL_Renderer *renderer, SvFont *font, SDL_FRect box,
                         const char *label, float scale, SDL_FPoint mouse)
{
    sv_cursor_interactive(renderer, box);
    bool hover = hit(box, mouse.x, mouse.y);
    return fill(renderer, box, hover ? (SDL_Color){29, 24, 13, 255} : (SDL_Color){7, 9, 7, 255}) &&
        fill(renderer, (SDL_FRect){box.x, box.y, scale, box.h}, (SDL_Color){84, 69, 37, 255}) &&
        text(renderer, font, label, -1, box, 20, scale, hover ? title_colour : quiet_colour);
}

static SDL_Color item_ink(SvApp *app, const SvItem *item)
{
    if (!item || !item->tval || item->unavailable) return quiet_colour;
    SvMapColour colour = sv_map_effects_colour(sv_app_map_effects(app), item->attr, 0, 0, SV_EFFECT_MAP);
    return (SDL_Color){colour.r, colour.g, colour.b, 255};
}

SDL_Color sv_item_list_container_colour(SvApp *app, const SvItem *item)
{
    switch (item->sval) {
    case SV_SI_POTION_BELT: return (SDL_Color){207, 91, 67, 255};
    case SV_SI_MDEVP_WRAPPING: return (SDL_Color){145, 129, 234, 255};
    case SV_SI_SATCHEL: return (SDL_Color){209, 138, 56, 255};
    case SV_SI_TRAPKIT_BAG: return (SDL_Color){77, 131, 216, 255};
    case SV_SI_FOOD_BAG: return (SDL_Color){156, 107, 75, 255};
    default: return item_ink(app, item);
    }
}

static bool draw_row(SvItemLists *lists, const SvItems *items, SvApp *app, SDL_Renderer *renderer,
                     SvFont *font, SDL_FRect row, int slot, int base, float scale,
                     bool enabled, bool hover, bool picker)
{
    const SvItem *item = sv_items_slot(items, slot);
    const char *name = item && item->name[0] ? item->name : "(empty)";
    unsigned capacity = sv_items_bag_capacity(items, slot), used;
    unsigned long total = sv_item_list_weight(item) + sv_item_list_bag_info(items, slot, capacity, &used);
    bool newest = lists->show_newest && sv_items_newest(items) == slot;
    bool selected = lists->page.focus == slot;
    bool equipment = slot >= SV_ITEM_EQUIPMENT && slot < SV_ITEM_TOTAL;
    bool browse = lists->page.kind == SV_ITEM_LIST_BROWSE || lists->page.kind == SV_ITEM_LIST_BAG;
    char label[] = {(char)('a' + slot - base), ')', newest ? '+' : 0, 0};
    char bag[24] = "", load[32] = "";
    if (capacity) snprintf(bag, sizeof(bag), "%u / %u", used, capacity);
    if (lists->show_weights && total && lists->page.kind != SV_ITEM_LIST_BROWSE)
        sv_item_list_weight_label(load, sizeof(load), total);
    if (enabled) sv_cursor_interactive(renderer, row);
    bool icon = item && (item->tval || equipment);
    float icon_width = 28 * scale, key_width = 30 * scale;
    float tail = (lists->show_weights || capacity ? 78 : 0) * scale;
    bool two_values = bag[0] && load[0];
    SDL_FRect label_box = {row.x + (picker ? 0 : icon_width), row.y, key_width, row.h};
    SDL_FRect name_box = {row.x + icon_width + key_width + 6*scale, row.y,
        row.w - icon_width - key_width - tail - (two_values ? 55*scale : 0) - 10*scale, row.h};
    SDL_FRect bag_box = {row.x + row.w - tail - (two_values ? 55*scale : 0), row.y,
        two_values ? 55*scale : tail, row.h};
    SDL_FRect weight_box = {row.x + row.w - tail, row.y, tail - 6*scale, row.h};
    const SDL_Color grid = {33, 30, 21, 255}, divider = {22, 23, 16, 255};
    const SDL_Color subdued = {129, 135, 125, 255};
    SDL_Color colour = item && item->tval ? (capacity ? sv_item_list_container_colour(app,item) : item_ink(app,item)) : subdued;
    float icon_size = (picker ? 17 : 14) * scale;
    SDL_FRect glyph = {row.x + (picker ? key_width : 0) + (icon_width-icon_size)/2,
        row.y+(row.h-icon_size)/2, icon_size, icon_size};
    bool ok = fill(renderer, row, selected ? (SDL_Color){36, 30, 16, 255} :
        hover ? (SDL_Color){24, 21, 13, 255} : (SDL_Color){4, 6, 4, 255}) &&
        fill(renderer, (SDL_FRect){row.x,row.y+row.h-1,row.w,1},grid) &&
        fill(renderer, (SDL_FRect){row.x+(picker ? key_width : icon_width),row.y,1,row.h},divider) &&
        fill(renderer, (SDL_FRect){row.x+icon_width+key_width,row.y,1,row.h},divider) &&
        (!tail || fill(renderer, (SDL_FRect){bag_box.x,row.y,1,row.h},divider)) &&
        (!selected || (outline(renderer,row,(SDL_Color){153,120,56,255}) &&
            fill(renderer,(SDL_FRect){row.x,row.y,3*scale,row.h},(SDL_Color){224,189,84,255})));
    if (!ok) return false;
    if (icon && !sv_hud_icon_draw(renderer, equipment ? sv_equipment_slot_icon(slot-base,item) :
        sv_item_list_icon(item), glyph, colour)) return false;
    if (!text(renderer, font, label, -1, label_box, 11, scale, browse || picker ? title_colour : subdued) ||
        !(capacity || !item || !item->tval || item->unavailable ?
          text(renderer, font, name, name_box.x, name_box, 12, scale, colour) :
          sv_item_list_name(app, renderer, font, item, name, name_box, scale)) ||
        !text(renderer, font, bag, -1, bag_box, 10, scale, subdued)) return false;
    int weight_width = 0, weight_height;
    if (load[0] && !sv_font_measure(font, load, 11, scale, &weight_width, &weight_height, false))
        return false;
    return text(renderer, font, load, weight_box.x+SDL_max(0,weight_box.w-weight_width),
        weight_box, 11, scale, subdued) && (!newest || newest_frame(renderer, row, scale));
}

enum { MENU_ACTION, MENU_OPEN_BAG, MENU_PASTE };
static const struct {
    const char *label;
    SvItemAction action;
    bool alternate;
    int kind;
} item_choices[] = {
    {.label="Open contents", .kind=MENU_OPEN_BAG},
    {"Take off", SV_ITEM_ACTION_TAKE_OFF, false, MENU_ACTION},
    {"Wear / wield", SV_ITEM_ACTION_WIELD, false, MENU_ACTION},
    {"Wear / wield secondary", SV_ITEM_ACTION_WIELD_SECONDARY, false, MENU_ACTION},
    {"Swap", SV_ITEM_ACTION_SWAP, false, MENU_ACTION},
    {"Quaff", SV_ITEM_ACTION_QUAFF, false, MENU_ACTION},
    {"Read", SV_ITEM_ACTION_READ, false, MENU_ACTION},
    {"Eat", SV_ITEM_ACTION_EAT, false, MENU_ACTION},
    {"Refill light", SV_ITEM_ACTION_REFILL, false, MENU_ACTION},
    {"Aim wand", SV_ITEM_ACTION_AIM_WAND, false, MENU_ACTION},
    {"Use staff", SV_ITEM_ACTION_USE_STAFF, false, MENU_ACTION},
    {"Zap rod", SV_ITEM_ACTION_ZAP_ROD, false, MENU_ACTION},
    {"Stow", SV_ITEM_ACTION_STOW, false, MENU_ACTION},
    {"Unstow", SV_ITEM_ACTION_UNSTOW, false, MENU_ACTION},
    {"Inspect", SV_ITEM_ACTION_INSPECT, false, MENU_ACTION},
    {"Inscribe", SV_ITEM_ACTION_INSCRIBE, false, MENU_ACTION},
    {"Uninscribe", SV_ITEM_ACTION_UNINSCRIBE, false, MENU_ACTION},
    {"Apply auto-inscription", SV_ITEM_ACTION_AUTOINSCRIBE, false, MENU_ACTION},
    {"Force stack", SV_ITEM_ACTION_STACK, false, MENU_ACTION},
    {"Split stack", SV_ITEM_ACTION_STACK, true, MENU_ACTION},
    {"Drop", SV_ITEM_ACTION_DROP, false, MENU_ACTION},
    {.label="Paste to chat", .kind=MENU_PASTE},
    {"Destroy", SV_ITEM_ACTION_DESTROY, false, MENU_ACTION},
};

static const SvItem *menu_item(const SvItemActionMenu *menu, const SvItems *items)
{
    if (menu->slot >= SV_ITEM_BAG_MULTIPLIER && menu->bag_generation !=
        sv_items_bag_generation(items, menu->slot / SV_ITEM_BAG_MULTIPLIER - 1)) return NULL;
    const SvItem *item = sv_items_find(items, menu->slot);
    return item && item->revision == menu->revision ? item : NULL;
}

static SDL_FRect menu_row(const SvItemActionMenu *menu, int row)
{
    float pad = 4 * menu->row_height / 27;
    return (SDL_FRect){menu->bounds.x + pad, menu->bounds.y + pad + (row+1)*menu->row_height,
        menu->bounds.w - 2*pad, menu->row_height};
}

static bool draw_action_menu(SvItemActionMenu *menu, SvApp *app, SDL_Renderer *renderer,
                             SvFont *font, int width, int height, float scale, SDL_FPoint mouse)
{
    if (!menu->open) return true;
    const SvItems *items = sv_app_items(app);
    const SvItem *item = menu_item(menu, items);
    if (!item) {
        menu->open = false;
        return true;
    }
    menu->count = 0;
    for (unsigned i = 0; i < SDL_arraysize(item_choices); ++i) {
        SvItemAction action = item_choices[i].action;
        bool available = item_choices[i].kind == MENU_OPEN_BAG ? sv_items_bag_capacity(items, menu->slot) != 0 :
            item_choices[i].kind == MENU_PASTE || sv_app_item_action_available(app, action, menu->slot,
                item_choices[i].alternate);
        if (action == SV_ITEM_ACTION_UNINSCRIBE && !item->inscription_length) available = false;
        if (available) menu->choices[menu->count++] = i;
    }
    float edge = 6*scale, offset = 8*scale, pad = 4*scale;
    float row = 27*scale, w = SDL_min(width - 2*edge, 214*scale);
    menu->row_height = row;
    menu->visible = SDL_clamp((int)((height - 2*edge - 2*pad)/row) - 1, 1, menu->count);
    menu->first = SDL_clamp(menu->first, 0, menu->count - menu->visible);
    float h = (menu->visible + 1)*row + 2*pad;
    float x = menu->anchor.x + offset;
    if (x + w > width - edge) x = menu->anchor.x - offset - w;
    menu->bounds = (SDL_FRect){SDL_max(edge, x), SDL_clamp(menu->anchor.y, edge, height-h-edge), w, h};
    SDL_FRect title = menu_row(menu, -1);
    title.x += 7*scale;
    title.w -= 14*scale;
    if (!sv_hud_surface(renderer, menu->bounds, scale) ||
        !sv_item_list_name(app, renderer, font, item, item->name, title, scale)) return false;
    for (int i = 0; i < menu->visible; ++i) {
        int choice = menu->choices[menu->first + i];
        SDL_FRect button = menu_row(menu, i);
        bool hover = hit(button, mouse.x, mouse.y);
        bool danger = item_choices[choice].action == SV_ITEM_ACTION_DESTROY;
        sv_cursor_interactive(renderer, button);
        if (hover && (!fill(renderer, button, danger ? (SDL_Color){52, 23, 18, 255} :
                    (SDL_Color){45, 37, 21, 255}) ||
                !outline(renderer, button, (SDL_Color){110, 89, 49, 255}))) return false;
        if (!text(renderer, font, item_choices[choice].label, button.x + 7*scale, button, 11, scale,
                  danger ? (SDL_Color){226, 99, 89, 255} : hover ? title_colour : quiet_colour)) return false;
    }
    return true;
}

static bool equipment_figure(SvItemLists *lists, const SvItems *items, SvApp *app,
    SDL_Renderer *renderer, SvFont *font, SDL_FRect figure, float scale, bool interactive, SDL_FPoint mouse)
{
    static const float positions[][2] = {
        {38,28},{62,28},{79,28},{38,47},{38,66},{50,28},{79,66},
        {50,47},{62,47},{50,10},{62,66},{50,84},{79,47},{79,84}
    };
    float cx = figure.x + figure.w/2, cy = figure.y + figure.h*.48f;
    float unit = SDL_min(figure.h/14, 17*scale);
    const SDL_FPoint silhouette[] = {
        {-1.7f,-3.3f},{-3.1f,-2.5f},{-2.7f,-1.4f},{-1.6f,-1.8f},
        {-1.55f,.6f},{-1.25f,4.2f},{-.36f,4.2f},{0,1.8f},{.36f,4.2f},
        {1.25f,4.2f},{1.55f,.6f},{1.6f,-1.8f},{2.7f,-1.4f},{3.1f,-2.5f},
        {1.7f,-3.3f},{-1.7f,-3.3f}
    };
    SDL_FPoint body[SDL_arraysize(silhouette)];
    for (size_t i=0; i<SDL_arraysize(body); ++i)
        body[i]=(SDL_FPoint){cx+silhouette[i].x*unit,cy+silhouette[i].y*unit};
    SDL_FRect torso={cx-1.5f*unit,cy-3*unit,3*unit,3.8f*unit};
    SDL_FRect head={cx-.7f*unit,cy-5.3f*unit,1.4f*unit,1.7f*unit};
    if (!fill(renderer,figure,(SDL_Color){5,8,6,255}) ||
        !outline(renderer,figure,(SDL_Color){82,67,35,255}) ||
        !fill(renderer,torso,(SDL_Color){13,17,14,255}) ||
        !fill(renderer,head,(SDL_Color){17,22,18,255}) ||
        !outline(renderer,head,(SDL_Color){38,47,40,255}) ||
        !SDL_SetRenderDrawColor(renderer,38,47,40,255) ||
        !SDL_RenderLines(renderer,body,SDL_arraysize(body))) return false;
    float size=SDL_min(unit*2,SDL_min(figure.w*.108f,35*scale));
    for (size_t i=0; i<SDL_arraysize(positions); ++i) {
        int slot=SV_ITEM_EQUIPMENT+(int)i;
        const SvItem *item=sv_items_slot(items,slot);
        bool worn=item && item->tval && !item->unavailable;
        SDL_Color ink=worn ? item_ink(app,item) : (SDL_Color){52,58,50,255};
        SDL_FRect box={figure.x+figure.w*positions[i][0]/100-size/2,
            figure.y+figure.h*positions[i][1]/100-size/2,size,size};
        SDL_FRect icon={box.x+size*.22f,box.y+size*.19f,size*.56f,size*.56f};
        SDL_FRect key={box.x+size*.65f,box.y+size*.57f,size*.32f,size*.40f};
        char letter[]={(char)('a'+i),0};
        if (worn && interactive) {
            sv_cursor_interactive(renderer,box);
            lists->equipment_map[i]=(SvItemListRow){box,slot,item->revision};
        }
        bool hover=worn && interactive && hit(box,mouse.x,mouse.y);
        if (!fill(renderer,box,hover ? (SDL_Color){37,32,19,255} : (SDL_Color){8,11,8,255}) ||
            !outline(renderer,box,hover ? title_colour : ink) ||
            !sv_hud_icon_draw(renderer,sv_equipment_slot_icon((int)i,item),icon,ink) ||
            !text(renderer,font,letter,-1,key,8,scale,ink)) return false;
    }
    return true;
}

bool sv_item_lists_draw(SvItemLists *lists, SvApp *app, SvAppView view, SDL_Renderer *renderer,
                        SvFont *font, SDL_FRect shortcut, float scale, bool allow_open, bool suspended)
{
    sv_item_lists_sync(lists, app, view);
    lists->row_count = 0;
    lists->close = lists->back = lists->panel = (SDL_FRect){0};
    memset(lists->equipment_map, 0, sizeof(lists->equipment_map));
    lists->layout_valid = true;
    float gap = 4 * (shortcut.h / 42.f);
    lists->inventory = (SDL_FRect){shortcut.x, shortcut.y - shortcut.h - gap, shortcut.w, shortcut.h};
    lists->equipment = (SDL_FRect){shortcut.x - shortcut.w - gap, shortcut.y, shortcut.w, shortcut.h};
    lists->game_menu = (SDL_FRect){lists->equipment.x, lists->inventory.y, shortcut.w, shortcut.h};
    SDL_FPoint mouse = pointer(renderer);
    if (view.active && shortcut.w > 0) {
        bool enabled = allow_open && lists->page.kind == SV_ITEM_LIST_CLOSED;
        bool inventory_hover = enabled && hit(lists->inventory, mouse.x, mouse.y);
        bool equipment_hover = enabled && hit(lists->equipment, mouse.x, mouse.y);
        bool menu_hover = enabled && hit(lists->game_menu, mouse.x, mouse.y);
        if (!shortcut_button(renderer, font, lists->inventory, SV_HUD_ICON_INVENTORY, "i", enabled, inventory_hover) ||
            !shortcut_button(renderer, font, lists->equipment, SV_HUD_ICON_EQUIPMENT, "e", enabled, equipment_hover) ||
            !shortcut_button(renderer, font, lists->game_menu, SV_HUD_ICON_GAME_MENU, "Esc", enabled, menu_hover) ||
            (inventory_hover && !shortcut_tooltip(renderer, font, lists->inventory, "Inventory · i", true)) ||
            (equipment_hover && !shortcut_tooltip(renderer, font, lists->equipment, "Equipment · e", false)) ||
            (menu_hover && !shortcut_tooltip(renderer, font, lists->game_menu, "Game Menu · Esc", false))) return false;
    }
    if (suspended || !allow_open) lists->menu.open = false;
    if (suspended || (lists->page.kind == SV_ITEM_LIST_CLOSED && !lists->menu.open)) return true;

    int width, height;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) return false;
    if (lists->page.kind == SV_ITEM_LIST_CLOSED)
        return draw_action_menu(&lists->menu, app, renderer, font, width, height, scale, mouse);
    const SvItems *items = sv_app_items(app);
    int available[SV_ITEM_SLOT_COUNT], base;
    unsigned count = list_slots(lists, items, available);
    slots(lists, items, &base);
    bool bag_page = lists->page.kind == SV_ITEM_LIST_BAG;
    bool browse_page = lists->page.kind == SV_ITEM_LIST_BROWSE;
    const SvItem *bag_item = bag_page ? sv_items_find(items, lists->bag) : NULL;
    float row_height = (bag_page || browse_page ? 21 : 29) * scale, pad = 12 * scale;
    float w = SDL_min(width - 2*pad, (bag_page || browse_page ? 620 : 720) * scale);
    float header = (bag_page || browse_page ? 34 : 47) * scale, footer = 36 * scale;
    float summary = bag_item ? 43 * scale : 0;
    if (w < 150 * scale || height < 2*pad + header + summary + footer + row_height) return true;
    int shown = SDL_max(1, (int)((height - 2*pad - header - summary - footer) / row_height));
    int visible = SDL_min((int)count, shown);
    int body_rows = SDL_min(shown, SDL_max(bag_page || browse_page ? 6 : 2, visible));
    if (!lists->scroll_pending && lists->page.top_slot >= 0) {
        for (unsigned i = 0; i < count; ++i) if (available[i] >= lists->page.top_slot) {
            lists->page.first = (int)i;
            break;
        }
    }
    lists->scroll_pending = false;
    lists->page.first = SDL_clamp(lists->page.first, 0, SDL_max(0, (int)count - shown));
    lists->page.top_slot = count ? available[lists->page.first] : -1;
    float h = header + summary + body_rows * row_height + footer;
    lists->panel = (SDL_FRect){(width - w) / 2, (height - h) / 2, w, h};
    SDL_FRect panel = lists->panel;
    lists->body = (SDL_FRect){panel.x + pad, panel.y + header + summary, w - 2*pad, body_rows * row_height};
    lists->close = (SDL_FRect){panel.x + w - header, panel.y + scale, header - scale, header - scale};
    float lead = pad;
    if (bag_page || (browse_page && lists->parent.kind != SV_ITEM_LIST_CLOSED)) {
        lists->back = (SDL_FRect){panel.x + scale, panel.y + scale, header - scale, header - scale};
        lead += header;
    }
    char bag_title[SV_ITEM_NAME + 12];
    SvMessageText bag_name = {0};
    const char *title = lists->page.kind == SV_ITEM_LIST_INVENTORY ? "INVENTORY" :
        lists->page.kind == SV_ITEM_LIST_EQUIPMENT ? "EQUIPMENT" : "BROWSE CONTAINERS";
    if (bag_item) {
        SvMessage source = {0};
        source.length = SDL_strlcpy((char *)source.bytes, bag_item->name, sizeof(source.bytes));
        bag_name = sv_message_text(&source);
        snprintf(bag_title, sizeof(bag_title), "BROWSE · %.*s", SV_ITEM_NAME-1, bag_name.text);
        for(char *letter=bag_title;*letter;++letter)
            if(*letter>='a'&&*letter<='z')*letter=(char)SDL_toupper(*letter);
        title = bag_title;
    }
    SDL_FRect heading = {panel.x + lead, panel.y, w - lead - header - 8*scale, header};
    SDL_FRect hint = {panel.x + pad, panel.y + h - footer, w - 2*pad, footer};
    if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) ||
        !fill(renderer, (SDL_FRect){0, 0, width, height},
            (SDL_Color){0, 2, 1, bag_page || browse_page ? 164 : 193}) ||
        !sv_hud_modal_frame(renderer, panel, scale, header) ||
        !text(renderer, font, title, heading.x, heading, bag_page || browse_page ? 13 : 17, scale,
            (SDL_Color){228,196,83,255}) ||
        !panel_button(renderer, font, lists->close, "×", scale, mouse) ||
        (lists->back.w && !panel_button(renderer, font, lists->back, "‹", scale, mouse)))
        return false;
    if (lists->page.kind == SV_ITEM_LIST_INVENTORY) {
        char occupied[24];
        snprintf(occupied, sizeof(occupied), "%u / %d", count, SV_ITEM_PACK);
        SDL_FRect count_box = {lists->close.x-78*scale, heading.y, 74*scale, heading.h};
        if (!text(renderer, font, occupied, -1, count_box, 11, scale, quiet_colour)) return false;
    }
    if (bag_item) {
        unsigned capacity = sv_items_bag_capacity(items, lists->bag), used;
        sv_item_list_bag_info(items, lists->bag, capacity, &used);
        char occupancy[24];
        snprintf(occupancy, sizeof(occupancy), "%u / %u", used, capacity);
        SDL_Color ink = sv_item_list_container_colour(app,bag_item);
        SDL_FRect bar = {lists->body.x, panel.y + header + 6*scale, lists->body.w, 30*scale};
        SDL_FRect symbol = {bar.x+8*scale,bar.y+7*scale,16*scale,16*scale};
        SDL_FRect label = {bar.x+34*scale,bar.y,bar.w-100*scale,bar.h};
        SDL_FRect value = {bar.x+bar.w-63*scale,bar.y,63*scale,bar.h};
        if (!fill(renderer,bar,(SDL_Color){5,8,5,255}) ||
            !outline(renderer,bar,(SDL_Color){79,66,33,255}) ||
            !sv_hud_icon_draw(renderer,SV_HUD_ICON_ITEM_BAG,symbol,ink) ||
            !text(renderer,font,bag_name.text,label.x,label,12,scale,ink) ||
            !text(renderer,font,occupancy,-1,value,10,scale,quiet_colour)) return false;
    }
    if (lists->page.kind == SV_ITEM_LIST_EQUIPMENT && w >= 625*scale && lists->body.h >= 190*scale) {
        SDL_FRect figure = lists->body;
        figure.w = 232*scale;
        if (!equipment_figure(lists,items,app,renderer,font,figure,scale,allow_open,mouse)) return false;
        lists->body.x += figure.w + 10*scale;
        lists->body.w -= figure.w + 10*scale;
    }
    if (!fill(renderer,lists->body,(SDL_Color){4,6,4,255}) ||
        !fill(renderer,(SDL_FRect){panel.x+scale,hint.y,panel.w-2*scale,hint.h-scale},(SDL_Color){7,9,7,255}) ||
        !fill(renderer,(SDL_FRect){panel.x+scale,hint.y,panel.w-2*scale,scale},(SDL_Color){77,63,34,255}))
        return false;
    unsigned long total = 0;
    for (unsigned i = 0; i < count; ++i) {
        int slot = available[i];
        unsigned used;
        total += sv_item_list_weight(sv_items_find(items, slot)) + sv_item_list_bag_info(items, slot,
            sv_items_bag_capacity(items, slot), &used);
    }
    const char *hint_text = lists->page.kind == SV_ITEM_LIST_INVENTORY ?
        (sv_items_bags_supported(items) ? "x Inspect   d Drop   s Stow   b Browse   Shift + letter or +: paste" :
         "x Inspect   d Drop   k Destroy   Shift + letter or +: paste") :
        lists->page.kind == SV_ITEM_LIST_EQUIPMENT ? "x Inspect   t Take off   Shift + letter: paste" :
        lists->page.kind == SV_ITEM_LIST_BROWSE ? "Choose a container by letter or click" :
        "x Inspect   s Unstow   Shift + letter: paste   Esc Close";
    if (view.notice[0]) hint_text=view.notice;
    if (!text(renderer, font, hint_text, hint.x, hint, 11, scale, quiet_colour)) return false;
    if (!view.notice[0] && lists->show_weights && total && lists->page.kind != SV_ITEM_LIST_BROWSE) {
        char load[32];
        sv_item_list_weight_label(load, sizeof(load), total);
        SDL_FRect load_box = {hint.x + hint.w - 85 * scale, hint.y, 85 * scale, hint.h};
        if (!text(renderer, font, load, -1, load_box, 11, scale, title_colour)) return false;
    }
    if (!count) return outline(renderer, lists->body, (SDL_Color){79,66,33,255}) &&
        text(renderer, font, browse_page ? "No containers available" : "Empty",
            -1, lists->body, 12, scale, quiet_colour);
    for (int i = 0; i < visible; ++i) {
        int slot = available[lists->page.first + i];
        SDL_FRect row = {lists->body.x, lists->body.y + i * row_height, lists->body.w, row_height};
        bool enabled = sv_items_bag_capacity(items, slot) || sv_items_find(items, slot);
        const SvItem *item = sv_items_slot(items, slot);
        lists->rows[lists->row_count++] = (SvItemListRow){row, slot, item ? item->revision : 0};
        if (!draw_row(lists, items, app, renderer, font, row, slot, base, scale, enabled,
                enabled && hit(row,mouse.x,mouse.y), false)) return false;
    }
    if (!outline(renderer,lists->body,(SDL_Color){76,63,34,255})) return false;
    if (count > (unsigned)visible) {
        float thumb_height=lists->body.h*visible/count;
        float offset=lists->body.h*lists->page.first/count;
        SDL_FRect thumb={lists->body.x+lists->body.w-4*scale,lists->body.y+offset,3*scale,thumb_height};
        if (!fill(renderer,thumb,(SDL_Color){105,84,43,255})) return false;
    }
    return draw_action_menu(&lists->menu, app, renderer, font, width, height, scale, mouse);
}

static void browse(SvItemLists *lists)
{
    lists->parent = lists->page;
    sv_item_lists_open(lists, SV_ITEM_LIST_BROWSE);
}

bool sv_item_lists_open_browse(SvItemLists *lists, const SvApp *app)
{
    if (!sv_items_bags_supported(sv_app_items(app))) return false;
    browse(lists);
    return true;
}

bool sv_item_lists_open_bag(SvItemLists *lists, const SvApp *app, int slot)
{
    const SvItems *items = sv_app_items(app);
    if (!sv_items_bag_capacity(items, slot)) return false;
    open_bag(lists, items, slot);
    return true;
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

static bool menu_click(SvItemLists *lists, SvApp *app, SvAppView view, float x, float y)
{
    SvItemActionMenu *menu = &lists->menu;
    if (!menu->open) return false;
    menu->open = false;
    if (!hit(menu->bounds, x, y)) return false;
    if (!view.active || lists->generation != view.generation) return true;
    if (!menu_item(menu, sv_app_items(app))) return true;
    for (int i = 0; i < menu->visible; ++i) {
        if (!hit(menu_row(menu, i), x, y)) continue;
        int choice = menu->choices[menu->first + i];
        if (item_choices[choice].kind != MENU_ACTION)
            choose(lists, app, view, menu->slot, item_choices[choice].kind == MENU_PASTE);
        else {
            SvItemAction action = item_choices[choice].action;
            SvResult result = sv_app_item_action_at(app, view.generation, action,
                menu->slot, menu->revision, item_choices[choice].alternate);
            /* An item effect can ask for a different item. Return to the game
             * so the server can open that selector. */
            if (result == SV_OK && action >= SV_ITEM_ACTION_QUAFF && action <= SV_ITEM_ACTION_ZAP_ROD)
                close_page(lists);
        }
        return true;
    }
    menu->open = true;
    return true;
}

bool sv_item_lists_open_action(SvItemLists *lists, SvApp *app, SvAppView view,
                              SvItemListRow row, SDL_FPoint anchor)
{
    const SvItems *items = sv_app_items(app);
    const SvItem *item = sv_items_find(items, row.slot);
    if (!view.active || lists->generation != view.generation || !item || item->revision != row.revision)
        return false;
    lists->page.focus = row.slot;
    uint64_t bag_generation = row.slot >= SV_ITEM_BAG_MULTIPLIER ?
        sv_items_bag_generation(items, row.slot / SV_ITEM_BAG_MULTIPLIER - 1) : 0;
    lists->menu = (SvItemActionMenu){.open=true, .slot=row.slot,
        .revision=row.revision, .bag_generation=bag_generation, .anchor=anchor};
    return true;
}

static void menu_scroll(SvItemActionMenu *menu, float lines)
{
    menu->first = SDL_clamp(menu->first - (int)(3 * lines), 0, menu->count - menu->visible);
    menu->bounds = (SDL_FRect){0};
}

bool sv_item_lists_sidebar_menu_event(SvItemLists *lists, SvApp *app, SvAppView view,
                                     SDL_Renderer *renderer, const SDL_Event *event)
{
    SvItemActionMenu *menu = &lists->menu;
    if (!menu->open || lists->page.kind != SV_ITEM_LIST_CLOSED) return false;
    if (event->type == SDL_EVENT_KEY_DOWN) {
        if (event->key.key == SDLK_ESCAPE) menu->open = false;
        return true;
    }
    if (event->type == SDL_EVENT_TEXT_INPUT || event->type == SDL_EVENT_TEXT_EDITING) return true;
    float density = SDL_GetWindowPixelDensity(SDL_GetRenderWindow(renderer));
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        float x=event->button.x*density,y=event->button.y*density;
        if(menu->bounds.w<=0)return true;
        if(!hit(menu->bounds,x,y)){menu->open=false;return true;}
        if(event->button.button==SDL_BUTTON_LEFT)return menu_click(lists,app,view,x,y);
        return true;
    }
    if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        if (!hit(menu->bounds, event->wheel.mouse_x*density, event->wheel.mouse_y*density)) {
            menu->open = false;
            return false;
        }
        menu_scroll(menu, event->wheel.y);
        return true;
    }
    return event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_MOUSE_BUTTON_UP ||
        event->type == SDL_EVENT_MOUSE_MOTION;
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
    SvItemSource source=kind==SV_ITEM_LIST_INVENTORY ? SV_ITEM_SOURCE_INVENTORY :
        kind==SV_ITEM_LIST_EQUIPMENT ? SV_ITEM_SOURCE_EQUIPMENT :
        kind==SV_ITEM_LIST_BAG ? SV_ITEM_SOURCE_BAG : 0;
    SvItemAction action=source ? sv_item_action_binding(key,source) : SV_ITEM_ACTION_NONE;
    if (key == 27) close_page(lists);
    else if (kind == SV_ITEM_LIST_BROWSE) {
        int slot = key == '+' ? sv_items_newest(items) : key == 13 ? lists->page.focus : key - 'a';
        if (sv_items_bag_capacity(items, slot)) choose(lists, app, view, slot, false);
    } else if (key >= 'A' && key < 'A' + count) choose(lists, app, view, base + key - 'A', true);
    else if (action) (void)sv_app_item_action(app,view.generation,action,key,source,lists->bag);
    else if (key == '+' && kind == SV_ITEM_LIST_INVENTORY) choose(lists, app, view, sv_items_newest(items), true);
    else if (key == 'b' && kind == SV_ITEM_LIST_INVENTORY && sv_items_bags_supported(items)) browse(lists);
    else if (key == 13 && kind == SV_ITEM_LIST_INVENTORY && sv_items_bag_capacity(items, lists->page.focus))
        choose(lists, app, view, lists->page.focus, false);
    else if (kind != SV_ITEM_LIST_BAG) close_page(lists);
}

static bool click_item_row(SvItemLists *lists, SvApp *app, SvAppView view,
                           const SDL_MouseButtonEvent *button_event, SvItemListRow row, SDL_FPoint point)
{
    if (!hit(row.bounds, point.x, point.y)) return false;
    const SvItem *current = sv_items_slot(sv_app_items(app), row.slot);
    if (!current || current->revision != row.revision) return true;
    bool paste = (button_event->clicks >= 2 || (SDL_GetModState() & SDL_KMOD_SHIFT)) &&
        lists->page.kind != SV_ITEM_LIST_BROWSE;
    if (!paste && current->tval && (lists->page.kind == SV_ITEM_LIST_INVENTORY ||
                                    lists->page.kind == SV_ITEM_LIST_EQUIPMENT))
        (void)sv_item_lists_open_action(lists, app, view, row, point);
    else choose(lists, app, view, row.slot, paste);
    return true;
}

bool sv_item_lists_event(SvItemLists *lists, SvApp *app, SvAppView view, SDL_Renderer *renderer,
                         const SDL_Event *event, bool allow_open, bool suspended)
{
    sv_item_lists_sync(lists, app, view);
    bool open = lists->page.kind != SV_ITEM_LIST_CLOSED;
    if (suspended || event->type == SDL_EVENT_WINDOW_MOUSE_LEAVE) lists->menu.open = false;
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
        lists->menu.open = false;
        if (open) list_key(lists, app, view, key);
        else if (command == 'i' || command == 'e')
            sv_item_lists_open(lists, command == 'i' ? SV_ITEM_LIST_INVENTORY : SV_ITEM_LIST_EQUIPMENT);
        else if (command == 'b' && sv_items_bags_supported(sv_app_items(app))) browse(lists);
        else return false;
    } else if (event->type == SDL_EVENT_KEY_DOWN && open) {
        SDL_Keycode key = event->key.key;
        unsigned modifiers = event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI);
        if (key == SDLK_ESCAPE && lists->menu.open) {
            lists->menu.open = false;
            return true;
        }
        if (key == SDLK_ESCAPE) list_key(lists, app, view, 27);
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            lists->menu.open = false;
            list_key(lists, app, view, 13);
        } else if (!event->key.repeat && (modifiers & SDL_KMOD_CTRL) && !(modifiers & ~SDL_KMOD_CTRL)) {
            lists->menu.open = false;
            list_key(lists,app,view,key==SDLK_D ? 4 : key==SDLK_K ? 11 : 0);
        } else if (!modifiers && (key == SDLK_UP || key == SDLK_DOWN || key == SDLK_PAGEUP || key == SDLK_PAGEDOWN)) {
            lists->menu.open = false;
            int step = key == SDLK_UP || key == SDLK_DOWN ? 1 : SDL_max(1, (int)lists->row_count - 1);
            move(lists, sv_app_items(app), (key == SDLK_UP || key == SDLK_PAGEUP) ? -step : step);
        } else if (!event->key.repeat && (modifiers || key < 32 || key > 126) &&
                   key != SDLK_LSHIFT && key != SDLK_RSHIFT && key != SDLK_LCTRL && key != SDLK_RCTRL &&
                   key != SDLK_LALT && key != SDLK_RALT && key != SDLK_LGUI && key != SDLK_RGUI)
            list_key(lists, app, view, 0);
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        SDL_Window *window = SDL_GetRenderWindow(renderer);
        float density = SDL_GetWindowPixelDensity(window);
        float x = event->button.x * density, y = event->button.y * density;
        if (!lists->layout_valid) return open;
        if (!open) {
            if (event->button.button != SDL_BUTTON_LEFT) return false;
            if (hit(lists->inventory, x, y)) sv_item_lists_open(lists, SV_ITEM_LIST_INVENTORY);
            else if (hit(lists->equipment, x, y)) sv_item_lists_open(lists, SV_ITEM_LIST_EQUIPMENT);
            else return false;
        } else {
            bool in_menu = lists->menu.open && hit(lists->menu.bounds,x,y);
            if (!in_menu && lists->panel.w > 0 && !hit(lists->panel,x,y)) {
                sv_item_lists_open(lists,SV_ITEM_LIST_CLOSED);
                lists->parent = (SvItemListPage){0};
                lists->bag = -1;
                return true;
            }
            if (event->button.button != SDL_BUTTON_LEFT) return true;
            if (lists->menu.open && event->button.clicks >= 2 &&
                SDL_fabsf(x - lists->menu.anchor.x) < 4 && SDL_fabsf(y - lists->menu.anchor.y) < 4) {
                if (menu_item(&lists->menu, sv_app_items(app)))
                    choose(lists, app, view, lists->menu.slot, true);
                lists->menu.open = false;
            } else if (menu_click(lists, app, view, x, y)) return true;
            else if (hit(lists->back,x,y) && lists->page.kind==SV_ITEM_LIST_BAG) {
                lists->bag=-1;
                sv_item_lists_open(lists,SV_ITEM_LIST_BROWSE);
            } else if (hit(lists->close, x, y) || hit(lists->back, x, y)) close_page(lists);
            else {
                SDL_FPoint point = {x,y};
                for (unsigned i=0; i<lists->row_count; ++i)
                    if (click_item_row(lists,app,view,&event->button,lists->rows[i],point)) return true;
                for (size_t i=0; i<SDL_arraysize(lists->equipment_map); ++i)
                    if (click_item_row(lists,app,view,&event->button,lists->equipment_map[i],point)) return true;
            }
        }
    } else if (event->type == SDL_EVENT_MOUSE_WHEEL && open) {
        if (lists->menu.open && hit(lists->menu.bounds,
            event->wheel.mouse_x * SDL_GetWindowPixelDensity(SDL_GetRenderWindow(renderer)),
            event->wheel.mouse_y * SDL_GetWindowPixelDensity(SDL_GetRenderWindow(renderer)))) {
            menu_scroll(&lists->menu, event->wheel.y);
            lists->layout_valid = false;
            return true;
        }
        lists->menu.open = false;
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

static bool draw_action_text(SDL_Renderer *renderer, SvFont *font, SDL_FRect input,
    const char *bytes, size_t length, size_t cursor, size_t anchor, float scale)
{
    char display[2*SV_TEXT_CAPACITY+1], prefix[2*SV_TEXT_CAPACITY+1];
    editor_utf8(display,bytes,length);
    editor_utf8(prefix,bytes,cursor);
    int caret=0, measured_height;
    if (cursor && !sv_font_measure(font,prefix,12,scale,&caret,&measured_height,false)) return false;
    sv_cursor_text(renderer,input);
    input.x+=7*scale;
    input.w-=14*scale;
    float caret_width=SDL_max(1.f,scale);
    float start=input.x-SDL_max(0,caret-input.w+caret_width);
    size_t from=SDL_min(cursor,anchor),to=SDL_max(cursor,anchor);
    if(from<to) {
        int begin=0,end=0;
        editor_utf8(prefix,bytes,from);
        if(from && !sv_font_measure(font,prefix,12,scale,&begin,&measured_height,false)) return false;
        editor_utf8(prefix,bytes,to);
        if(!sv_font_measure(font,prefix,12,scale,&end,&measured_height,false)) return false;
        SDL_FRect selected={start+begin,input.y+5*scale,end-begin,input.h-10*scale};
        SDL_FRect clipped;
        if(SDL_GetRectIntersectionFloat(&selected,&input,&clipped) &&
            !fill(renderer,clipped,(SDL_Color){62,57,38,255})) return false;
    }
    return text(renderer,font,display,start,input,12,scale,(SDL_Color){239,234,223,255}) &&
        fill(renderer,(SDL_FRect){start+caret,input.y+8*scale,caret_width,input.h-16*scale},title_colour);
}

static bool draw_quantity(SvNativeItemSelector *native, SvApp *app, SvAppView view,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height)
{
    SvQuantity quantity = sv_app_quantity_view(app, view.generation);
    const SvItemSelectorView *selector = &view.item_selector;
    float w = SDL_min(width - 24 * scale, 286 * scale), h = 200 * scale;
    if (w < 180*scale || h > height - 24*scale) return true;
    SDL_FRect b = {(width-w)/2,(height-h)/2,w,h};
    SDL_FRect title = {b.x+11*scale,b.y,b.w-50*scale,34*scale};
    SDL_FRect body = {b.x+13*scale,b.y+42*scale,b.w-26*scale,24*scale};
    SDL_FRect input = {body.x,b.y+88*scale,body.w,30*scale};
    SDL_FRect footer = {b.x+scale,b.y+h-43*scale,b.w-2*scale,42*scale};
    native->panel = b;
    native->close = (SDL_FRect){b.x+w-34*scale,b.y+scale,33*scale,33*scale};
    native->yes = (SDL_FRect){b.x+w-92*scale,footer.y+7*scale,82*scale,28*scale};
    native->no = (SDL_FRect){native->yes.x-89*scale,native->yes.y,82*scale,28*scale};
    native->valid = true;
    SDL_FPoint mouse = pointer(renderer);
    bool gold = quantity.maximum == -1;
    char available[64] = "";
    if(gold && sv_hud_has(&view.hud,SV_HUD_CURRENCY))
        snprintf(available,sizeof(available),"Current gold  %d",view.hud.currency.carried);
    else if (selector->quantity_stack > 0)
        snprintf(available,sizeof(available),"Current stack  %d",selector->quantity_stack);
    else if (quantity.maximum >= 0)
        snprintf(available,sizeof(available),"Maximum  %d",(int)quantity.maximum);
    const char *help = selector->hint[0] ? selector->hint : quantity.all_shortcut ?
        (selector->quantity_stack > quantity.maximum && !gold ?
            "a or Space selects the maximum" : "a or Space selects all") : "Enter confirms";
    if (!SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND) ||
        !fill(renderer,(SDL_FRect){0,0,width,height},(SDL_Color){0,2,1,184}) ||
        !sv_hud_modal_frame(renderer,b,scale,34*scale) ||
        !text(renderer,font,selector->quantity_title ? selector->quantity_title : "QUANTITY",
              title.x,title,11,scale,(SDL_Color){229,195,84,255}) ||
        !panel_button(renderer,font,native->close,"×",scale,mouse) ||
        !text(renderer,font,available,body.x,body,11,scale,quiet_colour)) return false;
    body.y += 21*scale;
    if (!text(renderer,font,selector->prompt[0] ? selector->prompt : "How many items?",
              body.x,body,12,scale,(SDL_Color){196,197,186,255}) ||
        !fill(renderer,input,(SDL_Color){2,4,2,255}) ||
        !outline(renderer,input,(SDL_Color){128,102,49,255}) ||
        !fill(renderer,footer,(SDL_Color){7,9,7,255}) ||
        !fill(renderer,(SDL_FRect){footer.x,footer.y,footer.w,scale},(SDL_Color){78,66,40,255}) ||
        !button(renderer,font,native->no,"Cancel",scale,true) ||
        !button(renderer,font,native->yes,selector->quantity_accept ? selector->quantity_accept : "OK",scale,true))
        return false;
    SDL_FRect instruction = {body.x,b.y+121*scale,body.w,31*scale};
    if (!text(renderer,font,help,instruction.x,instruction,11,scale,quiet_colour)) return false;

    const SvTextField *field = &quantity.field;
    return draw_action_text(renderer,font,input,field->bytes,field->length,field->cursor,field->anchor,scale);
}

static bool action_button(SDL_Renderer *renderer, SvFont *font, SDL_FRect box,
    const char *label, float scale, SDL_FPoint mouse, bool danger)
{
    bool hover=hit(box,mouse.x,mouse.y);
    SDL_Color border=hover ? (SDL_Color){161,129,62,255} : (SDL_Color){101,83,45,255};
    SDL_Color ink=hover ? (SDL_Color){240,211,109,255} : (SDL_Color){211,201,177,255};
    if(danger) {
        border=hover ? (SDL_Color){188,82,69,255} : (SDL_Color){118,55,47,255};
        ink=hover ? (SDL_Color){255,148,136,255} : (SDL_Color){238,106,95,255};
    }
    sv_cursor_interactive(renderer,box);
    return fill(renderer,box,(SDL_Color){17,19,14,255}) &&
        outline(renderer,box,border) &&
        text(renderer,font,label,-1,box,11,scale,ink);
}

static bool draw_inscription(SvNativeItemSelector *native, const SvItems *items, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height)
{
    float w=SDL_min(width-56*scale,480*scale), h=220*scale;
    if(w<220*scale || h>height-24*scale) return true;
    SDL_FRect panel={(width-w)/2,(height-h)/2,w,h};
    SDL_FRect heading={panel.x+12*scale,panel.y+scale,w-57*scale,34*scale};
    SDL_FRect body={panel.x+scale,panel.y+35*scale,w-2*scale,140*scale};
    SDL_FRect label={panel.x+14*scale,panel.y+47*scale,w-28*scale,18*scale};
    SDL_FRect input={label.x,panel.y+72*scale,label.w,30*scale};
    SDL_FRect mode={label.x,panel.y+110*scale,label.w,31*scale};
    SDL_FRect note={label.x,panel.y+147*scale,label.w,19*scale};
    SDL_FRect footer={body.x,panel.y+175*scale,body.w,44*scale};
    native->panel=panel;
    native->close=(SDL_FRect){panel.x+w-35*scale,panel.y+scale,34*scale,33*scale};
    native->yes=(SDL_FRect){panel.x+w-92*scale,footer.y+8*scale,82*scale,28*scale};
    native->no=(SDL_FRect){native->yes.x-89*scale,native->yes.y,82*scale,28*scale};
    native->inscription_mode=mode;
    native->valid=true;

    char title[sizeof("INSCRIBE · ")+SV_ITEM_NAME]="INSCRIBE";
    const SvItem *item=sv_items_find(items,selector->inscription_slot);
    if(item) {
        SvMessage source={0};
        source.length=strlen(item->name);
        memcpy(source.bytes,item->name,source.length);
        SvMessageText name=sv_message_text(&source);
        snprintf(title,sizeof(title),"INSCRIBE · %s",name.text);
    }
    bool append=selector->inscription_append;
    SDL_FPoint mouse=pointer(renderer);
    SDL_Color gold={229,195,84,255};
    SDL_FRect check={mode.x+8*scale,mode.y+8*scale,14*scale,14*scale};
    SDL_FRect mode_label={mode.x+31*scale,mode.y,mode.w-100*scale,mode.h};
    SDL_FRect mode_value={mode.x+mode.w-63*scale,mode.y,55*scale,mode.h};
    const char *help=selector->hint[0] ? selector->hint : append ?
        "The entered text is appended to the current inscription." :
        "Unchecked replaces the complete current inscription.";
    sv_cursor_interactive(renderer,mode);
    if(!SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND) ||
       !fill(renderer,(SDL_FRect){0,0,width,height},(SDL_Color){0,2,1,184}) ||
       !sv_hud_modal_frame(renderer,panel,scale,35*scale) ||
       !text(renderer,font,title,heading.x,heading,11,scale,gold) ||
       !panel_button(renderer,font,native->close,"×",scale,mouse) ||
       !fill(renderer,body,(SDL_Color){9,12,9,255}) ||
       !text(renderer,font,"Inscription",label.x,label,12,scale,(SDL_Color){168,169,159,255}) ||
       !fill(renderer,input,(SDL_Color){2,4,2,255}) ||
       !outline(renderer,input,(SDL_Color){161,129,62,255}) ||
       !fill(renderer,mode,(SDL_Color){7,9,7,255}) ||
       !outline(renderer,mode,hit(mode,mouse.x,mouse.y) ? (SDL_Color){117,91,44,255} : (SDL_Color){57,50,31,255}) ||
       !fill(renderer,check,append ? (SDL_Color){181,145,66,255} : (SDL_Color){255,255,255,255}) ||
       !outline(renderer,check,(SDL_Color){118,118,118,255}) ||
       !text(renderer,font,"Add to existing inscription",mode_label.x,mode_label,12,scale,(SDL_Color){194,192,181,255}) ||
       !text(renderer,font,append ? "ADD" : "REPLACE",-1,mode_value,10,scale,gold) ||
       !text(renderer,font,help,note.x,note,10,scale,selector->hint[0] ? gold : (SDL_Color){115,121,112,255}) ||
       !fill(renderer,footer,(SDL_Color){7,9,7,255}) ||
       !fill(renderer,(SDL_FRect){footer.x,footer.y,footer.w,scale},(SDL_Color){78,66,40,255}) ||
       !action_button(renderer,font,native->no,"Cancel",scale,mouse,false) ||
       !action_button(renderer,font,native->yes,"Apply",scale,mouse,false)) return false;
    if(append) {
        SDL_FPoint tick[]={{check.x+3*scale,check.y+7*scale},{check.x+6*scale,check.y+10*scale},
            {check.x+11*scale,check.y+4*scale}};
        if(!SDL_SetRenderDrawColor(renderer,17,19,14,255) || !SDL_RenderLines(renderer,tick,3)) return false;
    }
    return draw_action_text(renderer,font,input,selector->text,selector->length,selector->cursor,selector->anchor,scale);
}

static SvMessageText item_prompt_text(const char *text)
{
    SvMessage source = {.length = SDL_min(strlen(text), SV_MESSAGE_BYTES - 1)};
    memcpy(source.bytes, text, source.length);
    return sv_message_text(&source);
}

/* Store the wrapped lines consecutively as NUL-terminated strings. */
static int wrap_item_prompt(SvFont *font, const char *prompt, float points, float scale,
    float width, char lines[2 * SV_MESSAGE_BYTES])
{
    int cell, height;
    if (!sv_font_measure(font, "M", points, scale, &cell, &height, false)) return -1;
    size_t columns = SDL_max(1, (int)(width / SDL_max(1, cell)));
    int count = 0;
    while (*prompt) {
        size_t length = SDL_min(strlen(prompt), columns);
        int pixels;
        for (;;) {
            memcpy(lines, prompt, length);
            lines[length] = 0;
            if (!sv_font_measure(font, lines, points, scale, &pixels, &height, false)) return -1;
            if (pixels <= width || length == 1) break;
            --length;
        }
        if (prompt[length] && prompt[length] != ' ') {
            size_t word = length;
            while (word && prompt[word - 1] != ' ') --word;
            if (word > 1) length = word - 1;
        }
        lines[length] = 0;
        lines += length + 1;
        prompt += length;
        while (*prompt == ' ') ++prompt;
        ++count;
    }
    return count;
}

static bool draw_prompt_lines(SDL_Renderer *renderer, SvFont *font, const char *line, int count,
    SDL_FRect bounds, float points, float scale, SDL_Color colour)
{
    for (int i = 0; i < count; ++i) {
        if (!text(renderer, font, line, bounds.x, bounds, points, scale, colour)) return false;
        line += strlen(line) + 1;
        bounds.y += bounds.h;
    }
    return true;
}

static bool item_dialog_frame(SDL_Renderer *renderer, SDL_FRect panel, int width, int height,
    float header, float scale)
{
    return SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) &&
        fill(renderer, (SDL_FRect){0,0,width,height}, (SDL_Color){0,2,1,184}) &&
        sv_hud_modal_frame(renderer, panel, scale, header);
}

static bool item_dialog_footer(SDL_Renderer *renderer, SDL_FRect footer, float scale)
{
    return fill(renderer, footer, (SDL_Color){7,9,7,255}) &&
        fill(renderer, (SDL_FRect){footer.x,footer.y,footer.w,scale}, (SDL_Color){78,66,40,255});
}

static bool draw_item_confirmation(SvNativeItemSelector *native, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height)
{
    float w = SDL_min(width - 40 * scale, 286 * scale);
    if (w < 196 * scale) return true;
    SvMessageText prompt = item_prompt_text(selector->prompt);
    char lines[2 * SV_MESSAGE_BYTES];
    int count = wrap_item_prompt(font, prompt.text, 12, scale, w - 28 * scale, lines);
    if (count < 0) return false;

    float header = 34 * scale, line_height = 18 * scale, footer_height = 43 * scale;
    float h = header + count * line_height + 45 * scale + footer_height;
    if (h > height - 24 * scale) return true;
    SDL_FRect panel = {(width - w)/2, (height - h)/2, w, h};
    SDL_FRect title = {panel.x + 11*scale, panel.y, w - 50*scale, header};
    SDL_FRect question = {panel.x + 14*scale, panel.y + header + 10*scale, w - 28*scale, line_height};
    SDL_FRect help = {question.x, question.y + count*line_height + 5*scale, question.w, 20*scale};
    SDL_FRect footer = {panel.x+scale, panel.y+h-footer_height, w-2*scale, footer_height-scale};
    native->panel = panel;
    native->close = (SDL_FRect){panel.x+w-34*scale,panel.y+scale,33*scale,33*scale};
    native->yes = (SDL_FRect){panel.x+w-92*scale,footer.y+7*scale,82*scale,28*scale};
    native->no = (SDL_FRect){native->yes.x-89*scale,native->yes.y,82*scale,28*scale};
    native->valid = true;

    bool destroy = selector->destroy_confirm;
    SDL_FPoint mouse = pointer(renderer);
    return item_dialog_frame(renderer,panel,width,height,header,scale) &&
        text(renderer,font,destroy ? "DESTROY ITEM" : "VERIFY ITEM",title.x,title,11,scale,
            (SDL_Color){229,195,84,255}) &&
        panel_button(renderer,font,native->close,"×",scale,mouse) &&
        draw_prompt_lines(renderer,font,lines,count,question,12,scale,(SDL_Color){211,209,196,255}) &&
        text(renderer,font,"Y confirms · Enter or Esc cancels",help.x,help,10,scale,quiet_colour) &&
        item_dialog_footer(renderer,footer,scale) &&
        action_button(renderer,font,native->no,"Cancel",scale,mouse,false) &&
        action_button(renderer,font,native->yes,destroy ? "Destroy" : "Confirm",scale,mouse,destroy);
}

static bool draw_selector_sources(SvNativeItemSelector *native, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, SDL_FRect strip, float scale, SDL_FPoint mouse)
{
    static const char *names[] = {"Inventory", "Equipment", "Bags"};
    unsigned tabs = 0;
    for (size_t i = 0; i < SDL_arraysize(selector_sources); ++i)
        if (selector->sources & selector_sources[i]) ++tabs;
    if (!tabs) return true;
    float x = strip.x, w = strip.w / tabs;
    for (size_t i = 0; i < SDL_arraysize(selector_sources); ++i) {
        if (!(selector->sources & selector_sources[i])) continue;
        SDL_FRect tab = {x,strip.y,w,strip.h};
        native->sources[i] = tab;
        bool current = selector->source == selector_sources[i];
        bool hover = !selector->answer_waiting && hit(tab,mouse.x,mouse.y);
        SDL_Color background = current ? (SDL_Color){29,32,22,255} :
            hover ? (SDL_Color){22,25,18,255} : (SDL_Color){8,13,10,255};
        SDL_Color ink = current || hover ? (SDL_Color){235,207,96,255} : quiet_colour;
        if (!selector->answer_waiting) sv_cursor_interactive(renderer, tab);
        if (!fill(renderer,tab,background) ||
            !fill(renderer,(SDL_FRect){x+w-scale,tab.y,scale,tab.h},(SDL_Color){44,47,35,255}) ||
            !text(renderer,font,names[i],-1,tab,12,scale,ink) ||
            (current && !fill(renderer,(SDL_FRect){x,tab.y+tab.h-2*scale,w,2*scale},ink))) return false;
        x += w;
    }
    return true;
}

static bool draw_picker(SvNativeItemSelector *native, SvApp *app, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height)
{
    float w = SDL_min(width - 32*scale,620*scale);
    if (w < 220*scale) return true;
    char lines[2 * SV_MESSAGE_BYTES];
    SvMessageText title = item_prompt_text(selector->prompt);
    int line_count = wrap_item_prompt(font,title.text,13,scale,w-60*scale,lines);
    if (line_count < 0) return false;
    float heading = SDL_max(38.f,18.f*line_count+12)*scale;
    float footer_height = 28*scale, row_height = 26*scale, gutter = 4*scale;
    float max_height = SDL_min(height - 32*scale,680*scale);

    bool containers = selector->phase == SV_ITEM_SELECT_BAGS;
    bool listed = selector->show_list || containers;
    int slots[SV_ITEM_SLOT_COUNT], base = 0;
    int count = listed ? selector_rows(app,*selector,slots,&base) : 0;
    float tabs_height = selector->sources ? 34*scale : 0;
    float path_height = selector->sources ? 25*scale : 0;
    float list_space = max_height - heading - tabs_height - path_height - footer_height - 2*gutter;
    if (list_space < row_height) return true;
    int visible = SDL_min(count,(int)(list_space/row_height));
    native->first = SDL_clamp(native->first,0,count-visible);
    if (native->focus != selector->focus_slot) {
        native->focus = selector->focus_slot;
        for (int i = 0; i < count; ++i) if (slots[i] == native->focus) {
            if (i < native->first) native->first = i;
            if (i >= native->first+visible) native->first = i-visible+1;
            break;
        }
    }

    float list_height = SDL_clamp(visible*row_height,
        SDL_min((listed ? 172 : 26)*scale,list_space),list_space);
    float h = heading+tabs_height+path_height+list_height+2*gutter+footer_height;
    SDL_FRect panel = {(width-w)/2,(height-h)/2,w,h};
    SDL_FRect heading_box = {panel.x+12*scale,panel.y+(heading-line_count*18*scale)/2,
        w-60*scale,18*scale};
    SDL_FRect tabs = {panel.x+scale,panel.y+heading,w-2*scale,tabs_height};
    SDL_FRect path = {tabs.x,tabs.y+tabs.h,tabs.w,path_height};
    SDL_FRect list = {path.x,path.y+path.h,path.w,list_height+2*gutter};
    SDL_FRect footer = {tabs.x,list.y+list.h,tabs.w,footer_height-scale};
    native->panel = panel;
    native->close = (SDL_FRect){panel.x+w-43*scale,panel.y+scale,42*scale,heading-scale};
    native->valid = true;

    SDL_FPoint mouse = pointer(renderer);
    SDL_Color rule = {76,66,31,255};
    if (!item_dialog_frame(renderer,panel,width,height,heading,scale) ||
        !draw_prompt_lines(renderer,font,lines,line_count,heading_box,13,scale,(SDL_Color){240,214,79,255}) ||
        !panel_button(renderer,font,native->close,"×",scale,mouse) ||
        !draw_selector_sources(native,selector,renderer,font,tabs,scale,mouse) ||
        !fill(renderer,list,(SDL_Color){7,11,8,255}) ||
        !item_dialog_footer(renderer,footer,scale)) return false;

    const SvItems *items = sv_app_items(app);
    if (path_height > 0) {
        char label[SV_ITEM_NAME + 32];
        const char *name = selector->source == SV_ITEM_SOURCE_EQUIPMENT ? "Equipment" : "Inventory";
        if (containers) snprintf(label,sizeof(label),"Choose a container");
        else if (selector->source == SV_ITEM_SOURCE_BAG) {
            const SvItem *bag = sv_items_find(items,selector->bag);
            SvMessageText plain = item_prompt_text(bag ? bag->name : "Bag");
            snprintf(label,sizeof(label),"%.*s",SV_ITEM_NAME-1,plain.text);
        } else if (listed) snprintf(label,sizeof(label),"%s · %d eligible",name,count);
        else snprintf(label,sizeof(label),"%s",name);

        SDL_FRect path_label = {path.x+10*scale,path.y,path.w-20*scale,path.h};
        if (!fill(renderer,path,(SDL_Color){11,16,12,255}) ||
            !fill(renderer,(SDL_FRect){path.x,path.y,path.w,scale},rule) ||
            !fill(renderer,(SDL_FRect){path.x,path.y+path.h-scale,path.w,scale},(SDL_Color){32,39,30,255}) ||
            !text(renderer,font,label,path_label.x,path_label,11,scale,quiet_colour)) return false;
    }

    SvItemLists styling = {.show_weights = selector->show_weights, .show_newest = true,
        .page = {.focus = selector->focus_slot}};
    float scroll = count > visible ? 6*scale : 0;
    for (int i = 0; i < visible; ++i) {
        int slot = slots[native->first+i];
        SDL_FRect row = {list.x+gutter,list.y+gutter+i*row_height,list.w-2*gutter-scroll,row_height};
        native->rows[native->row_count++] = (SvItemListRow){.bounds = row,.slot = slot};
        if (!draw_row(&styling,items,app,renderer,font,row,slot,base,scale,!selector->answer_waiting,
                !selector->answer_waiting && hit(row,mouse.x,mouse.y),true)) return false;
    }
    if (scroll) {
        float track = list_height;
        SDL_FRect thumb = {list.x+list.w-gutter-3*scale,list.y+gutter+track*native->first/count,
            3*scale,track*visible/count};
        if (!fill(renderer,thumb,(SDL_Color){109,88,46,255})) return false;
    }
    if (!visible && !selector->answer_waiting) {
        const char *empty = !listed ? "Item list hidden" : containers ? "No containers available" : "No eligible items";
        if (!text(renderer,font,empty,-1,list,12,scale,quiet_colour)) return false;
    }

    char help[128] = "";
    unsigned pack_and_equipment = SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_EQUIPMENT;
    if (containers) snprintf(help,sizeof(help),"Letter or click opens a container");
    else if (selector->source == SV_ITEM_SOURCE_BAG) {
        if (selector->sources != SV_ITEM_SOURCE_BAG) snprintf(help,sizeof(help),"Backspace: previous source");
    } else {
        if ((selector->sources & pack_and_equipment) == pack_and_equipment)
            snprintf(help,sizeof(help),"/ or Tab: %s",selector->source == SV_ITEM_SOURCE_EQUIPMENT ? "Inventory" : "Equipment");
        if (selector->sources & SV_ITEM_SOURCE_BAG)
            SDL_strlcat(help,help[0] ? "   ! Bags" : "! Bags",sizeof(help));
    }
    if (!listed && !selector->answer_waiting)
        SDL_strlcat(help,help[0] ? "   * Show items" : "* Show items",sizeof(help));
    SDL_FRect hint = {footer.x+9*scale,footer.y,footer.w-18*scale,footer.h};
    return text(renderer,font,selector->hint[0] ? selector->hint : help,hint.x,hint,11,scale,quiet_colour);
}

static bool draw_item_name_query(SvNativeItemSelector *native, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height)
{
    float w = SDL_min(width-40*scale,360*scale), h = 136*scale, header = 34*scale;
    if (w < 196*scale || h > height-24*scale) return true;
    SDL_FRect panel = {(width-w)/2,(height-h)/2,w,h};
    SDL_FRect title = {panel.x+11*scale,panel.y,w-50*scale,header};
    SDL_FRect input = {panel.x+13*scale,panel.y+44*scale,w-26*scale,30*scale};
    SDL_FRect hint = {input.x,input.y+input.h,input.w,18*scale};
    SDL_FRect footer = {panel.x+scale,panel.y+h-43*scale,w-2*scale,42*scale};
    native->panel = panel;
    native->close = (SDL_FRect){panel.x+w-34*scale,panel.y+scale,33*scale,33*scale};
    native->yes = (SDL_FRect){panel.x+w-92*scale,footer.y+7*scale,82*scale,28*scale};
    native->no = (SDL_FRect){native->yes.x-89*scale,native->yes.y,82*scale,28*scale};
    native->valid = true;
    SDL_FPoint mouse = pointer(renderer);
    if (!item_dialog_frame(renderer,panel,width,height,header,scale) ||
        !text(renderer,font,selector->prompt,title.x,title,11,scale,(SDL_Color){229,195,84,255}) ||
        !panel_button(renderer,font,native->close,"×",scale,mouse) ||
        !fill(renderer,input,(SDL_Color){2,4,2,255}) ||
        !outline(renderer,input,(SDL_Color){161,129,62,255}) ||
        !item_dialog_footer(renderer,footer,scale) ||
        !action_button(renderer,font,native->no,"Cancel",scale,mouse,false) ||
        !action_button(renderer,font,native->yes,"OK",scale,mouse,false) ||
        !text(renderer,font,selector->hint,hint.x,hint,11,scale,quiet_colour)) return false;
    return draw_action_text(renderer,font,input,selector->text,selector->length,
        SDL_min(selector->cursor,selector->length),SDL_min(selector->anchor,selector->length),scale);
}

bool sv_item_selector_draw(SvNativeItemSelector *native, SvApp *app, SvAppView view,
                           SDL_Renderer *renderer, SvFont *font, float scale)
{
    SvItemSelectorView selector = view.item_selector;
    if (native->generation != view.generation || native->phase != selector.phase ||
        native->sequence != selector.sequence || native->bag != selector.bag || native->current != selector.source ||
        native->quantity != view.quantity_active) {
        *native = (SvNativeItemSelector){.generation = view.generation, .phase = selector.phase,
            .sequence = selector.sequence, .bag = selector.bag, .current = selector.source, .focus = -1,
            .quantity = view.quantity_active};
    }
    native->valid = false;
    native->row_count = 0;
    native->item_revision = sv_items_revision(sv_app_items(app));
    native->close = native->yes = native->no = native->inscription_mode = (SDL_FRect){0};
    memset(native->sources, 0, sizeof(native->sources));
    if ((selector.phase == SV_ITEM_SELECT_CLOSED && !view.quantity_active) || view.paused || view.request.pending ||
        view.temporary.document_open) return true;

    int width, height;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) return false;
    if (view.quantity_active) return draw_quantity(native,app,view,renderer,font,scale,width,height);
    if (selector.inscription) return draw_inscription(native,sv_app_items(app),&selector,renderer,font,scale,width,height);
    if (selector.phase == SV_ITEM_SELECT_VERIFY) return draw_item_confirmation(native,&selector,renderer,font,scale,width,height);
    if (selector.phase == SV_ITEM_SELECT_NAME) return draw_item_name_query(native,&selector,renderer,font,scale,width,height);
    return draw_picker(native,app,&selector,renderer,font,scale,width,height);
}

bool sv_item_selector_pointer(SvNativeItemSelector *native, SvApp *app, SvAppView view,
                              SDL_Renderer *renderer, const SDL_Event *event)
{
    if ((view.item_selector.phase == SV_ITEM_SELECT_CLOSED && !view.quantity_active) || view.paused || view.request.pending ||
        view.temporary.document_open) return false;
    if (event->type == SDL_EVENT_MOUSE_MOTION || event->type == SDL_EVENT_MOUSE_BUTTON_UP) return true;
    if (event->type != SDL_EVENT_MOUSE_WHEEL && event->type != SDL_EVENT_MOUSE_BUTTON_DOWN) return false;
    if (!native->valid || native->quantity != view.quantity_active ||
        native->generation != view.generation || native->phase != view.item_selector.phase ||
        native->sequence != view.item_selector.sequence || native->current != view.item_selector.source ||
        native->bag != view.item_selector.bag ||
        view.item_selector.answer_waiting) return true;
    if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        native->first = SDL_max(0, native->first - (int)(3 * event->wheel.y));
        return true;
    }
    float density = SDL_GetWindowPixelDensity(SDL_GetRenderWindow(renderer));
    float x = event->button.x * density, y = event->button.y * density;
    bool outside = !hit(native->panel,x,y), left = event->button.button == SDL_BUTTON_LEFT;
    if (view.quantity_active) {
        bool cancel = outside || (left && (hit(native->close,x,y) || hit(native->no,x,y)));
        if (cancel || (left && hit(native->yes,x,y))) {
            SvEditKey edit = cancel ? SV_EDIT_CANCEL : SV_EDIT_ACCEPT;
            if (native->phase == SV_ITEM_SELECT_NAME)
                (void)sv_app_item_selector_edit(app,view.generation,edit);
            else (void)sv_app_quantity_edit(app,view.generation,edit);
        }
        return true;
    }
    if (view.item_selector.inscription) {
        if (outside || (left && (hit(native->close,x,y) || hit(native->no,x,y))))
            (void)sv_app_item_selector_edit(app,view.generation,SV_EDIT_CANCEL);
        else if (left && hit(native->yes,x,y))
            (void)sv_app_item_selector_edit(app,view.generation,SV_EDIT_ACCEPT);
        else if (left && hit(native->inscription_mode,x,y))
            (void)sv_app_item_inscription_toggle(app,view.generation);
        return true;
    }
    if (outside || (left && (hit(native->close, x, y) ||
            (native->phase == SV_ITEM_SELECT_NAME && hit(native->no, x, y))))) {
        const unsigned char escape = 27;
        (void)sv_app_physical(app, view.generation, &escape, 1);
    } else if (!left) return true;
    else if (hit(native->yes, x, y) || hit(native->no, x, y)) {
        if (native->phase==SV_ITEM_SELECT_NAME)
            (void)sv_app_item_selector_edit(app,view.generation,SV_EDIT_ACCEPT);
        else (void)sv_app_item_selector_confirm(app, view.generation, hit(native->yes, x, y));
    }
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
