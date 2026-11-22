#ifndef SV_LOGIN_CLOSE_H
#define SV_LOGIN_CLOSE_H
#include "protocol/lifecycle.h"
#include "session/session.h"
#include "settings/startup.h"
typedef enum { SV_CLOSE_EXPORT_SUCCESS, SV_CLOSE_EXPORT_CANCEL, SV_CLOSE_EXPORT_ERROR } SvCloseExportResult;
/* C014 owns the continuation. C016/C029 supplies the full message source and
 * actual export child later; the short HUD feed is never exported as history. */
typedef struct {
    uint64_t generation;
    char account[80];
    SvLiveEnd continuation;
    int chat_log_mode;
    bool quit_no_prompt, active, child_requested, deferred;
    SvMessages last_feed;
    SvCloseExportResult child_result;
} SvCloseParent;
SvResult sv_close_parent_begin(SvCloseParent *,uint64_t,const char *,SvLiveEnd,
    const SvSettingsInvocation *,SvMessages);
/* Child receives the same account/generation; stale completion never resumes a
 * later close. All three actual child results preserve the original parent. */
SvResult sv_close_parent_complete(SvCloseParent *,uint64_t,SvCloseExportResult,SvLiveEnd *);
/* Explicit missing-consumer boundary, not export success or user cancellation. */
SvResult sv_close_parent_defer(SvCloseParent *,uint64_t,SvLiveEnd *);
#endif
