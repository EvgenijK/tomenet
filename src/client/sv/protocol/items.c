#include "protocol/items.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "../../../common/pack.h"
#include <string.h>

_Static_assert(SV_ITEM_NAME == ONAME_LEN && SV_ITEM_PACK == INVEN_PACK &&
    SV_ITEM_EQUIPMENT == INVEN_WIELD && SV_ITEM_TOTAL == INVEN_TOTAL,
    "SV slot and item name capacity must match the wire protocol");

typedef struct {
    bool artifact, flags_before_name, flags_after_name, extras_after_name;
    unsigned extra_width;
    size_t name_limit;
} ItemLayout;

static int compare(const int version[6], const int threshold[6])
{
    for (unsigned i = 0; i < 6; ++i)
        if (version[i] != threshold[i]) return version[i] > threshold[i] ? 1 : -1;
    return 0;
}

bool sv_item_bags_supported(const int version[6])
{
#ifdef ENABLE_SUBINVEN
    const int bags_since[6] = {4,7,4,5,0,0};
    _Static_assert(SV_ITEM_BAG_MULTIPLIER == SUBINVEN_INVEN_MUL, "bag slot encoding");
    return version && compare(version, bags_since) >= 0;
#else
    (void)version;
    return false;
#endif
}

bool sv_item_packet_supported(unsigned char type)
{
    switch (type) {
    case PKT_INVEN: case PKT_EQUIP: case PKT_INVEN_WIDE: case PKT_EQUIP_WIDE:
    case PKT_SI_MOVE: case PKT_ITEM_NEWEST: case PKT_ITEM_NEWEST_2ND:
    case PKT_FLOOR: case PKT_WHATS_UNDER_YOUR_FEET: case PKT_AUTOINSCRIBE:
        return true;
    default: return false;
    }
}

static ItemLayout slot_layout(unsigned char type, const int version[6])
{
    const int artifact[6] = {4,5,2,0,0,0}, direction[6] = {4,4,5,10,0,0};
    const int name[6] = {4,4,4,2,0,0}, wide[6] = {4,7,0,0,0,0};
    const int identified[6] = {4,7,1,1,0,0};
    if (type == PKT_SI_MOVE || type == PKT_EQUIP_WIDE)
        return (ItemLayout){.artifact = true, .flags_before_name = true,
            .extras_after_name = type == PKT_EQUIP_WIDE,
            .extra_width = type == PKT_EQUIP_WIDE ? 2 : 0, .name_limit = ONAME_LEN};
    ItemLayout layout = {.artifact = compare(version, artifact) > 0,
        .name_limit = compare(version, name) > 0 ? ONAME_LEN : MAX_CHARS};
    if (type == PKT_INVEN_WIDE) {
        layout.extra_width = compare(version, wide) > 0 ? 2 : 1;
        layout.flags_after_name = compare(version, identified) > 0;
    } else {
        layout.flags_before_name = compare(version, direction) > 0;
    }
    return layout;
}

static unsigned word(const unsigned char *p)
{ return (unsigned)p[0] << 8 | p[1]; }

static int signed_word(const unsigned char *p)
{
    unsigned value = word(p);
    return (int)value - (value >= 0x8000u ? 0x10000 : 0);
}

static int signed_byte(unsigned char value)
{ return (int)value - (value >= 0x80u ? 0x100 : 0); }

static int32_t signed_long(const unsigned char *p)
{
    uint32_t value = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
        (uint32_t)p[2] << 8 | p[3];
    return (int32_t)((int64_t)value - (value >= 0x80000000u ? INT64_C(0x100000000) : 0));
}

static SvResult read_name(const unsigned char *p, size_t available, size_t limit,
    char *name, size_t *length)
{
    size_t count = available < limit ? available : limit;
    const unsigned char *end = memchr(p, 0, count);
    if (!end) return available < limit ? SV_WAITING : SV_DECODE_ERROR;
    *length = (size_t)(end - p) + 1;
    memcpy(name, p, *length);
    return SV_OK;
}

static void display_name(SvItem *item)
{
    strcpy(item->name, item->raw_name);
#if defined(POWINS_DYNAMIC) && defined(POWINS_DYNAMIC_CLIENTSIDE)
    char *server_marker;
    while ((server_marker = strstr(item->name, "@&")) != NULL)
        memmove(server_marker, server_marker + 2, strlen(server_marker + 2) + 1);
    while ((server_marker = strstr(item->name, "@^")) != NULL)
        memmove(server_marker, server_marker + 2, strlen(server_marker + 2) + 1);
#endif
    char *marker = strchr(item->name, '\373');
    if (!marker || !marker[1]) return;
    size_t following = strlen(marker + 2);
    size_t inscription = (unsigned char)marker[1] - 1u;
    memmove(marker, marker + 2, following + 1);
    if (inscription <= following) {
        item->inscription_start = (size_t)(marker - item->name);
        item->inscription_length = inscription;
    }
}

static void read_extras(const unsigned char *p, unsigned width, SvItem *item)
{
    if (!width) return;
    for (unsigned i = 0; i < 9; ++i)
        item->xtra[i] = width == 2 ? signed_word(p + width * i) : p[i];
}

static SvResult decode_slot(const int version[6], const unsigned char *p,
    size_t available, SvItemUpdate *update, size_t *consumed)
{
    bool bag = p[0] == PKT_SI_MOVE;
    bool equip = p[0] == PKT_EQUIP || p[0] == PKT_EQUIP_WIDE;
    ItemLayout layout = slot_layout(p[0], version);
    size_t extras = 9u * layout.extra_width;
    size_t name_at = 11u + bag + 2u * layout.artifact + layout.flags_before_name +
        (layout.extras_after_name ? 0 : extras);
    if (available < name_at) return SV_WAITING;
    SvItem item = {.available = true, .wide = layout.extra_width != 0};
    size_t name_size;
    SvResult result = read_name(p + name_at, available - name_at, layout.name_limit,
        item.raw_name, &name_size);
    if (result != SV_OK) return result;
    size_t end = name_at + name_size + layout.flags_after_name +
        (layout.extras_after_name ? extras : 0);
    if (available < end) return SV_WAITING;
    size_t at = 1;
    unsigned container = bag ? p[at++] : 0;
    int key = p[at++] - 'a';
    if (key < 0 || key >= (equip ? SV_ITEM_TOTAL - SV_ITEM_EQUIPMENT : SV_ITEM_SLOT_COUNT) ||
        (bag && container > SV_ITEM_PACK)) return SV_DECODE_ERROR;
    item.attr = p[at++];
    item.weight = word(p + at); at += 2;
    item.count = signed_word(p + at); at += 2;
    item.tval = p[at++]; item.sval = p[at++];
    int property = signed_word(p + at); at += 2;
    if (item.tval == TV_SUBINVEN || (item.tval == TV_BOOK && is_custom_tome(item.sval)))
        item.bpval = property;
    else item.pval = property;
    if (layout.artifact) { item.artifact = signed_word(p + at); at += 2; }
    unsigned flags = layout.flags_before_name ? p[at++] :
        layout.flags_after_name ? p[name_at + name_size] : 0;
    item.uses_dir = (flags & 1u) != 0;
    item.ident = flags & 6u;
    item.iron_trade = (flags & 8u) != 0;
    item.equip_set = equip ? flags >> 4 : 0;
    read_extras(layout.extras_after_name ? p + name_at + name_size : p + at,
        layout.extra_width, &item);
#ifdef MSTAFF_MDEV_COMBO
    if (item.tval == TV_MSTAFF && item.weight >= 30000) {
        item.weight -= 30000;
        item.rechargeable = true;
        if (!item.wide) item.xtra[3] = 1;
    }
#endif
    item.is_mushroom = item.tval == TV_FOOD && item.sval == 255 &&
        strstr(item.raw_name, "ushroom") != NULL;
    item.unavailable = equip && !strcmp(item.raw_name, "(unavailable)");
    display_name(&item);
    update->kind = SV_ITEM_SLOT;
    update->slot = bag ? (int)(container + 1) * SV_ITEM_BAG_MULTIPLIER + key :
        equip ? SV_ITEM_EQUIPMENT + key : key;
    update->item = item;
    *consumed = end;
    return SV_OK;
}

SvResult sv_item_packet_decode(const int version[6], const void *bytes, size_t available,
    SvItemUpdate *update, size_t *consumed)
{
    if (!consumed) return SV_INVALID;
    *consumed = 0;
    if (!version || !update || (available && !bytes)) return SV_INVALID;
    if (!available) return SV_WAITING;
    const unsigned char *p = bytes;
    SvItemUpdate next = {0};
    size_t size;
    switch (p[0]) {
    case PKT_INVEN: case PKT_EQUIP: case PKT_INVEN_WIDE: case PKT_EQUIP_WIDE:
    case PKT_SI_MOVE:
        return decode_slot(version, p, available, update, consumed);
    case PKT_ITEM_NEWEST: case PKT_ITEM_NEWEST_2ND: {
        const int wide[6] = {4,8,1,1,0,0};
        size = p[0] == PKT_ITEM_NEWEST_2ND || compare(version, wide) >= 0 ? 5 : 2;
        if (available < size) return SV_WAITING;
        next.kind = p[0] == PKT_ITEM_NEWEST ? SV_ITEM_NEWEST : SV_ITEM_NEWEST_SECONDARY;
        next.slot = size == 5 ? signed_long(p + 1) : signed_byte(p[1]);
        break;
    }
    case PKT_AUTOINSCRIBE: {
        const int wide[6] = {4,9,2,1,0,1};
        size = compare(version, wide) >= 0 ? 3 : 2;
        if (available < size) return SV_WAITING;
        next.kind = SV_ITEM_AUTOINSCRIBE;
        next.slot = size == 3 ? signed_word(p + 1) : signed_byte(p[1]);
        break;
    }
    case PKT_FLOOR:
        size = 2;
        if (available < size) return SV_WAITING;
        next.kind = SV_ITEM_FLOOR_TYPE;
        next.floor.tval = p[1];
        break;
    case PKT_WHATS_UNDER_YOUR_FEET: {
        if (available < 4) return SV_WAITING;
        const int wide[6] = {4,7,4,1,0,0};
        size_t length;
        SvResult result = read_name(p + 4, available - 4,
            compare(version, wide) >= 0 ? ONAME_LEN : MAX_CHARS, next.floor.name, &length);
        if (result != SV_OK) return result;
        size = 4 + length;
        next.kind = SV_ITEM_FLOOR_DESCRIPTION;
        next.floor.crossmode = p[1] != 0;
        next.floor.cant_see = p[2] != 0;
        next.floor.on_pile = p[3] != 0;
        break;
    }
    default: return SV_INVALID;
    }
    *update = next;
    *consumed = size;
    return SV_OK;
}
