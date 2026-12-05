#include "ui/sidebar-items.h"
#include "../../../common/defines.h"
#include "session/map-effects.h"
#include "ui/cursor.h"
#include "ui/hud.h"
#include "ui/item-lists.h"
#include "ui/message-text.h"
#include <stdio.h>

enum { WIDGET_HEAD = 30, ITEM_ROW = 14, BAG_HEAD = 18, BAG_PREFERRED_ROWS = 13 };

SvSidebarLayout sv_sidebar_layout(SDL_FRect panel, float scale, bool messages,
    bool inventory, bool equipment, int bags_height, bool character)
{
    SvSidebarLayout layout = {.panel = panel};
    bool bags = bags_height > 0;
    const bool visible[] = {messages, inventory, equipment, bags, character};
    SDL_FRect *areas[] = {&layout.messages, &layout.inventory, &layout.equipment,
        &layout.bags, &layout.character};
    int count = messages + inventory + equipment + bags + character;
    if (!count || panel.w <= 0 || panel.h <= 0 || scale <= 0) return layout;

    float inset = SDL_min(6 * scale, SDL_min(panel.w / 6, panel.h / (3 * (count + 1))));
    float available = panel.h - (count + 1) * inset;
    const float minimum[] = {98, WIDGET_HEAD + 3 * ITEM_ROW + 2, WIDGET_HEAD + 3 * ITEM_ROW + 2,
        SDL_min(bags_height, WIDGET_HEAD + BAG_HEAD + 3 * ITEM_ROW + 2), 112};
    const float wanted[] = {98, WIDGET_HEAD + SV_ITEM_PACK * ITEM_ROW + 2,
        WIDGET_HEAD + (SV_ITEM_TOTAL - SV_ITEM_EQUIPMENT) * ITEM_ROW + 2,
        bags_height,
        SDL_max(112.f, (panel.h - 2 * inset) * .30f / scale)};
    float min_total = 0, want_total = 0;
    for (size_t i = 0; i < SDL_arraysize(visible); ++i) {
        if (!visible[i]) continue;
        min_total += minimum[i] * scale;
        want_total += wanted[i] * scale;
    }
    float minimum_fit = SDL_min(1.f, available / min_total);
    float extra_fit = want_total > min_total ?
        SDL_clamp((available - min_total) / (want_total - min_total), 0.f, 1.f) : 0.f;
    float y = panel.y + inset;
    for (size_t i = 0; i < SDL_arraysize(visible); ++i) {
        if (!visible[i]) continue;
        float height = (minimum[i] * minimum_fit + (wanted[i] - minimum[i]) * extra_fit) * scale;
        /* Any room left after the item lists reach their full height goes to the feed. */
        if (areas[i] == &layout.messages) height += SDL_max(0.f, available - want_total);
        *areas[i] = (SDL_FRect){panel.x + inset, y, panel.w - 2 * inset, height};
        y += height + inset;
    }
    return layout;
}

static bool contains(SDL_FRect box, float x, float y)
{
    return SDL_PointInRectFloat(&(SDL_FPoint){x, y}, &box);
}

static bool fill(SDL_Renderer *renderer, SDL_FRect box, SDL_Color colour)
{
    return SDL_SetRenderDrawColor(renderer, colour.r, colour.g, colour.b, colour.a) &&
        SDL_RenderFillRect(renderer, &box);
}

static bool label(SDL_Renderer *renderer, SvFont *font, const char *text, SDL_FRect box,
    float points, float scale, SDL_Color colour, float align)
{
    if (!text[0] || box.w <= 0 || box.h <= 0) return true;
    SDL_Surface *surface = sv_font_render_surface(font, text, points, scale, colour, false);
    if (!surface) return false;
    SDL_FRect at = {box.x + SDL_max(0.f, box.w - surface->w) * align,
        box.y + (box.h - surface->h) / 2, surface->w, surface->h};
    SDL_FRect visible;
    bool shown = SDL_GetRectIntersectionFloat(&box, &at, &visible);
    SDL_Texture *texture = shown ? SDL_CreateTextureFromSurface(renderer, surface) : NULL;
    SDL_DestroySurface(surface);
    if (!shown) return true;
    SDL_FRect source = {visible.x - at.x, visible.y - at.y, visible.w, visible.h};
    bool ok = texture && SDL_RenderTexture(renderer, texture, &source, &visible);
    SDL_DestroyTexture(texture);
    return ok;
}

static SDL_Color term_colour(SvApp *app, int role)
{
    SvMapColour colour = sv_map_effects_colour(sv_app_map_effects(app), role, 0, 0, SV_EFFECT_MAP);
    return (SDL_Color){colour.r, colour.g, colour.b, 255};
}

/* Defaults from the object kinds. Inventory packets identify the type
 * and subtype, but carry no map glyph or graphics preference. */
static char item_symbol(const SvItem *item)
{
    switch (item->tval) {
    case TV_POTION: case TV_POTION2: case TV_FLASK: case TV_BOTTLE: return '!';
    case TV_SCROLL: case TV_PARCHMENT: return '?';
    case TV_BOOK: return item->sval >= 19 && item->sval <= 21 ? '*' : '?';
    case TV_WAND: case TV_ROD: case TV_ROD_MAIN: return '-';
    case TV_STAFF: return '_';
    case TV_SHOT: case TV_ARROW: case TV_BOLT: case TV_BOOMERANG: return '{';
    case TV_BOW: return '}';
    case TV_SWORD: return '|';
    case TV_AXE: case TV_POLEARM: return '/';
    case TV_BLUNT: case TV_DIGGING: case TV_MSTAFF: return '\\';
    case TV_RING: return '=';
    case TV_AMULET: return '"';
    case TV_CLOAK: case TV_SOFT_ARMOR: return '(';
    case TV_HARD_ARMOR: case TV_DRAG_ARMOR: return '[';
    case TV_SHIELD: return ')';
    case TV_HELM: case TV_CROWN: case TV_GLOVES: case TV_BOOTS: return ']';
    case TV_TOOL:
#ifdef ENABLE_DEMOLITIONIST
        if (item->sval == SV_TOOL_GRINDER) return '~';
#endif
        return item->sval == SV_TOOL_FLINT ? '~' : '`';
    case TV_TRAPKIT: case TV_KEY: return '`';
    case TV_FOOD: return item->sval == SV_FOOD_EAR_OF_CORN ? '`' : ',';
    case TV_GOLD: return '$';
    case TV_RUNE: return '&';
    case TV_JUNK: return item->sval == SV_ENERGY_CELL || item->sval == SV_GLASS_SHARD ? '*' : '~';
    case TV_SKELETON: return item->sval == SV_BROKEN_SKULL ? '\'' :
        item->sval == 3 ? '%' : item->sval == 4 ? '-' : '~';
    case TV_GOLEM: return item->sval >= SV_GOLEM_ATTACK ? '?' : '*';
    case TV_SPECIAL: return item->sval >= 10 ? '&' : '*';
#ifdef ENABLE_DEMOLITIONIST
    case TV_CHARGE: return '%';
    case TV_CHEMICAL: return item->sval == SV_WOOD_CHIPS ? '~' : item->sval == SV_MIXTURE ? '&' : '*';
#endif
    case TV_GAME: {
        static const char glyphs[] = "****-+*#?|-+*#?|*&&";
        return item->sval <= SV_BLACK_DAME ? glyphs[item->sval] : '*';
    }
    case TV_PSEUDO_OBJ: return '*';
    default: return '~';
    }
}

static int equipment_key_role(SvSidebarItemStyle style, unsigned set)
{
    static const int roles[] = {TERM_GREEN, TERM_L_BLUE, TERM_VIOLET, TERM_RED, TERM_ORANGE};
    if (!style.equip_set_colour || set < 2) return style.equip_text_colour ? TERM_YELLOW : TERM_WHITE;
    return set - 2 < SDL_arraysize(roles) ? roles[set - 2] : TERM_L_UMBER;
}

static void sync_bags(SvSidebarBags *bags, const SvItems *items, bool supported)
{
    bags->supported = supported;
    bags->height = bags->row_count = bags->containers = bags->preferred_height = 0;
    if (!supported) return;

    int preferred_items = 0;
    int preferred_body = 0;
    for (int slot = 0; slot < SV_ITEM_PACK; ++slot) {
        unsigned capacity = sv_items_bag_capacity(items, slot);
        if (!capacity) continue;

        ++bags->containers;
        SvSidebarBagRow *group = &bags->rows[bags->row_count++];
        *group = (SvSidebarBagRow){.slot = slot, .capacity = capacity, .y = bags->height};
        bags->height += BAG_HEAD;
        if (preferred_items < BAG_PREFERRED_ROWS) preferred_body += BAG_HEAD;
        for (unsigned position = 0; position < capacity; ++position) {
            int child = (slot + 1) * SV_ITEM_BAG_MULTIPLIER + (int)position;
            const SvItem *item = sv_items_slot(items, child);
            if (!item || !item->tval) continue;

            ++group->used;
            bags->rows[bags->row_count++] = (SvSidebarBagRow){.slot = child, .y = bags->height};
            bags->height += ITEM_ROW;
            if (preferred_items++ < BAG_PREFERRED_ROWS) preferred_body += ITEM_ROW;
        }
    }
    bags->preferred_height = WIDGET_HEAD + SDL_max(BAG_HEAD, preferred_body) + 2;
}

static void sync_items(SvSidebarItems *sidebar, const SvItems *items, uint64_t generation)
{
    if (sidebar->generation != generation) *sidebar = (SvSidebarItems){.generation = generation};
    uint64_t revision = sv_items_revision(items);
    bool supported = sv_items_bags_supported(items);
    if (sidebar->model_valid && sidebar->item_revision == revision &&
        sidebar->bags.supported == supported) return;
    sidebar->valid = false;
    sidebar->item_revision = revision;
    sidebar->model_valid = true;
    sidebar->occupied = 0;
    for (int slot = 0; slot < SV_ITEM_PACK; ++slot) {
        const SvItem *item = sv_items_slot(items, slot);
        sidebar->occupied += item && item->tval;
    }
    sidebar->equipment_received = false;
    for (int slot = SV_ITEM_EQUIPMENT; slot < SV_ITEM_TOTAL; ++slot) {
        const SvItem *item = sv_items_slot(items, slot);
        if (item && item->available) {
            sidebar->equipment_received = true;
            break;
        }
    }
    sync_bags(&sidebar->bags, items, supported);
}

int sv_sidebar_bags_height(SvSidebarItems *sidebar, const SvItems *items, uint64_t generation)
{
    sync_items(sidebar, items, generation);
    return sidebar->bags.preferred_height;
}

static bool draw_name(SDL_Renderer *renderer, SvFont *font, SvApp *app, const SvItem *item,
    SDL_FRect box, float scale, SDL_Color ink, bool subdued)
{
    if (box.w <= 0 || !item->name[0]) return true;
    SvMessage source = {0};
    source.length = SDL_strlcpy((char *)source.bytes, item->name, sizeof(source.bytes));
    SvMessageText plain = sv_message_text(&source);
    if (!plain.length) return true;

    int width, height;
    if (!sv_font_measure(font, plain.text, 11, scale, &width, &height, false)) return false;
    SDL_FRect ellipsis = {0};
    if (width > box.w) {
        int dots;
        if (!sv_font_measure(font, "...", 11, scale, &dots, &height, false)) return false;
        if (dots < box.w) {
            box.w -= dots;
            ellipsis = (SDL_FRect){box.x + box.w, box.y, dots, box.h};
        }
    }
    bool ok = subdued ? label(renderer, font, plain.text, box, 11, scale, ink, 0) :
        sv_item_list_name(app, renderer, font, item, item->name, box, scale * 11 / 12);
    return ok && label(renderer, font, "...", ellipsis, 11, scale, ink, 1);
}

static bool draw_row(SDL_Renderer *renderer, SvFont *font, SvApp *app, const SvItems *items,
    const SvItem *item, int slot, bool equipment, SDL_FRect row, float scale,
    SvSidebarItemStyle style, bool hover)
{
    const SDL_Color muted = {133, 137, 128, 255};
    const SDL_Color line = {32, 30, 22, 255};
    const SDL_Color divider = {21, 22, 16, 255};
    bool bag_item = slot >= SV_ITEM_BAG_MULTIPLIER;
    SDL_FRect full_row = row;
    if (bag_item) {
        float indent = SDL_min(9 * scale, row.w * .06f);
        if (!fill(renderer, (SDL_FRect){row.x, row.y, indent, row.h},
                (SDL_Color){13, 16, 13, 255})) return false;
        row.x += indent;
        row.w -= indent;
    }
    float icon_width = SDL_min(22 * scale, row.w * .18f);
    float key_width = SDL_min(25 * scale, row.w * .19f);
    float weight_width = style.show_weights ? SDL_min(64 * scale, row.w * .32f) : 0.f;
    if (!bag_item && item && item->unavailable &&
        !fill(renderer, row, (SDL_Color){17, 7, 6, 255})) return false;
    if (hover && !fill(renderer, full_row, (SDL_Color){35, 29, 15, 255})) return false;
    if (!fill(renderer, (SDL_FRect){full_row.x, row.y + row.h - 1, full_row.w, 1}, line) ||
        !fill(renderer, (SDL_FRect){row.x + icon_width, row.y, 1, row.h}, divider) ||
        !fill(renderer, (SDL_FRect){row.x + icon_width + key_width, row.y, 1, row.h}, divider) ||
        (weight_width && !fill(renderer, (SDL_FRect){row.x + row.w - weight_width, row.y, 1, row.h}, divider)))
        return false;
    if (!item || (!equipment && !item->tval) || (equipment && !item->available)) return true;
    if (hover && (!SDL_SetRenderDrawColor(renderer, 152, 121, 55, 255) ||
        !SDL_RenderRect(renderer, &full_row))) return false;

    int position = equipment ? slot - SV_ITEM_EQUIPMENT : slot % SV_ITEM_BAG_MULTIPLIER;
    bool subdued = item->unavailable || !item->tval;
    SDL_Color ink = subdued ? muted : term_colour(app, item->attr);
    SDL_Color key_colour = equipment && !subdued ?
        term_colour(app, equipment_key_role(style, item->equip_set)) : muted;
    SDL_Color weight_colour = equipment && !subdued ? term_colour(app, item->iron_trade ?
        TERM_SLATE : style.equip_text_colour ? TERM_YELLOW : TERM_WHITE) : muted;
    char key[] = {(char)('a' + position), ')', '\0'};
    SDL_FRect icon_box = {row.x, row.y, icon_width, row.h};
    SDL_FRect key_box = {row.x + icon_width, row.y, key_width, row.h};
    SDL_FRect name_box = {key_box.x + key_width + 5 * scale, row.y,
        row.w - icon_width - key_width - weight_width - 8 * scale, row.h};
    SDL_FRect weight_box = {row.x + row.w - weight_width + 3 * scale, row.y,
        weight_width - 7 * scale, row.h};
    if (item->tval && !bag_item) {
        char symbol[] = {item_symbol(item), 0};
        if (!label(renderer, font, symbol, icon_box, 12, scale, ink, .5f)) return false;
    } else if (bag_item) {
        float size = SDL_min(icon_width, 11 * scale);
        SDL_FRect icon = {icon_box.x + (icon_box.w - size) / 2, row.y + (row.h - size) / 2, size, size};
        if (!sv_hud_icon_draw(renderer, sv_item_list_icon(item), icon, ink)) return false;
    }
    if (!label(renderer, font, key, key_box, 10, scale, key_colour, .5f) ||
        !draw_name(renderer, font, app, item, name_box, scale, ink, subdued)) return false;
    if (style.show_weights && item->tval) {
        unsigned long weight = sv_item_list_weight(item);
        unsigned capacity = bag_item ? 0 : sv_items_bag_capacity(items, slot), used;
        if (capacity) weight += sv_item_list_bag_info(items, slot, capacity, &used);
        if (weight) {
            char text[32];
            sv_item_list_weight_label(text, sizeof(text), weight);
            return label(renderer, font, text, weight_box, 9, scale, weight_colour, 1);
        }
    }
    return true;
}

static bool widget_head(SDL_Renderer *renderer, SvFont *font, SDL_FRect bounds, SDL_FRect head,
    const char *name, const char *count, float scale, bool interactive, SDL_FPoint pointer)
{
    bool hover = interactive && contains(head, pointer.x, pointer.y);
    if (interactive) sv_cursor_interactive(renderer, head);
    if (!sv_hud_widget_surface(renderer, bounds, scale) ||
        !fill(renderer, head, hover ? (SDL_Color){26, 23, 14, 255} : (SDL_Color){7, 9, 6, 255}) ||
        !fill(renderer, (SDL_FRect){head.x, head.y + head.h - scale, head.w, scale},
            (SDL_Color){81, 68, 38, 255})) return false;

    bool long_count = SDL_strlen(count) > 8;
    float count_width = count[0] ?
        SDL_min(scale * (long_count ? 100 : 60), head.w * (long_count ? .42f : .34f)) : 0;
    SDL_FRect title = {head.x + 10 * scale, head.y, head.w - count_width - 12 * scale, head.h};
    SDL_FRect end = {head.x + head.w - count_width, head.y, count_width - 9 * scale, head.h};
    return label(renderer, font, name, title, 10, scale,
        hover ? (SDL_Color){240, 207, 102, 255} : (SDL_Color){227, 191, 88, 255}, 0) &&
        label(renderer, font, count, end, 9, scale, (SDL_Color){130, 134, 124, 255}, 1);
}

static bool scrollbar(SDL_Renderer *renderer, SDL_FRect body, float track_width,
    float content_height, float offset_fraction, float scale)
{
    SDL_FRect track = {body.x + body.w - track_width, body.y, track_width, body.h};
    float height = SDL_min(track.h, SDL_max(12 * scale, track.h * body.h / content_height));
    SDL_FRect thumb = {track.x + scale, track.y + (track.h - height) * offset_fraction,
        track.w - 2 * scale, height};
    return fill(renderer, track, (SDL_Color){14, 17, 13, 255}) &&
        fill(renderer, thumb, (SDL_Color){98, 81, 43, 255});
}

static bool draw_widget(SvSidebarItemWidget *widget, SDL_Renderer *renderer, SvFont *font,
    SvApp *app, const SvItems *items, SDL_FRect bounds, float scale, SvSidebarItemStyle style,
    bool equipment, bool equipment_received, int occupied, bool interactive, SDL_FPoint pointer)
{
    widget->bounds = bounds;
    widget->header = widget->body = (SDL_FRect){0};
    widget->row_count = 0;
    widget->maximum = 0;
    if (bounds.w <= 2 * scale || bounds.h <= 2 * scale) return true;

    SDL_FRect head = {bounds.x + scale, bounds.y + scale, bounds.w - 2 * scale,
        SDL_min(WIDGET_HEAD * scale, bounds.h - 2 * scale)};
    widget->header = head;
    char count_text[24] = "";
    if (!equipment) snprintf(count_text, sizeof(count_text), "%d / %d", occupied, SV_ITEM_PACK);
    if (!widget_head(renderer, font, bounds, head, equipment ? "EQUIPMENT" : "INVENTORY",
            count_text, scale, interactive, pointer))
        return false;

    SDL_FRect body = {head.x, head.y + head.h, head.w, bounds.h - head.h - 2 * scale};
    if (body.h < 1) return true;
    widget->body = body;
    if (!fill(renderer, body, (SDL_Color){3, 5, 3, 255})) return false;
    if (equipment && !equipment_received) {
        SDL_FRect status = {body.x + 9 * scale, body.y, body.w - 18 * scale,
            SDL_min(body.h, 26 * scale)};
        return label(renderer, font, "Waiting for equipment...", status, 11, scale,
            (SDL_Color){132, 139, 125, 255}, 0);
    }

    float step = ITEM_ROW * scale;
    int count = equipment ? SV_ITEM_TOTAL - SV_ITEM_EQUIPMENT : SV_ITEM_PACK;
    int base = equipment ? SV_ITEM_EQUIPMENT : 0;
    widget->maximum = SDL_max(0.f, count - body.h / step);
    widget->first = SDL_clamp(widget->first, 0.f, widget->maximum);
    float track_width = widget->maximum > 0 ? 5 * scale : 0;
    SDL_Rect original, clip = {(int)SDL_floorf(body.x), (int)SDL_floorf(body.y),
        (int)SDL_ceilf(body.x + body.w) - (int)SDL_floorf(body.x),
        (int)SDL_ceilf(body.y + body.h) - (int)SDL_floorf(body.y)};
    bool clipped = SDL_RenderClipEnabled(renderer);
    if (clipped && (!SDL_GetRenderClipRect(renderer, &original) ||
        !SDL_GetRectIntersection(&clip, &original, &clip))) return true;
    if (!SDL_SetRenderClipRect(renderer, &clip)) return false;
    bool ok = true;
    for (int index = (int)widget->first; index < count; ++index) {
        float y = body.y + (index - widget->first) * step;
        if (y >= body.y + body.h) break;
        SDL_FRect row = {body.x, y, SDL_max(0.f, body.w - track_width), step};
        SDL_FRect visible;
        if (!SDL_GetRectIntersectionFloat(&row, &body, &visible)) continue;
        int slot = base + index;
        const SvItem *item = sv_items_slot(items, slot);
        bool active = interactive && item && item->tval && !item->unavailable;
        if (active) {
            unsigned i = widget->row_count++;
            widget->rows[i].bounds = visible;
            widget->rows[i].slot = slot;
            widget->rows[i].revision = item->revision;
            sv_cursor_interactive(renderer, visible);
        }
        ok = draw_row(renderer, font, app, items, item, slot, equipment, row, scale, style,
            active && contains(visible, pointer.x, pointer.y));
        if (!ok) break;
    }
    if (ok && track_width > 0)
        ok = scrollbar(renderer, body, track_width, count * step, widget->first / widget->maximum, scale);
    return SDL_SetRenderClipRect(renderer, clipped ? &original : NULL) && ok;
}

static SDL_FRect bag_row_bounds(const SvSidebarBags *bags, SvSidebarBagRow row)
{
    SDL_FRect at = bags->content;
    at.y += (row.y - bags->first) * bags->scale;
    at.h = (row.capacity ? BAG_HEAD : ITEM_ROW) * bags->scale;
    return at;
}

static bool bag_group_fill(SDL_Renderer *renderer, SDL_FRect row, SDL_Color accent, bool hover)
{
    const SDL_Color base = {8, 10, 8, 255};
    if (!fill(renderer, row, base)) return false;
    const SDL_FColor right = {base.r / 255.f, base.g / 255.f, base.b / 255.f, 1};
    const SDL_FColor left = {right.r + accent.r * .09f / 255.f,
        right.g + accent.g * .09f / 255.f, right.b + accent.b * .09f / 255.f, 1};
    float end = row.x + row.w * (hover ? 1.f : .6f);
    float bottom = row.y + row.h;
    SDL_Vertex vertices[] = {
        {{row.x, row.y}, left, {0, 0}}, {{end, row.y}, right, {0, 0}},
        {{end, bottom}, right, {0, 0}}, {{row.x, bottom}, left, {0, 0}}
    };
    const int indices[] = {0, 1, 2, 0, 2, 3};
    return SDL_RenderGeometry(renderer, NULL, vertices, SDL_arraysize(vertices),
        indices, SDL_arraysize(indices));
}

static bool draw_bag_group(SDL_Renderer *renderer, SvFont *font, SvApp *app,
    const SvItem *item, SvSidebarBagRow group, SDL_FRect row, float scale, bool hover)
{
    const SDL_Color muted = {132, 137, 128, 255};
    SDL_Color ink = item->unavailable ? muted : term_colour(app, item->attr);
    SDL_Color accent = item->unavailable ? muted : sv_item_list_container_colour(app,item);
    if (!bag_group_fill(renderer, row, hover ? (SDL_Color){255, 213, 122, 255} : accent, hover) ||
        (group.y > 0 && !fill(renderer, (SDL_FRect){row.x, row.y, row.w, 1},
            (SDL_Color){59, 49, 29, 255})) ||
        !fill(renderer, (SDL_FRect){row.x, row.y + row.h - 1, row.w, 1},
            (SDL_Color){59, 49, 29, 255}) ||
        (hover && (!SDL_SetRenderDrawColor(renderer, 178, 138, 61, 255) ||
            !SDL_RenderRect(renderer, &row)))) return false;

    float icon_width = SDL_min(22 * scale, row.w * .18f);
    float slot_width = SDL_min(24 * scale, row.w * .20f);
    float count_width = SDL_min(57 * scale, row.w * .34f);
    float icon_size = SDL_min(12 * scale, icon_width);
    char slot[] = {'[', (char)('a' + group.slot), ']', '\0'};
    char count[24];
    snprintf(count, sizeof(count), "%u / %u", group.used, group.capacity);
    SDL_FRect icon = {row.x + (icon_width - icon_size) / 2,
        row.y + (row.h - icon_size) / 2, icon_size, icon_size};
    SDL_FRect key = {row.x + icon_width, row.y, slot_width, row.h};
    SDL_FRect name = {key.x + slot_width, row.y, row.w - icon_width - slot_width - count_width, row.h};
    SDL_FRect amount = {row.x + row.w - count_width, row.y, count_width - 7 * scale, row.h};
    return sv_hud_icon_draw(renderer, SV_HUD_ICON_ITEM_BAG, icon, accent) &&
        label(renderer, font, slot, key, 9, scale, muted, 0) &&
        draw_name(renderer, font, app, item, name, scale, ink, item->unavailable) &&
        label(renderer, font, count, amount, 8, scale, muted, 1);
}

static bool draw_bags(SvSidebarBags *bags, SDL_Renderer *renderer, SvFont *font,
    SvApp *app, const SvItems *items, SDL_FRect bounds, float scale,
    SvSidebarItemStyle style, bool interactive, SDL_FPoint pointer)
{
    bags->bounds = bounds;
    bags->header = bags->body = bags->content = (SDL_FRect){0};
    bags->maximum = 0;
    bags->scale = scale;
    if (bounds.w <= 2 * scale || bounds.h <= 2 * scale) return true;

    SDL_FRect head = {bounds.x + scale, bounds.y + scale, bounds.w - 2 * scale,
        SDL_min(WIDGET_HEAD * scale, bounds.h - 2 * scale)};
    bags->header = head;
    char text[24];
    snprintf(text, sizeof(text), "%d CONTAINER%s", bags->containers, bags->containers == 1 ? "" : "S");
    if (!widget_head(renderer, font, bounds, head, "BAGS", text, scale, interactive, pointer))
        return false;

    SDL_FRect body = {head.x, head.y + head.h, head.w, bounds.h - head.h - 2 * scale};
    if (body.h < 1) return true;
    bags->body = body;
    if (!fill(renderer, body, (SDL_Color){9, 12, 9, 255})) return false;
    bags->maximum = SDL_max(0.f, bags->height - body.h / scale);
    bags->first = SDL_clamp(bags->first, 0.f, bags->maximum);
    if (!bags->containers) {
        SDL_FRect status = {body.x + 9 * scale, body.y, body.w - 18 * scale, SDL_min(body.h, 26 * scale)};
        return label(renderer, font, "No containers", status, 11, scale, (SDL_Color){132, 139, 125, 255}, 0);
    }

    float track_width = bags->maximum > 0 ? 5 * scale : 0;
    bags->content = body;
    bags->content.w = SDL_max(0.f, body.w - track_width);
    SDL_Rect original, clip = {(int)SDL_floorf(body.x), (int)SDL_floorf(body.y),
        (int)SDL_ceilf(body.x + body.w) - (int)SDL_floorf(body.x),
        (int)SDL_ceilf(body.y + body.h) - (int)SDL_floorf(body.y)};
    bool clipped = SDL_RenderClipEnabled(renderer);
    if (clipped && (!SDL_GetRenderClipRect(renderer, &original) ||
        !SDL_GetRectIntersection(&clip, &original, &clip))) return true;
    if (!SDL_SetRenderClipRect(renderer, &clip)) return false;

    bool ok = true;
    for (int i = 0; i < bags->row_count; ++i) {
        SvSidebarBagRow entry = bags->rows[i];
        SDL_FRect row = bag_row_bounds(bags, entry), visible;
        if (row.y >= body.y + body.h) break;
        if (!SDL_GetRectIntersectionFloat(&row, &bags->content, &visible)) continue;
        const SvItem *item = sv_items_slot(items, entry.slot);
        if (!item || !item->tval) continue;

        bool active = interactive && !item->unavailable;
        bool hover = active && contains(visible, pointer.x, pointer.y);
        if (active) sv_cursor_interactive(renderer, visible);
        ok = entry.capacity ? draw_bag_group(renderer, font, app, item, entry, row, scale, hover) :
            draw_row(renderer, font, app, items, item, entry.slot, false, row, scale, style, hover);
        if (!ok) break;
    }
    if (ok && track_width > 0)
        ok = scrollbar(renderer, body, track_width, bags->height * scale, bags->first / bags->maximum, scale);
    return SDL_SetRenderClipRect(renderer, clipped ? &original : NULL) && ok;
}

bool sv_sidebar_items_draw(SvSidebarItems *sidebar, SDL_Renderer *renderer, SvFont *font,
    SvApp *app, SvAppView view, const SvSidebarLayout *layout, float scale,
    SvSidebarItemStyle style, bool interactive)
{
    const SvItems *items = sv_app_items(app);
    sync_items(sidebar, items, view.generation);
    sidebar->valid = false;
    SDL_FPoint pointer = {-1, -1};
    SDL_Window *window = SDL_GetRenderWindow(renderer);
    if (interactive && SDL_GetMouseFocus() == window) {
        float density = SDL_GetWindowPixelDensity(window);
        SDL_GetMouseState(&pointer.x, &pointer.y);
        pointer.x *= density;
        pointer.y *= density;
    }
    bool ok = draw_widget(&sidebar->inventory, renderer, font, app, items, layout->inventory,
        scale, style, false, false, sidebar->occupied, interactive, pointer) &&
        draw_widget(&sidebar->equipment, renderer, font, app, items, layout->equipment,
            scale, style, true, sidebar->equipment_received, 0, interactive, pointer) &&
        draw_bags(&sidebar->bags, renderer, font, app, items, layout->bags,
            scale, style, interactive, pointer);
    sidebar->valid = ok && interactive;
    return ok;
}

static SvSidebarItemHit widget_hit(const SvSidebarItemWidget *widget, uint64_t generation,
    bool equipment, float x, float y)
{
    if (contains(widget->header, x, y))
        return (SvSidebarItemHit){.generation = generation, .slot = -1,
            .target = equipment ? SV_SIDEBAR_EQUIPMENT : SV_SIDEBAR_INVENTORY};
    for (unsigned i = 0; i < widget->row_count; ++i) {
        if (contains(widget->rows[i].bounds, x, y))
            return (SvSidebarItemHit){.target = SV_SIDEBAR_ITEM_ACTION, .generation = generation,
                .revision = widget->rows[i].revision, .slot = widget->rows[i].slot};
    }
    return (SvSidebarItemHit){0};
}

static SvSidebarItemHit bag_hit(const SvSidebarBags *bags, const SvItems *items, uint64_t generation,
    float x, float y)
{
    if (!sv_items_bags_supported(items)) return (SvSidebarItemHit){0};
    if (contains(bags->header, x, y))
        return (SvSidebarItemHit){.target = SV_SIDEBAR_BROWSE, .generation = generation, .slot = -1};
    if (!contains(bags->content, x, y)) return (SvSidebarItemHit){0};
    for (int i = 0; i < bags->row_count; ++i) {
        SvSidebarBagRow row = bags->rows[i];
        if (!contains(bag_row_bounds(bags, row), x, y)) continue;
        const SvItem *item = sv_items_find(items, row.slot);
        if (!item) break;
        int bag = row.capacity ? row.slot : row.slot / SV_ITEM_BAG_MULTIPLIER - 1;
        return (SvSidebarItemHit){.target = row.capacity ? SV_SIDEBAR_BAG : SV_SIDEBAR_ITEM_ACTION,
            .generation = generation, .revision = item->revision, .slot = row.slot,
            .bag_generation = sv_items_bag_generation(items, bag)};
    }
    return (SvSidebarItemHit){0};
}

SvSidebarItemHit sv_sidebar_items_hit(const SvSidebarItems *sidebar, const SvItems *items,
    float x, float y)
{
    if (!sidebar->valid) return (SvSidebarItemHit){0};
    if (contains(sidebar->inventory.bounds, x, y))
        return widget_hit(&sidebar->inventory, sidebar->generation, false, x, y);
    if (contains(sidebar->bags.bounds, x, y)) {
        if (sidebar->item_revision != sv_items_revision(items)) return (SvSidebarItemHit){0};
        return bag_hit(&sidebar->bags, items, sidebar->generation, x, y);
    }
    return widget_hit(&sidebar->equipment, sidebar->generation, true, x, y);
}

bool sv_sidebar_items_scroll(SvSidebarItems *sidebar, float x, float y, float lines)
{
    if (!sidebar->valid || !lines) return false;
    SvSidebarBags *bags = &sidebar->bags;
    if (contains(bags->bounds, x, y)) {
        float first = SDL_clamp(bags->first - 3 * ITEM_ROW * lines, 0.f, bags->maximum);
        if (first == bags->first) return false;
        bags->first = first;
        bags->content = (SDL_FRect){0};
        return true;
    }
    SvSidebarItemWidget *widget = contains(sidebar->inventory.bounds, x, y) ?
        &sidebar->inventory : &sidebar->equipment;
    if (!contains(widget->bounds, x, y)) return false;
    float first = SDL_clamp(widget->first - 3 * lines, 0.f, widget->maximum);
    if (first == widget->first) return false;
    widget->first = first;
    widget->row_count = 0;
    return true;
}

void sv_sidebar_items_invalidate(SvSidebarItems *sidebar)
{
    sidebar->valid = false;
}
