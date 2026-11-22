#ifndef SV_SERVER_REQUEST_H
#define SV_SERVER_REQUEST_H
#include <stdbool.h>
#include <stdint.h>

#define SV_REQUEST_BYTES 80
typedef enum {
    SV_REQUEST_KEY, SV_REQUEST_AMOUNT, SV_REQUEST_NUMBER, SV_REQUEST_STRING,
    SV_REQUEST_CONFIRM, SV_REQUEST_ITEM, SV_REQUEST_SPELL,
    SV_REQUEST_DIRECTION, SV_REQUEST_PICKUP,
    SV_REQUEST_STORE_LEAVE, SV_REQUEST_DOCUMENT_CLOSE
} SvServerRequestKind;
/* The first fields preserve the existing one-key request contract. */
typedef struct {
    uint64_t sequence;
    int id, pending, aborted;
    unsigned char prompt[SV_REQUEST_BYTES];
    SvServerRequestKind kind;
    int32_t minimum, maximum, initial, item;
    unsigned char default_choice, hint;
    char initial_text[SV_REQUEST_BYTES];
} SvServerRequest;
typedef SvServerRequest SvKeyRequest;
typedef struct {
    SvServerRequestKind kind;
    int32_t id, value;
    bool send;
    char text[SV_REQUEST_BYTES];
} SvServerRequestReply;
typedef struct {
    uint64_t store_sequence, document_sequence;
    bool store_open, document_open, sell_pending;
    char store_text[256], document_text[256];
} SvTemporarySurfaces;
#endif
