#ifndef SV_STORE_INPUT_H
#define SV_STORE_INPUT_H
#include "input/item-action.h"
#include "input/item-paste.h"
#include "input/quantity.h"
#include "lua/gameplay.h"
#include "session/store.h"
#include "settings/startup-ins.h"

struct SvAppView;
typedef enum {
    SV_STORE_ROOT, SV_STORE_STOCK, SV_STORE_ITEM, SV_STORE_QUANTITY,
    SV_STORE_DONATE, SV_STORE_OFFER
} SvStoreStage;
typedef enum {
    SV_STORE_FLOW_NONE, SV_STORE_FLOW_BUY, SV_STORE_FLOW_SELL, SV_STORE_FLOW_EXAMINE,
    SV_STORE_FLOW_PASTE, SV_STORE_FLOW_DEPOSIT, SV_STORE_FLOW_SERVICE
} SvStoreFlow;
typedef enum {
    SV_STORE_CHILD_NONE, SV_STORE_CHILD_LEAVE, SV_STORE_CHILD_ITEM,
    SV_STORE_CHILD_BOOK, SV_STORE_CHILD_LOCAL, SV_STORE_CHILD_DECLINE
} SvStoreChild;
enum { SV_STORE_UP = 256, SV_STORE_DOWN, SV_STORE_LEFT, SV_STORE_RIGHT,
       SV_STORE_LESS, SV_STORE_MORE, SV_STORE_ALL };
int32_t sv_store_amount_limit(const struct SvAppView *);
/* All entries are original BACT slots. Missing controls use -1. */
typedef struct {
    bool stock;
    int buy, examine, sell, steal;
    int services[SV_STORE_ACTIONS], count;
} SvStoreActions;
SvStoreActions sv_store_actions(const SvStore *);
typedef struct {
    const SvItems *items;
    const SvStartupIns *ins;
    SvLuaRuntime *lua;
    SvItemChatMode chat;
    bool big_map, no_verify_sell, whole_ammo_stack, id_selection, auto_inscr_off;
    int32_t wager;
} SvStoreOptions;
typedef struct {
    SvStoreOptions options;
    SvStoreStage stage;
    SvStoreFlow flow;
    int top, page_size, index, action_focus; /* absolute slots, -1 if unfocused */
    char prompt[160], notice[160];
    size_t prompt_length;
    SvQuantity quantity;

    /* App consumes each child request once, clearing child after reading it.
     * DECLINE releases the session offer on either answer, after any confirm. */
    SvStoreChild child;
    unsigned char local_key;
    SvItemSelectPolicy policy;
    int item_slot, action_slot, previous;
    unsigned char previous_tval, previous_sval;
    bool one, pending;
    uint64_t generation, sequence, offer_sequence, action_revision, stock_revision,
             item_revision, bag_generation;
    int32_t amount;
    uint32_t command_flags;
    SvStoreCommand command;
    char message[SV_ITEM_CHAT_BYTES];
    unsigned char raw_key;
} SvStoreInput;

/* Sync on model changes and after draining output. Input returning OK has
 * already been consumed, including any output retained for the next sync. */
SvResult sv_store_sync(SvStoreInput *, const struct SvAppView *, SvProtocol *);
SvResult sv_store_empty_book(SvStoreInput *, const struct SvAppView *, SvProtocol *, int index);
SvResult sv_store_edit(SvStoreInput *, const struct SvAppView *, SvProtocol *, SvEditKey);
SvResult sv_store_key(SvStoreInput *, const struct SvAppView *, SvProtocol *, int key);
SvResult sv_store_choose(SvStoreInput *, const struct SvAppView *, SvProtocol *, int index);
SvResult sv_store_action(SvStoreInput *, const struct SvAppView *, SvProtocol *, int slot);
SvResult sv_store_item(SvStoreInput *, const struct SvAppView *, SvProtocol *, int slot, bool verified);
bool sv_store_allows_item(const struct SvAppView *, SvItemAction);
#endif
