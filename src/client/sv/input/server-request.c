#include "input/server-request.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

bool sv_server_request_editable(SvServerRequestKind kind)
{ return kind==SV_REQUEST_AMOUNT||kind==SV_REQUEST_NUMBER||kind==SV_REQUEST_STRING; }
static void number_begin(SvServerRequestInput *input,SvServerRequest request)
{
    char initial[16];snprintf(initial,sizeof(initial),"%d",request.initial);
    sv_text_begin(&input->field,initial,SV_QUANTITY_WIDTH,false);
}
void sv_server_input_sync(SvServerRequestInput *input,SvServerRequest request)
{
    if(!request.pending||request.kind==SV_REQUEST_KEY){memset(input,0,sizeof(*input));return;}
    if(input->sequence==request.sequence&&input->kind==request.kind)return;
    memset(input,0,sizeof(*input));input->sequence=request.sequence;input->kind=request.kind;
    if(request.kind==SV_REQUEST_AMOUNT)sv_quantity_begin(&input->amount,0,request.maximum,false);
    else if(request.kind==SV_REQUEST_NUMBER)number_begin(input,request);
    else if(request.kind==SV_REQUEST_STRING)sv_text_begin(&input->field,request.initial_text,79,false);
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
static void amount_reply(SvServerRequestInput *input,SvServerRequest request)
{
    int32_t value;if(sv_quantity_take(&input->amount,&value))reply(input,request,true,value);
}
static bool digit(unsigned char c){return c>='0'&&c<='9';}
static bool letter(unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z');}
static int64_t factor(unsigned char c)
{
    if(c=='k'||c=='K')return 1000;
    if(c=='m'||c=='M')return 1000000;
    if(c=='g'||c=='G')return 1000000000;
    return 1;
}
/* c_get_number differs from quantity: signed values, range retry instead of
 * clamping, and Escape bypasses bounds. Arithmetic stays defined in int64_t;
 * undefined legacy signed-overflow artifacts are not protocol semantics. */
static int64_t number(const SvServerRequestInput *input,SvServerRequest request)
{
    const unsigned char *p=(const unsigned char *)input->field.bytes;
    if(!*p)return request.initial<0?SV_QUANTITY_ALL:request.initial;
    if(letter(*p)&&(factor(*p)==1||!digit(p[1])))
        return request.maximum<0?SV_QUANTITY_ALL:request.maximum;
    bool negative=*p=='-';if(negative)p++;
    int64_t amount=0,scale=1,tail=0;
    if(factor(*p)>1&&digit(p[1]))scale=factor(*p++);
    else {
        while(digit(*p))amount=amount*10+(*p++-'0');
        scale=factor(*p);if(scale>1)p++;
    }
    if(scale>1) {
        int places=scale==1000?3:scale==1000000?6:9,count=0;
        while(digit(*p)&&count<6){if(count<places)tail=tail*10+(*p-'0');p++;count++;}
        while(count++<places)tail*=10;
    }
    amount=amount*scale+tail;return negative?-amount:amount;
}
static SvTextField *editor(SvServerRequestInput *input)
{return input->kind==SV_REQUEST_AMOUNT?&input->amount.field:&input->field;}
static SvResult edited_result(SvServerRequestInput *input,SvTextResult edited)
{
    if(edited==SV_TEXT_INVALID)return SV_INVALID;
    if(edited==SV_TEXT_ENCODING_ERROR)strcpy(input->hint,"This text cannot be sent to the server.");
    else if(edited==SV_TEXT_TRUNCATED)strcpy(input->hint,"The field is full.");
    else input->hint[0]=0;
    return SV_OK;
}
SvResult sv_server_input_text(SvServerRequestInput *input,SvServerRequest request,const char *text)
{
    SvResult r=current(input,request);if(r!=SV_OK)return r;
    if(input->reply_ready)return SV_OK;
    if(!sv_server_request_editable(request.kind)||!text)return SV_WAITING;
    if(text[0]=='`'&&!text[1])return sv_server_input_edit(input,request,SV_EDIT_CANCEL);
    SvTextResult edited=request.kind==SV_REQUEST_AMOUNT?
        sv_quantity_text(&input->amount,text):sv_text_insert_utf8(&input->field,text);
    r=edited_result(input,edited);if(r!=SV_OK)return r;
    if(request.kind==SV_REQUEST_AMOUNT)amount_reply(input,request);
    return SV_OK;
}
SvResult sv_server_input_paste(SvServerRequestInput *input,SvServerRequest request,const char *text)
{
    SvResult result=current(input,request);if(result!=SV_OK)return result;
    if(input->reply_ready)return SV_OK;
    if(!sv_server_request_editable(request.kind)||!text)return SV_WAITING;
    return edited_result(input,sv_text_paste(editor(input),text,strlen(text)));
}
SvResult sv_server_input_edit(SvServerRequestInput *input,SvServerRequest request,SvEditKey key)
{
    SvResult r=current(input,request);if(r!=SV_OK)return r;
    if(input->reply_ready)return SV_OK;
    if(request.kind==SV_REQUEST_CONFIRM) {
        if(key==SV_EDIT_CANCEL||key==SV_EDIT_ACCEPT)
            return sv_server_input_key(input,request,key==SV_EDIT_CANCEL?27:13);
        return SV_WAITING;
    }
    if(request.kind==SV_REQUEST_AMOUNT) {
        sv_quantity_edit(&input->amount,key);amount_reply(input,request);input->hint[0]=0;return SV_OK;
    }
    if(key==SV_EDIT_CANCEL) {
        if(request.kind==SV_REQUEST_NUMBER)reply(input,request,true,0);
        else if(request.kind==SV_REQUEST_STRING){reply(input,request,true,0);input->reply.text[0]=27;}
        else reply(input,request,false,0);
        return SV_OK;
    }
    if(!sv_server_request_editable(request.kind))return SV_WAITING;
    if(key!=SV_EDIT_ACCEPT){sv_text_key(&input->field,key);input->hint[0]=0;return SV_OK;}
    if(request.kind==SV_REQUEST_STRING) {
        reply(input,request,true,0);memcpy(input->reply.text,input->field.bytes,input->field.length+1);return SV_OK;
    }
    int64_t value=number(input,request);
    if(value<request.minimum||value>request.maximum||value<INT32_MIN||value>INT32_MAX) {
        number_begin(input,request);
        snprintf(input->hint,sizeof(input->hint),"Enter a number from %d to %d.",request.minimum,request.maximum);
        return SV_OK;
    }
    reply(input,request,true,(int32_t)value);return SV_OK;
}
SvResult sv_server_input_key(SvServerRequestInput *input,SvServerRequest request,unsigned char key)
{
    SvResult r=current(input,request);if(r!=SV_OK)return r;
    if(input->reply_ready)return SV_OK;
    if(key=='`')key=27;
    if(request.kind==SV_REQUEST_CONFIRM) {
        if(!request.default_choice&&key!='Y'&&key!='y'&&key!='N'&&key!='n')return SV_OK;
        bool yes=request.default_choice==1?key!='N'&&key!='n':key=='Y'||key=='y';
        reply(input,request,true,yes);return SV_OK;
    }
    if(key==27)return sv_server_input_edit(input,request,SV_EDIT_CANCEL);
    if(key==13||key==10)return sv_server_input_edit(input,request,SV_EDIT_ACCEPT);
    if(key==8||key==127)return sv_server_input_edit(input,request,SV_EDIT_BACKSPACE);
    if(sv_server_request_editable(request.kind)) {
        SvEditKey edit;bool alias=true;
        switch(key) {
        case 1:edit=SV_EDIT_LEFT;break;       /* Ctrl+A */
        case 19:edit=SV_EDIT_RIGHT;break;     /* Ctrl+S */
        case 17:edit=SV_EDIT_WORD_LEFT;break; /* Ctrl+Q */
        case 23:edit=SV_EDIT_WORD_RIGHT;break;/* Ctrl+W */
        case 22:edit=SV_EDIT_HOME;break;      /* Ctrl+V */
        case 2:edit=SV_EDIT_END;break;        /* Ctrl+B */
        case 5:edit=SV_EDIT_WORD_DELETE;break;/* Ctrl+E */
        case 4:edit=SV_EDIT_DELETE;break;     /* Ctrl+D */
        default:alias=false;edit=SV_EDIT_HOME;break;
        }
        if(alias) {
            SvTextField *field=editor(input);
            /* askfor_aux starts with l=0 and k=0 over a displayed default.
             * Its first edit alias enables editing at the beginning, rather
             * than deleting the selected default (notably Ctrl+E). */
            if(!field->dirty&&field->anchor==0&&field->cursor==field->length)
                field->cursor=field->anchor=0;
            if(key==17||key==23) {
                size_t at=field->cursor;bool tail=false;
                if(key==17) {
                    while(at) {
                        unsigned char c=(unsigned char)field->bytes[--at];
                        if(!letter(c)&&!digit(c)&&tail){at++;break;}
                        tail=true;
                    }
                }else if(at<field->length) {
                    for(++at;at<=field->length;++at) {
                        unsigned char c=(unsigned char)field->bytes[at];
                        if(!letter(c)&&!digit(c)&&tail)break;
                        tail=true;
                    }
                    if(at>field->length)at=field->length;
                }
                field->cursor=field->anchor=at;input->hint[0]=0;return SV_OK;
            }
            return sv_server_input_edit(input,request,edit);
        }
    }
    if(sv_server_request_editable(request.kind)&&key>=32&&key<127){char value[2]={(char)key,0};return sv_server_input_text(input,request,value);}
    return SV_WAITING;
}
SvResult sv_server_input_abort(SvServerRequestInput *input,SvServerRequest request)
{
    request.aborted=0;
    SvResult result=current(input,request);if(result!=SV_OK)return result;
    /* A prepared answer has not committed until the app enqueues it. */
    if(input->reply_ready&&request.kind==SV_REQUEST_AMOUNT)
        sv_quantity_begin(&input->amount,0,request.maximum,false);
    input->reply_ready=false;input->reply=(SvServerRequestReply){0};
    return sv_server_input_key(input,request,27);
}
SvServerRequestDraft sv_server_input_view(const SvServerRequestInput *input)
{
    SvServerRequestDraft view={.editable=sv_server_request_editable(input->kind)};
    if(!input->sequence)return (SvServerRequestDraft){0};
    const SvTextField *field=input->kind==SV_REQUEST_AMOUNT?&input->amount.field:&input->field;
    view.length=field->length;view.cursor=field->cursor;view.anchor=field->anchor;
    memcpy(view.text,field->bytes,field->length+1);memcpy(view.hint,input->hint,sizeof(view.hint));return view;
}
