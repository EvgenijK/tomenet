#ifndef SV_TEMPORARY_H
#define SV_TEMPORARY_H
#include <stdint.h>
#include <stdbool.h>

/* Explicit temporary outcomes for known packets whose full owners come later.
 * This record contains no wire layout, SDL state, or automatic game action. */
typedef enum {
    SV_TEMP_NONE, SV_TEMP_TEXT, SV_TEMP_PAGE, SV_TEMP_WARNING, SV_TEMP_ACCOUNT,
    SV_TEMP_MACRO_FAILURE, SV_TEMP_STORE_OPEN, SV_TEMP_STORE_CLOSE,
    SV_TEMP_SELL, SV_TEMP_DOCUMENT_OPEN, SV_TEMP_OVERVIEW,
    SV_TEMP_EXPORT, SV_TEMP_GUIDE, SV_TEMP_DOCUMENT_LINE, SV_TEMP_DOCUMENT_POSITION
} SvTemporaryKind;
typedef struct {
    SvTemporaryKind kind;
    int32_t value;
    int32_t document_total;
    unsigned char document_attr;
    char text[256];
} SvTemporaryUpdate;
typedef struct {
    bool account_available;
    int16_t account_flags;
    uint64_t macro_failure_sequence;
} SvTemporaryData;
#endif
