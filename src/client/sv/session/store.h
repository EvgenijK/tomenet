#ifndef SV_SESSION_STORE_H
#define SV_SESSION_STORE_H
#include <stdbool.h>
#include <stdint.h>

#define SV_STORE_MAX 120
#define SV_STORE_ACTIONS 9

typedef struct {
    uint64_t revision;
    bool present;
    uint8_t attr, tval, sval;
    int16_t weight, number, xtra[9];
    int32_t price, pval;
    char name[256], powers[80];
} SvStoreItem;

typedef struct {
    uint64_t revision;
    int16_t bact, action;
    uint8_t attr, letter;
    int32_t cost;
    uint32_t flags;
    char name[80];
} SvStoreAction;

typedef struct {
    bool open, special, sell_pending;
    /* A kick records the ordinary visit it ended. A subsequent visit has
     * a distinct sequence even when it opens the very same shop. */
    uint64_t sequence, kick_sequence, offer_sequence, revision;
    int32_t offer, max_cost;
    int16_t store_num, stock_num;
    uint8_t attr, symbol, price_mul;
    char name[80], owner[80];
    /* Rows and actions can arrive before INFO. Only rows with present set
     * below stock_num are available in an open ordinary store. */
    SvStoreItem stock[SV_STORE_MAX];
    SvStoreAction actions[SV_STORE_ACTIONS];
} SvStore;

typedef enum {
    SV_STORE_NONE, SV_STORE_PURCHASE, SV_STORE_SELL, SV_STORE_EXAMINE,
    SV_STORE_CONFIRM, SV_STORE_LEAVE, SV_STORE_CMD
} SvStorePacket;
typedef struct {
    SvStorePacket kind;
    int16_t item, item2, action;
    int32_t amount, gold;
} SvStoreCommand;
#endif
