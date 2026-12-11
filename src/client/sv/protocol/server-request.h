#ifndef SV_PROTOCOL_SERVER_REQUEST_H
#define SV_PROTOCOL_SERVER_REQUEST_H
#include <stddef.h>
#include "result.h"
#include "session/server-request.h"
SvResult sv_special_line_encode(const int version[6], unsigned char type, int32_t line,
    const char *text, void *bytes, size_t capacity, size_t *written);
bool sv_server_request_supports(unsigned char type);
SvResult sv_server_request_decode(const int version[6], const void *data,
    size_t available, SvServerRequest *request, size_t *consumed);
/* Reply generation is all-or-nothing; send=false writes zero bytes. The
 * protocol owner enqueues this complete result atomically. */
SvResult sv_server_request_encode_reply(const int version[6],
    const SvServerRequestReply *, void *bytes, size_t capacity, size_t *written);
#endif
