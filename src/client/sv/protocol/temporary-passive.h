#ifndef SV_PROTOCOL_TEMPORARY_PASSIVE_H
#define SV_PROTOCOL_TEMPORARY_PASSIVE_H
#include <stdbool.h>
#include <stddef.h>
#include "result.h"
#include "session/temporary.h"

/* Known passive frames with explicitly temporary consumers. No replies or
 * local options are applied here. Partial/error leaves update untouched. */
bool sv_temporary_passive_supports(unsigned char type);
SvResult sv_temporary_passive_decode(const int version[6], const void *bytes,
    size_t available, SvTemporaryUpdate *update, size_t *consumed);
#endif
