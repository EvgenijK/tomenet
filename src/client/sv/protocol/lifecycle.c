#include "protocol/lifecycle.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "../../../common/pack.h"
#include <string.h>
void sv_live_bytes_clear(void *bytes,size_t size)
{
    volatile unsigned char *at=bytes;
    while(size--)*at++=0;
}
void sv_live_control_clear(SvLiveControl *control)
{ sv_live_bytes_clear(control,sizeof(*control)); }
SvLiveEnd sv_live_user_quit_policy(bool disabled)
{
#ifdef RETRY_LOGIN
    if(!disabled)return SV_LIVE_RETRY;
#else
    (void)disabled;
#endif
    return SV_LIVE_EXIT;
}
SvLiveEnd sv_live_quit_policy(const char *reason,bool disabled)
{
    if(strstr(reason,"Killed by")||strstr(reason,"Committed suicide")||strstr(reason,"Retired"))
        return SV_LIVE_FINAL_REVIEW; /* C032 continuation, not an accepted death UI. */
#ifdef RETRY_LOGIN
    if(!disabled) {
#ifdef ALWAYS_RETRY_LOGIN
        return SV_LIVE_RETRY;
#else
        if(!strcmp(reason,"client quit"))return SV_LIVE_RETRY;
#endif
    }
#else
    (void)disabled;
#endif
    return SV_LIVE_EXIT;
}
static SvResult string(const unsigned char *bytes,size_t size,size_t *cursor,char *out,size_t capacity)
{
    size_t available=size-*cursor;
    if(available>capacity)available=capacity;
    const unsigned char *end=memchr(bytes+*cursor,0,available);
    if(!end)return available==capacity?SV_DECODE_ERROR:SV_WAITING;
    size_t length=(size_t)(end-(bytes+*cursor));
    memcpy(out,bytes+*cursor,length+1);*cursor+=length+1;return SV_OK;
}
SvResult sv_live_control_decode(const void *data,size_t size,SvLiveControl *out,size_t *consumed)
{
    if(!data||!out||!consumed)return SV_INVALID;
    if(!size)return SV_WAITING;
    const unsigned char *bytes=data;
    SvLiveControl control={0};size_t at=1;
    SvResult result=SV_UNSUPPORTED;
    if(bytes[0]==PKT_QUIT) {
        result=string(bytes,size,&at,control.reason,sizeof(control.reason));
        control.end=SV_LIVE_EXIT;
    }
#ifdef SERVER_PORTALS
    else if(bytes[0]==PKT_RELOGIN) {
        result=string(bytes,size,&at,control.host,sizeof(control.host));
        if(result!=SV_OK)goto done;
        if(size-at<4){result=SV_WAITING;goto done;}
        uint32_t port=((uint32_t)bytes[at]<<24)|((uint32_t)bytes[at+1]<<16)|
            ((uint32_t)bytes[at+2]<<8)|bytes[at+3];at+=4;
        if(!port||port>65535){result=SV_DECODE_ERROR;goto done;}
        control.port=(uint16_t)port;
        result=string(bytes,size,&at,control.account,sizeof(control.account));if(result!=SV_OK)goto done;
        result=string(bytes,size,&at,control.password,sizeof(control.password));if(result!=SV_OK)goto done;
        result=string(bytes,size,&at,control.character,sizeof(control.character));if(result!=SV_OK)goto done;
        result=string(bytes,size,&at,control.reason,sizeof(control.reason));if(result!=SV_OK)goto done;
        if(at==size){result=SV_WAITING;goto done;}
        /* Baseline char delay is signed on the supported Linux build. Negative
         * delays would wrap usleep: reject rather than create an unbounded wait. */
        if(bytes[at]>127||!*control.host||!*control.account){result=SV_DECODE_ERROR;goto done;}
        control.delay_ms=(uint32_t)bytes[at++]*100u;control.end=SV_LIVE_PORTAL;
    }
#endif
#ifdef SERVER_PORTALS
 done:
#endif
    if(result==SV_OK){*out=control;*consumed=at;}
    sv_live_control_clear(&control);return result;
}
