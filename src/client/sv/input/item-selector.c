#include "../../../common/defines.h"
#include "input/item-selector.h"
#include <stdio.h>
#include <string.h>

static SvItemSource source_of(int slot)
{
    if (slot >= SV_ITEM_BAG_MULTIPLIER) return SV_ITEM_SOURCE_BAG;
    return slot >= SV_ITEM_EQUIPMENT ? SV_ITEM_SOURCE_EQUIPMENT : SV_ITEM_SOURCE_INVENTORY;
}

static int bag_of(int slot)
{
    return slot / SV_ITEM_BAG_MULTIPLIER - 1;
}

static int bag_slot(int bag,int index)
{
    return (bag + 1) * SV_ITEM_BAG_MULTIPLIER + index;
}

static bool weapon(const SvItem *item)
{
    return is_melee_weapon(item->tval) || is_ammo(item->tval) ||
        item->tval == TV_BOW || item->tval == TV_BOOMERANG ||
        (item->tval == TV_TRAPKIT && is_firearm_trapkit(item->sval)) ||
        item->tval == TV_DIGGING || item->tval == TV_MSTAFF;
}

static bool rune_target(int tval)
{
    switch (tval) {
    case TV_MSTAFF:case TV_SWORD:case TV_AXE:case TV_BLUNT:case TV_POLEARM:
    case TV_SHIELD:case TV_SOFT_ARMOR:case TV_HARD_ARMOR:case TV_DRAG_ARMOR:
    case TV_CLOAK:case TV_CROWN:case TV_HELM:case TV_GLOVES:case TV_BOOTS:
        return true;
    default:
        return false;
    }
}

static int weight_limit(unsigned hint)
{
    if (hint < ITH_MAX_WEIGHT) return 0;
    return hint == ITH_MAX_WEIGHT ? 4 : (int)(hint - ITH_MAX_WEIGHT);
}

const SvItem *sv_item_policy_candidate(const SvItemSelectPolicy *policy,const SvItems *items,
                                       int slot,unsigned sources)
{
    if (slot < 0 || !(sources & source_of(slot))) return NULL;
    const SvItem *item = sv_items_find(items,slot);
    if (!item || item->tval == TV_GOLD) return NULL;
    if (policy->filter && !policy->filter(items,item,slot)) return NULL;
    if (policy->context_filter && !policy->context_filter(policy->filter_context,items,item,slot)) return NULL;
    if (policy->tval && item->tval != policy->tval) return NULL;
    int weight = policy->max_weight ? policy->max_weight : weight_limit(policy->hint);
    if (weight && (int64_t)item->weight * item->count > weight) return NULL;
    bool allowed;
    switch (policy->hint) {
    case ITH_RECHARGE:
        allowed = item->tval == TV_ROD || item->tval == TV_STAFF || item->tval == TV_WAND ||
            (item->tval == TV_MSTAFF && item->rechargeable);
        break;
    case ITH_ENCH_AC:case ITH_ENCH_AC_NO_SHIELD:case ITH_ARMOUR:case ITH_ARMOUR_NO_SHIELD:
        allowed = is_armour(item->tval);
        if (policy->hint == ITH_ENCH_AC || policy->hint == ITH_ENCH_AC_NO_SHIELD)
            allowed = allowed && !item->artifact;
        if (policy->hint == ITH_ENCH_AC_NO_SHIELD || policy->hint == ITH_ARMOUR_NO_SHIELD)
            allowed = allowed && item->tval != TV_SHIELD;
        break;
    case ITH_ENCH_WEAP:case ITH_WEAPON:
        allowed = weapon(item) && (policy->hint != ITH_ENCH_WEAP || !item->artifact);
        break;
    case ITH_CUSTOM_TOME:
        allowed = item->tval == TV_BOOK && item->sval == SV_SPELLBOOK;
        break;
    case ITH_RUNE_ENCHANT:
        allowed = source_of(slot) == SV_ITEM_SOURCE_EQUIPMENT && rune_target(item->tval);
        break;
    case ITH_ID:
        allowed = !policy->id_selection || !(item->ident & 0x6);
        break;
    case ITH_STARID:
        allowed = !policy->id_selection || !(item->ident & 0x4);
        break;
    case ITH_CHEMICAL:
        allowed = item->tval == TV_CHEMICAL || item->tval == TV_BOTTLE ||
            item->tval == TV_POTION || item->tval == TV_POTION2 ||
            item->tval == TV_SCROLL || item->tval == TV_FLASK;
        break;
    default:
        allowed = true;
        break;
    }
    return allowed ? item : NULL;
}

static const SvItem *eligible(const SvItemSelector *selector,const SvItems *items,int slot,
                              unsigned sources)
{
    return sv_item_policy_candidate(&selector->policy,items,slot,sources);
}

static const char *name_prompt(unsigned hint)
{
    switch (hint) {
    case ITH_RECHARGE:return "Device name?";
    case ITH_ENCH_AC:case ITH_ENCH_AC_NO_SHIELD:case ITH_ARMOUR:case ITH_ARMOUR_NO_SHIELD:
        return "Armour name?";
    case ITH_ENCH_WEAP:case ITH_WEAPON:return "Weapon name?";
    case ITH_CUSTOM_TOME:return "Book name?";
    case ITH_CHEMICAL:return "Which ingredient?";
    default:return "Item name?";
    }
}

static void prompt(SvItemSelector *selector,const char *text)
{
    snprintf(selector->view.prompt,sizeof(selector->view.prompt),"%s",text);
}

static void hint(SvItemSelector *selector,const char *text)
{
    snprintf(selector->view.hint,sizeof(selector->view.hint),"%s",text);
}

static void pick_phase(SvItemSelector *selector)
{
    selector->view.phase = SV_ITEM_SELECT_PICK;
    prompt(selector,selector->policy.prompt ? selector->policy.prompt : "Which item?");
    selector->selected_slot = -1;
    selector->selected_revision = 0;
    selector->view.answer_waiting = false;
    selector->view.length = selector->view.cursor = selector->view.anchor = 0;
    selector->view.text[0] = 0;
}

static void set_source(SvItemSelector *selector,SvItemSource source,int bag)
{
    selector->view.source = source;
    selector->view.bag = bag;
    selector->view.focus_slot = -1;
    selector->focus_revision = 0;
    selector->focus_moved = false;
}

void sv_item_selector_reset(SvItemSelector *selector)
{
    *selector = (SvItemSelector){.view={.bag=-1,.focus_slot=-1},.selected_slot=-1};
}

static bool is_container(const SvItems *items,int slot)
{
    return slot >= 0 && slot < SV_ITEM_PACK && sv_items_bag_capacity(items,slot) != 0;
}

bool sv_item_selector_eligible(const SvItemSelector *selector,const SvItems *items,int slot)
{
    if (selector->view.phase == SV_ITEM_SELECT_BAGS) return is_container(items,slot);
    if (selector->view.phase == SV_ITEM_SELECT_CLOSED)
        return false;
    if (source_of(slot) != selector->view.source) return false;
    if (source_of(slot) == SV_ITEM_SOURCE_BAG && bag_of(slot) != selector->view.bag) return false;
    return eligible(selector,items,slot,selector->view.sources) != NULL;
}

static void range(const SvItemSelector *selector,const SvItems *items,int *first,int *end)
{
    *first = 0;
    *end = SV_ITEM_PACK;
    if (selector->view.phase == SV_ITEM_SELECT_BAGS) return;
    if (selector->view.source == SV_ITEM_SOURCE_EQUIPMENT) {
        *first = SV_ITEM_EQUIPMENT;
        *end = SV_ITEM_TOTAL;
    } else if (selector->view.source == SV_ITEM_SOURCE_BAG) {
        *first = bag_slot(selector->view.bag,0);
        *end = *first + (int)sv_items_bag_capacity(items,selector->view.bag);
    }
}

static int first_for(const SvItemSelector *selector,const SvItems *items,SvItemSource source)
{
    int first = source == SV_ITEM_SOURCE_EQUIPMENT ? SV_ITEM_EQUIPMENT : 0;
    int end = source == SV_ITEM_SOURCE_EQUIPMENT ? SV_ITEM_TOTAL : SV_ITEM_PACK;
    for (int slot = first; slot < end; ++slot)
        if (eligible(selector,items,slot,selector->view.sources)) return slot;
    return -1;
}

static int first_in_bag(const SvItemSelector *selector,const SvItems *items,int bag)
{
    unsigned capacity = sv_items_bag_capacity(items,bag);
    for (unsigned index = 0; index < capacity; ++index) {
        int slot = bag_slot(bag,(int)index);
        if (eligible(selector,items,slot,selector->view.sources)) return slot;
    }
    return -1;
}

static int choose_bag(const SvItemSelector *selector,const SvItems *items)
{
    int last_match = -1;
    for (int container = 0; container < SV_ITEM_PACK; ++container) {
        const SvItem *bag = sv_items_find(items,container);
        if (!bag || !is_container(items,container)) continue;
        if (bag->sval >= SV_SI_CHEST_SMALL_WOODEN &&
            bag->sval <= SV_SI_CHEST_LARGE_STEEL) continue;
        if (first_in_bag(selector,items,container) >= 0) last_match = container;
    }
    return last_match;
}

static void chosen(SvItemSelector *selector,const SvItem *item,int slot,bool alternate)
{
    selector->selected_slot = slot;
    selector->selected_revision = item->revision;
    selector->alternate = alternate;
    selector->outcome = SV_ITEM_SELECT_CHOSEN;
    selector->view.answer_waiting = true;
    selector->view.focus_slot = slot;
}

static bool charging(const SvItem *item)
{
    return strstr(item->name,"(charging)") || strstr(item->name,"(#)") ||
        strstr(item->name,"(0 charges") || strstr(item->name,"{empty}");
}

static bool has_tag(const SvItem *item,unsigned char tag,unsigned char command)
{
    for (const char *at = strchr(item->name,'@'); at; at = strchr(at + 1,'@')) {
        if ((unsigned char)at[1] == tag ||
            (command && (unsigned char)at[1] == command && (unsigned char)at[2] == tag))
            return true;
    }
    return false;
}

static void fold_name(char *target,const char *source)
{
    while (*source) {
        unsigned char c = (unsigned char)*source++;
        *target++ = (char)(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
        if (c == '@' && *source) *target++ = *source++;
    }
    *target = 0;
}

static bool matches(const SvItem *item,unsigned char command,unsigned char tag,const char *name)
{
    if (!name) return has_tag(item,tag,command);
    char normalized[sizeof(item->name)];
    fold_name(normalized,item->name);
    return strstr(normalized,name) != NULL;
}

static int search_slot(const SvItemSelector *selector,const SvItems *items,int slot,
                       unsigned sources,unsigned char tag,const char *name,bool ready)
{
    const SvItem *item = eligible(selector,items,slot,sources);
    return item && (!ready || !charging(item)) &&
        matches(item,selector->policy.command,tag,name) ? slot : -1;
}

static int search_bag(const SvItemSelector *selector,const SvItems *items,int bag,
                      unsigned sources,unsigned char tag,const char *name,bool ready)
{
    if (!(sources & SV_ITEM_SOURCE_BAG)) return -1;
    unsigned capacity = sv_items_bag_capacity(items,bag);
    for (unsigned index = 0; index < capacity; ++index) {
        int slot = bag_slot(bag,(int)index);
        if (!sv_items_find(items,slot)) break;
        if (search_slot(selector,items,slot,sources,tag,name,ready) >= 0) return slot;
    }
    return -1;
}

static int search_range(const SvItemSelector *selector,const SvItems *items,int first,int end,
                        unsigned sources,unsigned char tag,const char *name,bool ready)
{
    for (int slot = first; slot < end; ++slot) {
        if (search_slot(selector,items,slot,sources,tag,name,ready) >= 0) return slot;
        if (!name && slot < SV_ITEM_PACK) {
            int nested = search_bag(selector,items,slot,sources,tag,name,ready);
            if (nested >= 0) return nested;
        }
    }
    return -1;
}

static int search(const SvItemSelector *selector,const SvItems *items,unsigned sources,
                   unsigned char tag,const char *name,bool ready,bool pack_first)
{
    if (selector->policy.bag >= 0)
        return search_bag(selector,items,selector->policy.bag,sources,tag,name,ready);
    int slot = -1;
    if (!pack_first)
        slot = search_range(selector,items,SV_ITEM_EQUIPMENT,SV_ITEM_TOTAL,sources,tag,name,ready);
    if (slot >= 0) return slot;
    if (name && (sources & SV_ITEM_SOURCE_BAG)) {
        for (int bag = 0; bag < SV_ITEM_PACK; ++bag) {
            const SvItem *item = sv_items_find(items,bag);
            if (!item) continue;
            if (!is_container(items,bag)) break;
            slot = search_bag(selector,items,bag,sources,tag,name,ready);
            if (slot >= 0) return slot;
        }
    }
    slot = search_range(selector,items,0,SV_ITEM_EQUIPMENT,sources,tag,name,ready);
    if (slot >= 0 || !pack_first) return slot;
    return search_range(selector,items,SV_ITEM_EQUIPMENT,SV_ITEM_TOTAL,sources,tag,name,ready);
}

static bool swap_duplicate(const SvItem *item, const SvItem *equipped)
{
    if (item->sval != 255 || item->tval == TV_BOOK) {
        return item->tval == equipped->tval && item->sval == equipped->sval &&
            (item->tval == TV_RING || (item->tval == TV_BOOK &&
             (item->sval != SV_SPELLBOOK || item->pval == equipped->pval)));
    }
    const char *name = strstr(item->name, " of ");
    const char *equipped_name = strstr(equipped->name, " of ");
    return !name || !equipped_name || !strcmp(name,equipped_name);
}

static int swap_tag(const SvItemSelector *selector,const SvItems *items,int first,
                    unsigned char tag,const char *name)
{
    const SvItem *item = sv_items_find(items,first);
    if (first < 0 || first >= SV_ITEM_EQUIPMENT || !item ||
        !(selector->view.sources & SV_ITEM_SOURCE_EQUIPMENT)) return first;
    bool duplicate = false;
    for (int slot = SV_ITEM_EQUIPMENT; slot < SV_ITEM_TOTAL; ++slot) {
        const SvItem *equipped = eligible(selector,items,slot,selector->view.sources);
        if (equipped && matches(equipped,selector->policy.command,tag,name) &&
            swap_duplicate(item,equipped)) {
            duplicate = true;
            break;
        }
    }
    if (!duplicate) return first;
    for (int slot = first + 1; slot < SV_ITEM_PACK; ++slot) {
        const SvItem *alternative = eligible(selector,items,slot,selector->view.sources);
        if (!alternative || (item->tval == TV_RING &&
            item->tval == alternative->tval && item->sval == alternative->sval)) continue;
        if (matches(alternative,selector->policy.command,tag,name)) return slot;
    }
    return first;
}

static int search_shortcut(const SvItemSelector *selector,const SvItems *items,
                           unsigned char tag,const char *name)
{
    unsigned sources = selector->view.sources;
    int slot = search(selector,items,sources,tag,name,false,selector->policy.inventory_first);
    if (selector->policy.check_multi) slot=swap_tag(selector,items,slot,tag,name);
    const SvItem *item = eligible(selector,items,slot,sources);
    if (item && selector->policy.check_charged && charging(item)) {
        int ready = search(selector,items,sources,tag,name,true,false);
        if (ready >= 0) return ready;
    }
    return slot;
}

static void shortcut(SvItemSelector *selector,const SvItems *items,unsigned char tag,const char *name)
{
    int slot = search_shortcut(selector,items,tag,name);
    const SvItem *item = eligible(selector,items,slot,selector->view.sources);
    if (item) chosen(selector,item,slot,false);
    else hint(selector,name?"No matching item.":"No matching tag.");
}

void sv_item_selector_begin(SvItemSelector *selector,const SvItems *items,SvItemSelectPolicy policy,
                            uint64_t request,bool local)
{
    sv_item_selector_reset(selector);
    selector->view.sequence = request;
    selector->local = local;
    if (!sv_items_bags_supported(items)) policy.sources &= ~SV_ITEM_SOURCE_BAG;
    if (policy.hint == ITH_RUNE_ENCHANT) {
        policy.sources = SV_ITEM_SOURCE_EQUIPMENT;
        policy.name_search = false;
        policy.bag = -1;
    } else if (policy.bag >= 0) policy.sources &= SV_ITEM_SOURCE_BAG;
    selector->policy = policy;
    selector->view.sources = policy.sources;
    selector->view.show_list = policy.show_list;
    selector->view.show_weights = policy.show_weights;
    selector->view.short_names = policy.short_names;
    pick_phase(selector);

    int automatically = policy.bag >= 0 ? policy.bag : choose_bag(selector,items);
    int pack = first_for(selector,items,SV_ITEM_SOURCE_INVENTORY);
    int equipment = first_for(selector,items,SV_ITEM_SOURCE_EQUIPMENT);
    if (policy.bag >= 0 && first_in_bag(selector,items,policy.bag) < 0) automatically = -1;
    int immediate = search_shortcut(selector,items,'%',NULL);
    const SvItem *item = eligible(selector,items,immediate,policy.sources);
    if (item) { chosen(selector,item,immediate,false); return; }
    if (pack < 0 && equipment < 0 && automatically < 0) {
        selector->outcome = SV_ITEM_SELECT_UNAVAILABLE;
        hint(selector,policy.empty ? policy.empty : "You do not have an eligible item.");
        return;
    }
    SvItemSource source = policy.equipment_first || !(policy.sources & SV_ITEM_SOURCE_INVENTORY) ?
        SV_ITEM_SOURCE_EQUIPMENT : SV_ITEM_SOURCE_INVENTORY;
    if (policy.autoswitch && source == SV_ITEM_SOURCE_EQUIPMENT && equipment < 0 && pack >= 0)
        source = SV_ITEM_SOURCE_INVENTORY;
    if (policy.autoswitch && source == SV_ITEM_SOURCE_INVENTORY && pack < 0 && equipment >= 0)
        source = SV_ITEM_SOURCE_EQUIPMENT;
    selector->previous_source = source;
    if (policy.bag >= 0 || (automatically >= 0 &&
        ((policy.prefer_bag && !policy.unprefer_bag) || (policy.autoswitch && pack < 0 && equipment < 0))))
        set_source(selector,SV_ITEM_SOURCE_BAG,automatically);
    else set_source(selector,source,-1);
}

bool sv_item_selector_current(const SvItemSelector *selector,const SvItems *items)
{
    const SvItem *item = eligible(selector,items,selector->selected_slot,selector->view.sources);
    return item && item->revision == selector->selected_revision;
}

void sv_item_selector_check(SvItemSelector *selector,const SvItems *items)
{
    if (selector->view.phase == SV_ITEM_SELECT_CLOSED)
        return;
    if (selector->view.phase != SV_ITEM_SELECT_BAGS && selector->view.source == SV_ITEM_SOURCE_BAG &&
        !is_container(items,selector->view.bag)) {
        if (selector->policy.bag >= 0) selector->outcome = SV_ITEM_SELECT_CANCELLED;
        else {
            selector->outcome = SV_ITEM_SELECT_PENDING;
            pick_phase(selector);
            set_source(selector,selector->previous_source,-1);
            hint(selector,"The bag is no longer available.");
        }
        return;
    }
    if ((selector->view.phase == SV_ITEM_SELECT_VERIFY || selector->outcome == SV_ITEM_SELECT_CHOSEN) &&
        !sv_item_selector_current(selector,items)) {
        selector->outcome = SV_ITEM_SELECT_PENDING;
        pick_phase(selector);
        hint(selector,"The item changed. Choose it again.");
    }
    const SvItem *focus = sv_items_find(items,selector->view.focus_slot);
    if (!sv_item_selector_eligible(selector,items,selector->view.focus_slot) ||
        (selector->focus_moved && (!focus || focus->revision != selector->focus_revision))) {
        selector->view.focus_slot = -1;
        selector->focus_moved = false;
    }
}

void sv_item_selector_source(SvItemSelector *selector,SvItemSource source)
{
    if (selector->view.phase != SV_ITEM_SELECT_PICK && selector->view.phase != SV_ITEM_SELECT_BAGS)
        return;
    if (!(selector->view.sources & source) || selector->outcome != SV_ITEM_SELECT_PENDING) return;
    hint(selector,"");
    if (source == SV_ITEM_SOURCE_BAG) {
        if (selector->policy.bag >= 0) return;
        if (selector->view.source != SV_ITEM_SOURCE_BAG) selector->previous_source = selector->view.source;
        set_source(selector,source,-1);
        selector->view.phase = SV_ITEM_SELECT_BAGS;
        prompt(selector,"Use which bag?");
    } else {
        pick_phase(selector);
        set_source(selector,source,-1);
        selector->previous_source = source;
    }
}

void sv_item_selector_pick(SvItemSelector *selector,const SvItems *items,int slot,bool uppercase)
{
    if (selector->outcome != SV_ITEM_SELECT_PENDING) return;
    if (!sv_item_selector_eligible(selector,items,slot)) {
        hint(selector,"That slot is unavailable.");
        return;
    }
    hint(selector,"");
    if (selector->view.phase == SV_ITEM_SELECT_BAGS) {
        pick_phase(selector);
        set_source(selector,SV_ITEM_SOURCE_BAG,slot);
        if (first_in_bag(selector,items,slot) < 0) hint(selector,"No eligible item in this bag.");
        return;
    }
    if (selector->view.phase != SV_ITEM_SELECT_PICK) return;
    const SvItem *item = sv_items_find(items,slot);
    if (uppercase && !selector->policy.caps_alt) {
        selector->view.phase = SV_ITEM_SELECT_VERIFY;
        selector->selected_slot = slot;
        selector->selected_revision = item->revision;
        selector->view.focus_slot = slot;
        snprintf(selector->view.prompt,sizeof(selector->view.prompt),"Try %.153s?",item->name);
        return;
    }
    chosen(selector,item,slot,uppercase && selector->policy.caps_alt);
}

void sv_item_selector_confirm(SvItemSelector *selector,const SvItems *items,bool yes)
{
    if (selector->view.phase != SV_ITEM_SELECT_VERIFY) return;
    if (!yes) { selector->outcome = SV_ITEM_SELECT_CANCELLED; return; }
    if (!sv_item_selector_current(selector,items)) {
        sv_item_selector_check(selector,items);
        return;
    }
    selector->verified = true;
    chosen(selector,sv_items_find(items,selector->selected_slot),selector->selected_slot,false);
}

static void copy_editor(SvItemSelector *selector)
{
    const SvTextField *field = &selector->field;
    memcpy(selector->view.text,field->bytes,field->length + 1);
    selector->view.length = field->length;
    selector->view.cursor = field->cursor;
    selector->view.anchor = field->anchor;
}

static void begin_editor(SvItemSelector *selector,SvItemSelectPhase phase,const char *label)
{
    selector->view.phase = phase;
    prompt(selector,label);
    sv_text_begin(&selector->field,"",79,false);
    copy_editor(selector);
}

bool sv_item_selector_editable(const SvItemSelector *selector)
{
    return selector->view.phase == SV_ITEM_SELECT_NAME;
}

void sv_item_selector_text(SvItemSelector *selector,const char *text)
{
    if (!text || !sv_item_selector_editable(selector)) return;
    SvTextResult result = sv_text_insert_utf8(&selector->field,text);
    if (result == SV_TEXT_OK) hint(selector,"");
    else if (result == SV_TEXT_TRUNCATED) hint(selector,"Text is limited to 79 bytes.");
    else hint(selector,"This text cannot be entered here.");
    copy_editor(selector);
}

void sv_item_selector_edit(SvItemSelector *selector,const SvItems *items,SvEditKey key)
{
    if (!sv_item_selector_editable(selector)) return;
    hint(selector,"");
    sv_text_key(&selector->field,key);
    copy_editor(selector);
    if (selector->view.phase != SV_ITEM_SELECT_NAME) return;
    if (selector->field.cancelled) {
        pick_phase(selector);
        hint(selector,"");
        return;
    }
    if (selector->field.accepted) {
        char normalized[SV_TEXT_CAPACITY + 1];
        fold_name(normalized,selector->field.bytes);
        pick_phase(selector);
        hint(selector,"");
        shortcut(selector,items,0,normalized);
    }
}

static void cancel_pick(SvItemSelector *selector)
{
    if (selector->view.phase == SV_ITEM_SELECT_BAGS ||
        (selector->view.source == SV_ITEM_SOURCE_BAG && selector->policy.bag < 0)) {
        hint(selector,"");
        pick_phase(selector);
        set_source(selector,selector->previous_source,-1);
    } else selector->outcome = SV_ITEM_SELECT_CANCELLED;
}

void sv_item_selector_move(SvItemSelector *selector,const SvItems *items,int step)
{
    if ((step != -1 && step != 1) || selector->outcome != SV_ITEM_SELECT_PENDING ||
        (selector->view.phase != SV_ITEM_SELECT_PICK && selector->view.phase != SV_ITEM_SELECT_BAGS))
        return;
    int first,end;
    range(selector,items,&first,&end);
    int span = end - first;
    int slot = selector->view.focus_slot;
    if (slot < first || slot >= end) slot = step > 0 ? end - 1 : first;
    for (int count = 0; count < span; ++count) {
        slot = first + (slot - first + step + span) % span;
        if (sv_item_selector_eligible(selector,items,slot)) {
            const SvItem *item = sv_items_find(items,slot);
            selector->focus_moved = true;
            selector->focus_revision = item ? item->revision : 0;
            selector->view.focus_slot = slot;
            hint(selector,"");
            return;
        }
    }
}

static int enter_slot(const SvItemSelector *selector,const SvItems *items)
{
    if (selector->focus_moved && sv_item_selector_eligible(selector,items,selector->view.focus_slot))
        return selector->view.focus_slot;
    int first,end,only = -1;
    range(selector,items,&first,&end);
    for (int slot = first; slot < end; ++slot) {
        if (!sv_item_selector_eligible(selector,items,slot)) continue;
        if (only >= 0) return -1;
        only = slot;
    }
    return only;
}

static void select_newest(SvItemSelector *selector,const SvItems *items)
{
    int slot = sv_items_newest(items);
    if (selector->view.source == SV_ITEM_SOURCE_BAG && bag_of(slot) != selector->view.bag) slot = -1;
    const SvItem *item = eligible(selector,items,slot,selector->view.sources);
    if (!item) {
        slot = sv_items_second_newest(items);
        if (selector->view.source == SV_ITEM_SOURCE_BAG && bag_of(slot) != selector->view.bag) slot = -1;
        item = eligible(selector,items,slot,selector->view.sources);
    }
    if (item) chosen(selector,item,slot,false);
    else hint(selector,"No eligible newest item.");
}

static void edit_key(SvItemSelector *selector,const SvItems *items,unsigned char key)
{
    switch (key) {
    case 27:sv_item_selector_edit(selector,items,SV_EDIT_CANCEL);break;
    case '\r':case '\n':sv_item_selector_edit(selector,items,SV_EDIT_ACCEPT);break;
    case 8:case 127:sv_item_selector_edit(selector,items,SV_EDIT_BACKSPACE);break;
    case 1:sv_item_selector_edit(selector,items,SV_EDIT_LEFT);break;
    case 19:sv_item_selector_edit(selector,items,SV_EDIT_RIGHT);break;
    case 2:sv_item_selector_edit(selector,items,SV_EDIT_END);break;
    case 22:sv_item_selector_edit(selector,items,SV_EDIT_HOME);break;
    case 4:sv_item_selector_edit(selector,items,SV_EDIT_DELETE);break;
    default:
        if (key >= 32 && key < 127) {
            const char text[] = {(char)key,0};
            sv_item_selector_text(selector,text);
        }
        break;
    }
}

void sv_item_selector_key(SvItemSelector *selector,const SvItems *items,unsigned char key)
{
    if (selector->view.phase == SV_ITEM_SELECT_CLOSED) return;
    if (sv_item_selector_editable(selector)) { edit_key(selector,items,key); return; }
    if (selector->view.phase == SV_ITEM_SELECT_VERIFY) {
        if (key == 'y' || key == 'Y') sv_item_selector_confirm(selector,items,true);
        else if (key == 'n' || key == 'N' || key == 27 || key == '\r' || key == '\n')
            sv_item_selector_confirm(selector,items,false);
        return;
    }
    if (selector->view.answer_waiting) {
        if (key == 27) selector->outcome = SV_ITEM_SELECT_CANCELLED;
        return;
    }
    hint(selector,"");
    switch (key) {
    case 27:cancel_pick(selector);return;
    case 8:case 127:
        if (selector->view.source == SV_ITEM_SOURCE_BAG && selector->policy.bag < 0)
            cancel_pick(selector);
        return;
    case '*':case '?':case ' ':
        selector->view.show_list = !selector->view.show_list;
        return;
    case '/':case '\t':
        if ((selector->view.sources & 3) == 3 && selector->view.source != SV_ITEM_SOURCE_BAG)
            sv_item_selector_source(selector,selector->view.source == SV_ITEM_SOURCE_INVENTORY ?
                SV_ITEM_SOURCE_EQUIPMENT : SV_ITEM_SOURCE_INVENTORY);
        else hint(selector,"That source is unavailable.");
        return;
    case '!':
        if ((selector->view.sources & SV_ITEM_SOURCE_BAG) && selector->view.source != SV_ITEM_SOURCE_BAG)
            sv_item_selector_source(selector,SV_ITEM_SOURCE_BAG);
        else hint(selector,"Bags are unavailable for this selection.");
        return;
    case '\r':case '\n':
        sv_item_selector_pick(selector,items,enter_slot(selector,items),false);
        return;
    default:break;
    }
    if (selector->view.phase != SV_ITEM_SELECT_BAGS) {
        if (key == '@' && selector->policy.name_search) {
            begin_editor(selector,SV_ITEM_SELECT_NAME,name_prompt(selector->policy.hint));
            return;
        }
        if (key == '-' && selector->policy.special) { selector->outcome = SV_ITEM_SELECT_SPECIAL; return; }
        if (key == '+') { select_newest(selector,items); return; }
        if (key >= '0' && key <= '9') { shortcut(selector,items,key,NULL); return; }
    }
    bool uppercase = key >= 'A' && key <= 'Z';
    if (uppercase) key += 'a' - 'A';
    if (key >= 'a' && key <= 'z') {
        int first,end;
        range(selector,items,&first,&end);
        int slot = first + key - 'a';
        sv_item_selector_pick(selector,items,slot < end ? slot : -1,uppercase);
    }
}
