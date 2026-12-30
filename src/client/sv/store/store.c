#include "store/store.h"
#include "app.h"
#include "settings/item-inscription.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool home(const SvStore *store)
{
    return store->store_num == STORE_HOME || store->store_num == STORE_HOME_DUN;
}

static bool available(const SvStore *store, int index)
{
    return index >= 0 && index < store->stock_num && index < SV_STORE_MAX &&
           store->stock[index].present;
}

static bool action_exists(const SvStore *store, int slot)
{
    return slot >= 0 && slot < SV_STORE_ACTIONS && store->actions[slot].action != 0;
}

SvStoreActions sv_store_actions(const SvStore *store)
{
    SvStoreActions a = {.buy = -1, .examine = -1, .sell = -1, .steal = -1};
    for (int i = 0; i < SV_STORE_ACTIONS; ++i) {
        if (!action_exists(store, i)) continue;
        int *slot = NULL;
        switch (store->actions[i].bact) {
        case BACT_BUY: slot = &a.buy; break;
        case BACT_EXAMINE: slot = &a.examine; break;
        case BACT_SELL: slot = &a.sell; break;
        case BACT_STEAL: slot = &a.steal; break;
        }
        if (slot && *slot < 0) *slot = i;
        else a.services[a.count++] = i;
    }
    a.stock = store->stock_num > 0 || home(store) || a.buy >= 0 || a.examine >= 0;
    return a;
}

/* Keyboard and pointer share the same ordering, even with holes in BACT.
 * The service menu is vertical. In shops the trade shortcuts form
 * one row above the service strip. */
static int next_action(const SvStore *store, int focus, int key)
{
    SvStoreActions a = sv_store_actions(store);
    int slots[SV_STORE_ACTIONS], rows[SV_STORE_ACTIONS], n = 0;
    if (a.buy >= 0) { slots[n] = a.buy; rows[n++] = 0; }
    if (a.examine >= 0) { slots[n] = a.examine; rows[n++] = 0; }
    if (a.stock && a.sell >= 0) { slots[n] = a.sell; rows[n++] = 0; }
    for (int i = 0; i < a.count; ++i) {
        slots[n] = a.services[i];
        rows[n++] = a.stock ? 2 : i;
    }
    if (!a.stock && a.sell >= 0) { slots[n] = a.sell; rows[n++] = a.count; }
    if (a.steal >= 0) { slots[n] = a.steal; rows[n++] = a.stock ? 2 : a.count + 1; }
    if (focus < 0) return n ? slots[0] : -1;
    bool vertical = key == SV_STORE_UP || key == SV_STORE_DOWN;
    int step = key == SV_STORE_UP || key == SV_STORE_LEFT ? -1 : 1;
    for (int i = 0; i < n; ++i) {
        if (slots[i] != focus) continue;
        for (int j = i + step; j >= 0 && j < n; j += step) {
            if (vertical == (rows[i] != rows[j])) return slots[j];
        }
    }
    return focus;
}

static SvResult finish(SvStoreInput *s, const char *notice)
{
    s->stage = SV_STORE_ROOT;
    s->flow = SV_STORE_FLOW_NONE;
    s->action_slot = s->item_slot = -1;
    s->stock_revision = s->action_revision = s->item_revision = 0;
    s->child = SV_STORE_CHILD_NONE;
    s->one = s->pending = false;
    s->raw_key = 0;
    s->command = (SvStoreCommand){0};
    s->message[0] = s->prompt[0] = 0;
    if (s->quantity.active || s->quantity.completed) sv_quantity_reset(&s->quantity);
    snprintf(s->notice, sizeof(s->notice), "%s", notice ? notice : "");
    return SV_OK;
}

static bool current(const SvStoreInput *s, const SvAppView *v)
{
    return v->store && v->store->open && !v->store->special &&
           v->generation == s->generation && v->store->sequence == s->sequence;
}

/* Revalidate earlier choices before a later step or a deferred send. */
static const char *changed(const SvStoreInput *s, const SvAppView *v)
{
    const SvStore *store = v->store;
    if (s->stage == SV_STORE_OFFER &&
        (!store->sell_pending || s->offer_sequence != store->offer_sequence))
        return "The offer has changed.";
    if (s->action_slot >= 0 && (!action_exists(store, s->action_slot) ||
        store->actions[s->action_slot].revision != s->action_revision))
        return "This action has changed.";
    if (s->stock_revision) {
        if (!available(store, s->index) || store->stock[s->index].revision != s->stock_revision)
            return "The selected stock has changed.";
        if (s->flow == SV_STORE_FLOW_BUY && store->stock[s->index].price > v->hud.currency.carried)
            return "You do not have enough gold.";
    }
    if (s->item_slot >= 0) {
        const SvItem *item = sv_items_find(s->options.items, s->item_slot);
        if (!item || item->revision != s->item_revision) return "The selected item has changed.";
        if (s->item_slot >= SV_ITEM_BAG_MULTIPLIER &&
            sv_items_bag_generation(s->options.items, s->item_slot / SV_ITEM_BAG_MULTIPLIER - 1)
                != s->bag_generation)
            return "The selected bag has changed.";
    }
    return NULL;
}

static SvResult flush(SvStoreInput *s, SvProtocol *protocol)
{
    SvResult result;
    if (s->raw_key) result = sv_protocol_raw_key(protocol, s->raw_key);
    else if (s->message[0]) result = sv_protocol_send_message(protocol, s->message);
    else result = sv_protocol_send_store(protocol, &s->command);
    if (result == SV_BACKPRESSURE) return result;
    bool release = s->command.kind == SV_STORE_CONFIRM;
    finish(s, result == SV_OK ? NULL : "Unable to send the store command.");
    if (release) s->child = SV_STORE_CHILD_DECLINE;
    return result;
}

static SvResult send_command(SvStoreInput *s, SvProtocol *protocol, SvStoreCommand command)
{
    s->command = command;
    s->pending = true;
    SvResult result = flush(s, protocol);
    return result == SV_BACKPRESSURE ? SV_OK : result;
}

static int find_row(const SvStore *store, int first, int end, int step)
{
    for (int i = first; i != end; i += step)
        if (available(store, i) && (home(store) || store->stock[i].weight >= 0)) return i;
    return -1;
}

static void page(SvStoreInput *s, const SvStore *store, int top)
{
    if (s->top != top) {
        s->top = top;
        s->previous = s->index = -1;
    }
    /* Signs retain their wire positions but have no clickable product row. */
    if (s->index < top || s->index >= top + s->page_size || !available(store, s->index) ||
        (!s->stock_revision && !home(store) && store->stock[s->index].weight < 0)) {
        int start = s->index >= top && s->index < top + s->page_size ? s->index : top;
        s->index = find_row(store, start, top - 1, -1);
        if (s->index < 0) s->index = find_row(store, start, top + s->page_size, 1);
    }
    if (!available(store, s->previous) || store->stock[s->previous].number <= 1 ||
        store->stock[s->previous].tval != s->previous_tval ||
        store->stock[s->previous].sval != s->previous_sval)
        s->previous = -1;
    if (!action_exists(store, s->action_focus)) s->action_focus = -1;
}

SvResult sv_store_sync(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol)
{
    const SvStore *store = v->store;
    if (!current(s, v) || !s->page_size) {
        SvStoreOptions options = s->options;
        *s = (SvStoreInput){.options = options, .previous = -1, .index = -1,
                            .action_focus = -1, .action_slot = -1, .item_slot = -1};
        if (!store || !store->open || store->special) return SV_OK;
        s->sequence = store->sequence;
        s->generation = v->generation;
    }
    const char *error = changed(s, v);
    if (error) finish(s, error);
    int size = s->options.big_map ? 26 : 12;
    int top = s->top;
    if (s->page_size != size) {
        top = s->index < 0 ? 0 : (s->index / size) * size;
        s->top = top; /* Changing map height preserves the absolute choice. */
        s->previous = -1;
        s->page_size = size;
    }
    if (top >= store->stock_num) top = store->stock_num ? ((store->stock_num - 1) / size) * size : 0;
    page(s, store, top);
    if (s->stage == SV_STORE_STOCK && s->index < 0) finish(s, "This page is empty.");
    if (s->stage == SV_STORE_STOCK && s->previous < 0)
        s->prompt[s->prompt_length] = 0;
    if (s->pending) {
        SvResult sent = flush(s, protocol);
        if (sent != SV_OK) return sent;
    }
    /* SELL has no transaction ID. Only a new reception in this visit may
     * trigger a question or an automatic response. */
    if (store->sell_pending && store->offer_sequence != s->offer_sequence) {
        finish(s, NULL);
        s->offer_sequence = store->offer_sequence;
        s->stage = SV_STORE_OFFER;
        if (store->store_num == STORE_MATHOM_HOUSE)
            strcpy(s->prompt, "Really donate it?");
        else snprintf(s->prompt, sizeof(s->prompt), "Accept %d gold?", store->offer);
        if (s->options.no_verify_sell) {
            s->pending = true;
            s->command.kind = SV_STORE_CONFIRM;
        }
    }
    return s->pending ? flush(s, protocol) : SV_OK;
}

static int buy_default(const SvStoreInput *s, const char *name)
{
    const char *requirement = strchr(name, '{');
    if (!requirement || s->options.auto_inscr_off) return 0;
    const char *inscription = strchr(requirement + 1, '{');
    if (!(inscription && !NAME_DISCARDABLE_INSCR(inscription)) && !strpbrk(name, "!@")) {
        /* scan_auto_inscriptions_for_limit uses the first match, even if its
         * tag is empty or would be filtered out by auto-application. */
        const SvStartupIns *ins = s->options.ins;
        if (!ins) return 0;
        const char *tag = NULL;
        for (size_t i = 0; i < ins->count; ++i) {
            const SvStartupInsRule *rule = &ins->rules[i];
            if (!rule->disabled && *rule->match && strcmp(rule->match, "#") &&
                sv_item_inscription_matches(rule->match, name)) {
                tag = rule->tag;
                break;
            }
        }
        if (!tag) return 0;
        name = tag;
    }
    SvItem item = {0};
    const char *guard = strchr(name, '!');
    if (!guard) return 0;
    snprintf(item.name, sizeof(item.name), "%s", guard);
    return sv_item_action_guard_count(&item);
}

static void quantity(SvStoreInput *s, int32_t initial, int32_t maximum, bool shortcut)
{
    sv_quantity_begin(&s->quantity, initial, maximum, shortcut);
    s->stage = SV_STORE_QUANTITY;
}

static SvResult purchase(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol)
{
    const SvStoreItem *row = &v->store->stock[s->index];
    int32_t gold = v->hud.currency.carried;
    if (row->price > gold) return finish(s, "You do not have enough gold.");
    if (row->tval == TV_GOLD) {
        snprintf(s->prompt, sizeof(s->prompt), "How much gold? (1-%d)", row->pval);
        quantity(s, 1, row->pval, false);
    } else if (row->number > 1 && !s->one) {
        int limit = buy_default(s, row->name);
        int afford = row->price > 0 && !home(v->store) ? gold / row->price : row->number;
        int maximum = afford < row->number ? afford : row->number;
        int initial = limit <= 0 ? 1 : limit <= afford ? limit : maximum;
        if (home(v->store))
            snprintf(s->prompt, sizeof(s->prompt), "How many to take? (1-%d)", maximum);
        else if (maximum == 1)
            snprintf(s->prompt, sizeof(s->prompt), "Quantity (1) at %d Au each", row->price);
        else
            snprintf(s->prompt, sizeof(s->prompt), "Quantity (1-%d) at %d Au each", maximum, row->price);
        /* When only one is affordable the original prompt has no input cap. */
        quantity(s, initial, maximum == 1 ? -1 : maximum, maximum != 1);
    } else {
        return send_command(s, protocol, (SvStoreCommand){.kind = SV_STORE_PURCHASE,
                            .item = s->index, .amount = 1});
    }
    return SV_OK;
}

static SvResult sell(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol, int32_t amount)
{
    if (v->store->store_num == STORE_MATHOM_HOUSE) {
        const SvItem *item = sv_items_find(s->options.items, s->item_slot);
        s->stage = SV_STORE_DONATE;
        s->amount = amount;
        if (item->count == amount)
            snprintf(s->prompt, sizeof(s->prompt), "Really donate %.140s?", item->name);
        else
            snprintf(s->prompt, sizeof(s->prompt), "Really donate %d of your %.120s?", amount, item->name);
        return SV_OK;
    }
    return send_command(s, protocol, (SvStoreCommand){.kind = SV_STORE_SELL,
                        .item = s->item_slot, .amount = amount});
}

static bool service_filter(void *context, const SvItems *items, const SvItem *item, int slot)
{
    (void)items;
    (void)slot;
    const SvStoreInput *s = context;
    unsigned flags = s->command_flags;
    if ((flags & BACT_F_NO_ART) && item->artifact) return false;
    if (flags & BACT_F_ARMOUR)
        return !(flags & BACT_F_TOGGLE_CLOAKS) || item->tval != TV_CLOAK;
    if (flags & BACT_F_TOGGLE_CLOAKS) return item->tval == TV_CLOAK;
    if (flags & BACT_F_AMMO) return is_ammo(item->tval);
    if (flags & BACT_F_RANGED) return item->tval == TV_BOW || item->tval == TV_BOOMERANG;
    if (flags & BACT_F_MELEE) return is_melee_weapon(item->tval);
    return item->tval == TV_TRAPKIT && is_firearm_trapkit(item->sval);
}

static SvResult select_item(SvStoreInput *s, const SvStore *store, unsigned flags)
{
    SvItemSelectPolicy p = {
        .sources = SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_EQUIPMENT | SV_ITEM_SOURCE_BAG,
        .bag = -1, .id_selection = s->options.id_selection, .inventory_first = true,
        .unprefer_bag = true, .autoswitch = true, .name_search = true,
        .prompt = "Which item?", .empty = "You do not have an eligible item."
    };
    s->command_flags = flags;
    if (s->flow == SV_STORE_FLOW_SELL) {
        p.prompt = home(store) ? "Drop what?" :
            store->store_num == STORE_MATHOM_HOUSE ? "Donate what?" : "Sell what?";
        p.name_search = false;
    } else if (flags & BACT_F_STAR_ID) p.hint = ITH_STARID;
    else if (flags & BACT_F_ID) p.hint = ITH_ID;
    else if (flags & (BACT_F_ARMOUR | BACT_F_TOGGLE_CLOAKS)) {
        if (flags & BACT_F_ARMOUR)
            p.hint = flags & BACT_F_NO_SHIELDS ? ITH_ARMOUR_NO_SHIELD : ITH_ARMOUR;
        p.prompt = "Which armour?";
        p.context_filter = service_filter;
    } else if (flags & BACT_F_WEAPON) {
        p.hint = flags & BACT_F_NO_ART ? ITH_ENCH_WEAP : ITH_WEAPON;
        p.prompt = "Which weapon?";
    } else if (flags & (BACT_F_AMMO | BACT_F_RANGED | BACT_F_MELEE | BACT_F_TRAPKIT_FA)) {
        p.context_filter = service_filter;
        if (flags & BACT_F_AMMO) p.prompt = "What ammunition?";
        else if (flags & BACT_F_RANGED) p.prompt = "Which ranged weapon?";
        else if (flags & BACT_F_MELEE) p.prompt = "Which melee weapon?";
        else {
            p.prompt = "Which firearm trapkit?";
            p.unprefer_bag = false;
        }
    } else p.name_search = false;
    p.filter_context = s;
    s->policy = p;
    strcpy(s->prompt, p.prompt);
    s->stage = SV_STORE_ITEM;
    s->child = SV_STORE_CHILD_ITEM;
    return SV_OK;
}

static SvResult service(SvStoreInput *s, const SvStore *store, SvProtocol *protocol)
{
    const SvStoreAction *action = &store->actions[s->action_slot];
    /* The original store_do_command puts either selector's result into item.
     * If both are requested, the inventory choice replaces the stock slot. */
    if (action->flags & BACT_F_INVENTORY && s->item_slot < 0)
        return select_item(s, store, action->flags);
    int slot = s->item_slot >= 0 ? s->item_slot : s->stock_revision ? s->index : 0;
    s->command = (SvStoreCommand){.kind = SV_STORE_CMD, .action = action->action, .item = slot};
    if (action->flags & (BACT_F_GOLD_MORE | BACT_F_GOLD)) {
        int32_t wager = s->options.wager > 0 ? s->options.wager : 10;
        quantity(s, action->flags & BACT_F_GOLD_MORE ? wager : 1, -1, true);
        strcpy(s->prompt, "How much gold?");
        return SV_OK;
    }
    return send_command(s, protocol, s->command);
}

SvResult sv_store_item(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol,
                       int slot, bool verified)
{
    if (!current(s, v) || s->stage != SV_STORE_ITEM || s->pending) return SV_STALE;
    s->child = SV_STORE_CHILD_NONE;
    if (slot < 0) return finish(s, NULL);
    const char *error = changed(s, v);
    if (error) return finish(s, error);
    const SvItem *item = sv_item_policy_candidate(&s->policy, s->options.items, slot, s->policy.sources);
    if (!item) return finish(s, "The selected item is unavailable.");
    s->item_slot = slot;
    s->item_revision = item->revision;
    if (slot >= SV_ITEM_BAG_MULTIPLIER)
        s->bag_generation = sv_items_bag_generation(s->options.items, slot / SV_ITEM_BAG_MULTIPLIER - 1);
    if (s->flow == SV_STORE_FLOW_SERVICE) return service(s, v->store, protocol);
    if (item->count <= 1 || sv_item_action_cheap_stack(item, s->options.whole_ammo_stack, verified))
        return sell(s, v, protocol, item->count);
    int keep = sv_item_action_guard_count(item);
    int amount = item->count > keep ? item->count - keep : item->count;
    quantity(s, amount, item->count, true);
    snprintf(s->prompt, sizeof(s->prompt), "How many? (1-%d)", item->count);
    return SV_OK;
}

static SvResult amount_done(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol)
{
    int32_t amount;
    if (!sv_quantity_take(&s->quantity, &amount)) return SV_OK;
    switch (s->flow) {
    case SV_STORE_FLOW_SELL: return sell(s, v, protocol, amount);
    case SV_STORE_FLOW_DEPOSIT:
        return send_command(s, protocol, (SvStoreCommand){.kind = SV_STORE_SELL,
                            .item = 9999, .amount = amount});
    case SV_STORE_FLOW_BUY:
        if (!amount && v->store->stock[s->index].tval != TV_GOLD) return finish(s, NULL);
        return send_command(s, protocol, (SvStoreCommand){.kind = SV_STORE_PURCHASE,
                            .item = s->index, .amount = amount});
    case SV_STORE_FLOW_SERVICE:
        if (!amount) return finish(s, NULL);
        s->command.gold = amount;
        return send_command(s, protocol, s->command);
    default: return SV_INVALID;
    }
}

SvResult sv_store_edit(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol, SvEditKey key)
{
    if (!current(s, v) || s->stage != SV_STORE_QUANTITY || s->pending) return SV_STALE;
    const char *error = changed(s, v);
    if (error) return finish(s, error);
    sv_quantity_edit(&s->quantity, key);
    return amount_done(s, v, protocol);
}

static void spell_names(SvLuaRuntime *lua, const SvStoreItem *row, char *out, size_t capacity)
{
    size_t count = 0, used = 0;
    int ids[SV_SPELL_ROWS];
    if (!lua || row->sval == SV_SPELLBOOK) return;
    if (is_custom_tome(row->sval)) {
        for (size_t i = 0; i < 9; ++i)
            if (row->xtra[i] > 0) ids[count++] = row->xtra[i] - 1;
    } else if (sv_lua_game_book(lua, -1, row->sval, -1, ids, SV_SPELL_ROWS, &count) != SV_LUA_OK)
        return;
    for (size_t i = 0; i < count; ++i) {
        char name[SV_SPELL_NAME];
        if (sv_lua_game_spell_short_name(lua, ids[i], name, sizeof(name)) != SV_LUA_OK) continue;
        size_t length = strlen(name);
        if (used + (used != 0) + length >= capacity) return;
        if (used) out[used++] = ',';
        memcpy(out + used, name, length + 1);
        used += length;
    }
}

static void format_price(char price[32], int multiplier, int32_t value)
{
    if (value == -3) {
        strcpy(price, "\377DSOLD OUT\377s");
        return;
    }
    const char *colour = multiplier > 10 ? "\377r" : multiplier < 10 ? "\377g" : "";
    const char *unit = "";
    if (value >= 10000000) { unit = "M"; value /= 1000000; }
    else if (value >= 10000) { unit = "k"; value /= 1000; }
    snprintf(price, 32, "%s%d%s Au%s", colour, value, unit, *colour ? "\377s" : "");
}

static SvResult paste(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol)
{
    const SvStore *store = v->store;
    const SvStoreItem *row = &store->stock[s->index];
    static const char colours[] = "dwsorgbuDWvyRGBU" "mpfcaeCSHLAMIwwh"
                                  "PxnTqFVtENQYilOk" "KjJXz23Zw0145678";
    char colour = store->attr == TERM_SEL_GREEN ? '9' :
        store->attr < sizeof(colours) - 1 ? colours[store->attr] : 'w';
    char price[32] = "", spells[SV_ITEM_CHAT_BYTES] = "";
    const char *powers = "";
    if (!home(store)) {
        powers = row->powers;
        if (row->price >= 0 || row->price == -3) {
            format_price(price, store->price_mul, row->price);
            if (row->tval == TV_BOOK) {
                spell_names(s->options.lua, row, spells, sizeof(spells));
                powers = spells;
            }
        }
    }

    /* Legacy store_chat adds an extra space for unpriced objects. Escape
     * only the first colon of global chat, never the channel separator. */
    char body[SV_ITEM_CHAT_BYTES * 3];
    snprintf(body, sizeof(body), "\377s(%d,%d) \377%c%c\377s: %s%s%s%s%s%s%s%s",
        v->hud.depth.x, v->hud.depth.y, colour, store->symbol, *price ? "" : " ", row->name,
        *price ? " (" : "", price, *price ? ")" : "",
        *powers ? " (" : "", powers, *powers ? ")" : "");
    body[SV_ITEM_CHAT_BYTES - 2] = 0;
    size_t used = 0;
    if (s->options.chat >= SV_ITEM_CHAT_PARTY && s->options.chat <= SV_ITEM_CHAT_GUILD) {
        s->message[used++] = " !#$"[s->options.chat];
        s->message[used++] = ':';
        s->message[used++] = ' ';
    }
    const char *colon = used ? NULL : strchr(body, ':');
    for (const char *p = body; *p && used + 1 < sizeof(s->message); ++p) {
        s->message[used++] = *p;
        if (p == colon && p[1] != ':' && used + 1 < sizeof(s->message))
            s->message[used++] = ':';
    }
    if (used && (unsigned char)s->message[used - 1] == 255) --used;
    s->message[used] = 0;
    if (sv_protocol_item_paste_metadata(v->server_flags[1])) {
        char marker[12];
        size_t length = snprintf(marker, sizeof(marker), "\372%u,%u", row->tval, row->sval);
        if (used + length < sizeof(s->message)) memcpy(s->message + used, marker, length + 1);
    }
    return send_command(s, protocol, (SvStoreCommand){0});
}

SvResult sv_store_empty_book(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol, int index)
{
    if (!current(s, v) || s->pending || !available(v->store, index) || index != s->index)
        return SV_STALE;
    const SvStoreItem *row = &v->store->stock[index];
    if (row->tval != TV_BOOK || !is_custom_tome(row->sval) || row->xtra[0]) return SV_STALE;
    s->stock_revision = row->revision;
    return send_command(s, protocol, (SvStoreCommand){.kind = SV_STORE_EXAMINE, .item = index});
}

SvResult sv_store_choose(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol, int index)
{
    if (!current(s, v) || s->pending) return SV_STALE;
    if (s->stage != SV_STORE_ROOT && s->stage != SV_STORE_STOCK) return SV_BUSY;
    const char *error = changed(s, v);
    if (error) return finish(s, error);
    if (index < s->top || index >= s->top + s->page_size || !available(v->store, index)) {
        strcpy(s->notice, "This item is unavailable.");
        return SV_OK;
    }
    s->notice[0] = 0;
    s->index = index;
    s->action_focus = -1;
    if (s->stage == SV_STORE_ROOT) return SV_OK;
    const SvStoreItem *row = &v->store->stock[index];
    s->stock_revision = row->revision;
    s->previous = row->number > 1 ? index : -1;
    s->previous_tval = row->tval;
    s->previous_sval = row->sval;
    switch (s->flow) {
    case SV_STORE_FLOW_BUY: return purchase(s, v, protocol);
    case SV_STORE_FLOW_SERVICE: return service(s, v->store, protocol);
    case SV_STORE_FLOW_PASTE: return paste(s, v, protocol);
    case SV_STORE_FLOW_EXAMINE:
        if (!s->one && row->tval == TV_BOOK) {
            if (is_custom_tome(row->sval) && !row->xtra[0])
                return sv_store_empty_book(s, v, protocol, index);
            finish(s, NULL);
            s->child = SV_STORE_CHILD_BOOK;
            return SV_OK;
        }
        return send_command(s, protocol, (SvStoreCommand){.kind = SV_STORE_EXAMINE, .item = index});
    default: return SV_INVALID;
    }
}

static SvResult pick_stock(SvStoreInput *s, const SvStore *store, const char *prompt)
{
    if (!store->stock_num) return finish(s, home(store) ? "Your home is empty." : "I am currently out of stock.");
    if (!available(store, s->index)) return finish(s, "Waiting for stock information.");
    s->stage = SV_STORE_STOCK;
    s->action_focus = -1;
    snprintf(s->prompt, sizeof(s->prompt), "%s", prompt);
    s->prompt_length = strlen(s->prompt);
    if (s->previous >= 0)
        snprintf(s->prompt + s->prompt_length, sizeof(s->prompt) - s->prompt_length, "  + Previous");
    return SV_OK;
}

static SvResult action(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol, int slot, bool one)
{
    if (!current(s, v) || s->pending) return SV_STALE;
    if (s->stage != SV_STORE_ROOT) return SV_BUSY;
    const SvStore *store = v->store;
    if (!action_exists(store, slot)) return finish(s, "This action is unavailable.");
    const SvStoreAction *a = &store->actions[slot];
    s->action_focus = -1;
    s->notice[0] = 0;
    s->action_slot = slot;
    s->action_revision = a->revision;
    s->one = one;
    switch (a->bact) {
    case BACT_BUY:
        s->flow = SV_STORE_FLOW_BUY;
        return pick_stock(s, store, home(store) ? "Which item do you want to take?" :
                          "Which item do you want to buy?");
    case BACT_SELL:
        s->flow = SV_STORE_FLOW_SELL;
        return select_item(s, store, 0);
    case BACT_EXAMINE:
        s->flow = SV_STORE_FLOW_EXAMINE;
        return pick_stock(s, store, "Which item do you want to examine?");
    default:
        s->flow = SV_STORE_FLOW_SERVICE;
        if (a->flags & BACT_F_STORE_ITEM) return pick_stock(s, store, "Which item?");
        return service(s, store, protocol);
    }
}

SvResult sv_store_action(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol, int slot)
{
    return action(s, v, protocol, slot, false);
}

static int exact(const SvStore *store, int key)
{
    for (int i = 0; i < SV_STORE_ACTIONS; ++i)
        if (action_exists(store, i) && store->actions[i].letter == key) return i;
    return -1;
}

bool sv_store_allows_item(const SvAppView *v, SvItemAction intent)
{
    const SvStore *store = v->store;
    if (!store || !store->open) return true;
    if (store->special) return false;
    switch (intent) {
    case SV_ITEM_ACTION_INSPECT: return exact(store, 'I') < 0;
    case SV_ITEM_ACTION_INSCRIBE: return exact(store, '{') < 0;
    case SV_ITEM_ACTION_UNINSCRIBE: return exact(store, '}') < 0;
    case SV_ITEM_ACTION_DESTROY: return exact(store, v->roguelike ? 4 : 'k') < 0;
    case SV_ITEM_ACTION_WIELD: case SV_ITEM_ACTION_WIELD_SECONDARY: case SV_ITEM_ACTION_TAKE_OFF:
        if (exact(store, 'w') >= 0) return false;
        if (!v->roguelike) return exact(store, 'W') < 0 && exact(store, 't') < 0;
        return exact(store, 'T') < 0 &&
            (intent != SV_ITEM_ACTION_WIELD_SECONDARY || exact(store, 23) < 0);
    default: return false;
    }
}

static void navigate(SvStoreInput *s, const SvStore *store, int key)
{
    if (s->stage == SV_STORE_ROOT && key == '\t') {
        if (s->action_focus < 0) s->action_focus = next_action(store, -1, key);
        else s->action_focus = -1;
    } else if (s->action_focus >= 0) {
        s->action_focus = next_action(store, s->action_focus, key);
    } else if (s->stage == SV_STORE_ROOT && !sv_store_actions(store).stock) {
        s->action_focus = next_action(store, -1, key);
    } else if (s->index >= 0 && (key == SV_STORE_UP || key == SV_STORE_DOWN)) {
        int next = key == SV_STORE_UP ?
            find_row(store, s->index - 1, s->top - 1, -1) :
            find_row(store, s->index + 1, s->top + s->page_size, 1);
        if (next >= 0) s->index = next;
    }
}

static void switch_page(SvStoreInput *s, const SvStore *store, int key)
{
    int pages = (store->stock_num + s->page_size - 1) / s->page_size;
    int number = s->top / s->page_size;
    if (pages <= 1) {
        if (key != '1') strcpy(s->notice, pages ? "Only one page is available." : "No items available.");
        return;
    }
    if (key == ' ' || key == 8 || key == 127) {
        number = (number + (key == ' ' ? 1 : pages - 1)) % pages;
    } else number = key == '0' ? 9 : key - '1';
    if (number >= 0 && number < pages) {
        page(s, store, number * s->page_size);
        s->action_focus = -1;
    } else {
        snprintf(s->notice, sizeof(s->notice), "Choose a page from 1 to %d.", pages);
    }
}

static bool local_key(const SvAppView *v, int key)
{
    switch (key) {
    case ':': case 'i': case 'e': case 'b':
    case 20: case 3: case 24: case 14: case 22:
        return true;
    case 'I': case '{': case '}': case 'w':
        return sv_store_allows_item(v, sv_item_action_binding(key, 0));
    default:
        if (key == (v->roguelike ? 23 : 'W'))
            return sv_store_allows_item(v, SV_ITEM_ACTION_WIELD_SECONDARY);
        if (key == (v->roguelike ? 'T' : 't'))
            return sv_store_allows_item(v, SV_ITEM_ACTION_TAKE_OFF);
        if (key == (v->roguelike ? 4 : 'k'))
            return sv_store_allows_item(v, SV_ITEM_ACTION_DESTROY);
        return false;
    }
}

static SvResult root_key(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol, int key)
{
    const SvStore *store = v->store;
    int slot = exact(store, key);
    if (slot >= 0) return sv_store_action(s, v, protocol, slot);
    for (int i = 0; i < SV_STORE_ACTIONS; ++i) {
        if (!action_exists(store, i)) continue;
        int letter = store->actions[i].letter;
        if ((letter == 'p' || letter == 'g') && key == (v->roguelike ? 26 : 7))
            return action(s, v, protocol, i, true);
        if ((letter == 'p' && key == 'g') || (letter == 'g' && key == 'p') ||
            (letter == 's' && key == 'd') || (letter == 'd' && key == 's') ||
            (letter == 'x' && (key == 'l' || key == 'X')))
            return action(s, v, protocol, i, key == 'X');
    }
    if (key == 27 || key == 17) {
        s->child = SV_STORE_CHILD_LEAVE;
    } else if (key == ' ' || key == 8 || key == 127 || (key >= '0' && key <= '9')) {
        switch_page(s, store, key);
    } else if (key == '\t') {
        navigate(s, store, key);
    } else if (key == '\r' || key == '\n') {
        if (s->action_focus >= 0) return sv_store_action(s, v, protocol, s->action_focus);
    } else if (key == 'c') {
        s->flow = SV_STORE_FLOW_PASTE;
        return pick_stock(s, store, "Which item do you want to paste to chat?");
    } else if (key == '$' && home(store)) {
        s->flow = SV_STORE_FLOW_DEPOSIT;
        strcpy(s->prompt, "How much gold do you want to deposit?");
        quantity(s, 1, -1, true);
    } else if (local_key(v, key)) {
        s->child = SV_STORE_CHILD_LOCAL;
        s->local_key = key;
    } else {
        s->raw_key = key;
        return send_command(s, protocol, (SvStoreCommand){0});
    }
    return SV_OK;
}

/* The editor retains the legacy uncapped mode for typed quantities.
 * Mouse adjustments offer only amounts the displayed transaction permits. */
int32_t sv_store_amount_limit(const SvAppView *v)
{
    const SvStoreInput *s=v->store_input;
    if (s->quantity.maximum>=0) return s->quantity.maximum;
    if (s->flow==SV_STORE_FLOW_BUY) return 1;
    if (s->flow==SV_STORE_FLOW_DEPOSIT) return v->hud.currency.carried;
    return INT32_MAX;
}

SvResult sv_store_key(SvStoreInput *s, const SvAppView *v, SvProtocol *protocol, int key)
{
    if (!current(s, v) || !s->page_size) return SV_STALE;
    if (s->pending || s->child != SV_STORE_CHILD_NONE) return SV_BUSY;
    if (key <= 0 || key > SV_STORE_ALL) return SV_INVALID;
    const char *error = changed(s, v);
    if (error) return finish(s, error);
    s->notice[0] = 0;
    if (key >= SV_STORE_LESS) {
        if (s->stage != SV_STORE_QUANTITY) return SV_STALE;
        int32_t cap = sv_store_amount_limit(v);
        if (cap < 1 || (key == SV_STORE_ALL && cap == INT32_MAX)) return SV_WAITING;
        int64_t value = sv_quantity_preview(&s->quantity);
        value = key == SV_STORE_ALL ? cap : value + (key == SV_STORE_MORE ? 1 : -1);
        int32_t amount = value > cap ? cap : value < 1 ? 1 : (int32_t)value;
        sv_quantity_begin(&s->quantity, amount, s->quantity.maximum, s->quantity.all_shortcut);
        return SV_OK;
    }
    if (key >= SV_STORE_UP) {
        if (s->stage == SV_STORE_ROOT || s->stage == SV_STORE_STOCK)
            navigate(s, v->store, key);
        else if (s->stage == SV_STORE_QUANTITY && (key == SV_STORE_LEFT || key == SV_STORE_RIGHT))
            sv_quantity_edit(&s->quantity, key == SV_STORE_LEFT ? SV_EDIT_LEFT : SV_EDIT_RIGHT);
        return SV_OK;
    }
    bool yes = key == 'Y' || key == 'y';
    switch (s->stage) {
    case SV_STORE_ROOT: return root_key(s, v, protocol, key);
    case SV_STORE_STOCK:
        if (key == 27) return finish(s, NULL);
        if (key == ' ' || key == 8 || key == 127 || (key >= '0' && key <= '9')) {
            switch_page(s, v->store, key);
            return SV_OK;
        }
        if (key == '+' && s->previous >= 0)
            return sv_store_choose(s, v, protocol, s->previous);
        if (key == '\r' || key == '\n') return sv_store_choose(s, v, protocol, s->index);
        if (key >= 'a' && key <= 'z') return sv_store_choose(s, v, protocol, s->top + key - 'a');
        return SV_OK;
    case SV_STORE_QUANTITY:
        sv_quantity_key(&s->quantity, key);
        return amount_done(s, v, protocol);
    case SV_STORE_DONATE:
        if (!yes) return finish(s, NULL);
        return send_command(s, protocol, (SvStoreCommand){.kind = SV_STORE_SELL,
                            .item = s->item_slot, .amount = s->amount});
    case SV_STORE_OFFER:
        if (yes) return send_command(s, protocol, (SvStoreCommand){.kind = SV_STORE_CONFIRM});
        finish(s, NULL);
        s->child = SV_STORE_CHILD_DECLINE;
        return SV_OK;
    case SV_STORE_ITEM: return SV_BUSY;
    }
    return SV_INVALID;
}
