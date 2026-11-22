#include "input/server-request.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

bool sv_server_request_editable(SvServerRequestKind kind)
{ return kind==SV_REQUEST_AMOUNT||kind==SV_REQUEST_NUMBER||kind==SV_REQUEST_STRING; }
void sv_server_input_sync(SvServerRequestInput *input,SvServerRequest request)
{
    if(!request.pending||request.kind==SV_REQUEST_KEY||request.aborted){memset(input,0,sizeof(*input));return;}
    if(input->sequence==request.sequence&&input->kind==request.kind)return;
    memset(input,0,sizeof(*input));input->sequence=request.sequence;input->kind=request.kind;
    char initial[SV_REQUEST_BYTES]={0};
    if(request.kind==SV_REQUEST_STRING)memcpy(initial,request.initial_text,sizeof(initial));
    else if(request.kind==SV_REQUEST_NUMBER)snprintf(initial,sizeof(initial),"%d",request.initial);
    else if(request.kind==SV_REQUEST_AMOUNT)strcpy(initial,"0");
    sv_text_begin(&input->field,initial,request.kind==SV_REQUEST_STRING?79:11,false);
}
static SvResult current(const SvServerRequestInput *input,SvServerRequest request)
{
    return request.pending&&!request.aborted&&request.kind!=SV_REQUEST_KEY&&
        input->sequence==request.sequence&&input->kind==request.kind?SV_OK:SV_STALE;
}
static void reply(SvServerRequestInput *input,SvServerRequest request,bool send,int32_t value)
{
    input->reply=(SvServerRequestReply){.kind=request.kind,.id=request.id,.value=value,.send=send};
    input->reply_ready=true;
}
static bool number(const char *text,int32_t *result)
{
    const unsigned char *at=(const unsigned char *)text;bool negative=*at=='-';
    if(negative)at++;if(!*at)return false;
    uint64_t n=0;
    for(;*at;at++) {
        if(*at<'0'||*at>'9')return false;
        n=n*10+(*at-'0');if(n>(negative?UINT64_C(2147483648):INT32_MAX))return false;
    }
    *result=negative?(int32_t)(-(int64_t)n):(int32_t)n;return true;
}
SvResult sv_server_input_text(SvServerRequestInput *input,SvServerRequest request,const char *text)
{
    SvResult r=current(input,request);if(r!=SV_OK)return r;
    if(input->reply_ready)return SV_OK;
    if(!sv_server_request_editable(request.kind)||!text)return SV_WAITING;
    SvTextResult edited=sv_text_insert_utf8(&input->field,text);
    if(edited==SV_TEXT_INVALID)return SV_INVALID;
    if(edited==SV_TEXT_ENCODING_ERROR)strcpy(input->hint,"This text cannot be sent to the server.");
    else if(edited==SV_TEXT_TRUNCATED)strcpy(input->hint,"The field is full.");
    else input->hint[0]=0;
    return SV_OK;
}
SvResult sv_server_input_edit(SvServerRequestInput *input,SvServerRequest request,SvEditKey key)
{
    SvResult r=current(input,request);if(r!=SV_OK)return r;
    if(input->reply_ready)return SV_OK;
    if(key==SV_EDIT_CANCEL) {
        if(request.kind==SV_REQUEST_AMOUNT||request.kind==SV_REQUEST_NUMBER) {
            strcpy(input->hint,"A number is required. Enter submits; Esc keeps this request open.");return SV_OK;
        }
        if(request.kind==SV_REQUEST_STRING){reply(input,request,true,0);input->reply.text[0]=27;}
        else if(request.kind==SV_REQUEST_CONFIRM)reply(input,request,true,0);
        else reply(input,request,false,0);
        return SV_OK;
    }
    if(!sv_server_request_editable(request.kind))return SV_WAITING;
    if(key!=SV_EDIT_ACCEPT){sv_text_key(&input->field,key);input->hint[0]=0;return SV_OK;}
    if(request.kind==SV_REQUEST_STRING) {
        reply(input,request,true,0);memcpy(input->reply.text,input->field.bytes,input->field.length+1);return SV_OK;
    }
    int32_t value;
    if(!number(input->field.bytes,&value)) {
        strcpy(input->hint,"Enter a whole number within the shown limits.");return SV_OK;
    }
    int32_t minimum=request.kind==SV_REQUEST_AMOUNT?0:request.minimum;
    bool above=request.kind==SV_REQUEST_NUMBER?value>request.maximum:
        (request.maximum>=0&&value>request.maximum);
    if(value<minimum||above) {
        snprintf(input->hint,sizeof(input->hint),"Number is outside the permitted range (minimum %d).",minimum);return SV_OK;
    }
    reply(input,request,true,value);return SV_OK;
}
SvResult sv_server_input_key(SvServerRequestInput *input,SvServerRequest request,unsigned char key)
{
    SvResult r=current(input,request);if(r!=SV_OK)return r;
    if(input->reply_ready)return SV_OK;
    if(key==27)return sv_server_input_edit(input,request,SV_EDIT_CANCEL);
    if(request.kind==SV_REQUEST_CONFIRM) {
        if(key=='Y'||key=='y')reply(input,request,true,1);
        else if(key=='N'||key=='n')reply(input,request,true,0);
        else if(key==13&&(request.default_choice==1||request.default_choice==2))
            reply(input,request,true,request.default_choice==1);
        return SV_OK;
    }
    if(key==13)return sv_server_input_edit(input,request,SV_EDIT_ACCEPT);
    if(key==8||key==127)return sv_server_input_edit(input,request,SV_EDIT_BACKSPACE);
    if(sv_server_request_editable(request.kind)&&key>=32&&key<127){char value[2]={(char)key,0};return sv_server_input_text(input,request,value);}
    return SV_WAITING;
}
SvServerRequestDraft sv_server_input_view(const SvServerRequestInput *input)
{
    SvServerRequestDraft view={.editable=sv_server_request_editable(input->kind)};
    if(!input->sequence)return (SvServerRequestDraft){0};
    memcpy(view.text,input->field.bytes,input->field.length+1);memcpy(view.hint,input->hint,sizeof(view.hint));return view;
}
