#include "login/close.h"
#include <string.h>
SvResult sv_close_parent_begin(SvCloseParent *parent,uint64_t generation,const char *account,
    SvLiveEnd continuation,const SvSettingsInvocation *invocation,SvMessages feed)
{
    if(!parent||!generation||!account||strlen(account)>=sizeof(parent->account))return SV_INVALID;
    if(parent->active)return SV_BUSY;
    *parent=(SvCloseParent){.generation=generation,.continuation=continuation,
        .chat_log_mode=invocation?invocation->chat_log_mode:0,
        .quit_no_prompt=invocation&&invocation->quit_no_prompt,.active=true,.last_feed=feed};
    memcpy(parent->account,account,strlen(account)+1);
    /* Full recall is pending C016. Preserve policy even when the short feed is
     * empty: it is not a substitute for baseline message_num(). */
    parent->child_requested=parent->chat_log_mode!=3 &&
        (parent->chat_log_mode || !parent->quit_no_prompt);
    return SV_OK;
}
SvResult sv_close_parent_complete(SvCloseParent *parent,uint64_t generation,
    SvCloseExportResult result,SvLiveEnd *continuation)
{
    if(!parent||!continuation)return SV_INVALID;
    if(!parent->active||generation!=parent->generation)return SV_STALE;
    if(result<SV_CLOSE_EXPORT_SUCCESS||result>SV_CLOSE_EXPORT_ERROR)return SV_INVALID;
    parent->child_result=result;parent->active=false;*continuation=parent->continuation;return SV_OK;
}
SvResult sv_close_parent_defer(SvCloseParent *parent,uint64_t generation,SvLiveEnd *continuation)
{
    if(!parent||!continuation)return SV_INVALID;
    if(!parent->active||generation!=parent->generation)return SV_STALE;
    parent->deferred=parent->child_requested;parent->active=false;
    *continuation=parent->continuation;return SV_OK;
}
