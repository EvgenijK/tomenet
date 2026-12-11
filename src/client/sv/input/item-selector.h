#ifndef SV_ITEM_SELECTOR_H
#define SV_ITEM_SELECTOR_H
#include "input/text-field.h"
#include "session/items.h"
#include <stdint.h>

typedef enum {
    SV_ITEM_SOURCE_INVENTORY = 1, SV_ITEM_SOURCE_EQUIPMENT = 2, SV_ITEM_SOURCE_BAG = 4
} SvItemSource;
typedef enum {
    SV_ITEM_SELECT_CLOSED, SV_ITEM_SELECT_PICK, SV_ITEM_SELECT_BAGS,
    SV_ITEM_SELECT_NAME, SV_ITEM_SELECT_VERIFY
} SvItemSelectPhase;
typedef enum {
    SV_ITEM_SELECT_PENDING, SV_ITEM_SELECT_CHOSEN, SV_ITEM_SELECT_CANCELLED,
    SV_ITEM_SELECT_UNAVAILABLE, SV_ITEM_SELECT_SPECIAL
} SvItemSelectOutcome;
typedef struct {
    SvItemSelectPhase phase;
    uint64_t sequence;
    SvItemSource source;
    unsigned sources;
    int bag, focus_slot;
    bool show_list, show_weights, short_names, answer_waiting;
    char prompt[160], hint[160], text[SV_TEXT_CAPACITY + 1];
    const char *quantity_title, *quantity_accept;
    int quantity_stack;
    bool inscription, inscription_append, destroy_confirm;
    int inscription_slot;
    size_t length, cursor, anchor;
} SvItemSelectorView;
typedef struct {
    unsigned sources, hint;
    unsigned char command;
    int bag, tval, max_weight;
    bool inventory_first, equipment_first, unprefer_bag, prefer_bag, autoswitch;
    bool show_list, show_weights, short_names, id_selection;
    bool name_search, check_charged, caps_alt, special, safe_macros;
    bool check_multi;
    const char *prompt, *empty;
    bool (*filter)(const SvItems *,const SvItem *,int);
    bool (*context_filter)(void *,const SvItems *,const SvItem *,int);
    void *filter_context;
} SvItemSelectPolicy;
typedef struct {
    SvItemSelectorView view;
    SvItemSelectPolicy policy;
    SvItemSelectOutcome outcome;
    SvTextField field;
    uint64_t selected_revision, focus_revision;
    int selected_slot;
    SvItemSource previous_source;
    bool local, alternate, verified;
    bool focus_moved;
} SvItemSelector;

void sv_item_selector_begin(SvItemSelector *,const SvItems *,SvItemSelectPolicy,
    uint64_t request,bool local);
void sv_item_selector_reset(SvItemSelector *);
void sv_item_selector_check(SvItemSelector *,const SvItems *);
bool sv_item_selector_eligible(const SvItemSelector *,const SvItems *,int);
const SvItem *sv_item_policy_candidate(const SvItemSelectPolicy *,const SvItems *,int,unsigned sources);
bool sv_item_selector_current(const SvItemSelector *,const SvItems *);
bool sv_item_selector_editable(const SvItemSelector *);
void sv_item_selector_text(SvItemSelector *,const char *);
void sv_item_selector_edit(SvItemSelector *,const SvItems *,SvEditKey);
void sv_item_selector_key(SvItemSelector *,const SvItems *,unsigned char);
void sv_item_selector_move(SvItemSelector *,const SvItems *,int);
void sv_item_selector_source(SvItemSelector *,SvItemSource);
void sv_item_selector_pick(SvItemSelector *,const SvItems *,int,bool);
void sv_item_selector_confirm(SvItemSelector *,const SvItems *,bool);
#endif
