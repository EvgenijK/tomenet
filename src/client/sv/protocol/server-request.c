#include "protocol/server-request.h"
#include "../../../common/pack.h"
#include <string.h>

static int compare(const int v[6], const int w[6])
{ for(unsigned i=0;i<6;i++)if(v[i]!=w[i])return v[i]<w[i]?-1:1;return 0; }
static int32_t integer(const unsigned char *p)
{ return (int32_t)((uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3]); }
static void put(unsigned char *p,int32_t value)
{ uint32_t v=(uint32_t)value;p[0]=(unsigned char)(v>>24);p[1]=(unsigned char)(v>>16);p[2]=(unsigned char)(v>>8);p[3]=(unsigned char)v; }
static SvResult string(const unsigned char *p,size_t size,size_t *at,char out[SV_REQUEST_BYTES])
{
    for(size_t i=0;i<SV_REQUEST_BYTES;i++) {
        if(*at+i>=size)return SV_WAITING;
        if(!p[*at+i]){memcpy(out,p+*at,i+1);*at+=i+1;return SV_OK;}
    }
    return SV_DECODE_ERROR;
}
bool sv_server_request_supports(unsigned char type)
{
    switch(type) {
    case PKT_PICKUP_CHECK:case PKT_DIRECTION:case PKT_ITEM:case PKT_SPELL:
    case PKT_REQUEST_AMT:case PKT_REQUEST_NUM:case PKT_REQUEST_STR:case PKT_REQUEST_CFR:return true;
    default:return false;
    }
}
SvResult sv_server_request_decode(const int version[6],const void *data,size_t available,
    SvServerRequest *request,size_t *consumed)
{
    if(!version||!request||!consumed||(!data&&available))return SV_INVALID;
    *consumed=0;if(!available)return SV_WAITING;
    const unsigned char *p=data;size_t at=1;SvResult r;SvServerRequest out={0};
    const int item_hint[6]={4,5,2,0,0,0},confirm_default[6]={4,5,6,0,0,1};
#define NEED(n) do{if((n)>available-at)return SV_WAITING;}while(0)
    switch(p[0]) {
    case PKT_PICKUP_CHECK:
        out.kind=SV_REQUEST_PICKUP;r=string(p,available,&at,(char *)out.prompt);if(r!=SV_OK)return r;break;
    case PKT_DIRECTION:
        out.kind=SV_REQUEST_DIRECTION;break;
    case PKT_ITEM:
        out.kind=SV_REQUEST_ITEM;if(compare(version,item_hint)>0){NEED(1);out.hint=p[at++];}
        break;
    case PKT_SPELL:
        out.kind=SV_REQUEST_SPELL;NEED(4);out.item=integer(p+at);at+=4;
        strcpy((char *)out.prompt,"Spell selection is not available yet.");break;
    case PKT_REQUEST_AMT:case PKT_REQUEST_NUM:case PKT_REQUEST_STR:case PKT_REQUEST_CFR:
        NEED(4);out.id=integer(p+at);at+=4;
        r=string(p,available,&at,(char *)out.prompt);if(r!=SV_OK)return r;
        if(p[0]==PKT_REQUEST_AMT){out.kind=SV_REQUEST_AMOUNT;NEED(4);out.maximum=integer(p+at);at+=4;}
        else if(p[0]==PKT_REQUEST_NUM){out.kind=SV_REQUEST_NUMBER;NEED(12);out.initial=integer(p+at);out.minimum=integer(p+at+4);out.maximum=integer(p+at+8);at+=12;}
        else if(p[0]==PKT_REQUEST_STR){out.kind=SV_REQUEST_STRING;r=string(p,available,&at,out.initial_text);if(r!=SV_OK)return r;}
        else {out.kind=SV_REQUEST_CONFIRM;if(compare(version,confirm_default)>0){NEED(1);out.default_choice=p[at++];}}
        break;
    default:return SV_INVALID;
    }
#undef NEED
    *request=out;*consumed=at;return SV_OK;
}
SvResult sv_special_line_encode(const int version[6],unsigned char type,int32_t line,
    const char *text,void *bytes,size_t capacity,size_t *written)
{
    const int search[6]={4,7,4,5,0,0},wide[6]={4,4,7,0,0,0};
    if(!version||!text||!written||(!bytes&&capacity))return SV_INVALID;
    bool wide_line=compare(version,wide)>0;
    bool with_text=compare(version,search)>0;
    size_t size=wide_line?6u:4u;
    size_t length=with_text?strlen(text)+1:0;
    if(length>80)return SV_INVALID;
    *written=size+length;
    if(*written>capacity)return SV_OUTPUT_TOO_SMALL;
    unsigned char *out=bytes;
    out[0]=PKT_SPECIAL_LINE;out[1]=type;
    if(wide_line)put(out+2,line);
    else {
        out[2]=(unsigned char)((uint32_t)line>>8);
        out[3]=(unsigned char)line;
    }
    if(with_text)memcpy(out+size,text,length);
    return SV_OK;
}
SvResult sv_server_request_encode_reply(const int version[6],const SvServerRequestReply *reply,
    void *bytes,size_t capacity,size_t *written)
{
    if(!version||!reply||!written||(!bytes&&capacity))return SV_INVALID;
    *written=0;if(!reply->send)return SV_OK;
    unsigned char out[SV_REQUEST_BYTES+5];size_t size=0;
    switch(reply->kind) {
    case SV_REQUEST_ITEM:
        if(reply->value<0||reply->value>INT16_MAX)return SV_INVALID;
        out[0]=PKT_ITEM;out[1]=(unsigned char)(reply->value>>8);
        out[2]=(unsigned char)reply->value;size=3;break;
    case SV_REQUEST_DIRECTION:
        if(reply->value<1||reply->value>11)return SV_INVALID;
        out[0]=PKT_DIRECTION;out[1]=(unsigned char)reply->value;size=2;break;
    case SV_REQUEST_AMOUNT:case SV_REQUEST_NUMBER:case SV_REQUEST_CONFIRM:
        out[0]=reply->kind==SV_REQUEST_AMOUNT?PKT_REQUEST_AMT:reply->kind==SV_REQUEST_NUMBER?PKT_REQUEST_NUM:PKT_REQUEST_CFR;
        put(out+1,reply->id);put(out+5,reply->value);size=9;break;
    case SV_REQUEST_STRING: {
        const char *end=memchr(reply->text,0,sizeof(reply->text));if(!end)return SV_INVALID;
        size=5+(size_t)(end-reply->text)+1;out[0]=PKT_REQUEST_STR;put(out+1,reply->id);memcpy(out+5,reply->text,size-5);break;
    }
    case SV_REQUEST_STORE_LEAVE:out[0]=PKT_STORE_LEAVE;size=1;break;
    case SV_REQUEST_DOCUMENT_CLOSE:
        return sv_special_line_encode(version,0,0,"",bytes,capacity,written);
    default:return SV_INVALID;
    }
    if(capacity<size){*written=size;return SV_OUTPUT_TOO_SMALL;}
    memcpy(bytes,out,size);*written=size;return SV_OK;
}
