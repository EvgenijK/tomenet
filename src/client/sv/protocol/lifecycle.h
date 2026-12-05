#ifndef SV_PROTOCOL_LIFECYCLE_H
#define SV_PROTOCOL_LIFECYCLE_H
#include "result.h"
#include <stdbool.h>
#include <stdint.h>
typedef enum {
    SV_LIVE_RUNNING, SV_LIVE_LIMIT, SV_LIVE_EXIT, SV_LIVE_RETRY,
    SV_LIVE_PORTAL, SV_LIVE_FAILURE, SV_LIVE_FINAL_REVIEW
} SvLiveEnd;
/* Private owner-thread control. Never put this object in a presentation view,
 * diagnostics, history or settings: a portal carries a temporary secret. */
typedef struct {
    SvLiveEnd end;
    char host[40], account[16], password[16], character[16], reason[160];
    uint16_t port;
    uint32_t delay_ms;
} SvLiveControl;
/* Atomic leading-frame parse. WAITING leaves control and consumed untouched. */
SvResult sv_live_control_decode(const void *, size_t, SvLiveControl *, size_t *consumed);
SvLiveEnd sv_live_quit_policy(const char *reason, bool retry_disabled);
SvLiveEnd sv_live_user_quit_policy(bool retry_disabled);
void sv_live_bytes_clear(void *,size_t);
void sv_live_control_clear(SvLiveControl *);
#endif
