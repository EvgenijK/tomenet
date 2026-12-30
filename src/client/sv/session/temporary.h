#ifndef SV_TEMPORARY_H
#define SV_TEMPORARY_H
#include <stdint.h>
#include <stdbool.h>
#include "session/store.h"

/* Collection updates include typed store data and temporary outcomes for
 * packets awaiting their full owners. No wire pointers or SDL state. */
typedef enum {
    SV_TEMP_NONE, SV_TEMP_TEXT, SV_TEMP_PAGE, SV_TEMP_WARNING, SV_TEMP_ACCOUNT,
    SV_TEMP_MACRO_FAILURE, SV_TEMP_STORE_OPEN, SV_TEMP_STORE_CLOSE,
    SV_TEMP_STORE_ITEM, SV_TEMP_STORE_ACTION, SV_TEMP_SELL,
    SV_TEMP_DOCUMENT_OPEN, SV_TEMP_OVERVIEW,
    SV_TEMP_EXPORT, SV_TEMP_GUIDE, SV_TEMP_DOCUMENT_LINE, SV_TEMP_DOCUMENT_POSITION
} SvTemporaryKind;
typedef struct {
    SvTemporaryKind kind;
    int32_t value;
    int32_t document_total;
    unsigned char document_attr;
    union {
        char text[256];
        SvStoreItem store_item;
        SvStoreAction store_action;
        struct {
            int16_t store_num, stock_num;
            int32_t max_cost;
            uint8_t attr, symbol, price_mul;
            char name[80], owner[80];
        } store_info;
    };
} SvTemporaryUpdate;
typedef struct {
    bool account_available;
    int16_t account_flags;
    uint64_t macro_failure_sequence;
} SvTemporaryData;
#endif
