#include "protocol/temporary-collections.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "../../../common/pack.h"
#include <stdio.h>
#include <string.h>

#if SV_STORE_MAX != STORE_INVEN_MAX || SV_STORE_ACTIONS != MAX_STORE_ACTIONS
#error "SV store capacities must match the negotiated client limits"
#endif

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
static uint8_t read_byte(Reader *r)
{ return skip(r,1)?r->bytes[r->at-1]:0; }
static int16_t read_short(Reader *r)
{ return skip(r,2)?signed_short(r->bytes+r->at-2):0; }
static int32_t read_word(Reader *r)
{ return skip(r,4)?signed_word(r->bytes+r->at-4):0; }
static void read_text(Reader *r,char *out,size_t limit)
{
    const char *s=string(r,limit);
    if(s)memcpy(out,s,strlen(s)+1);
}
static void store_item(Reader *r,SvTemporaryUpdate *update,const int *version,bool wide)
{
    SvStoreItem *item=&update->store_item;
    *item=(SvStoreItem){.present=true};
    update->kind=SV_TEMP_STORE_ITEM;
    update->value=read_byte(r);
    item->attr=read_byte(r);
    item->weight=read_short(r);
    item->number=read_short(r);
    item->price=read_word(r);
    bool long_name=compare(version,(int[]){4,4,7,0,0,0})>0;
    read_text(r,item->name,long_name?sizeof(item->name):MAX_CHARS);
    item->tval=read_byte(r);
    item->sval=read_byte(r);
    item->pval=compare(version,(int[]){4,9,3,0,0,3})>=0?read_word(r):read_short(r);
    if(wide) {
        bool shorts=compare(version,(int[]){4,7,0,0,0,0})>0;
        for(unsigned i=0;i<9;i++)item->xtra[i]=shorts?read_short(r):read_byte(r);
    } else if(compare(version,(int[]){4,7,3,0,0,0})>=0) {
        read_text(r,item->powers,sizeof(item->powers));
    }
}
static void store_action(Reader *r,SvTemporaryUpdate *update,const int *version)
{
    SvStoreAction *action=&update->store_action;
    update->kind=SV_TEMP_STORE_ACTION;
    update->value=read_byte(r);
    action->bact=read_short(r);
    action->action=read_short(r);
    read_text(r,action->name,sizeof(action->name));
    action->attr=read_byte(r);
    action->letter=read_byte(r);
    if(compare(version,(int[]){4,9,3,0,0,3})>=0) {
        action->cost=read_word(r);
        action->flags=(uint32_t)read_word(r);
    } else {
        action->cost=(uint16_t)read_short(r);
        action->flags=compare(version,(int[]){4,9,2,1,0,1})>=0?
            (uint16_t)read_short(r):read_byte(r);
    }
}
static void notice(SvTemporaryUpdate *update,SvTemporaryKind kind,const char *text)
{
    update->kind=kind;snprintf(update->text,sizeof(update->text),"%s",text);
}
bool sv_temporary_collections_supports(unsigned char type)
{
    switch(type) {
    case PKT_SPECIAL_OTHER:case PKT_STORE:case PKT_STORE_INFO:
    case PKT_SELL:case PKT_SPECIAL_LINE:case PKT_STORE_LEAVE:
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
        const int long_name[]={4,4,7,0,0,0};
        switch(type) {
        case PKT_SPECIAL_OTHER:
            update.kind=SV_TEMP_DOCUMENT_OPEN;break;
        case PKT_STORE:case PKT_STORE_WIDE:
            store_item(&r,&update,config->version,type==PKT_STORE_WIDE);
            break;
        case PKT_STORE_INFO: {
            const int colours[]={4,4,4,0,0,0},multiplier[]={4,7,4,2,0,0};
            update.kind=SV_TEMP_STORE_OPEN;
            update.store_info.store_num=read_short(&r);
            read_text(&r,update.store_info.name,sizeof(update.store_info.name));
            read_text(&r,update.store_info.owner,sizeof(update.store_info.owner));
            update.store_info.stock_num=read_short(&r);
            update.store_info.max_cost=read_word(&r);
            bool colour=compare(config->version,colours)>0;
            update.store_info.attr=colour?read_byte(&r):TERM_SLATE;
            update.store_info.symbol=colour?read_byte(&r):'?';
            update.store_info.price_mul=compare(config->version,multiplier)>0?read_byte(&r):0;
            break;
        }
        case PKT_SELL:
            update.kind=SV_TEMP_SELL;
            update.value=read_word(&r);
            break;
        case PKT_SPECIAL_LINE: {
            bool wide=compare(config->version,long_name)>0;
            if(!skip(&r,wide?9u:5u))break;
            const char *line=string(&r,ONAME_LEN);
            if(line) {
                update.kind=SV_TEMP_DOCUMENT_LINE;
                update.document_total=wide?signed_word(bytes+1):signed_short(bytes+1);
                update.value=wide?signed_word(bytes+5):signed_short(bytes+3);
                update.document_attr=bytes[wide?9:5];
                memcpy(update.text,line,strlen(line)+1);
            }
            break;
        }
        case PKT_STORE_LEAVE:
            update.kind=SV_TEMP_STORE_CLOSE;break;
        case PKT_CHARDUMP: {
            const int tagged[]={4,4,2,0,0,0};
            if(compare(config->version,tagged)>0)string(&r,MAX_CHARS);
            notice(&update,SV_TEMP_EXPORT,"The server requested a character export. Export is not available yet; no file was saved.");break;
        }
        case PKT_BACT:
            store_action(&r,&update,config->version);break;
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
        case PKT_SPECIAL_LINE_POS:
            if(skip(&r,4)) {
                update.kind=SV_TEMP_DOCUMENT_POSITION;
                update.value=signed_word(bytes+1);
            }
            break;
        case PKT_STORE_SPECIAL_ANIM:skip(&r,8);break;
        default:return SV_INVALID;
        }
    }
    if(r.result!=SV_OK)return r.result;
    *state=next;*out=update;*consumed=r.at;return SV_OK;
}
