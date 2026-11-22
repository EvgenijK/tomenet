#include "protocol/temporary-collections.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "../../../common/pack.h"
#include <stdio.h>
#include <string.h>

static int compare(const int *a,const int *b)
{
    for(unsigned i=0;i<6;i++)if(a[i]!=b[i])return a[i]>b[i]?1:-1;
    return 0;
}
static int32_t signed_word(const unsigned char *p)
{
    uint32_t n=(uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];
    return n<=INT32_MAX?(int32_t)n:-1-(int32_t)(UINT32_MAX-n);
}
static int16_t signed_short(const unsigned char *p)
{
    unsigned n=(unsigned)p[0]<<8|p[1];
    return n<=INT16_MAX?(int16_t)n:(int16_t)(-1-(int)(UINT16_MAX-n));
}
typedef struct {
    const unsigned char *bytes;
    size_t size,at;
    SvResult result;
} Reader;
static bool skip(Reader *r,size_t size)
{
    if(r->result!=SV_OK)return false;
    if(size>r->size-r->at){r->result=SV_WAITING;return false;}
    r->at+=size;return true;
}
static const char *string(Reader *r,size_t limit)
{
    if(r->result!=SV_OK)return NULL;
    size_t n=r->size-r->at;if(n>limit)n=limit;
    const unsigned char *end=memchr(r->bytes+r->at,0,n);
    if(!end){r->result=n==limit?SV_DECODE_ERROR:SV_WAITING;return NULL;}
    const char *value=(const char *)r->bytes+r->at;
    r->at=(size_t)(end-r->bytes)+1;return value;
}
static void notice(SvTemporaryUpdate *update,SvTemporaryKind kind,const char *text)
{
    update->kind=kind;snprintf(update->text,sizeof(update->text),"%s",text);
}
bool sv_temporary_collections_supports(unsigned char type)
{
    switch(type) {
    case PKT_SPECIAL_OTHER:case PKT_STORE:case PKT_STORE_INFO:case PKT_MINI_MAP:
    case PKT_SELL:case PKT_SPECIAL_LINE:case PKT_STORE_LEAVE:case PKT_MINI_MAP_POS:
    case PKT_CHARDUMP:case PKT_BACT:case PKT_STORE_WIDE:
    case PKT_STORE_SPECIAL_STR:case PKT_STORE_SPECIAL_CHAR:case PKT_STORE_SPECIAL_CLR:
    case PKT_GUIDE:case PKT_PLAYERLIST:case PKT_SPECIAL_LINE_POS:case PKT_STORE_SPECIAL_ANIM:
        return true;
    default:return false;
    }
}
bool sv_temporary_collections_at_boundary(const SvTemporaryCollections *state)
{ return state && !state->playerlist_active; }

SvResult sv_temporary_collections_decode(SvTemporaryCollections *state,
    const SvStartupPrefixConfig *config,const void *data,size_t size,
    SvTemporaryUpdate *out,size_t *consumed)
{
    if(!consumed)return SV_INVALID;
    *consumed=0;
    if(!state || !config || !out || (size&&!data))return SV_INVALID;
    if(!size)return SV_WAITING;
    const unsigned char *bytes=data;
    SvTemporaryCollections next=*state;
    SvTemporaryUpdate update={0};
    Reader r={bytes,size,0,SV_OK};
    if(state->playerlist_active) {
        const char *name=string(&r,MAX_CHARS);
        string(&r,ONAME_LEN);
        if(r.result!=SV_OK)return r.result;
        if(!name[0])next.playerlist_active=false;
    } else {
        unsigned char type=bytes[0];
        if(!sv_temporary_collections_supports(type))return SV_INVALID;
        r.at=1;
        const int store_gold[]={4,9,3,0,0,3},store_powers[]={4,7,3,0,0,0};
        const int long_name[]={4,4,7,0,0,0},wide_extra[]={4,7,0,0,0,0};
        switch(type) {
        case PKT_SPECIAL_OTHER:
            notice(&update,SV_TEMP_DOCUMENT_OPEN,"This document view is not available yet.");break;
        case PKT_STORE:case PKT_STORE_WIDE: {
            skip(&r,10);string(&r,compare(config->version,long_name)>0?MSG_LEN:MAX_CHARS);
            skip(&r,2+(compare(config->version,store_gold)>=0?4u:2u));
            if(type==PKT_STORE_WIDE)
                skip(&r,9*(compare(config->version,wide_extra)>0?2u:1u));
            else if(compare(config->version,store_powers)>=0)string(&r,MAX_CHARS);
            break;
        }
        case PKT_STORE_INFO: {
            const int colours[]={4,4,4,0,0,0},multiplier[]={4,7,4,2,0,0};
            if(!skip(&r,2))break;
            update.value=signed_short(bytes+1);
            const char *title=string(&r,MAX_CHARS),*owner=string(&r,MAX_CHARS);
            skip(&r,6);
            if(compare(config->version,colours)>0)skip(&r,2);
            if(compare(config->version,multiplier)>0)skip(&r,1);
            if(r.result==SV_OK) {
                update.kind=SV_TEMP_STORE_OPEN;
                snprintf(update.text,sizeof(update.text),"%s / %s",title,owner);
            }
            break;
        }
        case PKT_MINI_MAP: {
            if(!skip(&r,2))break;
            if(signed_short(bytes+1)==-1){next.overview_active=false;break;}
            /* Same wire grammar as LINE_INFO, but it must not alter the main
             * map. Every legal 80-column row fits this bounded scratch slice. */
            unsigned char row[963];
            size_t n=size<sizeof(row)?size:sizeof(row);memcpy(row,bytes,n);row[0]=PKT_LINE_INFO;
            size_t used=0;
            SvResult result=sv_startup_prefix_decode(config,row,n,&used);
            if(result!=SV_OK)return result;
            r.at=used;
            if(!next.overview_active)
                notice(&update,SV_TEMP_OVERVIEW,"The overview map is not available yet.");
            next.overview_active=true;break;
        }
        case PKT_SELL:
            if(skip(&r,4)) {
                update.value=signed_word(bytes+1);
                notice(&update,SV_TEMP_SELL,"Trade confirmation is not available. Cancel this offer or leave the store.");
            }
            break;
        case PKT_SPECIAL_LINE:
            skip(&r,compare(config->version,long_name)>0?9u:5u);string(&r,ONAME_LEN);break;
        case PKT_STORE_LEAVE:
            update.kind=SV_TEMP_STORE_CLOSE;break;
        case PKT_MINI_MAP_POS: {
            const int offset[]={4,8,1,2,0,0},unicode[]={4,8,1,0,0,0};
            skip(&r,compare(config->version,offset)>=0?11u:
                compare(config->version,unicode)>=0?9u:6u);break;
        }
        case PKT_CHARDUMP: {
            const int tagged[]={4,4,2,0,0,0};
            if(compare(config->version,tagged)>0)string(&r,MAX_CHARS);
            notice(&update,SV_TEMP_EXPORT,"The server requested a character export. Export is not available yet; no file was saved.");break;
        }
        case PKT_BACT: {
            const int wide_flags[]={4,9,2,1,0,1};
            skip(&r,5);string(&r,MAX_CHARS);
            skip(&r,compare(config->version,store_gold)>=0?10u:
                compare(config->version,wide_flags)>=0?6u:5u);break;
        }
        case PKT_STORE_SPECIAL_STR:skip(&r,3);string(&r,MAX_CHARS);break;
        case PKT_STORE_SPECIAL_CHAR:skip(&r,4);break;
        case PKT_STORE_SPECIAL_CLR:skip(&r,2);break;
        case PKT_GUIDE:
            skip(&r,5);string(&r,MAX_CHARS);
            notice(&update,SV_TEMP_GUIDE,"The requested guide view is not available yet.");break;
        case PKT_PLAYERLIST: {
            if(!skip(&r,4))break;
            int32_t mode=signed_word(bytes+1);
            if(mode==1)next.playerlist_active=true;
            else if(mode==2){string(&r,MAX_CHARS);string(&r,ONAME_LEN);}
            else if(mode==3)string(&r,MAX_CHARS);
            else if(mode!=0)return SV_DECODE_ERROR;
            break;
        }
        case PKT_SPECIAL_LINE_POS:skip(&r,4);break;
        case PKT_STORE_SPECIAL_ANIM:skip(&r,8);break;
        default:return SV_INVALID;
        }
    }
    if(r.result!=SV_OK)return r.result;
    *state=next;*out=update;*consumed=r.at;return SV_OK;
}
