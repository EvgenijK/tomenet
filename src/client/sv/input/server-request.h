#ifndef SV_INPUT_SERVER_REQUEST_H
#define SV_INPUT_SERVER_REQUEST_H
#include "input/text-field.h"
#include "input/quantity.h"
#include "session/server-request.h"
#include "result.h"
typedef struct {
    bool editable;
    size_t length, cursor, anchor;
    char text[SV_REQUEST_BYTES], hint[160];
} SvServerRequestDraft;
typedef struct {
    uint64_t sequence;
    SvServerRequestKind kind;
    SvTextField field;
    SvQuantity amount;
    bool reply_ready;
    SvServerRequestReply reply;
    char hint[160];
} SvServerRequestInput;
void sv_server_input_sync(SvServerRequestInput *,SvServerRequest);
bool sv_server_request_editable(SvServerRequestKind);
SvResult sv_server_input_text(SvServerRequestInput *,SvServerRequest,const char *);
/* Clipboard contents are editor text, never a sequence of protocol keys. */
SvResult sv_server_input_paste(SvServerRequestInput *,SvServerRequest,const char *);
SvResult sv_server_input_edit(SvServerRequestInput *,SvServerRequest,SvEditKey);
SvResult sv_server_input_key(SvServerRequestInput *,SvServerRequest,unsigned char);
/* Apply one server abort as the primitive's Escape, without replaying it. */
SvResult sv_server_input_abort(SvServerRequestInput *,SvServerRequest);
SvServerRequestDraft sv_server_input_view(const SvServerRequestInput *);
#endif
