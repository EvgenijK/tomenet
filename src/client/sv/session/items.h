#ifndef SV_SESSION_ITEMS_H
#define SV_SESSION_ITEMS_H
#include "result.h"
#include <stdbool.h>
#include <stdint.h>

enum {
    SV_ITEM_PACK = 23, SV_ITEM_EQUIPMENT = 24, SV_ITEM_TOTAL = 38,
    SV_ITEM_SLOT_COUNT = 24, SV_ITEM_BAG_MULTIPLIER = 100, SV_ITEM_NAME = 160
};
typedef struct {
    uint64_t revision;
    unsigned char tval, sval, attr, ident, equip_set;
    int16_t count, pval, bpval, artifact, xtra[9];
    uint16_t weight;
    bool available, uses_dir, iron_trade, rechargeable, is_mushroom, wide, unavailable;
    size_t inscription_start, inscription_length;
    char name[SV_ITEM_NAME], raw_name[SV_ITEM_NAME];
} SvItem;
typedef struct {
    uint64_t revision;
    unsigned char tval;
    bool type_available, available, current, crossmode, cant_see, on_pile;
    char name[SV_ITEM_NAME];
} SvFloorItem;
typedef struct { int primary, secondary, effective; } SvNewestItems;
typedef enum {
    SV_ITEM_SLOT, SV_ITEM_NEWEST, SV_ITEM_NEWEST_SECONDARY,
    SV_ITEM_FLOOR_TYPE, SV_ITEM_FLOOR_DESCRIPTION, SV_ITEM_AUTOINSCRIBE
} SvItemUpdateKind;
typedef struct {
    SvItemUpdateKind kind;
    int slot;
    union { SvItem item; SvFloorItem floor; };
} SvItemUpdate;
typedef struct SvItems SvItems;

/* Standard object-kind ASCII, independent of graphics preferences. The wire
 * item attr is the matching display colour; packets carry no glyph. */
char sv_item_ascii_symbol(const SvItem *);
SvItems *sv_items_create(void);
void sv_items_destroy(SvItems *);
void sv_items_enable_bags(SvItems *, bool enabled);
SvResult sv_items_apply(SvItems *, const SvItemUpdate *);
void sv_items_boundary(SvItems *);
void sv_items_leave_floor(SvItems *);
SvResult sv_items_assign_newest(SvItems *, int slot);

/* Borrowed rows expire on update or session close. A wire slot is never a
 * display-row index. Use row revision to revalidate deferred selections. */
const SvItem *sv_items_slot(const SvItems *, int slot);
const SvItem *sv_items_find(const SvItems *, int slot);
bool sv_items_bags_supported(const SvItems *);
unsigned sv_items_bag_capacity(const SvItems *, int container);
uint64_t sv_items_bag_generation(const SvItems *, int container);
uint64_t sv_items_revision(const SvItems *);
int sv_items_newest(const SvItems *);
int sv_items_second_newest(const SvItems *);
SvNewestItems sv_items_newest_state(const SvItems *);
SvFloorItem sv_items_floor(const SvItems *);
#endif
