#include "messages/history.h"
#include "messages/colours.h"
#include <ctype.h>
#include <regex.h>
#include <stdio.h>
#include <string.h>

/* Unlike input-history wildcard search, recall searches raw formatted bytes. */
static bool literal(const char *text,const char *query)
{
    if(!*query)return true;
    for(;*text;++text) {
        size_t i=0;
        while(query[i]&&text[i]&&tolower((unsigned char)text[i])==tolower((unsigned char)query[i]))++i;
        if(!query[i])return true;
    }
    return false;
}
static const char *display_text(SvMessageKind kind,const SvHistoryMessage *message)
{
    const char *text=(const char *)message->message.bytes;
    return kind==SV_MESSAGES_ALL&&(unsigned char)*text==254?text+1:text;
}
static bool visible(SvMessageKind kind,const SvHistoryMessage *message)
{
    const char *text=(const char *)message->message.bytes;
    return kind!=SV_MESSAGES_ALL||(!strstr(text,"Target selected.")&&!strstr(text,"Map sector "));
}
static bool read_at(const SvRecall *recall,const SvMessageHistory *history,size_t position,SvHistoryMessage *out)
{
    return position<recall->count&&sv_message_history_read(history,recall->kind,recall->ages[position],out)==SV_OK;
}
static void set_anchor(SvRecall *recall,const SvMessageHistory *history)
{
    SvHistoryMessage message;
    recall->anchor=read_at(recall,history,recall->position,&message)?message.id:0;
}
SvResult sv_recall_sync(SvRecall *recall,const SvMessageHistory *history)
{
    if(!recall||!history)return SV_INVALID;
    if(!recall->open)return SV_CLOSED;
    uint64_t revision=sv_message_history_revision(history);
    if(recall->revision==revision)return SV_OK;
    uint64_t anchor=recall->following?0:recall->anchor;
    recall->count=0;
    bool retained=false;
    size_t count=sv_message_history_count(history,recall->kind);
    for(size_t age=0;age<count;++age) {
        SvHistoryMessage message;
        if(sv_message_history_read(history,recall->kind,age,&message)!=SV_OK)return SV_INVALID;
        if(!visible(recall->kind,&message))continue;
        recall->ages[recall->count]=age;
        if(message.id==anchor){recall->position=recall->count;retained=true;}
        ++recall->count;
    }
    if(!retained) {
        recall->position=anchor&&recall->count?recall->count-1:0;
        if(anchor)recall->evicted=true;
    }
    recall->revision=revision;
    set_anchor(recall,history);
    return SV_OK;
}
size_t sv_recall_count_since(SvRecall *recall,const SvMessageHistory *history,uint64_t after_id)
{
    if(sv_recall_sync(recall,history)!=SV_OK || after_id>=recall->revision)return 0;
    size_t count=0;
    for(size_t position=0;position<recall->count;++position) {
        SvHistoryMessage message;
        if(!read_at(recall,history,position,&message)||message.id<=after_id)break;
        ++count;
    }
    return count;
}
SvResult sv_recall_open(SvRecall *recall,const SvMessageHistory *history,SvMessageKind kind,
                        uint64_t generation,size_t page_lines)
{
    if(!recall||!history||(unsigned)kind>=SV_MESSAGES_KIND_COUNT||
       !page_lines||page_lines>SV_HISTORY_PAGE_MAX)return SV_INVALID;
    if(recall->epoch==UINT64_MAX)return SV_EVENT_OVERFLOW;
    uint64_t epoch=recall->epoch+1;
    *recall=(SvRecall){.open=true,.following=true,.kind=kind,.generation=generation,.epoch=epoch,
        .page_lines=page_lines,.revision=UINT64_MAX};
    return sv_recall_sync(recall,history);
}
void sv_recall_close(SvRecall *recall)
{
    if(!recall)return;
    recall->open=false;recall->query=SV_RECALL_QUERY_NONE;recall->child=SV_RECALL_CHILD_NONE;
}
SvResult sv_recall_goto(SvRecall *recall,const SvMessageHistory *history,size_t position)
{
    SvResult result=sv_recall_sync(recall,history);if(result!=SV_OK)return result;
    recall->position=recall->count?(position<recall->count?position:recall->count-1):0;
    recall->following=recall->position==0;
    set_anchor(recall,history);return SV_OK;
}
SvResult sv_recall_navigate(SvRecall *recall,const SvMessageHistory *history,SvRecallNavigation action)
{
    SvResult result=sv_recall_sync(recall,history);if(result!=SV_OK)return result;
    size_t before=recall->position,position=before,delta;
    recall->bell=false;
    switch(action) {
    case SV_RECALL_OLDER_LINE: if(position+1<recall->count)++position;break;
    case SV_RECALL_NEWER_LINE: if(position)--position;break;
    case SV_RECALL_OLDER_TEN: if(position+10<recall->count)position+=10;break;
    case SV_RECALL_NEWER_TEN: position=position>=10?position-10:0;break;
    case SV_RECALL_OLDER_PAGE: if(position+recall->page_lines<recall->count)position+=recall->page_lines;break;
    case SV_RECALL_NEWER_PAGE: delta=recall->page_lines;position=position>=delta?position-delta:0;break;
    case SV_RECALL_OLDEST: position=recall->count>recall->page_lines?recall->count-recall->page_lines:0;break;
    case SV_RECALL_NEWEST: position=0;break;
    case SV_RECALL_LEFT: recall->horizontal=recall->horizontal>=40?recall->horizontal-40:0;return SV_OK;
    case SV_RECALL_RIGHT: if(recall->horizontal+40<160)recall->horizontal+=40;return SV_OK;
    default:return SV_INVALID;
    }
    recall->position=position;recall->following=position==0;
    recall->bell=position==before;set_anchor(recall,history);return SV_OK;
}
SvResult sv_recall_query_begin(SvRecall *recall,SvRecallQuery query)
{
    if(!recall||query==SV_RECALL_QUERY_NONE||(unsigned)query>SV_RECALL_REGEX)return SV_INVALID;
    if(!recall->open)return SV_CLOSED;
    recall->query=query;recall->bell=false;recall->error[0]=0;return SV_OK;
}
const char *sv_recall_query_default(const SvRecall *recall)
{
    return !recall?"":recall->query==SV_RECALL_MARK?recall->mark:recall->finder;
}
void sv_recall_query_cancel(SvRecall *recall)
{
    if(!recall)return;
    if(recall->query==SV_RECALL_MARK)recall->mark[0]=0;
    else if(recall->query!=SV_RECALL_QUERY_NONE)recall->finder[0]=0;
    recall->query=SV_RECALL_QUERY_NONE;recall->error[0]=0;recall->bell=false;
}
SvResult sv_recall_query_submit(SvRecall *recall,const SvMessageHistory *history,uint64_t epoch,const char *query)
{
    if(!recall||!query||strlen(query)>SV_HISTORY_QUERY)return SV_INVALID;
    if(!recall->open)return SV_CLOSED;
    if(epoch!=recall->epoch)return SV_STALE;
    if(recall->query==SV_RECALL_QUERY_NONE)return SV_INVALID;
    char submitted[SV_HISTORY_QUERY+1];
    strcpy(submitted,query);query=submitted;
    SvResult result=sv_recall_sync(recall,history);if(result!=SV_OK)return result;
    SvRecallQuery kind=recall->query;recall->query=SV_RECALL_QUERY_NONE;
    recall->bell=false;recall->error[0]=0;
    if(kind==SV_RECALL_MARK){strcpy(recall->mark,query);return SV_OK;}
    strcpy(recall->finder,query);
    regex_t regex;
    if(kind==SV_RECALL_REGEX) {
        int error=regcomp(&regex,query,REG_EXTENDED|REG_ICASE);
        if(error) {
            snprintf(recall->error,sizeof(recall->error),"Invalid regular expression (%d).",error);
            return SV_RECOVERED;
        }
    }
    bool found=false;
    for(size_t at=recall->count;at>recall->position;) {
        --at;SvHistoryMessage message;if(!read_at(recall,history,at,&message))continue;
        const char *text=display_text(recall->kind,&message);
        bool match;
        if(kind==SV_RECALL_REGEX) {
            regmatch_t range;
            match=!regexec(&regex,text,1,&range,0)&&range.rm_so>=0&&range.rm_eo>range.rm_so;
        } else match=literal(text,query);
        if(!match)continue;
        size_t context=(recall->page_lines-1)*9/12;
        recall->position=at>context?at-context:0;
        recall->following=recall->position==0;
        strcpy(recall->mark,query);found=true;break;
    }
    if(kind==SV_RECALL_REGEX)regfree(&regex);
    recall->regex=kind==SV_RECALL_REGEX;recall->bell=!found;
    set_anchor(recall,history);return found?SV_OK:SV_WAITING;
}
SvResult sv_recall_key(SvRecall *recall,const SvMessageHistory *history,unsigned char key)
{
    if(!recall)return SV_INVALID;
    if(!recall->open)return SV_CLOSED;
    if(recall->query!=SV_RECALL_QUERY_NONE) {
        if(key==27)sv_recall_query_cancel(recall);
        return SV_WAITING; /* Query editor owns all other input. */
    }
    recall->child=SV_RECALL_CHILD_NONE;
    switch(key) {
    case 27:case 17:sv_recall_close(recall);return SV_OK;
    case '/':return sv_recall_query_begin(recall,SV_RECALL_FIND);
    case '=':return sv_recall_query_begin(recall,SV_RECALL_MARK);
    case 'r':return sv_recall_query_begin(recall,SV_RECALL_REGEX);
    case '8':case '\b':case 'k':return sv_recall_navigate(recall,history,SV_RECALL_OLDER_LINE);
    case '2':case 'j':case '\n':case '\r':return sv_recall_navigate(recall,history,SV_RECALL_NEWER_LINE);
    case '+':return sv_recall_navigate(recall,history,SV_RECALL_OLDER_TEN);
    case '-':return sv_recall_navigate(recall,history,SV_RECALL_NEWER_TEN);
    case 'p':case 16:case 'b':case 21:return sv_recall_navigate(recall,history,SV_RECALL_OLDER_PAGE);
    case 15:if(recall->kind==SV_MESSAGES_IMPORTANT)return sv_recall_navigate(recall,history,SV_RECALL_OLDER_PAGE);break;
    case 'n':case 14:case ' ':return sv_recall_navigate(recall,history,SV_RECALL_NEWER_PAGE);
    case 'g':return sv_recall_navigate(recall,history,SV_RECALL_OLDEST);
    case 'G':return sv_recall_navigate(recall,history,SV_RECALL_NEWEST);
    case '4':case '<':case 'h':return sv_recall_navigate(recall,history,SV_RECALL_LEFT);
    case '6':case '>':case 'l':return sv_recall_navigate(recall,history,SV_RECALL_RIGHT);
    case '#':recall->child=SV_RECALL_CHILD_GOTO;return SV_OK;
    case ':':recall->child=SV_RECALL_CHILD_CHAT;return SV_OK;
    case 'f':case 'F':recall->child=SV_RECALL_CHILD_EXPORT;return SV_OK;
    case 11:recall->child=SV_RECALL_CHILD_COPY;return SV_OK;
    case 20:recall->child=SV_RECALL_CHILD_CAPTURE;return SV_OK;
    }
    recall->bell=true;return SV_WAITING;
}
size_t sv_recall_rows(SvRecall *recall,const SvMessageHistory *history,SvRecallRow *rows,size_t capacity)
{
    if(!rows||sv_recall_sync(recall,history)!=SV_OK)return 0;
    if(capacity>recall->page_lines)capacity=recall->page_lines;
    regex_t regex;bool valid_regex=false;
    if(recall->mark[0]&&recall->regex)valid_regex=!regcomp(&regex,recall->mark,REG_EXTENDED|REG_ICASE);
    size_t count=0;
    for(size_t at=recall->position;at<recall->count;) {
        SvHistoryMessage message;if(!read_at(recall,history,at++,&message))break;
        if(count&&recall->kind==SV_MESSAGES_ALL&&
           rows[count-1].occurrence.text_identity==message.text_identity) {
            ++rows[count-1].repetitions;continue;
        }
        if(count==capacity)break;
        SvRecallRow *row=&rows[count++];*row=(SvRecallRow){.occurrence=message,.repetitions=1,.initial_color=1};
        const char *text=display_text(recall->kind,&message);
        size_t length=strlen(text);unsigned char base=1,previous=1;
        for(size_t i=0;i<recall->horizontal&&i<length;++i) {
            if((unsigned char)text[i]!=255||!text[i+1])continue;
            if(text[i+1]=='.')row->initial_color=previous;
            else {
                int colour=sv_message_colour((unsigned char)text[i+1]);
                if(colour>=0){previous=base;row->initial_color=base=(unsigned char)colour;}
            }
        }
        text=length>=recall->horizontal?text+recall->horizontal:"";
        if(recall->mark[0]) {
            if(!recall->regex)row->highlighted=literal(text,recall->mark);
            else if(valid_regex) {
                regmatch_t range;
                row->highlighted=!regexec(&regex,text,1,&range,0)&&range.rm_so>=0&&range.rm_eo>range.rm_so;
            }
        }
        if(!row->highlighted)strcpy(row->text,text);
        else {
            size_t to=0;
            for(size_t from=0;text[from];++from) {
                if((unsigned char)text[from]==255){if(text[from+1])++from;continue;}
                row->text[to++]=text[from];
            }
            row->text[to]=0;
        }
    }
    if(valid_regex)regfree(&regex);
    return count;
}
