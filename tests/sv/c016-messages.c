#include "messages/history.h"
#include "messages/colours.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint64_t sequence;
static void add(SvMessageHistory *history,const char *text)
{
    SvMessage message={.sequence=++sequence,.length=strlen(text)};
    memcpy(message.bytes,text,message.length+1);
    assert(sv_message_history_append(history,7,&message)==SV_OK);
}
static void retained_sources_and_bounds(void)
{
    SvMessageHistory *h=sv_message_history_create();assert(h);
    add(h,"normal");add(h,"\375chat");add(h,"\374both");add(h,"\376important");add(h,"\377");
    assert(sv_message_history_count(h,SV_MESSAGES_ALL)==4);
    assert(sv_message_history_count(h,SV_MESSAGES_CHAT)==2);
    assert(sv_message_history_count(h,SV_MESSAGES_NO_CHAT)==3);
    assert(sv_message_history_count(h,SV_MESSAGES_IMPORTANT)==3);
    SvRecall *view=calloc(1,sizeof(*view));assert(view);SvRecallRow rows[4];
    for(SvMessageKind kind=SV_MESSAGES_CHAT;kind<=SV_MESSAGES_NO_CHAT;++kind){
        assert(sv_recall_open(view,h,kind,7,4)==SV_OK);
        assert(sv_recall_rows(view,h,rows,4)==(kind==SV_MESSAGES_CHAT?2:3));
        assert(!strcmp(rows[0].text,kind==SV_MESSAGES_CHAT?"both":"important"));
        assert(sv_recall_query_begin(view,SV_RECALL_FIND)==SV_OK);
        assert(sv_recall_query_submit(view,h,view->epoch,"chat")==
               (kind==SV_MESSAGES_CHAT?SV_OK:SV_WAITING));
    }
    assert(sv_recall_open(view,h,SV_MESSAGES_KIND_COUNT,7,4)==SV_INVALID);free(view);
    SvHistoryMessage message;assert(sv_message_history_read(h,SV_MESSAGES_ALL,0,&message)==SV_OK);
    assert(message.message.bytes[0]==254&&message.generation==7&&message.message.sequence==4);
    for(size_t i=0;i<SV_HISTORY_SLOTS+20;++i)add(h,"repeated");
    assert(sv_message_history_count(h,SV_MESSAGES_ALL)==SV_HISTORY_SLOTS-1);
    assert(sv_message_history_count(h,SV_MESSAGES_IMPORTANT)==3);
    SvHistoryMessage first,second;
    assert(sv_message_history_read(h,SV_MESSAGES_ALL,0,&first)==SV_OK);
    assert(sv_message_history_read(h,SV_MESSAGES_ALL,1,&second)==SV_OK);
    assert(first.id!=second.id&&first.text_identity==second.text_identity);
    sv_message_history_destroy(h);
    h=sv_message_history_create();assert(h);
    char text[SV_MESSAGE_BYTES];
    for(size_t i=0;i<1400;++i) {
        memset(text,'x',sizeof(text)-1);text[sizeof(text)-1]=0;
        snprintf(text,16,"%014zu",i);text[14]='x';
        add(h,text);
    }
    size_t count=sv_message_history_count(h,SV_MESSAGES_ALL);
    assert(count<1400&&count>900); /* byte eviction precedes pointer pressure */
    assert(sv_message_history_read(h,SV_MESSAGES_ALL,count-1,&message)==SV_OK);
    sv_message_history_destroy(h);
}
static void interactions_and_search(void)
{
    SvMessageHistory *h=sv_message_history_create();assert(h);
    add(h,"old Needle");add(h,"Target selected.");add(h,"\377rRed newer needle");
    add(h,"\375chat");add(h,"\376important");
    SvRecall *r=calloc(1,sizeof(*r));assert(r);
    assert(sv_recall_open(r,h,SV_MESSAGES_ALL,7,2)==SV_OK&&r->count==4);
    SvRecallRow rows[3];assert(sv_recall_rows(r,h,rows,3)==2);
    assert(!strcmp(rows[0].text,"important"));
    add(h,"latest");assert(sv_recall_sync(r,h)==SV_OK&&r->position==0&&r->following);
    assert(sv_recall_rows(r,h,rows,3)==2&&!strcmp(rows[0].text,"latest"));
    assert(sv_recall_query_begin(r,SV_RECALL_FIND)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"NEEDLE")==SV_OK);
    assert(r->position==3&&!strcmp(r->mark,"NEEDLE")&&!r->regex);
    assert(sv_recall_query_begin(r,SV_RECALL_FIND)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"NEEDLE")==SV_OK&&r->position==3);
    assert(sv_recall_query_begin(r,SV_RECALL_REGEX)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"[")==SV_RECOVERED);
    assert(r->error[0]&&!r->regex&&!strcmp(r->mark,"NEEDLE"));
    assert(sv_recall_goto(r,h,0)==SV_OK);
    assert(sv_recall_query_begin(r,SV_RECALL_REGEX)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"Need.e")==SV_OK&&r->regex);
    assert(sv_recall_query_begin(r,SV_RECALL_MARK)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"^old")==SV_OK&&r->regex);
    assert(sv_recall_rows(r,h,rows,3)==2&&rows[1].highlighted);
    assert(sv_recall_query_begin(r,SV_RECALL_FIND)==SV_OK);sv_recall_query_cancel(r);
    assert(!r->finder[0]&&!strcmp(r->mark,"^old")&&r->open);
    assert(sv_recall_query_begin(r,SV_RECALL_MARK)==SV_OK);sv_recall_query_cancel(r);
    assert(!r->mark[0]&&r->open&&r->regex);
    assert(sv_recall_query_begin(r,SV_RECALL_REGEX)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"^$")==SV_WAITING&&r->bell);
    assert(sv_recall_query_begin(r,SV_RECALL_MARK)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"old.*")==SV_OK&&r->regex);
    size_t unchanged=r->position;
    assert(sv_recall_query_begin(r,SV_RECALL_FIND)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"absent literal")==SV_WAITING);
    assert(r->position==unchanged&&!r->regex&&!strcmp(r->mark,"old.*")&&r->bell);
    assert(sv_recall_goto(r,h,0)==SV_OK);
    assert(sv_recall_query_begin(r,SV_RECALL_FIND)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"")==SV_OK);
    assert(r->position==r->count-r->page_lines&&!r->mark[0]&&!r->regex);
    assert(sv_recall_goto(r,h,0)==SV_OK);
    assert(sv_recall_query_begin(r,SV_RECALL_FIND)==SV_OK);
    assert(sv_recall_query_submit(r,h,r->epoch,"rRed")==SV_OK); /* raw colour bytes count */
    assert(sv_recall_rows(r,h,rows,3)>=1&&rows[0].highlighted&&!strcmp(rows[0].text,"Red newer needle"));
    size_t position=r->position;uint64_t anchor=r->anchor;
    add(h,"appended");assert(sv_recall_sync(r,h)==SV_OK);
    assert(r->anchor==anchor&&r->position==position+1);
    assert(sv_recall_key(r,h,':')==SV_OK&&r->child==SV_RECALL_CHILD_CHAT&&r->open);
    uint64_t old_epoch=r->epoch;
    assert(sv_recall_open(r,h,SV_MESSAGES_IMPORTANT,8,2)==SV_OK);
    assert(!r->regex&&!r->finder[0]&&!r->mark[0]);
    assert(sv_recall_key(r,h,15)==SV_OK&&r->position==0&&r->bell);
    assert(sv_recall_query_begin(r,SV_RECALL_FIND)==SV_OK);
    assert(sv_recall_query_submit(r,h,old_epoch,"chat")==SV_STALE);
    assert(sv_recall_key(r,h,27)==SV_WAITING&&r->open&&r->query==SV_RECALL_QUERY_NONE);
    assert(sv_recall_key(r,h,27)==SV_OK&&!r->open);
    assert(sv_recall_open(r,h,SV_MESSAGES_ALL,8,2)==SV_OK);
    assert(sv_recall_goto(r,h,r->count-1)==SV_OK);
    for(size_t i=0;i<SV_HISTORY_SLOTS;++i)add(h,"flood");
    assert(sv_recall_sync(r,h)==SV_OK&&r->evicted&&r->following);
    free(r);sv_message_history_destroy(h);
}
static void navigation_and_formatted_rows(void)
{
    SvMessageHistory *h=sv_message_history_create();SvRecall *r=calloc(1,sizeof(*r));assert(h&&r);
    for(size_t i=0;i<4;++i)add(h,"Target selected.");
    for(size_t i=0;i<8;++i)add(h,"oldest");
    add(h,"latest");
    assert(sv_recall_open(r,h,SV_MESSAGES_ALL,7,4)==SV_OK);
    assert(sv_recall_navigate(r,h,SV_RECALL_OLDER_LINE)==SV_OK);
    SvRecallRow rows[4];
    assert(r->following&&!sv_recall_scroll_span(r));
    assert(sv_recall_rows(r,h,rows,4)==2&&!strcmp(rows[0].text,"latest")&&rows[1].repetitions==8);
    sv_message_history_destroy(h);h=sv_message_history_create();assert(h);
    for(size_t i=0;i<24;++i){char text[32];snprintf(text,sizeof(text),"line %zu",i);add(h,text);}
    assert(sv_recall_open(r,h,SV_MESSAGES_ALL,7,4)==SV_OK);
    assert(sv_recall_key(r,h,16)==SV_OK&&r->position==4);
    assert(sv_recall_key(r,h,'+')==SV_OK&&r->position==14);
    assert(sv_recall_key(r,h,'g')==SV_OK&&r->position==20);
    assert(sv_recall_key(r,h,'G')==SV_OK&&r->position==0);
    assert(sv_recall_goto(r,h,999)==SV_OK&&r->position==20);
    assert(sv_recall_key(r,h,'8')==SV_OK&&r->position==20&&r->bell);
    assert(sv_recall_set_page_lines(r,h,6)==SV_OK&&r->position==18);
    assert(sv_recall_set_page_lines(r,h,4)==SV_OK&&r->position==18);
    assert(sv_recall_key(r,h,'2')==SV_OK&&r->position==17);
    char coloured[96];memset(coloured,'z',sizeof(coloured));
    coloured[0]=(char)255;coloured[1]='r';coloured[sizeof(coloured)-1]=0;
    add(h,coloured);assert(sv_recall_goto(r,h,0)==SV_OK);
    assert(sv_recall_key(r,h,'6')==SV_OK&&r->horizontal==40);
    assert(sv_recall_rows(r,h,rows,4)==4&&rows[0].initial_color==4);
    assert(!strcmp(rows[0].text,coloured+40));
    coloured[1]='f';add(h,coloured);assert(sv_recall_goto(r,h,0)==SV_OK);
    assert(sv_recall_rows(r,h,rows,4)==4&&rows[0].initial_color==18);
    assert(sv_message_colour('9')==95&&sv_message_colour('?')==-1);
    assert(sv_recall_key(r,h,'h')==SV_OK&&r->horizontal==0);
    for(size_t i=0;i<8;++i)add(h,"\375repeat chat");
    assert(sv_recall_goto(r,h,0)==SV_OK);
    assert(sv_recall_rows(r,h,rows,4)>=1&&rows[0].repetitions>1);
    assert(sv_recall_open(r,h,SV_MESSAGES_IMPORTANT,7,4)==SV_OK);
    assert(sv_recall_rows(r,h,rows,4)==4&&rows[0].repetitions==1&&rows[1].repetitions==1);
    assert(sv_recall_key(r,h,15)==SV_OK&&r->position==4);
    free(r);sv_message_history_destroy(h);
}
static void visible_arrivals(void)
{
    SvMessageHistory *h=sv_message_history_create();SvRecall *r=calloc(1,sizeof(*r));assert(h&&r);
    assert(sv_recall_open(r,h,SV_MESSAGES_ALL,7,4)==SV_OK);
    assert(sv_recall_count_since(r,h,0)==0);
    add(h,"Target selected.");add(h,"Map sector 2,3");
    assert(sv_recall_count_since(r,h,0)==0);
    uint64_t watermark=sv_message_history_revision(h);
    add(h,"normal");add(h,"repeat");add(h,"repeat");
    add(h,"\375chat");add(h,"\374both");add(h,"\376important");
    const size_t expected[SV_MESSAGES_KIND_COUNT]={6,2,5,3};
    for(SvMessageKind kind=SV_MESSAGES_ALL;kind<SV_MESSAGES_KIND_COUNT;++kind) {
        assert(sv_recall_open(r,h,kind,7,4)==SV_OK);
        assert(sv_recall_count_since(r,h,watermark)==expected[kind]);
        assert(sv_recall_count_since(r,h,sv_message_history_revision(h))==0);
    }
    assert(sv_recall_open(r,h,SV_MESSAGES_ALL,7,4)==SV_OK);
    assert(sv_recall_goto(r,h,2)==SV_OK);
    uint64_t anchor=r->anchor;watermark=sv_message_history_revision(h);
    add(h,"Map sector 3,4");
    assert(sv_recall_count_since(r,h,watermark)==0&&r->anchor==anchor);
    watermark=sv_message_history_revision(h);
    add(h,"visible after hidden");
    assert(sv_recall_sync(r,h)==SV_OK); /* Navigation may sync before UI reads delta. */
    assert(sv_recall_count_since(r,h,watermark)==1&&r->anchor==anchor&&!r->following);
    for(size_t i=0;i<SV_HISTORY_SLOTS;++i)add(h,"flood");
    assert(sv_recall_sync(r,h)==SV_OK&&r->evicted);
    size_t retained=r->count;watermark=sv_message_history_revision(h);
    add(h,"one more");
    assert(sv_recall_count_since(r,h,watermark)==1&&r->count==retained);
    assert(sv_recall_count_since(r,h,0)==SV_HISTORY_SLOTS-1);
    sv_recall_close(r);assert(sv_recall_count_since(r,h,0)==0);
    free(r);sv_message_history_destroy(h);
}
int main(void)
{
    retained_sources_and_bounds();interactions_and_search();navigation_and_formatted_rows();visible_arrivals();
    puts("C016 retained messages/recall/search core passed");return 0;
}
