#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "ui/item-lists.h"
#include "ui/store-menu.h"
#include "input/menu-key.h"
#include "session/items.h"
#include "session/map-effects.h"
#include "ui/cursor.h"
#include "ui/hud.h"
#include "ui/frame.h"
#include "ui/message-text.h"
#include "messages/colours.h"
#include <stdio.h>
#include <string.h>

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
                      const char *value, SDL_FRect box, float points, float scale)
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
            if (!sv_font_measure(font, run, points, scale, &width, &height, false) ||
                !text(renderer, font, run, x, box, points, scale, item_colour(app, (int)colour))) return false;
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
    items->store_focus = items->store_visit && kind != SV_ITEM_LIST_CLOSED;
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
    items->store_focus = items->store_visit && items->page.kind != SV_ITEM_LIST_CLOSED;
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
    uint64_t visit=view.temporary.store_open?view.temporary.store_sequence:0;
    if (items->store_visit!=visit) {
        sv_item_lists_open(items,SV_ITEM_LIST_CLOSED);
        items->parent=(SvItemListPage){0};
        items->store_visit=visit;
        items->bag=-1;
    }
    if (!view.temporary.store_open) items->store_list_sequence=view.store_list_sequence;
    if (view.temporary.store_open && items->store_list_sequence!=view.store_list_sequence) {
        items->store_list_sequence=view.store_list_sequence;
        items->parent=(SvItemListPage){0};
        sv_item_lists_open(items,view.store_list_key=='i'?SV_ITEM_LIST_INVENTORY:
            view.store_list_key=='e'?SV_ITEM_LIST_EQUIPMENT:SV_ITEM_LIST_BROWSE);
    }
    if (items->page.kind == SV_ITEM_LIST_BAG &&
        items->bag_generation != sv_items_bag_generation(sv_app_items(app), items->bag)) close_page(items);
    if (view.item_browse_sequence && items->browse_sequence != view.item_browse_sequence) {
        items->browse_sequence = view.item_browse_sequence;
        if (sv_items_bag_capacity(sv_app_items(app),view.item_browse_bag))
            open_bag(items,sv_app_items(app),view.item_browse_bag);
    }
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
    if (lists->page.kind == SV_ITEM_LIST_BROWSE) return SV_ITEM_TOTAL;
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

unsigned sv_item_list_slots(SvItemLists *lists, const SvItems *items, int available[SV_ITEM_TOTAL])
{
    int base;
    int length = slots(lists, items, &base);
    unsigned count = 0;
    for (int i = 0; i < length; ++i) {
        int slot = base + i;
        const SvItem *item=sv_items_find(items,slot);
        if (lists->page.kind == SV_ITEM_LIST_BROWSE && !sv_items_bag_capacity(items, slot) &&
            (lists->store_visit||!item||item->tval!=TV_BOOK)) continue;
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

static void item_frame_outline(SDL_FPoint outline[ITEM_FRAME_POINTS], SDL_FRect row, float scale)
{
    float left = SDL_floorf(row.x);
    float top = SDL_floorf(row.y);
    float right = SDL_floorf(row.x + row.w) - 1;
    float bottom = SDL_floorf(row.y + row.h) - 1;
    float corner = SDL_clamp(SDL_roundf(6 * scale), 0.f, SDL_max(0.f, SDL_min(right-left, bottom-top)/2));
    const SDL_FPoint points[ITEM_FRAME_POINTS] = {
        {left + corner, top}, {right - corner, top},
        {right, top + corner}, {right, bottom - corner},
        {right - corner, bottom}, {left + corner, bottom},
        {left, bottom - corner}, {left, top + corner},
        {left + corner, top}
    };
    memcpy(outline, points, sizeof(points));
}

static bool newest_frame(SDL_Renderer *renderer, SDL_FRect row, float scale, SDL_Color border)
{
    SDL_FPoint outline[ITEM_FRAME_POINTS];
    item_frame_outline(outline, row, scale);
    float gap = SDL_max(1.f, SDL_roundf(3 * scale));
    if (!SDL_SetRenderDrawColor(renderer, border.r, border.g, border.b, border.a)) return false;
    for (size_t i = 0; i + 1 < SDL_arraysize(outline); ++i) {
        SDL_FPoint a = outline[i], b = outline[i + 1];
        float dx = b.x - a.x, dy = b.y - a.y;
        float length = SDL_sqrtf(dx * dx + dy * dy);
        if (length <= 0) continue;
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

static bool dialog_close(SDL_Renderer *renderer, SvFont *font, SDL_FRect box,
    float scale, SDL_FPoint mouse, const SvGameplayDialogsUi *ui)
{
    sv_cursor_interactive(renderer, box);
    const SvUiPaint *paint = hit(box, mouse.x, mouse.y) ? &ui->close.hover : &ui->close.normal;
    return sv_ui_fill(renderer, box, paint->background) &&
        sv_ui_fill(renderer, (SDL_FRect){box.x, box.y, scale, box.h}, paint->border) &&
        text(renderer, font, "×", -1, box, ui->close_size, scale, paint->text);
}

static bool list_header_button(SDL_Renderer *renderer, SvFont *font, SDL_FRect bounds,
    const char *label, float scale, SDL_FPoint mouse, const SvItemListUi *ui)
{
    const SvUiPaint *paint = hit(bounds, mouse.x, mouse.y) ?
        &ui->header_button.hover : &ui->header_button.normal;
    sv_cursor_interactive(renderer, bounds);
    return sv_ui_fill(renderer, bounds, paint->background) &&
        sv_ui_fill(renderer, (SDL_FRect){bounds.x, bounds.y, scale, bounds.h}, paint->border) &&
        text(renderer, font, label, -1, bounds, ui->header_button_size, scale, paint->text);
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
                     bool enabled, bool hover, bool picker, const SvItemListUi *ui)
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
    if(lists->page.kind==SV_ITEM_LIST_BROWSE&&equipment)label[0]=(char)('A'+slot-SV_ITEM_EQUIPMENT);
    char bag[24] = "", load[32] = "";
    if (capacity) snprintf(bag, sizeof(bag), "%u / %u", used, capacity);
    if (lists->show_weights && total && lists->page.kind != SV_ITEM_LIST_BROWSE)
        sv_item_list_weight_label(load, sizeof(load), total);
    if (enabled) sv_cursor_interactive(renderer, row);
    bool icon = item && (item->tval || equipment);
    float icon_width = (picker ? 28 : ui->icon_column) * scale;
    float key_width = (picker ? 30 : ui->key_column) * scale;
    float tail = (lists->show_weights || capacity ? (picker ? 78 : ui->value_column) : 0) * scale;
    float inset = (picker ? 6 : ui->name_inset) * scale;
    float extra = bag[0] && load[0] ? (picker ? 55 : ui->extra_value_column) * scale : 0;
    SDL_FRect label_box = {row.x + (picker ? 0 : icon_width), row.y, key_width, row.h};
    SDL_FRect name_box = {row.x + icon_width + key_width + inset, row.y,
        row.w - icon_width - key_width - tail - extra - 10*scale, row.h};
    SDL_FRect bag_box = {row.x + row.w - tail - extra, row.y,
        extra ? extra : tail, row.h};
    SDL_FRect weight_box = {row.x + row.w - tail, row.y, tail - 6*scale, row.h};
    const SvUiPaint *paint = selected ? &ui->row.keyboard_focus : hover ? &ui->row.hover : enabled ? &ui->row.normal : &ui->row.disabled;
    SDL_Color subdued = paint->text;
    int key_size = picker ? 11 : ui->key_size, name_size = picker ? 12 : ui->name_size;
    int value_size = picker ? 11 : ui->value_size, detail_size = picker ? 10 : ui->detail_size;
    SDL_Color colour = item && item->tval ? (capacity ? sv_item_list_container_colour(app,item) : item_ink(app,item)) : subdued;
    float icon_size = SDL_min(row.h, (picker ? 17 : ui->icon_size) * scale);
    SDL_FRect glyph = {row.x + (picker ? key_width : 0) + (icon_width-icon_size)/2,
        row.y+(row.h-icon_size)/2, icon_size, icon_size};
    bool ok = sv_ui_fill(renderer, row, paint->background) &&
        sv_ui_fill(renderer, (SDL_FRect){row.x,row.y+row.h-1,row.w,1},ui->grid) &&
        sv_ui_fill(renderer, (SDL_FRect){row.x+(picker ? key_width : icon_width),row.y,1,row.h},ui->divider) &&
        sv_ui_fill(renderer, (SDL_FRect){row.x+icon_width+key_width,row.y,1,row.h},ui->divider) &&
        (!tail || sv_ui_fill(renderer, (SDL_FRect){bag_box.x,row.y,1,row.h},ui->divider)) &&
        (!paint->border.a || sv_ui_outline(renderer, row, paint->border)) &&
        (!selected || sv_ui_fill(renderer,(SDL_FRect){row.x,row.y,3*scale,row.h},ui->accent));
    if (!ok) return false;
    if (icon && !sv_hud_icon_draw(renderer, equipment ? sv_equipment_slot_icon(slot-SV_ITEM_EQUIPMENT,item) :
        sv_item_list_icon(item), glyph, colour)) return false;
    if (!text(renderer, font, label, -1, label_box, key_size, scale, browse || picker ? ui->warm : subdued) ||
        !(capacity || !item || !item->tval || item->unavailable ?
          text(renderer, font, name, name_box.x, name_box, name_size, scale, colour) :
          sv_item_list_name(app, renderer, font, item, name, name_box, name_size, scale)) ||
        !text(renderer, font, bag, -1, bag_box, detail_size, scale, subdued)) return false;
    int weight_width = 0, weight_height;
    if (load[0] && !sv_font_measure(font, load, value_size, scale, &weight_width, &weight_height, false))
        return false;
    return text(renderer, font, load, weight_box.x+SDL_max(0,weight_box.w-weight_width),
        weight_box, value_size, scale, subdued) && (!newest || newest_frame(renderer, row, scale, ui->newest_border));
}

enum { MENU_ACTION, MENU_OPEN_BAG, MENU_PASTE, MENU_BROWSE_BOOK, MENU_SELL };
static const struct {
    const char *label;
    SvItemAction action;
    bool alternate;
    int kind;
} item_choices[] = {
    {.kind=MENU_SELL},
    {.label="Open contents", .kind=MENU_OPEN_BAG},
    {.label="Browse book", .kind=MENU_BROWSE_BOOK},
    {"Use", SV_ITEM_ACTION_USE_SELECTED, false, MENU_ACTION},
    {"Activate", SV_ITEM_ACTION_ACTIVATE, false, MENU_ACTION},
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
    float pad = menu->inset;
    return (SDL_FRect){menu->bounds.x + pad, menu->bounds.y + pad + (row+1)*menu->row_height,
        menu->bounds.w - 2*pad, menu->row_height};
}

static bool store_menu_current(const SvItemActionMenu *menu,const SvAppView *v)
{
    if (!v->temporary.store_open || !v->store || v->store_stage!=SV_STORE_ROOT ||
        v->store_revision!=menu->store_revision || v->store_chat || v->store_book) return false;
    return !menu->stock || (v->store_input && v->store_input->index==menu->slot &&
        menu->slot>=0 && menu->slot<v->store->stock_num && v->store->stock[menu->slot].present);
}

static void stock_choices(SvItemActionMenu *menu,const SvAppView *v)
{
    const SvStore *st=v->store;
    SvStoreActions a=sv_store_actions(st);
    if (store_can_buy(v,menu->slot)) menu->choices[menu->count++]=a.buy;
    if (a.examine>=0) {
        menu->choices[menu->count++]=a.examine;
        if (st->stock[menu->slot].tval==TV_BOOK && st->actions[a.examine].letter=='x' &&
            store_key_free(st,'X')) menu->choices[menu->count++]=STOCK_INSPECT;
    }
    if (store_key_free(st,'c')) menu->choices[menu->count++]=STOCK_PASTE;
    for (int i=0;i<a.count;++i) {
        int slot=a.services[i];
        if (st->actions[slot].flags&BACT_F_STORE_ITEM) menu->choices[menu->count++]=slot;
    }
    if (a.steal>=0 && (st->actions[a.steal].flags&BACT_F_STORE_ITEM))
        menu->choices[menu->count++]=a.steal;
}

static const char *stock_choice_label(const SvAppView *v,int index,int choice)
{
    if (choice==STOCK_PASTE) return "Paste to chat";
    if (choice==STOCK_INSPECT) return "Examine";
    const SvStoreAction *a=&v->store->actions[choice];
    if (a->bact==BACT_BUY) return store_buy_label(v);
    if (a->bact==BACT_EXAMINE) return v->store->stock[index].tval==TV_BOOK?"Browse book":"Examine";
    if (a->bact==BACT_STEAL) return "Steal";
    return a->name;
}

static bool draw_action_menu(SvItemActionMenu *menu, SvApp *app, SDL_Renderer *renderer,
                             SvFont *font, int width, int height, float scale, SDL_FPoint mouse, const SvItemListUi *ui)
{
    if (!menu->open) return true;
    const SvItems *items = sv_app_items(app);
    SvAppView view=sv_app_view(app);
    bool shopping=view.temporary.store_open;
    const SvItem *item=menu->stock?NULL:menu_item(menu,items);
    if ((!menu->stock && !item) || ((shopping || menu->stock) && !store_menu_current(menu,&view))) {
        menu->open=false;
        return true;
    }
    menu->count=0;
    if (menu->stock) stock_choices(menu,&view);
    else for (unsigned i = 0; i < SDL_arraysize(item_choices); ++i) {
        SvItemAction action = item_choices[i].action;
        if (item_choices[i].kind==MENU_SELL) {
            if (shopping && item->tval!=TV_GOLD && sv_store_actions(view.store).sell>=0)
                menu->choices[menu->count++]=i;
            continue;
        }
        if (shopping && item_choices[i].kind!=MENU_OPEN_BAG &&
            (item_choices[i].kind!=MENU_ACTION || !sv_app_store_allows_item(app,action))) continue;
        bool available = item_choices[i].kind == MENU_OPEN_BAG ? sv_items_bag_capacity(items, menu->slot) != 0 :
            item_choices[i].kind == MENU_BROWSE_BOOK ? item->tval==TV_BOOK&&menu->slot<SV_ITEM_TOTAL :
            item_choices[i].kind == MENU_PASTE || sv_app_item_action_available(app, action, menu->slot,
                item_choices[i].alternate);
        if (action == SV_ITEM_ACTION_UNINSCRIBE && !item->inscription_length) available = false;
        if (available && menu->count < (int)SDL_arraysize(menu->choices))
            menu->choices[menu->count++] = i;
    }
    if (!menu->count) { menu->open=false; return true; }
    float edge = ui->menu_margin*scale, offset = ui->menu_offset*scale, pad = ui->menu_inset*scale;
    float row = ui->menu_row_height*scale, w = SDL_min(width - 2*edge, ui->menu_width*scale);
    menu->bounds = (SDL_FRect){0};
    if (w <= 2*pad || height < 2*(edge + pad + row)) return true;
    menu->inset = pad;
    menu->row_height = row;
    menu->visible = SDL_clamp((int)((height - 2*edge - 2*pad)/row) - 1, 1, menu->count);
    menu->selected=SDL_clamp(menu->selected,0,SDL_max(0,menu->count-1));
    menu->first = SDL_clamp(menu->first, 0, menu->count - menu->visible);
    float h = (menu->visible + 1)*row + 2*pad;
    float x = menu->anchor.x + offset;
    if (x + w > width - edge) x = menu->anchor.x - offset - w;
    menu->bounds = (SDL_FRect){SDL_max(edge, x), SDL_clamp(menu->anchor.y, edge, height-h-edge), w, h};
    SDL_FRect title = menu_row(menu, -1);
    title.x += 7*scale;
    title.w -= 14*scale;
    if (!sv_ui_surface_with_rim(renderer, menu->bounds, scale, ui->frame.rims)) return false;
    if (menu->stock) {
        const SvStoreItem *row=&view.store->stock[menu->slot];
        SvItem display={.attr=row->attr,.tval=row->tval};
        if (!sv_item_list_name(app,renderer,font,&display,row->name,title,ui->name_size,scale)) return false;
    } else if (!sv_item_list_name(app,renderer,font,item,item->name,title,ui->name_size,scale)) return false;
    for (int i = 0; i < menu->visible; ++i) {
        int choice = menu->choices[menu->first + i];
        SDL_FRect button = menu_row(menu, i);
        bool hover = hit(button, mouse.x, mouse.y);
        bool sell=!menu->stock && item_choices[choice].kind==MENU_SELL;
        bool primary=sell || (menu->stock && choice==sv_store_actions(view.store).buy);
        bool danger=menu->stock?choice==sv_store_actions(view.store).steal:
            item_choices[choice].action==SV_ITEM_ACTION_DESTROY;
        const char *label=menu->stock?stock_choice_label(&view,menu->slot,choice):
            sell?store_sell_label(view.store):item_choices[choice].label;
        const SvUiStyle *style = danger ? &ui->danger_row : &ui->menu_row;
        bool focused=menu->keyboard_selected && menu->selected==menu->first+i;
        const SvUiPaint *paint = hover || (shopping && focused) ? &style->hover :
            focused?&style->keyboard_focus:&style->normal;
        sv_cursor_interactive(renderer, button);
        if ((paint->background.a && !sv_ui_fill(renderer, button, paint->background)) ||
            ((primary || paint->border.a) && !sv_ui_outline(renderer, button, primary?ui->accent:paint->border)) ||
            !text(renderer, font, label, button.x + 7*scale, button,
                ui->key_size, scale, primary?ui->accent:paint->text)) return false;
    }
    return true;
}

bool sv_item_lists_draw(SvItemLists *lists, SvApp *app, SvAppView view, SDL_Renderer *renderer,
                        SvFont *font, const SvHudShortcutLayout *shortcuts, float scale,
                        bool allow_open, bool suspended, const SvItemListUi *ui, const SvHudShortcutsUi *controls)
{
    sv_item_lists_sync(lists, app, view);
    suspended = suspended || view.item_action_pending ||
        view.item_selector.phase != SV_ITEM_SELECT_CLOSED ||
        (view.spells && view.spells->stage != SV_SPELL_CLOSED);
    /* A store owns the table and its hit regions. Only the item action
     * menu floats above the two pages of the shop. */
    if (view.temporary.store_open) {
        int width, height;
        if (suspended || !allow_open) lists->menu.open=false;
        return !lists->menu.open || (SDL_GetCurrentRenderOutputSize(renderer,&width,&height) &&
            draw_action_menu(&lists->menu,app,renderer,font,width,height,scale,pointer(renderer),ui));
    }
    lists->row_count = 0;
    lists->close = lists->back = lists->panel = (SDL_FRect){0};
    lists->layout_valid = true;
    lists->inventory = shortcuts->inventory;
    lists->equipment = shortcuts->equipment;
    lists->game_menu = shortcuts->menu;
    SDL_FPoint mouse = pointer(renderer);
    if (view.active && shortcuts->character.w > 0) {
        bool enabled = allow_open && lists->page.kind == SV_ITEM_LIST_CLOSED;
        const SDL_FRect buttons[SV_HUD_SHORTCUT_COUNT] = {
            [SV_HUD_SHORTCUT_INVENTORY] = lists->inventory,
            [SV_HUD_SHORTCUT_EQUIPMENT] = lists->equipment,
            [SV_HUD_SHORTCUT_MENU] = lists->game_menu
        };
        SvHudShortcut hovered = SV_HUD_SHORTCUT_COUNT;
        for (SvHudShortcut id = SV_HUD_SHORTCUT_INVENTORY; id <= SV_HUD_SHORTCUT_MENU; ++id) {
            SDL_FRect box = buttons[id];
            bool hover = enabled && hit(box, mouse.x, mouse.y);
            if (enabled) sv_cursor_interactive(renderer, box);
            if (hover) hovered = id;
            if (!sv_hud_shortcut_draw(renderer, font, box, shortcuts->scale, id, hover, controls)) return false;
        }
        if (hovered != SV_HUD_SHORTCUT_COUNT &&
            !sv_hud_shortcut_tooltip(renderer, font, buttons[hovered], shortcuts->scale, hovered, &controls->tooltip))
            return false;
    }
    if (suspended || !allow_open) lists->menu.open = false;
    if (suspended || (lists->page.kind == SV_ITEM_LIST_CLOSED && !lists->menu.open)) return true;

    int width, height;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) return false;
    if (lists->page.kind == SV_ITEM_LIST_CLOSED)
        return draw_action_menu(&lists->menu, app, renderer, font, width, height, scale, mouse, ui);
    const SvItems *items = sv_app_items(app);
    int available[SV_ITEM_TOTAL], base;
    unsigned count = sv_item_list_slots(lists, items, available);
    slots(lists, items, &base);
    bool bag_page = lists->page.kind == SV_ITEM_LIST_BAG;
    bool browse_page = lists->page.kind == SV_ITEM_LIST_BROWSE;
    const SvItem *bag_item = bag_page ? sv_items_find(items, lists->bag) : NULL;
    const SvItemListDensity *density = bag_page || browse_page ? &ui->compact : &ui->standard;
    float row_height = density->row_height * scale, pad = ui->margin * scale;
    float w = SDL_min(width - 2*pad, density->width * scale);
    float header = density->header_height * scale, footer = ui->footer_height * scale;
    float summary = bag_item ? ui->summary_height * scale : 0;
    float height_for_rows = height - 2*pad - header - summary - footer;
    if (w < ui->minimum_width * scale || w <= 2*pad || height_for_rows < row_height) return true;
    int shown = SDL_min((int)SDL_arraysize(lists->rows), (int)(height_for_rows / row_height));
    int visible = SDL_min((int)count, shown);
    int body_rows = SDL_min(shown, SDL_max(density->minimum_rows, visible));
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
    float button_width = SDL_min(header, (w-scale)/2);
    lists->close = (SDL_FRect){panel.x + w - button_width, panel.y + scale, button_width - scale, header - scale};
    float lead = pad;
    if (bag_page || (browse_page && lists->parent.kind != SV_ITEM_LIST_CLOSED)) {
        lists->back = (SDL_FRect){panel.x + scale, panel.y + scale, button_width - scale, header - scale};
        lead += button_width;
    }
    char bag_title[SV_ITEM_NAME + 12];
    SvMessageText bag_name = {0};
    const char *title = lists->page.kind == SV_ITEM_LIST_INVENTORY ? "INVENTORY" :
        lists->page.kind == SV_ITEM_LIST_EQUIPMENT ? "EQUIPMENT" : "BROWSE BOOKS / CONTAINERS";
    if (bag_item) {
        SvMessage source = {0};
        source.length = SDL_strlcpy((char *)source.bytes, bag_item->name, sizeof(source.bytes));
        bag_name = sv_message_text(&source);
        snprintf(bag_title, sizeof(bag_title), "BROWSE · %.*s", SV_ITEM_NAME-1, bag_name.text);
        for(char *letter=bag_title;*letter;++letter)
            if(*letter>='a'&&*letter<='z')*letter=(char)SDL_toupper(*letter);
        title = bag_title;
    }
    SDL_FRect heading = {panel.x + lead, panel.y, w - lead - button_width - ui->title_gap*scale, header};
    SDL_FRect count_box = {0};
    bool inventory_page = lists->page.kind == SV_ITEM_LIST_INVENTORY;
    if (inventory_page) {
        const SvInventoryCountUi *count_ui = &ui->inventory_count;
        float right = lists->close.x - count_ui->gap*scale;
        float count_width = SDL_clamp(right-heading.x, 0.f, count_ui->width*scale);
        count_box = (SDL_FRect){right-count_width, heading.y, count_width, heading.h};
        if (count_width > 0) heading.w = SDL_min(heading.w, count_box.x-heading.x);
    }
    SDL_FRect hint = {panel.x + pad, panel.y + h - footer, w - 2*pad, footer};
    SDL_Color backdrop = ui->backdrop;
    backdrop.a = (Uint8)density->dim_opacity;
    if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) ||
        !sv_ui_fill(renderer, (SDL_FRect){0, 0, width, height}, backdrop) ||
        !sv_ui_dialog_frame(renderer, panel, scale, header, &ui->frame) ||
        !text(renderer, font, title, heading.x, heading, density->title_size, scale, ui->title) ||
        !list_header_button(renderer, font, lists->close, "×", scale, mouse, ui) ||
        (lists->back.w && !list_header_button(renderer, font, lists->back, "‹", scale, mouse, ui)))
        return false;
    if (inventory_page) {
        const SvInventoryCountUi *count_ui = &ui->inventory_count;
        char occupied[24];
        snprintf(occupied, sizeof(occupied), "%u / %d", count, SV_ITEM_PACK);
        if (!text(renderer, font, occupied, -1, count_box, count_ui->text_size, scale, count_ui->text))
            return false;
    }
    if (bag_item) {
        const SvBagSummaryUi *summary_ui = &ui->bag_summary;
        unsigned capacity = sv_items_bag_capacity(items, lists->bag), used;
        sv_item_list_bag_info(items, lists->bag, capacity, &used);
        char occupancy[24];
        snprintf(occupancy, sizeof(occupancy), "%u / %u", used, capacity);
        SDL_Color ink = sv_item_list_container_colour(app,bag_item);
        SDL_FRect bar = {lists->body.x, panel.y + header + summary_ui->top*scale, lists->body.w,
            summary-(summary_ui->top+summary_ui->bottom)*scale};
        float icon_size = SDL_clamp(bar.w-summary_ui->icon_inset*scale, 0.f,
            summary_ui->icon_size*scale);
        float name_start = bar.x + summary_ui->name_inset*scale;
        float value_width = SDL_clamp(bar.x+bar.w-name_start-summary_ui->name_gap*scale,
            0.f, summary_ui->value_width*scale);
        SDL_FRect symbol = {bar.x+summary_ui->icon_inset*scale, bar.y+(bar.h-icon_size)/2,
            icon_size, icon_size};
        SDL_FRect label = {name_start, bar.y,
            bar.w-(summary_ui->name_inset+summary_ui->name_gap)*scale-value_width, bar.h};
        SDL_FRect value = {bar.x+bar.w-value_width, bar.y, value_width, bar.h};
        if (!sv_ui_box(renderer,bar,ui->summary.background,ui->summary.border) ||
            !sv_hud_icon_draw(renderer,SV_HUD_ICON_ITEM_BAG,symbol,ink) ||
            !text(renderer,font,bag_name.text,label.x,label,summary_ui->name_size,scale,ink) ||
            !text(renderer,font,occupancy,-1,value,summary_ui->value_size,scale,ui->summary.text)) return false;
    }
    const SvUiPaint *body = count ? &ui->body.normal : &ui->body.disabled;
    SDL_FRect footer_band = {panel.x+scale,hint.y,panel.w-2*scale,hint.h-scale};
    SDL_FRect footer_rule = {footer_band.x,footer_band.y,footer_band.w,scale};
    if (!sv_ui_fill(renderer,lists->body,body->background) ||
        !sv_ui_fill(renderer,footer_band,ui->footer.background) ||
        !sv_ui_fill(renderer,footer_rule,ui->footer.border)) return false;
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
        lists->page.kind == SV_ITEM_LIST_BROWSE ? "a-w Inventory / A-N Equipment / Enter Browse / Esc Back" :
        "x Inspect   s Unstow   Shift + letter: paste   Esc Close";
    if (bag_item && bag_item->sval==SV_SI_SATCHEL)
        hint_text="a Activate   x Inspect   s Unstow   Shift + letter: paste";
    if (view.temporary.store_open) {
        hint_text=bag_page?"S Sell   x Inspect   Esc Back":browse_page?"Enter Open bag   Esc Back":
            "Enter Actions   x Inspect   Esc Back";
        if (view.store_input && view.store_input->notice[0]) hint_text=view.store_input->notice;
    }
    if (view.notice[0]) hint_text=view.notice;
    if (!text(renderer, font, hint_text, hint.x, hint, ui->value_size, scale, ui->footer.text)) return false;
    if (!view.notice[0] && lists->show_weights && total && lists->page.kind != SV_ITEM_LIST_BROWSE) {
        char load[32];
        sv_item_list_weight_label(load, sizeof(load), total);
        SDL_FRect load_box = {hint.x + hint.w - 85 * scale, hint.y, 85 * scale, hint.h};
        if (!text(renderer, font, load, -1, load_box, ui->value_size, scale, ui->warm)) return false;
    }
    if (!count) return sv_ui_outline(renderer, lists->body, body->border) &&
        text(renderer, font, browse_page ? "No books or containers available" : "Empty",
            -1, lists->body, ui->name_size, scale, body->text);
    for (int i = 0; i < visible; ++i) {
        int slot = available[lists->page.first + i];
        SDL_FRect row = {lists->body.x, lists->body.y + i * row_height, lists->body.w, row_height};
        bool enabled = sv_items_bag_capacity(items, slot) || sv_items_find(items, slot);
        const SvItem *item = sv_items_slot(items, slot);
        lists->rows[lists->row_count++] = (SvItemListRow){row, slot, item ? item->revision : 0};
        if (!draw_row(lists, items, app, renderer, font, row, slot, base, scale, enabled,
                enabled && hit(row,mouse.x,mouse.y), false, ui)) return false;
    }
    if (!sv_ui_outline(renderer,lists->body,body->border)) return false;
    if (count > (unsigned)visible) {
        float thumb_height=lists->body.h*visible/count;
        float offset=lists->body.h*lists->page.first/count;
        SDL_FRect thumb={lists->body.x+lists->body.w-4*scale,lists->body.y+offset,3*scale,thumb_height};
        if (!sv_ui_fill(renderer,thumb,ui->scroll_thumb)) return false;
    }
    return draw_action_menu(&lists->menu, app, renderer, font, width, height, scale, mouse, ui);
}

static void browse(SvItemLists *lists)
{
    lists->parent = lists->page;
    sv_item_lists_open(lists, SV_ITEM_LIST_BROWSE);
}

bool sv_item_lists_open_browse(SvItemLists *lists, const SvApp *app)
{
    (void)app;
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
    } else if(!view.temporary.store_open&&!paste&&sv_items_find(state,slot)&&sv_items_find(state,slot)->tval==TV_BOOK&&slot<SV_ITEM_TOTAL){
        lists->page.focus=slot;
        (void)sv_app_spells_browse(app,view.generation,slot);
    } else if (paste && !view.temporary.store_open) {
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
    if ((menu->stock || view.temporary.store_open) && !store_menu_current(menu,&view)) return true;
    if (!menu->stock && !menu_item(menu, sv_app_items(app))) return true;
    for (int i = 0; i < menu->visible; ++i) {
        if (!hit(menu_row(menu, i), x, y)) continue;
        int choice = menu->choices[menu->first + i];
        if (menu->stock) {
            (void)store_stock_command(app,&view,menu->slot,choice);
        } else if (item_choices[choice].kind==MENU_SELL) {
            (void)sv_app_store_sell_at(app,view.generation,menu->store_revision,menu->slot,menu->revision);
        } else if(item_choices[choice].kind==MENU_BROWSE_BOOK){
            lists->page.focus=menu->slot;
            (void)sv_app_spells_browse(app,view.generation,menu->slot);
        }else if (item_choices[choice].kind != MENU_ACTION)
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
        .revision=row.revision, .bag_generation=bag_generation, .store_revision=view.store_revision, .anchor=anchor};
    return true;
}

static void menu_scroll(SvItemActionMenu *menu, float lines)
{
    menu->first = SDL_clamp(menu->first - (int)(3 * lines), 0, menu->count - menu->visible);
    menu->bounds = (SDL_FRect){0};
}

static bool menu_key(SvItemLists *lists,SvApp *app,SvAppView view,const SDL_KeyboardEvent *event)
{
    SvItemActionMenu *menu=&lists->menu;
    if(!menu->open)return false;
    SDL_Keycode key=sv_menu_key(event->key);
    if(key==SDLK_ESCAPE){if(!event->repeat)menu->open=false;return true;}
    if(key==SDLK_UP||key==SDLK_DOWN||key==SDLK_HOME||key==SDLK_END||key==SDLK_TAB){
        if(!menu->count)return true;
        int delta=key==SDLK_UP||(key==SDLK_TAB&&(event->mod&SDL_KMOD_SHIFT))?-1:1;
        menu->selected=key==SDLK_HOME?0:key==SDLK_END?menu->count-1:
            SDL_clamp(menu->selected+delta,0,menu->count-1);
        menu->keyboard_selected=true;
        if(menu->selected<menu->first)menu->first=menu->selected;
        if(menu->selected>=menu->first+menu->visible)menu->first=menu->selected-menu->visible+1;
        return true;
    }
    if(key==SDLK_LEFT||key==SDLK_RIGHT)return true;
    if(key==SDLK_RETURN||key==SDLK_KP_ENTER){
        if(!event->repeat&&menu->count&&menu->bounds.w>0){
            SDL_FRect bounds=menu_row(menu,menu->selected-menu->first);
            (void)menu_click(lists,app,view,bounds.x+bounds.w/2,bounds.y+bounds.h/2);
        }
        return true;
    }
    return false;
}

bool sv_item_lists_menu_event(SvItemLists *lists, SvApp *app, SvAppView view,
                                     SDL_Renderer *renderer, const SDL_Event *event)
{
    SvItemActionMenu *menu = &lists->menu;
    if (view.item_action_pending || view.item_selector.phase != SV_ITEM_SELECT_CLOSED ||
        (view.spells && view.spells->stage != SV_SPELL_CLOSED)) {
        menu->open = false;
        return false;
    }
    if (!menu->open || (!view.temporary.store_open && lists->page.kind != SV_ITEM_LIST_CLOSED)) return false;
    if (event->type==SDL_EVENT_WINDOW_MOUSE_LEAVE) { menu->open=false; return false; }
    if (event->type == SDL_EVENT_KEY_DOWN) {
        (void)menu_key(lists,app,view,&event->key);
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
    int available[SV_ITEM_TOTAL];
    unsigned count = sv_item_list_slots(lists, items, available);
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
    if (action == SV_ITEM_ACTION_ACTIVATE && source == SV_ITEM_SOURCE_BAG) {
        const SvItem *bag=sv_items_find(items,lists->bag);
        if (!bag || bag->sval != SV_SI_SATCHEL) action=SV_ITEM_ACTION_NONE;
    }
    if (view.temporary.store_open) {
        if (kind==SV_ITEM_LIST_BAG && (key=='S' || (key=='s' && !sv_app_store_allows_item(app,action)))) {
            (void)sv_app_store_sell(app,view.generation,lists->bag);
            return;
        }
        if (action && !sv_app_store_allows_item(app,action)) return;
    }
    if (key == 27) close_page(lists);
    else if (kind == SV_ITEM_LIST_BROWSE) {
        int slot = key == '+' ? sv_items_newest(items) : key == 13 ? lists->page.focus :
            key>='A'&&key<'A'+SV_ITEM_TOTAL-SV_ITEM_EQUIPMENT?SV_ITEM_EQUIPMENT+key-'A':key-'a';
        const SvItem *item=sv_items_find(items,slot);
        if (sv_items_bag_capacity(items, slot)||(item&&item->tval==TV_BOOK)) choose(lists, app, view, slot, false);
    } else if (key >= 'A' && key < 'A' + count) choose(lists, app, view, base + key - 'A', true);
    else if (action) (void)sv_app_item_action(app,view.generation,action,key,source,lists->bag);
    else if (key == '+' && kind == SV_ITEM_LIST_INVENTORY) choose(lists, app, view, sv_items_newest(items), true);
    else if (key == 'b' && kind == SV_ITEM_LIST_INVENTORY) browse(lists);
    else if(!view.temporary.store_open&&key==13&&(kind==SV_ITEM_LIST_INVENTORY||kind==SV_ITEM_LIST_EQUIPMENT)&&
        sv_items_find(items,lists->page.focus)&&sv_items_find(items,lists->page.focus)->tval==TV_BOOK)
        choose(lists,app,view,lists->page.focus,false);
    else if (key == 13 && kind == SV_ITEM_LIST_INVENTORY && sv_items_bag_capacity(items, lists->page.focus))
        choose(lists, app, view, lists->page.focus, false);
    else if (key == 13) {
        for (unsigned i=0;i<lists->row_count;++i) if (lists->rows[i].slot==lists->page.focus) {
            SDL_FRect bounds=lists->rows[i].bounds;
            (void)sv_item_lists_open_action(lists,app,view,lists->rows[i],
                (SDL_FPoint){bounds.x+bounds.w/2,bounds.y+bounds.h/2});
            break;
        }
    }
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
                                    lists->page.kind == SV_ITEM_LIST_EQUIPMENT ||
                                    lists->page.kind == SV_ITEM_LIST_BAG))
        (void)sv_item_lists_open_action(lists, app, view, row, point);
    else choose(lists, app, view, row.slot, paste);
    return true;
}

bool sv_item_lists_event(SvItemLists *lists, SvApp *app, SvAppView view, SDL_Renderer *renderer,
                         const SDL_Event *event, bool allow_open, bool suspended)
{
    sv_item_lists_sync(lists, app, view);
    suspended = suspended || view.item_action_pending ||
        view.item_selector.phase != SV_ITEM_SELECT_CLOSED ||
        (view.spells && view.spells->stage != SV_SPELL_CLOSED);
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
        else if (command == 'b') browse(lists);
        else return false;
    } else if (event->type == SDL_EVENT_KEY_DOWN && open) {
        SDL_Keycode key = sv_menu_key(event->key.key);
        if(menu_key(lists,app,view,&event->key))return true;
        unsigned modifiers = event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI);
        if (key == SDLK_ESCAPE && lists->menu.open) {
            lists->menu.open = false;
            return true;
        }
        if (view.temporary.store_open && event->key.repeat &&
            (key==SDLK_ESCAPE || key==SDLK_RETURN || key==SDLK_KP_ENTER)) return true;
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
            if (view.temporary.store_open && !in_menu && lists->menu.open) {
                lists->menu.open=false;
                return true;
            }
            if (!in_menu && lists->panel.w > 0 && !hit(lists->panel,x,y)) {
                if (view.temporary.store_open) {
                    close_page(lists);
                    return true;
                }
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

int sv_item_selector_rows(SvApp *app, SvItemSelectorView selector, int *rows, int *base)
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

bool sv_item_editor_draw(SDL_Renderer *renderer, SvFont *font, SDL_FRect input,
    const char *bytes, size_t length, size_t cursor, size_t anchor, float scale,
    const SvGameplayDialogsUi *ui, SDL_Color ink)
{
    char display[2*SV_TEXT_CAPACITY+1], prefix[2*SV_TEXT_CAPACITY+1];
    editor_utf8(display,bytes,length);
    editor_utf8(prefix,bytes,cursor);
    int caret=0, measured_height;
    if (cursor && !sv_font_measure(font,prefix,ui->body_size,scale,&caret,&measured_height,false)) return false;
    sv_cursor_text(renderer,input);
    input.x+=ui->field_inset*scale;
    input.w-=2*ui->field_inset*scale;
    float caret_width=SDL_max(1.f,scale);
    float start=input.x-SDL_max(0,caret-input.w+caret_width);
    size_t from=SDL_min(cursor,anchor),to=SDL_max(cursor,anchor);
    if(from<to) {
        int begin=0,end=0;
        editor_utf8(prefix,bytes,from);
        if(from && !sv_font_measure(font,prefix,ui->body_size,scale,&begin,&measured_height,false)) return false;
        editor_utf8(prefix,bytes,to);
        if(!sv_font_measure(font,prefix,ui->body_size,scale,&end,&measured_height,false)) return false;
        float inset=ui->selection_inset*scale;
        SDL_FRect selected={start+begin,input.y+inset,end-begin,input.h-2*inset};
        SDL_FRect clipped;
        if(SDL_GetRectIntersectionFloat(&selected,&input,&clipped) &&
            !sv_ui_fill(renderer,clipped,ui->selection)) return false;
    }
    float inset=ui->caret_inset*scale;
    return text(renderer,font,display,start,input,ui->body_size,scale,ink) &&
        sv_ui_fill(renderer,(SDL_FRect){start+caret,input.y+inset,caret_width,input.h-2*inset},ui->caret);
}

typedef struct {
    SDL_FRect title, footer;
} ItemDialog;

static float dialog_width(const SvItemDialogLayoutUi *ui, int width, float scale)
{
    return SDL_min(width-2*ui->horizontal_margin*scale,ui->width*scale);
}

static bool item_dialog_layout(SvNativeItemSelector *native, ItemDialog *layout,
    const SvGameplayDialogsUi *ui, const SvItemDialogLayoutUi *variant,
    int width, int height, float w, float h, float s)
{
    if (w<variant->minimum_width*s || h>height-2*ui->vertical_margin*s) return false;
    SDL_FRect b={(width-w)/2,(height-h)/2,w,h};
    float header=variant->header_height*s, footer=variant->footer_height*s;
    native->panel=b;
    native->close=(SDL_FRect){b.x+w-(variant->close_width+1)*s,b.y+s,variant->close_width*s,header-s};
    layout->title=(SDL_FRect){b.x+variant->title_inset*s,b.y,
        native->close.x-b.x-(variant->title_inset+variant->title_gap)*s,header};
    layout->footer=(SDL_FRect){b.x+s,b.y+h-footer,w-2*s,footer-s};
    float button_width=SDL_min(ui->button_width*s,(w-(2*ui->button_inset+ui->button_gap)*s)/2);
    native->yes=(SDL_FRect){b.x+w-ui->button_inset*s-button_width,
        layout->footer.y+variant->footer_top*s,button_width,ui->button_height*s};
    native->no=native->yes;
    native->no.x-=button_width+ui->button_gap*s;
    native->valid=true;
    return true;
}

static SDL_FRect dialog_body(SDL_FRect panel, int inset, int top, int height, float s)
{
    return (SDL_FRect){panel.x+inset*s,panel.y+top*s,panel.w-2*inset*s,height*s};
}

static bool item_dialog_frame(SDL_Renderer *renderer, SDL_FRect panel, int width, int height,
    float header, float scale, const SvGameplayDialogsUi *ui)
{
    return SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) &&
        sv_ui_fill(renderer, (SDL_FRect){0,0,width,height}, ui->backdrop) &&
        sv_ui_dialog_frame(renderer, panel, scale, header, &ui->frame);
}

static bool item_dialog_footer(SDL_Renderer *renderer, SDL_FRect footer, float scale,
    const SvGameplayDialogsUi *ui)
{
    return sv_ui_fill(renderer, footer, ui->footer.background) &&
        sv_ui_fill(renderer, (SDL_FRect){footer.x,footer.y,footer.w,scale}, ui->footer.border);
}

static bool action_button(SDL_Renderer *renderer, SvFont *font, SDL_FRect box,
    const char *label, float scale, bool hover, const SvUiStyle *style, const SvGameplayDialogsUi *ui)
{
    SDL_Color ink;
    return sv_ui_control_draw(renderer, (SvUiControl){.bounds=box,.enabled=true}, style, hover, false, &ink) &&
        text(renderer,font,label,-1,box,ui->button_size,scale,ink);
}

static bool dialog_actions(SvNativeItemSelector *native, SDL_Renderer *renderer, SvFont *font, float scale,
    SDL_FPoint mouse, const char *accept, const SvUiStyle *cancel_style, const SvUiStyle *accept_style,
    const SvGameplayDialogsUi *ui)
{
    return action_button(renderer,font,native->no,"Cancel",scale,hit(native->no,mouse.x,mouse.y),cancel_style,ui) &&
        action_button(renderer,font,native->yes,accept,scale,hit(native->yes,mouse.x,mouse.y),accept_style,ui);
}

bool sv_item_dialog_draw(SvNativeItemSelector *native, SDL_Renderer *renderer, SvFont *font,
    float scale, int width, int height, const SvGameplayDialogsUi *ui, SvItemDialogSpec spec)
{
    const SvItemDialogLayoutUi *variant=spec.quantity?&ui->quantity:&ui->confirm;
    ItemDialog layout;
    native->valid=false;
    if (!item_dialog_layout(native,&layout,ui,variant,width,height,spec.width,spec.height,scale))
        return true;
    SDL_FPoint mouse=pointer(renderer);
    const SvUiStyle *style=spec.quantity?&ui->amount_button:&ui->action;
    return item_dialog_frame(renderer,native->panel,width,height,variant->header_height*scale,scale,ui) &&
        text(renderer,font,spec.title,layout.title.x,layout.title,ui->title_size,scale,ui->title) &&
        dialog_close(renderer,font,native->close,scale,mouse,ui) &&
        item_dialog_footer(renderer,layout.footer,scale,ui) &&
        dialog_actions(native,renderer,font,scale,mouse,spec.accept,style,spec.danger?&ui->danger:style,ui);
}

static bool draw_quantity(SvNativeItemSelector *native, SvApp *app, SvAppView view,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height, const SvGameplayDialogsUi *ui)
{
    const SvItemDialogLayoutUi *variant=&ui->quantity;
    const SvItemSelectorView *selector = &view.item_selector;
    SvItemDialogSpec spec={.title=selector->quantity_title?selector->quantity_title:"QUANTITY",
        .accept=selector->quantity_accept?selector->quantity_accept:"OK",.quantity=true,
        .width=dialog_width(variant,width,scale),.height=variant->height*scale};
    if (!sv_item_dialog_draw(native,renderer,font,scale,width,height,ui,spec)) return false;
    if (!native->valid) return true;
    SvQuantity quantity = sv_app_quantity_view(app, view.generation);
    SDL_FRect b=native->panel;
    SDL_FRect body=dialog_body(b,ui->body_inset,ui->quantity_body_top,ui->quantity_body_height,scale);
    SDL_FRect input=dialog_body(b,ui->body_inset,ui->quantity_field_top,ui->field_height,scale);
    SDL_FRect instruction=dialog_body(b,ui->body_inset,ui->quantity_field_top+ui->field_height+ui->quantity_hint_gap,
        ui->quantity_hint_height,scale);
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
    if (!text(renderer,font,available,body.x,body,ui->hint_size,scale,ui->hint)) return false;
    body.y += ui->quantity_prompt_offset*scale;
    if (!text(renderer,font,selector->prompt[0] ? selector->prompt : "How many items?",
              body.x,body,ui->body_size,scale,ui->amount_prompt) ||
        !sv_ui_box(renderer,input,ui->amount_field.background,ui->amount_field.border) ||
        !text(renderer,font,help,instruction.x,instruction,ui->hint_size,scale,ui->hint)) return false;

    const SvTextField *field = &quantity.field;
    return sv_item_editor_draw(renderer,font,input,field->bytes,field->length,field->cursor,field->anchor,
        scale,ui,ui->amount_field.text);
}

static bool draw_inscription(SvNativeItemSelector *native, const SvItems *items, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height, const SvGameplayDialogsUi *ui)
{
    const SvItemDialogLayoutUi *variant=&ui->inscription;
    ItemDialog layout;
    if (!item_dialog_layout(native,&layout,ui,variant,width,height,dialog_width(variant,width,scale),
            variant->height*scale,scale)) return true;
    SDL_FRect panel=native->panel;
    layout.title.y+=scale;
    layout.title.h-=scale;
    SDL_FRect body={panel.x+scale,panel.y+variant->header_height*scale,panel.w-2*scale,
        layout.footer.y-panel.y-variant->header_height*scale};
    int inset=ui->body_inset+1;
    SDL_FRect label=dialog_body(panel,inset,ui->inscription_label_top,ui->inscription_label_height,scale);
    SDL_FRect input=dialog_body(panel,inset,ui->inscription_field_top,ui->field_height,scale);
    SDL_FRect mode=dialog_body(panel,inset,ui->inscription_toggle_top,ui->inscription_toggle_height,scale);
    SDL_FRect note=dialog_body(panel,inset,ui->inscription_hint_top,ui->inscription_hint_height,scale);
    native->inscription_mode=mode;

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
    SDL_FRect check={mode.x+8*scale,mode.y+8*scale,14*scale,14*scale};
    SDL_FRect mode_label={mode.x+31*scale,mode.y,mode.w-100*scale,mode.h};
    SDL_FRect mode_value={mode.x+mode.w-63*scale,mode.y,55*scale,mode.h};
    const char *help=selector->hint[0] ? selector->hint : append ?
        "The entered text is appended to the current inscription." :
        "Unchecked replaces the complete current inscription.";
    SDL_Color mode_ink;
    if(!item_dialog_frame(renderer,panel,width,height,variant->header_height*scale,scale,ui) ||
       !text(renderer,font,title,layout.title.x,layout.title,ui->title_size,scale,ui->title) ||
       !dialog_close(renderer,font,native->close,scale,mouse,ui) ||
       !sv_ui_fill(renderer,body,ui->inscription_body) ||
       !text(renderer,font,"Inscription",label.x,label,ui->body_size,scale,ui->quiet) ||
       !sv_ui_box(renderer,input,ui->field.background,ui->field.border) ||
       !sv_ui_control_draw(renderer,(SvUiControl){.bounds=mode,.enabled=true},&ui->toggle,
            hit(mode,mouse.x,mouse.y),false,&mode_ink) ||
       !sv_ui_box(renderer,check,append ? ui->check_on : ui->check_off,ui->check_border) ||
       !text(renderer,font,"Add to existing inscription",mode_label.x,mode_label,ui->body_size,scale,mode_ink) ||
       !text(renderer,font,append ? "ADD" : "REPLACE",-1,mode_value,ui->small_size,scale,ui->title) ||
       !text(renderer,font,help,note.x,note,ui->small_size,scale,selector->hint[0] ? ui->title : ui->inscription_hint) ||
       !item_dialog_footer(renderer,layout.footer,scale,ui) ||
       !dialog_actions(native,renderer,font,scale,mouse,"Apply",&ui->action,&ui->action,ui)) return false;
    if(append) {
        SDL_FPoint tick[]={{check.x+3*scale,check.y+7*scale},{check.x+6*scale,check.y+10*scale},
            {check.x+11*scale,check.y+4*scale}};
        SDL_Color ink=ui->check_mark;
        if(!SDL_SetRenderDrawColor(renderer,ink.r,ink.g,ink.b,ink.a) || !SDL_RenderLines(renderer,tick,3)) return false;
    }
    return sv_item_editor_draw(renderer,font,input,selector->text,selector->length,selector->cursor,
        selector->anchor,scale,ui,ui->field.text);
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

static bool draw_item_confirmation(SvNativeItemSelector *native, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height, const SvGameplayDialogsUi *ui)
{
    const SvItemDialogLayoutUi *variant=&ui->confirm;
    float w=dialog_width(variant,width,scale);
    if(w<variant->minimum_width*scale)return true;
    int inset=ui->body_inset+1;
    SvMessageText prompt = item_prompt_text(selector->prompt);
    char lines[2 * SV_MESSAGE_BYTES];
    int count=wrap_item_prompt(font,prompt.text,ui->body_size,scale,w-2*inset*scale,lines);
    if (count < 0) return false;

    int question_top=variant->header_height+ui->confirm_top;
    int hint_top=question_top+count*ui->confirm_line_height+ui->confirm_hint_gap;
    float h=(hint_top+ui->confirm_hint_height+ui->confirm_bottom+variant->footer_height)*scale;
    bool destroy=selector->destroy_confirm;
    SvItemDialogSpec spec={.title=destroy?"DESTROY ITEM":"VERIFY ITEM",
        .accept=destroy?"Destroy":"Confirm",.danger=destroy,.width=w,.height=h};
    if (!sv_item_dialog_draw(native,renderer,font,scale,width,height,ui,spec)) return false;
    if (!native->valid) return true;
    SDL_FRect panel=native->panel;
    SDL_FRect question=dialog_body(panel,inset,question_top,ui->confirm_line_height,scale);
    SDL_FRect help=dialog_body(panel,inset,hint_top,ui->confirm_hint_height,scale);

    return draw_prompt_lines(renderer,font,lines,count,question,ui->body_size,scale,ui->prompt) &&
        text(renderer,font,"Y confirms · Enter or Esc cancels",help.x,help,ui->small_size,scale,ui->hint);
}

static bool draw_selector_sources(SvNativeItemSelector *native, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, SDL_FRect strip, float scale, SDL_FPoint mouse,
    const SvGameplayDialogsUi *dialogs)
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
        const SvItemPickerUi *ui=&dialogs->picker;
        SvUiPaint paint=current?ui->selected_tab:hover?ui->tab.hover:ui->tab.normal;
        if (!selector->answer_waiting) sv_cursor_interactive(renderer, tab);
        if (!sv_ui_fill(renderer,tab,paint.background) ||
            !sv_ui_fill(renderer,(SDL_FRect){x+w-scale,tab.y,scale,tab.h},paint.border) ||
            !text(renderer,font,names[i],-1,tab,dialogs->body_size,scale,paint.text) ||
            (current && !sv_ui_fill(renderer,(SDL_FRect){x,tab.y+tab.h-2*scale,w,2*scale},paint.text))) return false;
        x += w;
    }
    return true;
}

static bool draw_picker(SvNativeItemSelector *native, SvApp *app, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height,
    const SvItemListUi *ui, const SvGameplayDialogsUi *dialogs)
{
    const SvItemPickerUi *picker=&dialogs->picker;
    float w=SDL_min(width-2*picker->margin*scale,picker->width*scale);
    if (w < picker->minimum_width*scale) return true;
    char lines[2 * SV_MESSAGE_BYTES];
    SvAppView app_view=sv_app_view(app);
    bool school=app_view.spells&&app_view.spells->flow==SV_SPELL_FLOW_SCHOOL&&
        app_view.spells->stage==SV_SPELL_ITEM;
    bool limited=school&&(app_view.server_flags[1]&SFLG1_LIMIT_SPELLS);
    int spell_buttons=school?(limited?2:1):0;
    SvMessageText title = item_prompt_text(selector->prompt);
    float title_width=w-(picker->title_inset+(1+spell_buttons)*picker->close_width+picker->title_gap+1)*scale;
    int line_count=wrap_item_prompt(font,title.text,picker->title_size,scale,title_width,lines);
    if (line_count < 0) return false;
    float heading=SDL_max(picker->header_minimum,picker->line_height*line_count+picker->header_padding)*scale;
    float footer_height=picker->footer_height*scale,row_height=picker->row_height*scale,gutter=picker->gutter*scale;
    float max_height=SDL_min(height-2*picker->margin*scale,picker->max_height*scale);

    bool containers = selector->phase == SV_ITEM_SELECT_BAGS;
    bool listed = selector->show_list || containers;
    int slots[SV_ITEM_SLOT_COUNT], base = 0;
    int count = listed ? sv_item_selector_rows(app,*selector,slots,&base) : 0;
    float tabs_height=selector->sources?picker->tabs_height*scale:0;
    float path_height=selector->sources?picker->path_height*scale:0;
    float list_space = max_height - heading - tabs_height - path_height - footer_height - 2*gutter;
    if (list_space < row_height) return true;
    int visible=SDL_min(count,SDL_min((int)(list_space/row_height),(int)SDL_arraysize(native->rows)));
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
        SDL_min(listed?picker->list_minimum*scale:row_height,list_space),list_space);
    float h = heading+tabs_height+path_height+list_height+2*gutter+footer_height;
    SDL_FRect panel = {(width-w)/2,(height-h)/2,w,h};
    SDL_FRect heading_box={panel.x+picker->title_inset*scale,panel.y+(heading-line_count*picker->line_height*scale)/2,
        title_width,picker->line_height*scale};
    SDL_FRect tabs = {panel.x+scale,panel.y+heading,w-2*scale,tabs_height};
    SDL_FRect path = {tabs.x,tabs.y+tabs.h,tabs.w,path_height};
    SDL_FRect list = {path.x,path.y+path.h,path.w,list_height+2*gutter};
    SDL_FRect footer = {tabs.x,list.y+list.h,tabs.w,footer_height-scale};
    native->panel = panel;
    native->close=(SDL_FRect){panel.x+w-(picker->close_width+1)*scale,panel.y+scale,picker->close_width*scale,heading-scale};
    native->valid = true;

    SDL_FPoint mouse = pointer(renderer);
    if (!item_dialog_frame(renderer,panel,width,height,heading,scale,dialogs) ||
        !draw_prompt_lines(renderer,font,lines,line_count,heading_box,picker->title_size,scale,picker->title) ||
        !dialog_close(renderer,font,native->close,scale,mouse,dialogs) ||
        !draw_selector_sources(native,selector,renderer,font,tabs,scale,mouse,dialogs) ||
        !sv_ui_fill(renderer,list,picker->body) ||
        !item_dialog_footer(renderer,footer,scale,dialogs)) return false;
    if(school){
        SDL_Color spell_ink;
        native->spell_name=(SDL_FRect){native->close.x-picker->close_width*scale,native->close.y,picker->close_width*scale,native->close.h};
        if(!sv_ui_control_draw(renderer,(SvUiControl){.bounds=native->spell_name,.enabled=true},&dialogs->action,
            hit(native->spell_name,mouse.x,mouse.y),false,&spell_ink))return false;
        if(!text(renderer,font,"@",-1,native->spell_name,dialogs->body_size,scale,spell_ink))return false;
        if(limited){
            native->spell_level=native->spell_name;native->spell_level.x-=picker->close_width*scale;
            if(!sv_ui_control_draw(renderer,(SvUiControl){.bounds=native->spell_level,.enabled=true},&dialogs->action,
                hit(native->spell_level,mouse.x,mouse.y),false,&spell_ink)||
               !text(renderer,font,"#",-1,native->spell_level,dialogs->body_size,scale,spell_ink))return false;
        }
    }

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
        if (!sv_ui_fill(renderer,path,picker->path.background) ||
            !sv_ui_fill(renderer,(SDL_FRect){path.x,path.y,path.w,scale},picker->path.border) ||
            !sv_ui_fill(renderer,(SDL_FRect){path.x,path.y+path.h-scale,path.w,scale},picker->path_bottom) ||
            !text(renderer,font,label,path_label.x,path_label,dialogs->hint_size,scale,picker->path.text)) return false;
    }

    SvItemLists styling = {.show_weights = selector->show_weights, .show_newest = true,
        .page = {.focus = selector->focus_slot}};
    float thumb_width=picker->scroll_width*scale;
    float scroll=count>visible?2*thumb_width:0;
    for (int i = 0; i < visible; ++i) {
        int slot = slots[native->first+i];
        SDL_FRect row = {list.x+gutter,list.y+gutter+i*row_height,list.w-2*gutter-scroll,row_height};
        native->rows[native->row_count++] = (SvItemListRow){.bounds = row,.slot = slot};
        if (!draw_row(&styling,items,app,renderer,font,row,slot,base,scale,!selector->answer_waiting,
                !selector->answer_waiting && hit(row,mouse.x,mouse.y),true,ui)) return false;
    }
    if (scroll) {
        float track = list_height;
        SDL_FRect thumb={list.x+list.w-gutter-thumb_width,list.y+gutter+track*native->first/count,
            thumb_width,track*visible/count};
        if (!sv_ui_fill(renderer,thumb,picker->scroll_thumb)) return false;
    }
    if (!visible && !selector->answer_waiting) {
        const char *empty = !listed ? "Item list hidden" : containers ? "No containers available" : "No eligible items";
        if (!text(renderer,font,empty,-1,list,dialogs->body_size,scale,dialogs->hint)) return false;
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
    return text(renderer,font,selector->hint[0] ? selector->hint : help,hint.x,hint,dialogs->hint_size,scale,dialogs->footer.text);
}

static bool draw_item_name_query(SvNativeItemSelector *native, const SvItemSelectorView *selector,
    SDL_Renderer *renderer, SvFont *font, float scale, int width, int height, const SvGameplayDialogsUi *ui)
{
    const SvItemDialogLayoutUi *variant=&ui->name;
    ItemDialog layout;
    if(!item_dialog_layout(native,&layout,ui,variant,width,height,dialog_width(variant,width,scale),
           variant->height*scale,scale))return true;
    SDL_FRect panel=native->panel;
    SDL_FRect input=dialog_body(panel,ui->body_inset,ui->name_field_top,ui->field_height,scale);
    SDL_FRect hint={input.x,input.y+input.h,input.w,ui->name_hint_height*scale};
    SDL_FPoint mouse=pointer(renderer);
    if(!item_dialog_frame(renderer,panel,width,height,variant->header_height*scale,scale,ui) ||
       !text(renderer,font,selector->prompt,layout.title.x,layout.title,ui->title_size,scale,ui->title) ||
       !dialog_close(renderer,font,native->close,scale,mouse,ui) ||
       !sv_ui_box(renderer,input,ui->field.background,ui->field.border) ||
       !item_dialog_footer(renderer,layout.footer,scale,ui) ||
       !dialog_actions(native,renderer,font,scale,mouse,"OK",&ui->action,&ui->action,ui) ||
       !text(renderer,font,selector->hint,hint.x,hint,ui->hint_size,scale,ui->hint))return false;
    return sv_item_editor_draw(renderer,font,input,selector->text,selector->length,
        SDL_min(selector->cursor,selector->length),SDL_min(selector->anchor,selector->length),
        scale,ui,ui->field.text);
}

bool sv_item_selector_draw(SvNativeItemSelector *native, SvApp *app, SvAppView view,
                           SDL_Renderer *renderer, SvFont *font, float scale, const SvItemListUi *ui,
                           const SvGameplayDialogsUi *dialogs)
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
    native->close = native->yes = native->no = native->inscription_mode = native->spell_level = native->spell_name = (SDL_FRect){0};
    memset(native->sources, 0, sizeof(native->sources));
    if ((selector.phase == SV_ITEM_SELECT_CLOSED && !view.quantity_active) || view.paused || view.request.pending ||
        view.temporary.document_open) return true;

    int width, height;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) return false;
    if (view.quantity_active) return draw_quantity(native,app,view,renderer,font,scale,width,height,dialogs);
    if (selector.inscription) return draw_inscription(native,sv_app_items(app),&selector,renderer,font,scale,width,height,dialogs);
    if (selector.phase == SV_ITEM_SELECT_VERIFY) return draw_item_confirmation(native,&selector,renderer,font,scale,width,height,dialogs);
    if (selector.phase == SV_ITEM_SELECT_NAME) return draw_item_name_query(native,&selector,renderer,font,scale,width,height,dialogs);
    return draw_picker(native,app,&selector,renderer,font,scale,width,height,ui,dialogs);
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
    if(left&&view.spells&&view.spells->flow==SV_SPELL_FLOW_SCHOOL&&view.spells->stage==SV_SPELL_ITEM){
        if(hit(native->spell_name,x,y)){(void)sv_app_spells_key(app,view.generation,'@');return true;}
        if(hit(native->spell_level,x,y)){(void)sv_app_spells_key(app,view.generation,'#');return true;}
    }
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
