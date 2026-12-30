#define _XOPEN_SOURCE 700
#include "app.h"
#include "protocol/protocol.h"
#include "input/item-use.h"
#include "ui/hud.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
/* Wire fixtures deliberately use documented byte values, independent of the
 * production decoder's framing/branches. All effects pass through SvApp. */
enum { LINE=41, CHAR=47, DIRECT=214, PAUSE=58, FLUSH=150, END=11,
       PALETTE=137, WEATHER=177, COLOURING=199, FLASH=203 };
typedef struct { unsigned char bytes[1024];size_t size; } Packet;
static const int current[]={4,9,2,1,0,0};
static void byte(Packet *p,unsigned value){assert(p->size<sizeof(p->bytes));p->bytes[p->size++]=(unsigned char)value;}
static void wide(Packet *p,uint32_t value,unsigned count)
{ for(unsigned i=count;i;i--)byte(p,value>>((i-1)*8)); }
static Packet cell(unsigned type,int x,int y,unsigned width,bool dual,
                   uint32_t fore,unsigned attr,uint32_t back,unsigned attr_back)
{
    Packet p={0};byte(&p,type);byte(&p,(unsigned)x);byte(&p,(unsigned)y);
    byte(&p,attr);wide(&p,fore,width);
    if(dual){byte(&p,attr_back);wide(&p,back,width);}return p;
}
static Packet row(unsigned width,bool dual,bool old_rle,int y,uint32_t fore,
                  unsigned attr,uint32_t back,bool literal)
{
    Packet p={0};byte(&p,LINE);wide(&p,(uint16_t)y,2);
    for(unsigned x=0;x<80;) {
        unsigned repeat=literal?1:80;
        wide(&p,fore,width);byte(&p,old_rle?(attr|0x40):255);
        if(dual){wide(&p,back,width);byte(&p,3);}
        if(!old_rle)byte(&p,attr);
        byte(&p,repeat);x+=repeat;
    }
    return p;
}
static SvApp *open_map(const int *version,unsigned width,unsigned graphics,int rows)
{
    SvApp *a=sv_app_create((SvAlertSink){0});assert(a);
    assert(sv_app_open(a,version)==SV_OK);
    SvMapDecodeConfig cfg={graphics,width,rows,0x123456};
    assert(sv_app_configure_map(a,sv_app_view(a).generation,&cfg)==SV_OK);
    assert(sv_app_map(a) && sv_map_rows(sv_app_map(a))==rows);
    return a;
}
static SvStep feed(SvApp *a,const void *data,size_t size,size_t expected)
{
    assert(sv_app_receive(a,sv_app_view(a).generation,data,size)==SV_OK);
    SvStep step=sv_app_step(a,128);
    if(step.result!=SV_OK && step.result!=SV_WAITING)
        fprintf(stderr,"map ingress %u: %s processed=%zu expected=%zu\n",
            size?*(const unsigned char *)data:0,sv_result_text(step.result),step.processed,expected);
    assert(step.result==SV_OK || step.result==SV_WAITING);
    assert(step.processed==expected);return step;
}
static void packet(SvApp *a,Packet p){feed(a,p.bytes,p.size,1);}
static void close_app(SvApp *a){assert(sv_app_destroy(a)==SV_OK);}
static const SvMapCell *at(SvApp *a,int x,int y){return sv_map_cell(sv_app_map(a),x,y);}
static void split_widths(void)
{
    for(unsigned width=1;width<=4;width++)for(unsigned dual=0;dual<2;dual++) {
        uint32_t glyph=width==4?0x12345678:width==3?0x123456:width==2?0x1234:'@';
        Packet p=cell(CHAR,13,1,width,dual,glyph,0x8c,'.',6);
        for(size_t split=0;split<p.size;split++) {
            SvApp *a=open_map(current,width,dual?2:0,22);
            uint64_t revision=sv_map_revision(sv_app_map(a));
            feed(a,p.bytes,split,0);
            assert(sv_map_revision(sv_app_map(a))==revision);
            assert(!sv_map_indicator(sv_app_map(a),SV_MAP_SELF).visible);
            Packet tail={0};memcpy(tail.bytes,p.bytes+split,p.size-split);tail.size=p.size-split;
            byte(&tail,END);feed(a,tail.bytes,tail.size,2);
            assert(at(a,0,0)->foreground.glyph==glyph && at(a,0,0)->foreground.attribute==12);
            assert(sv_map_indicator(sv_app_map(a),SV_MAP_SELF).visible);
            if(dual)assert(at(a,0,0)->terrain.glyph=='.');
            close_app(a);
        }
    }
    const int old[]={4,7,2,0,0,0};SvApp *a=open_map(old,4,2,22);
    packet(a,cell(CHAR,13,1,1,false,'x',128,0,0));
    assert(at(a,0,0)->foreground.attribute==128 && !sv_map_indicator(sv_app_map(a),SV_MAP_SELF).visible);
    close_app(a);
}
static void rows_and_retention(void)
{
    SvApp *a=open_map(current,4,2,44);Packet p=row(4,true,false,44,0x12345678,12,'.',true);
    assert(p.size==963);
    uint64_t revision=sv_map_revision(sv_app_map(a));
    /* A partial maximal legal row leaves every cell and revision untouched. */
    feed(a,p.bytes,p.size-1,0);assert(sv_map_revision(sv_app_map(a))==revision);
    unsigned char tail[]={p.bytes[p.size-1],END};feed(a,tail,sizeof(tail),2);
    for(int x=0;x<66;x++)assert(at(a,x,43)->foreground.glyph==0x12345678 && at(a,x,43)->terrain.glyph=='.');
    SvMapUpdate aux;assert(sv_app_take_map_aux(a,sv_app_view(a).generation,&aux)==SV_OK);
    assert(aux.row && aux.cells[0].foreground.present && !aux.cells[13].foreground.present);
    /* Per-cell background retention, not the legacy RLE x/i indexing defect. */
    packet(a,cell(CHAR,14,44,4,true,'a',1,',',4));
    packet(a,row(4,true,false,44,'b',5,0,false));
    assert(at(a,0,43)->terrain.glyph=='.' && at(a,1,43)->terrain.glyph==',');
    revision=sv_map_revision(sv_app_map(a));packet(a,row(4,true,false,44,0,5,0,false));
    assert(sv_map_revision(sv_app_map(a))==revision);
    packet(a,cell(CHAR,13,1,4,true,'z',7,0,0));
    assert(at(a,0,0)->terrain.glyph==0x123456);
    while(sv_app_take_map_aux(a,sv_app_view(a).generation,&aux)==SV_OK){}
    packet(a,cell(DIRECT,13,1,4,true,'d',0x81,'~',3));
    assert(at(a,0,0)->foreground.glyph=='z' && at(a,0,0)->terrain.glyph==0x123456);
    SvMapCell projection;
    assert(sv_app_map_direct(a,0,0,&projection) && projection.foreground.glyph=='d' &&
        projection.foreground.attribute==1 && projection.terrain.glyph=='~');
    assert(sv_app_take_map_aux(a,sv_app_view(a).generation,&aux)==SV_WAITING);
    assert(sv_app_tick_map(a,sv_app_view(a).generation,100000)==SV_OK);
    assert(sv_app_map_direct(a,0,0,&projection)); /* no local TTL */
    packet(a,row(4,true,false,1,0,1,0,false));
    assert(sv_app_map_direct(a,0,0,&projection)); /* zero-row skip */
    packet(a,cell(DIRECT,13,1,4,true,'e',2,0,0));
    assert(sv_app_map_direct(a,0,0,&projection) && projection.terrain.glyph==0x123456);
    packet(a,cell(CHAR,13,1,4,true,'r',1,':',3));
    assert(!sv_app_map_direct(a,0,0,&projection) && at(a,0,0)->foreground.glyph=='r' &&
        at(a,0,0)->terrain.glyph==':');
    packet(a,cell(DIRECT,14,1,4,true,'d',1,'~',3));
    packet(a,row(4,true,false,1,'R',2,',',false));
    assert(!sv_app_map_direct(a,1,0,&projection) && at(a,1,0)->terrain.glyph==',');
    while(sv_app_take_map_aux(a,sv_app_view(a).generation,&aux)==SV_OK){}
    packet(a,cell(DIRECT,-1,-1,4,true,'n',0x81,0,0));
    assert(sv_app_take_map_aux(a,sv_app_view(a).generation,&aux)==SV_OK &&
        aux.direct && aux.x==-1 && aux.y==-1 && aux.cells[0].self);
    packet(a,row(4,true,false,-1,'n',128,0,false));
    assert(sv_app_take_map_aux(a,sv_app_view(a).generation,&aux)==SV_OK && aux.row &&
        aux.y==-1 && aux.cells[0].foreground.attribute==128 && !aux.cells[0].self);
    close_app(a);
    const int old[]={4,4,3,0,0,5};a=open_map(old,4,2,22);
    packet(a,row(1,false,true,1,'o',3,0,false));
    assert(at(a,0,0)->foreground.glyph=='o' && at(a,65,0)->foreground.attribute==3);
    close_app(a);
}
typedef struct { SvApp *app;unsigned count;uint32_t seen[8];unsigned red[8];bool paused[8]; } Submissions;
static bool submitted(void *context,SvAppView view,bool pause)
{
    Submissions *s=context;assert(s->count<8);
    s->seen[s->count]=at(s->app,0,0)->foreground.glyph;
    s->red[s->count]=sv_map_effects_colour(sv_app_map_effects(s->app),1,0,0,SV_EFFECT_MAP).r;
    s->paused[s->count++]=pause;assert(view.active);return true;
}
static void ordered_controls(void)
{
    SvApp *a=open_map(current,1,0,22);Submissions s={.app=a};
    assert(sv_app_set_control_sink(a,(SvControlSink){&s,submitted,NULL})==SV_OK);
    Packet p=cell(CHAR,13,1,1,false,'a',1,0,0);
    const unsigned char controls[]={PALETTE,1,12,34,56,FLUSH,PAUSE,END};
    memcpy(p.bytes+p.size,controls,sizeof(controls));p.size+=sizeof(controls);
    Packet next=cell(CHAR,13,1,1,false,'b',1,0,0);
    memcpy(p.bytes+p.size,next.bytes,next.size);p.size+=next.size;byte(&p,PAUSE);
    feed(a,p.bytes,p.size,7);
    assert(s.count==3 && s.seen[0]=='a' && s.seen[1]=='a' && s.seen[2]=='b');
    assert(s.red[0]==12 && !s.paused[0] && s.paused[1] && s.paused[2]);
    SvAppView v=sv_app_view(a);
    assert(sv_app_ack_pause(a,v.generation,v.pause_sequence)==SV_OK);
    v=sv_app_view(a);assert(v.paused);
    assert(sv_app_ack_pause(a,v.generation,v.pause_sequence)==SV_OK);
    assert(!sv_app_view(a).paused && at(a,0,0)->foreground.glyph=='b');
    close_app(a);
}
static Packet weather_stop(void)
{
    Packet p={0};byte(&p,WEATHER);
    for(int i=0;i<8;i++)wide(&p,i==0?UINT32_MAX:0,4);
    return p;
}
static void effects_backpressure(void)
{
    SvApp *a=open_map(current,1,0,22);Packet p=weather_stop();
    for(int i=0;i<16;i++)packet(a,p);
    uint64_t revision=sv_map_effects_revision(sv_app_map_effects(a));
    byte(&p,FLUSH);assert(sv_app_receive(a,sv_app_view(a).generation,p.bytes,p.size)==SV_OK);
    SvStep step=sv_app_step(a,8);
    assert(step.result==SV_BACKPRESSURE && step.processed==0 && step.pending_bytes==p.size && sv_app_view(a).active);
    assert(sv_map_effects_revision(sv_app_map_effects(a))==revision && !sv_app_view(a).flush_sequence);
    SvWeatherSound sound;
    assert(sv_map_effects_sound(sv_app_map_effects(a),&sound,true)==SV_OK && sound.sequence==1);
    step=sv_app_step(a,8);assert(step.processed==2 && sv_app_view(a).flush_sequence==1);
    unsigned count=0;uint64_t seq=1;
    while(sv_map_effects_sound(sv_app_map_effects(a),&sound,true)==SV_OK){assert(sound.sequence==++seq);++count;}
    assert(count==16 && seq==17);assert(sv_app_step(a,8).processed==0);
    assert(sv_app_tick_map(a,sv_app_view(a).generation,100)==SV_OK);
    close_app(a);
}
static void failure_and_reset(void)
{
    SvApp *a=open_map(current,1,0,22);uint64_t generation=sv_app_view(a).generation;
    packet(a,cell(CHAR,13,1,1,false,'a',1,0,0));
    packet(a,cell(DIRECT,13,1,1,false,'d',1,0,0));
    assert(sv_app_open(a,current)==SV_OK && !sv_app_map(a));
    SvMapCell direct;assert(!sv_app_map_direct(a,0,0,&direct));
    assert(sv_app_receive(a,generation,"x",1)==SV_STALE);
    SvMapDecodeConfig cfg={0,1,22,'#'};generation=sv_app_view(a).generation;
    assert(sv_app_configure_map(a,generation,&cfg)==SV_OK && !at(a,0,0)->foreground.present);
    assert(sv_app_tick_map(a,generation-1,10)==SV_STALE);
    /* Known store packets now have a temporary consumer. Malformed known
     * framing must still terminate explicitly, without unknown recovery. */
    const unsigned char malformed[]={55,0,0,'@',255,1,0}; /* RLE count zero. */
    assert(sv_app_receive(a,generation,malformed,sizeof(malformed))==SV_OK);
    SvStep step=sv_app_step(a,4);assert(step.result==SV_DECODE_ERROR && !sv_app_view(a).active);
    close_app(a);
    a=open_map(current,1,0,22);
    const unsigned char markers[]={11,147,47,13,1,1,'x'}; /* END, KEYPRESS, valid map. */
    feed(a,markers,sizeof(markers),3);
    assert(at(a,0,0)->foreground.glyph=='x' && !sv_app_view(a).paused && !sv_app_view(a).request.pending);
    unsigned char reply[20];SvCommand command;
    assert(sv_app_take_output(a,sv_app_view(a).generation,reply,sizeof(reply)).result==SV_WAITING);
    assert(sv_app_take_command(a,sv_app_view(a).generation,&command)==SV_WAITING);
    close_app(a);
    for(unsigned i=0;i<2;i++) {
        a=open_map(current,1,0,22);packet(a,cell(CHAR,13,1,1,false,'a',1,0,0));
        unsigned char type=i?0:255; /* Unknown and baseline NULL receiver. */
        const unsigned char unknown[]={type,47,13,1,1,'x'};
        assert(sv_app_receive(a,sv_app_view(a).generation,unknown,sizeof(unknown))==SV_OK);
        step=sv_app_step(a,4);assert(step.result==SV_RECOVERED && step.processed==1);
        assert(at(a,0,0)->foreground.glyph=='a' && !step.pending_bytes);
        const unsigned char expected[]={211,0,0,0,type,0,0,0,47,111,0};
        SvOutput out=sv_app_take_output(a,sv_app_view(a).generation,reply,sizeof(reply));
        assert(out.result==SV_OK && out.size==sizeof(expected) && !memcmp(reply,expected,sizeof(expected)));
        char diagnostic[128];snprintf(diagnostic,sizeof(diagnostic),
            "\377RReceived unknown packet type (%u, 47), dropping",type);
        SvMessages messages=sv_app_view(a).messages;
        assert(messages.count==1 && !strcmp((char *)messages.lines[0].bytes,diagnostic));
        assert(sv_app_step(a,4).processed==0 && at(a,0,0)->foreground.glyph=='a');
        close_app(a);
    }
    a=open_map(current,1,0,22);Packet bad=row(1,false,false,1,'x',1,0,false);
    bad.bytes[bad.size-1]=0;
    assert(sv_app_receive(a,sv_app_view(a).generation,bad.bytes,bad.size)==SV_OK);
    step=sv_app_step(a,4);assert(step.result==SV_DECODE_ERROR && !sv_app_view(a).active);
    close_app(a);
}
static void legacy_status_row_cleanup(void)
{
    const int version[]={4,9,3,0,2,0};
    for(unsigned viewport=0;viewport<2;++viewport) {
    int rows=viewport?44:22;
    SvApp *a=open_map(version,2,1,rows);
    uint64_t generation=sv_app_view(a).generation;
    packet(a,cell(CHAR,13,rows,2,false,'M',5,0,0));
    Packet speed={{42,0,10},3};packet(a,speed);
    SvHud hud=sv_app_view(a).hud;
    SvMapCell bottom=*at(a,0,rows-1);
    uint64_t revision=sv_map_revision(sv_app_map(a));
    for(int x=13;x<66;++x)packet(a,cell(CHAR,x,rows+1,2,false,' ',0,0,0));
    SvMapUpdate aux;
    assert(sv_app_take_map_aux(a,generation,&aux)==SV_WAITING);
    assert(!memcmp(&bottom,at(a,0,rows-1),sizeof(bottom)));
    assert(sv_map_revision(sv_app_map(a))==revision);
    SvHud after=sv_app_view(a).hud;assert(!memcmp(&hud,&after,sizeof(hud)));
    /* Nearby display data, direct writes and self markers remain mandatory. */
    Packet other[]={cell(CHAR,13,rows+1,2,false,'X',0,0,0),
        cell(CHAR,13,rows+1,2,false,' ',1,0,0),
        cell(CHAR,12,rows+1,2,false,' ',0,0,0),
        cell(CHAR,66,rows+1,2,false,' ',0,0,0),
        cell(DIRECT,13,rows+1,2,false,' ',0,0,0),
        cell(CHAR,13,rows+1,2,false,' ',128,0,0),
        row(2,false,false,rows+1,' ',0,0,false)};
    for(unsigned i=0;i<sizeof(other)/sizeof(other[0]);++i) {
        packet(a,other[i]);
        assert(sv_app_take_map_aux(a,generation,&aux)==SV_OK);
        assert(!aux.legacy_status_clear && aux.sequence==55+i);
    }
    close_app(a);
    }
    /* Unconfirmed render modes keep their original mandatory route. */
    for(unsigned variant=0;variant<2;++variant) {
        SvApp *a=open_map(version,2,variant==0?2:0,44);
        SvMapUpdate aux;
        packet(a,cell(CHAR,13,45,2,variant==0,' ',0,'T',6));
        assert(sv_app_take_map_aux(a,sv_app_view(a).generation,&aux)==SV_OK);
        assert(!aux.legacy_status_clear);
        close_app(a);
    }
}
static void temporary_social_receive_stubs(void)
{
    unsigned char party[]={63,255,'G','T','e','a','m',0,'2',0,'H','e','r','o',0};
    const unsigned char gold[]={23,0,0,0,9,0,0,0,8};
    const unsigned char types[]={63,153};
    for(unsigned type=0;type<sizeof(types);++type) {
        party[0]=types[type];
        for(size_t split=0;split<sizeof(party);++split) {
            SvApp *a=open_map(current,2,1,44);
            uint64_t generation=sv_app_view(a).generation;
            assert(sv_app_supports_packet(a,63));
            assert(sv_app_supports_packet(a,153));
            assert(sv_app_supports_packet(a,132));
            feed(a,party,split,0);
            assert(!sv_app_view(a).hud.available);
            unsigned char tail[sizeof(party)+sizeof(gold)];
            memcpy(tail,party+split,sizeof(party)-split);
            memcpy(tail+sizeof(party)-split,gold,sizeof(gold));
            feed(a,tail,sizeof(party)-split+sizeof(gold),2);
            assert(sv_app_view(a).hud.currency.carried==9 && sv_app_view(a).hud.currency.bank==8);
            assert(sv_app_view(a).hud.revision==1 && !sv_app_view(a).messages.count);
            unsigned char output[16];
            assert(sv_app_take_output(a,generation,output,sizeof(output)).result==SV_WAITING);
            assert(sv_app_step(a,4).processed==0);
            close_app(a);
        }
        SvApp *a=open_map(current,2,1,44);
        unsigned char malformed[81];memset(malformed,'X',sizeof(malformed));malformed[0]=types[type];
        assert(sv_app_receive(a,sv_app_view(a).generation,malformed,sizeof(malformed))==SV_OK);
        SvStep step=sv_app_step(a,4);
        assert(step.result==SV_DECODE_ERROR && !step.processed && !sv_app_view(a).active);
        close_app(a);
    }
    /* GUILD_CFG: seven int32 fields and a counted list, followed by GOLD. */
    unsigned char config[37]={132};config[16]=2;
    memcpy(config+29,"One\0Two\0",8);
    for(size_t split=0;split<sizeof(config);++split) {
        SvApp *a=open_map(current,2,1,44);
        uint64_t generation=sv_app_view(a).generation;
        feed(a,config,split,0);assert(!sv_app_view(a).hud.available);
        unsigned char tail[sizeof(config)+sizeof(gold)];
        memcpy(tail,config+split,sizeof(config)-split);
        memcpy(tail+sizeof(config)-split,gold,sizeof(gold));
        feed(a,tail,sizeof(config)-split+sizeof(gold),2);
        assert(sv_app_view(a).hud.currency.carried==9 && sv_app_view(a).hud.currency.bank==8);
        assert(sv_app_view(a).hud.revision==1 && !sv_app_view(a).messages.count);
        unsigned char output[16];
        assert(sv_app_take_output(a,generation,output,sizeof(output)).result==SV_WAITING);
        assert(sv_app_step(a,4).processed==0);close_app(a);
    }
    SvApp *a=open_map(current,2,1,44);
    unsigned char excessive_count[29]={132};
    excessive_count[13]=0x7f;excessive_count[14]=excessive_count[15]=excessive_count[16]=0xff;
    assert(sv_app_receive(a,sv_app_view(a).generation,excessive_count,sizeof(excessive_count))==SV_OK);
    SvStep step=sv_app_step(a,4);
    assert(step.result==SV_INPUT_OVERFLOW && !step.processed && !sv_app_view(a).active);
    close_app(a);
    /* Individually legal strings can still exhaust the smaller live buffer. */
    a=open_map(current,2,1,44);
    unsigned char full[1024];memset(full,'X',sizeof(full));memset(full,0,29);
    full[0]=132;full[16]=20;
    for(size_t at=99;at<sizeof(full);at+=71)full[at]=0;
    assert(sv_app_receive(a,sv_app_view(a).generation,full,sizeof(full))==SV_OK);
    step=sv_app_step(a,4);
    assert(step.result==SV_INPUT_OVERFLOW && !step.processed && !sv_app_view(a).active);
    close_app(a);
}
/* Approved diagnostic receivers: fixed fixtures follow legacy wire fields,
 * never the production framer's own length calculation. */
static Packet startup_stub(unsigned type)
{
    Packet p={0};byte(&p,type);
    unsigned fixed=0,strings=0;
    switch(type) {
    case 65:fixed=21;break;
    case 154:fixed=13;strings=3;break;
    case 160:fixed=4;break;
    case 57:fixed=24;break;
    case 173:fixed=8;break;
    case 139:fixed=16;break;
    case 133:fixed=43;break;
    case 176:fixed=8;strings=1;break;
    case 29:fixed=2;strings=1;break;
    case 148:fixed=2;break;
    case 149:fixed=4;break;
    case 183:fixed=12;break;
    default:assert(false);
    }
    for(unsigned i=0;i<fixed;++i)byte(&p,0);
    if(type==154)p.bytes[3]=p.bytes[4]=255; /* Valid metadata root, not self-parent. */
    for(unsigned i=0;i<strings;++i){byte(&p,'x');byte(&p,0);}
    return p;
}
static void startup_batch_receivers(void)
{
    const int version[]={4,9,3,0,2,0};
    const unsigned types[]={65,154,160,57,173,139,133,176,29,148,149,183};
    for(unsigned i=0;i<sizeof(types)/sizeof(types[0]);++i) {
        Packet p=startup_stub(types[i]);
        for(size_t split=0;split<p.size;++split) {
            SvApp *a=open_map(version,2,1,44);uint64_t g=sv_app_view(a).generation;
            assert(sv_app_supports_packet(a,types[i]));
            feed(a,p.bytes,split,0);assert(!sv_app_view(a).hud.available);
            Packet tail={0};memcpy(tail.bytes,p.bytes+split,p.size-split);tail.size=p.size-split;
            byte(&tail,END);feed(a,tail.bytes,tail.size,2);
            assert(!sv_app_view(a).hud.available && !sv_app_view(a).messages.count);
            unsigned char out[32];assert(sv_app_take_output(a,g,out,sizeof(out)).result==SV_WAITING);
            close_app(a);
        }
    }
    /* Server-version boundaries, not old-client sender compatibility branches. */
    const int old[]={4,4,1,2,0,0},compact[]={4,4,4,1,0,1};
    for(unsigned i=0;i<2;++i) {
        SvApp *a=open_map(i?compact:old,1,0,22);Packet p={0};byte(&p,65);
        for(unsigned n=0;n<(i?21u:28u);++n)byte(&p,0);
        byte(&p,END);feed(a,p.bytes,p.size,2);close_app(a);
    }
    SvApp *a=open_map(version,2,1,44);uint64_t g=sv_app_view(a).generation;
    assert(!sv_app_view(a).title.available && !sv_app_view(a).movement.available &&
           !sv_app_view(a).inventory_revision.available);
    const char *titles[]={"Ghost","\377rGhost (dead)","Ghostly","** Winner","\377vKing","Adventurer"};
    for(unsigned i=0;i<sizeof(titles)/sizeof(titles[0]);++i) {
        Packet p={0};byte(&p,32);size_t n=strlen(titles[i])+1;
        memcpy(p.bytes+p.size,titles[i],n);p.size+=n;
        uint64_t before=sv_app_view(a).title.revision;
        feed(a,p.bytes,p.size-1,0);assert(sv_app_view(a).title.revision==before);
        feed(a,p.bytes+p.size-1,1,1);
        SvAppView view=sv_app_view(a);
        assert(view.title.available && !strcmp(view.title.text,titles[i]));
        assert(view.title.ghost==(i<2) && view.title.winner==(i==3||i==4));
    }
    Packet state={0};byte(&state,40);wide(&state,3,2);wide(&state,1,2);wide(&state,(uint16_t)-1,2);
    feed(a,state.bytes,state.size-1,0);assert(!sv_app_view(a).movement.available);
    feed(a,state.bytes+state.size-1,1,1);
    assert(sv_app_view(a).movement.paralyzed==3 && sv_app_view(a).movement.searching==1 &&
           sv_app_view(a).movement.resting==-1);
    const unsigned char rev[]={178,0x89,0xab,0xcd,0xef};
    feed(a,rev,4,0);assert(!sv_app_view(a).inventory_revision.available);
    unsigned char out[1024];assert(sv_app_take_output(a,g,out,sizeof(out)).result==SV_WAITING);
    feed(a,rev+4,1,1);
    assert(sv_app_view(a).inventory_revision.available &&
           sv_app_view(a).inventory_revision.value==(int32_t)0x89abcdefu);
    SvOutput ack=sv_app_take_output(a,g,out,sizeof(out));
    assert(ack.result==SV_OK && ack.size==sizeof(rev) && !memcmp(out,rev,sizeof(rev)));
    assert(sv_app_take_output(a,g,out,sizeof(out)).result==SV_WAITING);
    assert(sv_app_close(a)==SV_OK);
    assert(!sv_app_view(a).title.available && !sv_app_view(a).movement.available &&
           !sv_app_view(a).inventory_revision.available);
    assert(sv_app_open(a,version)==SV_OK);
    assert(!sv_app_view(a).title.available && !sv_app_view(a).movement.available &&
           !sv_app_view(a).inventory_revision.available);
    close_app(a);
    /* Revision ACK reserves output before consume/model publication. */
    SvProtocol *wire=sv_protocol_create(version);assert(wire);
    while(sv_protocol_raw_key(wire,'x')==SV_OK){}
    assert(sv_protocol_receive(wire,rev,sizeof(rev))==SV_OK);
    SvChange change,sentinel;memset(&sentinel,0x5a,sizeof(sentinel));change=sentinel;
    assert(sv_protocol_next(wire,&change)==SV_BACKPRESSURE);
    assert(sv_protocol_pending(wire)==sizeof(rev) && !memcmp(&change,&sentinel,sizeof(change)));
    assert(sv_protocol_output(wire,out,sizeof(out)).result==SV_OK);
    assert(sv_protocol_next(wire,&change)==SV_OK && change.kind==SV_CHANGE_INVENTORY_REV);
    assert(sv_protocol_pending(wire)==0);
    ack=sv_protocol_output(wire,out,sizeof(out));
    assert(ack.result==SV_OK && ack.size==sizeof(rev) && !memcmp(out,rev,sizeof(rev)));
    sv_protocol_destroy(wire);
    /* A full malformed TITLE is an error, never a clipped success. */
    a=open_map(version,2,1,44);unsigned char bad[81];memset(bad,'X',sizeof(bad));bad[0]=32;
    assert(sv_app_receive(a,sv_app_view(a).generation,bad,sizeof(bad))==SV_OK);
    SvStep step=sv_app_step(a,2);assert(step.result==SV_DECODE_ERROR && !step.processed);
    close_app(a);
}
static void c021_item_ingress(void)
{
    const int version[] = {4,9,4,0,0,0};
    SvApp *a = open_map(version,1,0,22);
    uint64_t generation = sv_app_view(a).generation;
    SvStartupIns *ins = calloc(1,sizeof(*ins)); assert(ins);
    ins->count = 1;
    ins->rules[0] = (SvStartupInsRule){.match = "Potion", .tag = "!q"};
    assert(sv_app_set_startup_ins(a,generation,ins) == SV_OK);
    const unsigned char inventory[] = {
        30,'a',6,0,15,0,2,71,3,0,0,0,0,7,'{','1','}',' ','P','o','t','i','o','n',0
    };
    feed(a,inventory,sizeof(inventory)-1,0);
    assert(!sv_items_find(sv_app_items(a),0));
    feed(a,inventory+sizeof(inventory)-1,1,1);
    const SvItem *item = sv_items_find(sv_app_items(a),0);
    assert(item && item->weight == 15 && item->count == 2 && item->attr == 6 &&
           item->uses_dir && item->ident == 6 && !strcmp(item->name,"{1} Potion"));
    unsigned char output[SV_PROTOCOL_CAPACITY];
    assert(sv_app_take_output(a,generation,output,sizeof(output)).result == SV_WAITING);
    const unsigned char request[] = {178,1,2,3,4,135,0,0,END};
    feed(a,request,sizeof(request),3);
    const unsigned char expected[] = {178,1,2,3,4,91,0,0,'!','q',0};
    SvOutput sent = sv_app_take_output(a,generation,output,sizeof(output));
    assert(sent.result == SV_OK && sent.size == sizeof(expected) &&
           !memcmp(output,expected,sizeof(expected)));
    assert(!strcmp(sv_items_find(sv_app_items(a),0)->name,"{1} Potion"));

    while (sv_app_raw_key(a,generation,'x') == SV_OK) {}
    assert(sv_app_receive(a,generation,request+5,4) == SV_OK);
    assert(sv_app_step(a,2).result == SV_BACKPRESSURE);
    assert(sv_app_take_output(a,generation,output,sizeof(output)).result == SV_OK);
    assert(sv_app_step(a,2).processed == 2);
    sent = sv_app_take_output(a,generation,output,sizeof(output));
    assert(sent.result == SV_OK && sent.size == sizeof(expected)-5 &&
           !memcmp(output,expected+5,sizeof(expected)-5));
    assert(sv_app_take_output(a,generation,output,sizeof(output)).result == SV_WAITING);

    assert(sv_app_expect_startup_ins(a,generation) == SV_OK);
    feed(a,request+5,3,1);
    unsigned char replacement[sizeof(inventory)];
    memcpy(replacement,inventory,sizeof(replacement));
    replacement[6] = 3;
    feed(a,replacement,sizeof(replacement),1);
    feed(a,request+5,3,1);
    assert(sv_app_take_output(a,generation,output,sizeof(output)).result == SV_WAITING);
    assert(sv_app_set_startup_ins(a,generation,ins) == SV_OK);
    assert(sv_app_step(a,1).result == SV_WAITING);
    sent = sv_app_take_output(a,generation,output,sizeof(output));
    assert(sent.result == SV_OK && sent.size == sizeof(expected)-5 &&
           !memcmp(output,expected+5,sizeof(expected)-5));
    assert(sv_app_take_output(a,generation,output,sizeof(output)).result == SV_WAITING);

    unsigned char wide_inventory[35] = {175,'b',2,0,9,0,1,71,8,0,0,0,5,255,255};
    wide_inventory[31] = 'W';
    wide_inventory[33] = 8;
    wide_inventory[34] = END;
    feed(a,wide_inventory,sizeof(wide_inventory)-2,0);
    feed(a,wide_inventory+sizeof(wide_inventory)-2,2,2);
    item = sv_items_find(sv_app_items(a),1);
    assert(item && item->wide && item->artifact == 5 && item->xtra[0] == -1 &&
           item->iron_trade && !strcmp(item->name,"W"));
    unsigned char wide_equipment[35] = {209,'a',6,0,6,0,1,71,3,0,0,0,0,0x24,'E'};
    wide_equipment[16] = 0xff; wide_equipment[17] = 0xfe; wide_equipment[34] = END;
    feed(a,wide_equipment,sizeof(wide_equipment),2);
    item = sv_items_find(sv_app_items(a),SV_ITEM_EQUIPMENT);
    assert(item && item->wide && item->equip_set == 2 && item->ident == 4 &&
           item->xtra[0] == -2 && !strcmp(item->name,"E"));
    assert(sv_app_take_output(a,generation,output,sizeof(output)).result == SV_WAITING);
    const unsigned char newest_pair[] = {145,0,0,0,0,212,0,0,0,1,END};
    feed(a,newest_pair,sizeof(newest_pair),3);
    assert(sv_items_newest(sv_app_items(a)) == 1 && sv_items_second_newest(sv_app_items(a)) == 1);

    const unsigned char bag_item[] = {204,2,'a',1,0,15,0,1,71,0,0,0,0,0,0,'x',0};
    const unsigned char bag[] = {30,'c',1,0,15,0,1,126,0,0,2,0,0,0,'B','a','g',0};
    const unsigned char newest[] = {145,0,0,1,44};
    const int bag_slot = 300;
    feed(a,bag_item,sizeof(bag_item),1);
    assert(!sv_items_find(sv_app_items(a),bag_slot));
    feed(a,bag,sizeof(bag),1);
    feed(a,newest,sizeof(newest),1);
    assert(sv_items_bag_capacity(sv_app_items(a),2) == 2);
    assert(sv_items_newest(sv_app_items(a)) == bag_slot);
    const unsigned char empty[] = {30,'c',1,0,0,0,0,0,0,0,0,0,0,0,0};
    feed(a,empty,sizeof(empty),1);
    assert(!sv_items_find(sv_app_items(a),bag_slot) && sv_items_newest(sv_app_items(a)) == -1);

    const unsigned char floor[] = {201,1,1,1,255,'y','t','o','m','e',0,49,0,END};
    feed(a,floor,sizeof(floor),3);
    SvFloorItem read = sv_items_floor(sv_app_items(a));
    assert(read.available && read.current && read.type_available && !read.tval &&
           read.crossmode && read.cant_see && read.on_pile && !strcmp(read.name,"\377ytome"));
    assert(!strcmp((char *)sv_app_view(a).messages.lines[0].bytes,
                   "\377DYou feel \377ytome on a pile here."));
    feed(a,floor+sizeof(floor)-3,2,1);
    read = sv_items_floor(sv_app_items(a));
    assert(read.available && !read.current && !strcmp(read.name,"\377ytome"));
    assert(sv_app_close(a) == SV_OK && !sv_app_items(a));
    free(ins);
    close_app(a);

    const int old[] = {4,4,4,2,0,0};
    a = open_map(old,1,0,22);
    assert(!sv_items_bags_supported(sv_app_items(a)));
    const unsigned char old_equipment[] = {31,'a',1,0,4,0,1,71,2,0,0,'E',0,145,255,135,255,END};
    feed(a,old_equipment,sizeof(old_equipment),4);
    item = sv_items_find(sv_app_items(a),SV_ITEM_EQUIPMENT);
    assert(item && item->weight == 4 && !item->ident && !item->uses_dir &&
           !item->iron_trade && !item->equip_set && !item->artifact);
    assert(sv_items_newest(sv_app_items(a)) == -1);
    close_app(a);
}
#include "temporary-passive.inc"
#include "temporary-collections.inc"
#include "temporary-interactive.inc"
#include "input/native-input.h"
static void c021_item_chat(void)
{
    const int version[] = {4,9,4,0,0,0};
    SvApp *app = open_map(version,1,0,22);
    uint64_t generation = sv_app_view(app).generation;
    const unsigned char inventory[] = {
        30,'a',6,0,15,0,1,71,3,0,0,0,0,0,255,'g','A',':','B',0
    };
    const unsigned char flags[17] = {213,0,0,0,0,0,0,0,0x80};
    feed(app,inventory,sizeof(inventory),1);
    unsigned char output[SV_PROTOCOL_CAPACITY];
    assert(sv_app_item_paste(app,generation,1)==SV_WAITING);
    assert(sv_app_item_paste(app,generation,0)==SV_OK);
    const unsigned char global[] = {46,255,'s',255,'g','A',':',':','B',0};
    SvOutput sent=sv_app_take_output(app,generation,output,sizeof(output));
    assert(sent.result==SV_OK && sent.size==sizeof(global) && !memcmp(output,global,sizeof(global)));

    feed(app,flags,sizeof(flags),1);
    assert(sv_app_set_item_chat_mode(app,generation,SV_ITEM_CHAT_PARTY)==SV_OK);
    while (sv_app_raw_key(app,generation,'x')==SV_OK) {}
    assert(sv_app_item_paste(app,generation,0)==SV_OK);
    assert(sv_app_item_paste(app,generation,0)==SV_BUSY);
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result==SV_OK);
    sent=sv_app_take_output(app,generation,output,sizeof(output));
    const unsigned char party[] = {46,'!',':',' ',255,'s',255,'g','A',':',':','B',250,'7','1',',','3',0};
    assert(sent.result==SV_OK && sent.size==sizeof(party) && !memcmp(output,party,sizeof(party)));
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result==SV_WAITING);

    const unsigned char colon=':';
    assert(sv_app_physical(app,generation,&colon,1)==SV_OK);
    assert(sv_app_message_text(app,generation,"cancel this draft")==SV_OK);
    assert(sv_app_message_edit(app,generation,SV_EDIT_CANCEL)==SV_OK);
    assert(!sv_app_view(app).message_input.active);
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result==SV_WAITING);

    assert(sv_app_physical(app,generation,&colon,1)==SV_OK);
    assert(sv_app_message_text(app,generation,"@name: {ghello")==SV_OK);
    assert(!strcmp(sv_app_view(app).message_input.text,"@name: {ghello"));
    assert(sv_app_message_edit(app,generation,SV_EDIT_ACCEPT)==SV_OK);
    const unsigned char typed[] = {46,'@','n','a','m','e',':',' ',255,'g','h','e','l','l','o',0};
    sent=sv_app_take_output(app,generation,output,sizeof(output));
    assert(sent.result==SV_OK && sent.size==sizeof(typed) && !memcmp(output,typed,sizeof(typed)));
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result==SV_WAITING);
    close_app(app);
    puts("C021 chat and item paste: PASS (message editor, cancellation, modes/color/escaping/metadata/backpressure)");
}
static void c022_bulk_inscriptions(void)
{
    const int version[] = {4,9,4,0,0,0};
    SvApp *app = open_map(version,1,0,22);
    uint64_t generation = sv_app_view(app).generation;
    SvStartupIns *ins = calloc(1,sizeof(*ins)); assert(ins);
    ins->count = 1;
    ins->rules[0] = (SvStartupInsRule){.match = "Potion", .tag = "!q"};
    assert(sv_app_set_startup_ins(app,generation,ins) == SV_OK);
    unsigned char inventory[] = {
        30,'a',6,0,15,0,2,71,3,0,0,0,0,0,
        '{','1','}',' ','P','o','t','i','o','n',' ','{','o','l','d','}',0
    };
    feed(app,inventory,sizeof(inventory),1);
    inventory[1] = 'b';
    feed(app,inventory,sizeof(inventory),1);

    /* Leave room for just one packet. The second must resume without
     * applying the first again, even if its server update has not arrived. */
    for (size_t i = 0; i < (SV_PROTOCOL_CAPACITY - 6) / 2; ++i)
        assert(sv_app_raw_key(app,generation,'x') == SV_OK);
    const unsigned char colon = ':';
    assert(sv_app_physical(app,generation,&colon,1) == SV_OK);
    assert(sv_app_message_text(app,generation,"/AaI") == SV_OK);
    assert(sv_app_message_edit(app,generation,SV_EDIT_ACCEPT) == SV_OK);
    assert(!sv_app_view(app).message_input.active);
    unsigned char output[SV_PROTOCOL_CAPACITY];
    SvOutput sent = sv_app_take_output(app,generation,output,sizeof(output));
    const unsigned char first[] = {91,0,0,'!','q',0};
    assert(sent.result == SV_OK && sent.size == sizeof(output) &&
           !memcmp(output+sent.size-sizeof(first),first,sizeof(first)));
    assert(sv_app_step(app,1).result == SV_WAITING);
    sent = sv_app_take_output(app,generation,output,sizeof(output));
    const unsigned char second[] = {91,0,1,'!','q',0};
    assert(sent.result == SV_OK && sent.size == sizeof(second) &&
           !memcmp(output,second,sizeof(second)));
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result == SV_WAITING);

    const unsigned char inscribe = '{', uninscribe = '}', item = 'a';
    assert(sv_app_physical(app,generation,&inscribe,1) == SV_OK);
    assert(sv_app_physical(app,generation,&item,1) == SV_OK);
    assert(sv_app_item_selector_edit(app,generation,SV_EDIT_ACCEPT) == SV_OK);
    const unsigned char manual_empty[] = {91,0,0,0};
    sent = sv_app_take_output(app,generation,output,sizeof(output));
    assert(sent.result == SV_OK && sent.size == sizeof(manual_empty) &&
           !memcmp(output,manual_empty,sizeof(manual_empty)));
    assert(sv_app_physical(app,generation,&uninscribe,1) == SV_OK);
    assert(sv_app_physical(app,generation,&item,1) == SV_OK);
    const unsigned char remove[] = {92,0,0};
    sent = sv_app_take_output(app,generation,output,sizeof(output));
    assert(sent.result == SV_OK && sent.size == sizeof(remove) &&
           !memcmp(output,remove,sizeof(remove)));

    assert(sv_app_physical(app,generation,&inscribe,1) == SV_OK);
    assert(sv_app_physical(app,generation,&item,1) == SV_OK);
    assert(sv_app_item_inscription_toggle(app,generation) == SV_OK);
    assert(sv_app_item_selector_edit(app,generation,SV_EDIT_ACCEPT) == SV_OK);
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result == SV_WAITING);
    assert(sv_app_item_selector_text(app,generation," tag") == SV_OK);
    assert(sv_app_item_selector_edit(app,generation,SV_EDIT_ACCEPT) == SV_OK);
    const unsigned char append[] = {91,0,0,'\\',' ','t','a','g',0};
    sent = sv_app_take_output(app,generation,output,sizeof(output));
    assert(sent.result == SV_OK && sent.size == sizeof(append) &&
           !memcmp(output,append,sizeof(append)));

    const unsigned char reverse = '-';
    assert(sv_app_physical(app,generation,&inscribe,1) == SV_OK);
    assert(sv_app_physical(app,generation,&reverse,1) == SV_OK);
    char long_tag[71];
    memset(long_tag,'s',sizeof(long_tag)-1);
    long_tag[sizeof(long_tag)-1] = 0;
    assert(sv_app_item_selector_text(app,generation,long_tag) == SV_OK);
    assert(sv_app_item_selector_edit(app,generation,SV_EDIT_ACCEPT) == SV_OK);
    assert(sv_app_physical(app,generation,&item,1) == SV_OK);
    sent = sv_app_take_output(app,generation,output,sizeof(output));
    assert(sent.result == SV_OK && sent.size == 63 && output[0] == 91 &&
           !output[1] && !output[2] && !output[62] && !memcmp(output+3,long_tag,59));

    SvSettingsOptions options;
    sv_settings_options_defaults(&options);
    assert(sv_settings_option_set(&options,"auto_inscr_off",true));
    assert(sv_settings_option_set(&options,"auto_inscr_server",true));
    assert(sv_app_message_options(app,&options,NULL) == SV_OK);
    assert(sv_app_item_command(app,generation,"/apply_auto_inscriptions") == SV_OK);
    const unsigned char fallback[] = {135,0,0,135,0,1};
    sent = sv_app_take_output(app,generation,output,sizeof(output));
    assert(sent.result == SV_OK && sent.size == sizeof(fallback) &&
           !memcmp(output,fallback,sizeof(fallback)));
    close_app(app);
    free(ins);
    puts("C022 inscriptions: PASS (forced rule, ordered retry, text boundary, empty/remove and server fallback)");
}
static void item_document_dismissal(void)
{
    SvApp *app=ti_app();
    SvNativeInput native={.generation=sv_app_view(app).generation};
    const unsigned char open=50;
    const unsigned char title[]="\100\0\0\0\43\377\377\377\377\1"
        "    \377W- [\377wItem Details\377W] -    ";
    const unsigned char untitled[]="\100\0\0\0\43\377\377\377\377\1"
        "    \377W- [\377wInformation\377W] -    ";
    const unsigned char close[]={64,0,0,0,0,0,0};
    const struct { const unsigned char *title; size_t size; SDL_Event event; } cases[]={
        {title,sizeof(title),{.key={.type=SDL_EVENT_KEY_DOWN,.key=SDLK_S,.scancode=SDL_SCANCODE_S}}},
        {title,sizeof(title),{.key={.type=SDL_EVENT_KEY_DOWN,.key=SDLK_DOWN,.scancode=SDL_SCANCODE_DOWN}}},
        {title,sizeof(title),{.key={.type=SDL_EVENT_KEY_DOWN,.key=SDLK_F13,.scancode=SDL_SCANCODE_F13}}},
        {NULL,0,{.key={.type=SDL_EVENT_KEY_DOWN,.key=SDLK_S,.scancode=SDL_SCANCODE_S}}},
        {untitled,sizeof(untitled),{.text={.type=SDL_EVENT_TEXT_INPUT,.text="й"}}},
        {title,sizeof(title),{.button={.type=SDL_EVENT_MOUSE_BUTTON_DOWN,.button=SDL_BUTTON_LEFT}}},
        {title,sizeof(title),{.button={.type=SDL_EVENT_MOUSE_BUTTON_DOWN,.button=SDL_BUTTON_RIGHT}}},
        {NULL,0,{.button={.type=SDL_EVENT_MOUSE_BUTTON_DOWN,.button=SDL_BUTTON_MIDDLE}}},
    };
    unsigned char output[32];
    for(size_t i=0;i<sizeof(cases)/sizeof(*cases);++i) {
        ti_receive(app,&open,1,1);
        assert(ti_output(app,output,sizeof(output))==sizeof(close));
        if(cases[i].title) ti_receive(app,cases[i].title,cases[i].size,1);
        assert(sv_native_input(&native,app,&cases[i].event)&&native.last_result==SV_OK);
        assert(!sv_app_view(app).document);
        assert(ti_output(app,output,sizeof(output))==sizeof(close)&&!memcmp(output,close,sizeof(close)));
    }
    close_app(app);
}
static void temporary_effects_and_surfaces(void)
{
    SvApp *a=ti_app();uint64_t generation=sv_app_view(a).generation;
    unsigned char output[2048];
    const unsigned char page=161,warning=192,macro=219;
    assert(sv_app_set_paging(a,false)==SV_OK);
    ti_receive(a,&page,1,1);assert(!sv_app_view(a).messages.count);
    ti_receive(a,&warning,1,1);assert(sv_app_view(a).messages.count==1);
    assert(sv_app_set_paging(a,true)==SV_OK);
    ti_receive(a,&page,1,1);assert(sv_app_view(a).messages.count==1);
    const unsigned char account[]={179,255,254};
    ti_receive(a,account,sizeof(account),1);
    assert(sv_app_view(a).temporary_data.account_available &&
        sv_app_view(a).temporary_data.account_flags==-2);
    ti_item(a,30,'a',36,"Soft Armour");
    TiFrame item=ti_request(61);ti_receive(a,item.bytes,item.size,1);
    ti_receive(a,&macro,1,1);
    assert(sv_app_view(a).temporary_data.macro_failure_sequence==1 &&
        sv_app_view(a).item_selector.phase==SV_ITEM_SELECT_PICK);
    assert(ti_output(a,output,sizeof(output))==0);
    ti_key(a,27);
    TcPacket store=tc_fixture(52,0),offer=tc_fixture(62,0);
    /* Ordinary stock and BACT precede INFO. Replacing a slot clears the
     * other representation, without publishing an early surface. */
    const unsigned char gold[]={23,0,0,0,80,0,0,1,1};
    ti_receive(a,gold,sizeof(gold),1);
    TcPacket stock=tc_fixture(51,0),book=tc_fixture(181,0);
    TcPacket buy=tc_action(0,44,31,'p',0),sell=tc_action(1,43,32,'s',0);
    TcPacket examine=tc_action(2,45,33,'x',0),service=tc_action(3,12,356,'v',1);
    ti_receive(a,stock.data,stock.size,1);
    ti_receive(a,buy.data,buy.size,1);ti_receive(a,sell.data,sell.size,1);
    ti_receive(a,examine.data,examine.size,1);ti_receive(a,service.data,service.size,1);
    assert(!sv_app_view(a).temporary.store_open);
    store.data[store.size-8]=1; /* stock_num */
    ti_receive(a,store.data,store.size,1);
    uint64_t store_sequence=sv_app_view(a).temporary.store_sequence;
    const SvStore *shop=sv_app_view(a).store;
    assert(shop && shop->stock_num==1 && shop->stock[0].present &&
        !strcmp(shop->stock[0].powers,"powers") && shop->actions[3].action==356);
    ti_receive(a,book.data,book.size,1);
    assert(!shop->stock[0].powers[0] && shop->stock[0].xtra[8]==-7);
    ti_receive(a,stock.data,stock.size,1);assert(!shop->stock[0].xtra[8]);
    /* The second page has one loaded row. Letters remain relative, the
     * request is absolute. A late refresh invalidates the quoted price. */
    stock.data[1]=26;store.data[store.size-8]=27;
    ti_receive(a,stock.data,stock.size,1);ti_receive(a,store.data,store.size,1);
    SvNativeInput pages={.generation=generation};
    SDL_Event digit={.type=SDL_EVENT_KEY_DOWN};
    /* Physical keypad with Num Lock off produces no text event. */
    digit.key.key=SDLK_KP_2;digit.key.scancode=SDL_SCANCODE_KP_2;
    assert(sv_native_input(&pages,a,&digit) && sv_app_view(a).store_input->top==26);
    digit.key.key=SDLK_KP_1;digit.key.scancode=SDL_SCANCODE_KP_1;
    assert(sv_native_input(&pages,a,&digit) && sv_app_view(a).store_input->top==0);
    ti_key(a,'X');
    digit.key.key=SDLK_2;digit.key.scancode=SDL_SCANCODE_2;
    assert(sv_native_input(&pages,a,&digit));
    assert(sv_app_view(a).store_input->top==26 && sv_app_view(a).store_stage==SV_STORE_STOCK);
    ti_key(a,'a');
    assert(ti_output(a,output,sizeof(output))==3 && !memcmp(output,(unsigned char[]){68,0,26},3));
    ti_key(a,'p');ti_key(a,'+');
    assert(sv_app_view(a).store_stage==SV_STORE_QUANTITY);
    stock.data[10]=13;ti_receive(a,stock.data,stock.size,1);
    assert(sv_app_view(a).store_stage==SV_STORE_ROOT);
    ti_key(a,13);
    store.data[store.size-8]=1;ti_receive(a,store.data,store.size,1);
    assert(!shop->stock[26].present && sv_app_view(a).store_input->top==0);
    stock.data[1]=0;
    ti_key(a,'g');ti_key(a,'a');ti_key(a,27); /* cancel purchase quantity */
    ti_key(a,'v');ti_key(a,27);ti_key(a,'c');ti_key(a,27);
    ti_key(a,'s');ti_key(a,27);
    assert(shop->open && !ti_output(a,output,sizeof(output)));
    ti_key(a,'v');ti_key(a,'a');
    assert(ti_output(a,output,sizeof(output))==13 &&
        !memcmp(output,(unsigned char[13]){159,1,100},13));
    ti_key(a,'X');ti_key(a,'a');
    assert(ti_output(a,output,sizeof(output))==3 && !memcmp(output,(unsigned char[]){68,0,0},3));
    ti_key(a,'p');ti_key(a,'a');ti_key(a,'2');ti_key(a,13);
    assert(ti_output(a,output,sizeof(output))==7 &&
        !memcmp(output,(unsigned char[]){107,0,0,0,0,0,2},7));
    ti_key(a,'s');ti_key(a,'a');
    assert(ti_output(a,output,sizeof(output))==7 &&
        !memcmp(output,(unsigned char[]){62,0,0,0,0,0,1},7));
    ti_receive(a,offer.data,offer.size,1);
    assert(shop->offer==1234);
    assert(sv_app_view(a).temporary.sell_pending && !ti_output(a,output,sizeof(output)));
    const unsigned char escape=27;
    const unsigned char nested_document=50;ti_receive(a,&nested_document,1,1);
    const unsigned char first_document[]={64,4,0,0,0,0,0};
    assert(ti_output(a,output,sizeof(output))==sizeof(first_document) &&
        !memcmp(output,first_document,sizeof(first_document)));
    assert(sv_app_physical(a,generation,&escape,1)==SV_OK);
    assert(!sv_app_view(a).temporary.document_open && sv_app_view(a).temporary.sell_pending);
    assert(ti_output(a,output,sizeof(output))==7 && output[0]==64);
    assert(sv_app_physical(a,generation,&escape,1)==SV_OK);
    assert(sv_app_view(a).temporary.store_open && !sv_app_view(a).temporary.sell_pending);
    assert(!ti_output(a,output,sizeof(output))); /* Refusal is not STORE_CONFIRM. */
    ti_receive(a,offer.data,offer.size,1);ti_key(a,'y');
    assert(!shop->sell_pending && ti_output(a,output,sizeof(output))==1 && output[0]==109);
    /* Hybrid triggers honour macros_in_stores. Automatic confirmation
     * must not repeat when more frames are pumped. */
    unsigned char trigger='?';
    assert(sv_app_bind_physical(a,&trigger,1,'p',SV_MACRO_HYBRID)==SV_OK);
    ti_key(a,trigger);
    assert(ti_output(a,output,sizeof(output))==2 && output[0]==156 && output[1]==trigger);
    SvSettingsOptions options;sv_settings_options_defaults(&options);
    assert(sv_settings_option_set(&options,"macros_in_stores",true));
    assert(sv_settings_option_set(&options,"no_verify_sell",true));
    SvPreferences *prefs=sv_preferences_create("/tmp",NULL,&options);assert(prefs);
    assert(sv_app_set_input_preferences(a,generation,prefs)==SV_OK);
    ti_key(a,trigger);assert(sv_app_view(a).store_stage==SV_STORE_STOCK);ti_key(a,27);
    ti_receive(a,offer.data,offer.size,1);
    assert(!shop->sell_pending && sv_app_tick_map(a,generation,0)==SV_OK);
    assert(ti_output(a,output,sizeof(output))==1 && output[0]==109);
    assert(sv_app_set_input_preferences(a,generation,NULL)==SV_OK);sv_preferences_destroy(prefs);
    TcPacket clear=tc_action(0,44,0,'p',0);
    ti_receive(a,clear.data,clear.size,1);
    store.data[store.size-8]=0;ti_receive(a,store.data,store.size,1);
    assert(!shop->actions[0].letter && !shop->stock[0].present && shop->sequence==store_sequence);
    assert(sv_app_raw_key(a,generation,'x')==SV_BUSY);
    assert(sv_app_close_temporary(a,generation,store_sequence,false)==SV_OK);
    assert(ti_output(a,output,sizeof(output))==1 && output[0]==108);
    size_t queued=0;
    while(sv_app_raw_key(a,generation,'x')==SV_OK){queued+=2;assert(queued<2048);}
    ti_receive(a,store.data,store.size,1);
    store_sequence=sv_app_view(a).temporary.store_sequence;
    assert(sv_app_close_temporary(a,generation,store_sequence,false)==SV_BACKPRESSURE);
    assert(sv_app_view(a).temporary.store_open);
    assert(ti_output(a,output,sizeof(output))==queued);
    assert(sv_app_close_temporary(a,generation,store_sequence,false)==SV_OK);
    assert(ti_output(a,output,sizeof(output))==1 && output[0]==108);
    assert(sv_app_close_temporary(a,generation,store_sequence,false)==SV_STALE);
    /* A house receives INFO first. Even a cancelled gold deposit sends 0. */
    store.data[2]=7;store.data[store.size-8]=1;
    ti_receive(a,store.data,store.size,1);
    assert(!shop->stock[0].present && !shop->actions[1].action);
    ti_receive(a,stock.data,stock.size,1);assert(shop->stock[0].present);
    ti_key(a,'$');ti_key(a,27);
    assert(ti_output(a,output,sizeof(output))==7 &&
        !memcmp(output,(unsigned char[]){62,39,15,0,0,0,0},7));
    assert(sv_app_view(a).temporary.store_sequence!=store_sequence);
    assert(sv_app_close_temporary(a,generation,store_sequence,false)==SV_STALE);
    const unsigned char server_leave=108;ti_receive(a,&server_leave,1,1);
    assert(!sv_app_view(a).temporary.store_open && ti_output(a,output,sizeof(output))==1 && output[0]==108);
    ti_receive(a,&server_leave,1,1);ti_receive(a,offer.data,offer.size,1);
    assert(!sv_app_view(a).temporary.store_open && !ti_output(a,output,sizeof(output)));
    assert(sv_app_begin_quantity(a,generation,3,20,false)==SV_OK);
    ti_receive(a,store.data,store.size,1);
    SvNativeInput native={.generation=generation};
    SDL_Event event={.type=SDL_EVENT_KEY_DOWN};
    event.key.key=SDLK_ESCAPE;event.key.scancode=SDL_SCANCODE_ESCAPE;
    assert(sv_native_input(&native,a,&event) && native.last_result==SV_OK);
    assert(!sv_app_view(a).temporary.store_open && sv_app_view(a).quantity_active);
    assert(ti_output(a,output,sizeof(output))==1 && output[0]==108);
    assert(sv_app_quantity_edit(a,generation,SV_EDIT_CANCEL)==SV_OK);
    int32_t cancelled_quantity;
    assert(sv_app_take_quantity(a,generation,&cancelled_quantity)==SV_OK && !cancelled_quantity);
    queued=0;
    while(sv_app_raw_key(a,generation,'x')==SV_OK){queued+=2;assert(queued<2048);}
    const unsigned char document=50;ti_receive(a,&document,1,1);
    uint64_t document_sequence=sv_app_view(a).temporary.document_sequence;
    assert(!sv_app_view(a).document->requested && ti_output(a,output,sizeof(output))==queued);
    assert(sv_app_tick_map(a,generation,0)==SV_OK && sv_app_view(a).document->requested);
    assert(ti_output(a,output,sizeof(output))==sizeof(first_document) &&
        !memcmp(output,first_document,sizeof(first_document)));
    assert(sv_app_step(a,1).result==SV_WAITING && !ti_output(a,output,sizeof(output)));
    const unsigned char title[]={64,0,0,0,35,255,255,255,255,11,255,'g','I','t','e','m',0};
    ti_receive(a,title,sizeof(title)-1,0);
    assert(!sv_app_view(a).document->title.present);
    ti_receive(a,title+sizeof(title)-1,1,1);
    assert(sv_app_view(a).document->title.attr==11 &&
           !memcmp(sv_app_view(a).document->title.text,title+10,sizeof(title)-10));
    const unsigned char search='s';
    assert(sv_app_physical(a,generation,&search,1)==SV_OK);
    event=(SDL_Event){.type=SDL_EVENT_TEXT_INPUT};event.text.text="speed";
    assert(sv_native_input(&native,a,&event)&&native.last_result==SV_OK);
    event=(SDL_Event){.type=SDL_EVENT_KEY_DOWN};
    event.key.key=SDLK_RETURN;event.key.scancode=SDL_SCANCODE_RETURN;
    assert(sv_native_input(&native,a,&event)&&native.last_result==SV_OK);
    const unsigned char find[]={64,4,0,0,0,0,'s','p','e','e','d',0};
    assert(ti_output(a,output,sizeof(output))==sizeof(find) && !memcmp(output,find,sizeof(find)));
    const unsigned char position[]={206,0,0,0,24};
    ti_receive(a,position,sizeof(position),1);
    assert(sv_app_view(a).document->first==24);
    const unsigned char reverse='D';
    assert(sv_app_physical(a,generation,&reverse,1)==SV_OK);
    const unsigned char find_back[]={64,4,0,0,0,24,251,'s','p','e','e','d',0};
    assert(ti_output(a,output,sizeof(output))==sizeof(find_back) &&
           !memcmp(output,find_back,sizeof(find_back)));
    const unsigned char regexp='r';
    assert(sv_app_physical(a,generation,&regexp,1)==SV_OK);
    assert(sv_app_view(a).document_input.edit==SV_DOCUMENT_EDIT_REGEXP);
    assert(sv_app_physical(a,generation,&escape,1)==SV_OK);
    assert(sv_app_view(a).document_input.edit==SV_DOCUMENT_EDIT_NONE &&
           !ti_output(a,output,sizeof(output)));
    assert(sv_app_physical(a,generation,&reverse,1)==SV_OK);
    const unsigned char find_regexp[]={64,4,0x3b,0x9a,0xca,24,251,'s','p','e','e','d',0};
    assert(ti_output(a,output,sizeof(output))==sizeof(find_regexp) &&
           !memcmp(output,find_regexp,sizeof(find_regexp)));
    const unsigned char ctrl_q=17;
    assert(sv_app_physical(a,generation,&ctrl_q,1)==SV_OK);
    const unsigned char close_document[]={64,0,0,0,0,0,0};
    assert(ti_output(a,output,sizeof(output))==sizeof(close_document) &&
        !memcmp(output,close_document,sizeof(close_document)));
    assert(sv_app_close_temporary(a,generation,document_sequence,true)==SV_STALE);
    ti_receive(a,position,sizeof(position),1);
    assert(!sv_app_view(a).document&&!ti_output(a,output,sizeof(output)));
    assert(sv_app_close(a)==SV_OK);
    assert(!sv_app_view(a).temporary_data.account_available &&
        !sv_app_view(a).temporary_data.macro_failure_sequence &&
        !sv_app_view(a).temporary.store_open && !sv_app_view(a).temporary.document_open);
    close_app(a);
}
static void c017_abort_and_retry(void)
{
    unsigned char out[2048],abort=188;
    /* A request abort is one primitive ESC, not universal completion. */
    for(unsigned type=185;type<=187;type++)for(unsigned mode=0;mode<(type==187?3u:1u);mode++) {
        SvApp *a=ti_app();TiFrame f=ti_request(type);
        if(type==187)f.bytes[f.size-1]=(unsigned char)mode;
        ti_receive(a,&abort,1,1); /* No pending owner. */
        ti_receive(a,f.bytes,f.size,1);SvAppView v=sv_app_view(a);
        ti_receive(a,&abort,1,1);
        if(type==187&&mode==0) {
            assert(sv_app_view(a).request.pending&&!sv_app_view(a).request.aborted);
            assert(!ti_output(a,out,sizeof(out)));
            assert(sv_app_step(a,32).processed==0&&sv_app_view(a).request.pending);
            assert(sv_app_key(a,v.generation,v.request.sequence,'n')==SV_OK);
        }
        size_t n=ti_output(a,out,sizeof(out));
        assert(n==(type==186?7u:9u)&&out[0]==type);
        assert(out[4]==(unsigned char)(type==185?101:type==186?103:104));
        if(type==186)assert(out[5]==27&&!out[6]);
        else assert(!out[5]&&!out[6]&&!out[7]&&out[8]==(type==187&&mode==1));
        assert(!sv_app_view(a).request.pending);
        assert(sv_app_key(a,v.generation,v.request.sequence,'y')==SV_STALE);
        assert(sv_app_destroy(a)==SV_OK);
    }
    /* The generic abort does not own item selection. */
    SvApp *a=ti_app();ti_item(a,30,'a',36,"Soft Armour");
    TiFrame f=ti_request(61);ti_receive(a,f.bytes,f.size,1);
    SvAppView v=sv_app_view(a);ti_receive(a,&abort,1,1);
    assert(sv_app_view(a).item_selector.phase==SV_ITEM_SELECT_PICK&&!sv_app_view(a).request.pending);
    ti_key(a,27);
    assert(!ti_output(a,out,sizeof(out)));
    /* An abort supersedes an uncommitted answer while output is full. */
    size_t queued=0;
    while(sv_app_send_ping(a,v.generation)==SV_OK){queued+=15;assert(queued<sizeof(out));}
    f=ti_request(218);ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    assert(sv_app_request_text(a,v.generation,v.request.sequence,"5")==SV_OK);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_BACKPRESSURE);
    const unsigned char controls[]={58,188,11};ti_receive(a,controls,sizeof(controls),3);
    assert(sv_app_view(a).paused&&sv_app_view(a).request.pending);
    assert(ti_output(a,out,sizeof(out))==queued);
    assert(sv_app_step(a,32).processed==0);
    assert(!sv_app_view(a).request.pending&&sv_app_view(a).paused);
    assert(ti_output(a,out,sizeof(out))==9&&out[0]==218&&out[4]==102);
    assert(!out[5]&&!out[6]&&!out[7]&&!out[8]);
    assert(!sv_app_step(a,32).processed&&!ti_output(a,out,sizeof(out)));
    assert(sv_app_ack_pause(a,v.generation,sv_app_view(a).pause_sequence)==SV_OK);
    ti_receive(a,f.bytes,f.size,1);
    assert(sv_app_view(a).request.sequence!=v.request.sequence);
    assert(sv_app_request_text(a,v.generation,v.request.sequence,"9")==SV_STALE);
    assert(sv_app_destroy(a)==SV_OK);
    /* Draining output after ingress must not let retry overtake buffered ABORT. */
    a=ti_app();queued=0;uint64_t generation=sv_app_view(a).generation;
    while(sv_app_send_ping(a,generation)==SV_OK){queued+=15;assert(queued<sizeof(out));}
    ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    assert(sv_app_request_text(a,generation,v.request.sequence,"5")==SV_OK);
    assert(sv_app_request_edit(a,generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_BACKPRESSURE);
    const unsigned char buffered[]={11,188};
    assert(sv_app_receive(a,generation,buffered,sizeof(buffered))==SV_OK);
    assert(ti_output(a,out,sizeof(out))==queued);
    assert(sv_app_request_edit(a,generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_BACKPRESSURE);
    assert(!ti_output(a,out,sizeof(out)));
    assert(sv_app_step(a,1).processed==1&&sv_app_view(a).request.pending);
    assert(!ti_output(a,out,sizeof(out)));
    assert(sv_app_step(a,32).processed==1&&!sv_app_view(a).request.pending);
    assert(ti_output(a,out,sizeof(out))==9&&!out[8]);
    assert(sv_app_destroy(a)==SV_OK);
    /* CFR default is absent on the exact protocol boundary. */
    const int boundary[]={4,5,6,0,0,1};
    a=sv_app_create((SvAlertSink){0});assert(a&&sv_app_open(a,boundary)==SV_OK);
    f=ti_request(187);f.bytes[f.size-1]=11;ti_receive(a,f.bytes,f.size,2);
    v=sv_app_view(a);assert(!v.request.default_choice);
    ti_receive(a,&abort,1,1);assert(sv_app_view(a).request.pending);
    assert(sv_app_key(a,v.generation,v.request.sequence,'y')==SV_OK);
    assert(ti_output(a,out,sizeof(out))==9&&out[8]==1);
    assert(sv_app_destroy(a)==SV_OK);
    /* A second concurrent request exhausts the single-owner capacity explicitly. */
    a=ti_app();f=ti_request(185);ti_receive(a,f.bytes,f.size,1);
    assert(sv_app_receive(a,sv_app_view(a).generation,f.bytes,f.size)==SV_OK);
    assert(sv_app_step(a,32).result==SV_EVENT_OVERFLOW&&!sv_app_view(a).active);
    assert(sv_app_destroy(a)==SV_OK);
}
#include "target.inc"
static void c022_use_and_split(void)
{
    SvApp *app = ti_app();
    unsigned char output[16];
    c018_key(app, 'q');
    SvAppView empty_quaff = sv_app_view(app);
    assert(empty_quaff.message_topline_visible && empty_quaff.message_topline.local &&
        !strcmp((const char *)empty_quaff.message_topline.bytes, "You don't have any potions."));
    assert(!ti_output(app, output, sizeof(output)));
    ti_item(app, 30, 'a', 65, "Wand");
    const unsigned char stack[] = {
        30, 'b', 6, 0, 15, 0, 5, 71, 3, 0, 0, 0, 0, 0, 'P', 'o', 't', 'i', 'o', 'n',
        ' ', '{', '!', 'G', '2', '}', 0
    };
    ti_receive(app, stack, sizeof(stack), 1);

    c018_key(app, 'F');
    assert(strstr(sv_app_view(app).notice, "not wielding a light source"));
    assert(!ti_output(app, output, sizeof(output)));
    c018_key(app, 'q');
    c018_key(app, 'a');
    assert(sv_app_view(app).item_selector.phase == SV_ITEM_SELECT_PICK);
    c018_key(app, 'b');
    const unsigned char quaff[] = {82, 0, 1};
    assert(ti_output(app, output, sizeof(output)) == sizeof(quaff) &&
        !memcmp(output, quaff, sizeof(quaff)));

    c018_key(app, 'a');
    c018_key(app, 'a');
    assert(sv_app_view(app).direction.active);
    c018_key(app, 27);
    assert(!sv_app_view(app).direction.sequence && !ti_output(app, output, sizeof(output)));
    c018_key(app, 'a');
    c018_key(app, 'a');
    c018_key(app, '6');
    const unsigned char aim[] = {73, 0, 0, 6};
    assert(ti_output(app, output, sizeof(output)) == sizeof(aim) &&
        !memcmp(output, aim, sizeof(aim)));

    c018_key(app, 'a');
    c018_key(app, 'a');
    assert(sv_app_view(app).direction.active);
    ti_item(app, 30, 'a', 65, "Wand (0 charges) {@a%}");
    assert(!sv_app_view(app).direction.sequence && !ti_output(app, output, sizeof(output)));
    ti_item(app, 30, 'c', 65, "Wand (1 charge) {@a%}");
    c018_key(app, 'a');
    assert(sv_app_view(app).direction.active);
    c018_key(app, '6');
    const unsigned char ready_wand[] = {73, 0, 2, 6};
    assert(ti_output(app, output, sizeof(output)) == sizeof(ready_wand) &&
        !memcmp(output, ready_wand, sizeof(ready_wand)));

    c018_key(app, 'a');
    c018_key(app, '*');
    assert(sv_app_view(app).direction.targeting && sv_app_view(app).target_interaction.active);
    c018_output(app, 90, 0, 2);
    c018_key(app, 't');
    assert(!sv_app_step(app, 32).processed);
    const unsigned char aim_at_target[] = {90, 0, 5, 73, 0, 2, 5};
    assert(ti_output(app, output, sizeof(output)) == sizeof(aim_at_target) &&
        !memcmp(output, aim_at_target, sizeof(aim_at_target)));
    assert(!sv_app_view(app).direction.sequence && !sv_app_view(app).target_interaction.active);

    c018_key(app, 'K');
    c018_key(app, 'B');
    assert(sv_app_view(app).quantity_active);
    c018_key(app, 13);
    const unsigned char split[] = {215, 0, 1, 0, 3};
    assert(ti_output(app, output, sizeof(output)) == sizeof(split) &&
        !memcmp(output, split, sizeof(split)));

    c018_key(app, 'I');
    c018_key(app, 'b');
    const unsigned char observe[] = {151, 0, 1};
    assert(ti_output(app, output, sizeof(output)) == sizeof(observe) &&
        !memcmp(output, observe, sizeof(observe)));
    close_app(app);
}
static void c022_transfer_wire_versions(void)
{
    const int versions[][6] = {{4, 7, 4, 4, 0, 0}, {4, 7, 4, 4, 0, 1}, {4, 9, 2, 0, 0, 0}};
    const unsigned char old[] = {204, 0, 4, 205, 0, 2, 0, 7};
    const unsigned char current[] = {204, 0, 4, 0, 7, 205, 0, 2, 0, 7, 0, 8};
    for (size_t i = 0; i < SDL_arraysize(versions); ++i) {
        SvProtocol *protocol = sv_protocol_create(versions[i]);
        assert(protocol);
        SvResult expected = i ? SV_OK : SV_UNSUPPORTED;
        assert(sv_protocol_send_item_action(protocol, SV_ITEM_PACKET_SI_MOVE, 4, 7) == expected);
        assert(sv_protocol_send_item_action(protocol, SV_ITEM_PACKET_SI_REMOVE, 307, 8) == expected);
        unsigned char bytes[16];
        SvOutput output = sv_protocol_output(protocol, bytes, sizeof(bytes));
        if (i == 0) assert(output.result == SV_WAITING && !output.size);
        else if (i == 1) assert(output.result == SV_OK && output.size == sizeof(old) &&
            !memcmp(bytes, old, sizeof(old)));
        else assert(output.result == SV_OK && output.size == sizeof(current) &&
            !memcmp(bytes, current, sizeof(current)));
        sv_protocol_destroy(protocol);
    }
}
static void c022_bag_row_action(void)
{
    SvApp *app = ti_app();
    uint64_t generation = sv_app_view(app).generation;
    const unsigned char bag[] = {30,'c',1,0,15,0,1,126,0,0,3,0,0,0,'B','a','g',0};
    const unsigned char stack[] = {204,2,'b',1,0,15,0,5,71,0,0,0,0,0,0,'x',0};
    const unsigned char empty[] = {30,'c',1,0,0,0,0,0,0,0,0,0,0,0,0};
    const int slot = 3 * SV_ITEM_BAG_MULTIPLIER + 1;
    unsigned char output[16];

    ti_receive(app, bag, sizeof(bag), 1);
    ti_receive(app, stack, sizeof(stack), 1);
    const SvItem *item = sv_items_find(sv_app_items(app), slot);
    assert(item && item->count == 5);
    uint64_t revision = item->revision;
    assert(sv_app_item_action_available(app, SV_ITEM_ACTION_UNSTOW, slot, false));
    assert(!sv_app_item_action_available(app, SV_ITEM_ACTION_UNSTOW, slot - 1, false));
    assert(!sv_app_item_action_available(app, SV_ITEM_ACTION_UNSTOW, 2, false));
    assert(!sv_app_item_action_available(app, SV_ITEM_ACTION_SWAP, slot, false));
    assert(!sv_app_item_action_available(app, SV_ITEM_ACTION_TAKE_OFF, slot, false));

    assert(sv_app_item_action_at(app, generation, SV_ITEM_ACTION_UNSTOW, slot, revision, false) == SV_OK);
    assert(sv_app_view(app).quantity_active && !ti_output(app, output, sizeof(output)));
    c018_key(app, 27);
    assert(!sv_app_view(app).quantity_active && !ti_output(app, output, sizeof(output)));

    assert(sv_app_item_action_at(app, generation, SV_ITEM_ACTION_UNSTOW, slot, revision, false) == SV_OK);
    c018_key(app, '2');
    c018_key(app, 13);
    const unsigned char unstow[] = {205,0,2,0,1,0,2};
    assert(ti_output(app, output, sizeof(output)) == sizeof(unstow) &&
        !memcmp(output, unstow, sizeof(unstow)));

    assert(sv_app_item_action_at(app, generation, SV_ITEM_ACTION_UNSTOW, slot, revision, false) == SV_OK);
    ti_receive(app, empty, sizeof(empty), 1);
    ti_receive(app, bag, sizeof(bag), 1);
    ti_receive(app, stack, sizeof(stack), 1);
    assert(!sv_app_view(app).quantity_active && !ti_output(app, output, sizeof(output)));
    assert(sv_app_item_action_at(app, generation, SV_ITEM_ACTION_UNSTOW, slot, revision, false) == SV_STALE);
    close_app(app);
}
static void c019_direction_for_caller(void)
{
    SvApp *app = ti_app();
    uint64_t generation = sv_app_view(app).generation, sequence;
    SvDirectionResult direction;
    assert(sv_app_begin_direction(app, generation, 4, &sequence) == SV_OK);
    assert(!sv_app_view(app).direction.active);
    assert(!sv_hud_direction_topline(sv_app_view(app).direction));
    assert(sv_app_take_direction(app, generation, sequence, &direction) == SV_OK);
    assert(!direction.cancelled && direction.direction == 4);
    assert(sv_app_take_direction(app, generation, sequence, &direction) != SV_OK);

    static const struct { unsigned char key; int direction; } cases[] = {
        {'6', 6}, {'5', 5}, {'-', 10}, {'+', 11}, {27, 0}, {'!', 0}
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        assert(sv_app_begin_direction(app, generation, 0, &sequence) == SV_OK);
        SvDirectionView view = sv_app_view(app).direction;
        assert(view.active && sv_hud_direction_topline(view));
        c018_key(app, cases[i].key);
        assert(sv_app_take_direction(app, generation, sequence, &direction) == SV_OK);
        assert(direction.cancelled == (cases[i].direction == 0));
        if (!direction.cancelled) assert(direction.direction == cases[i].direction);
    }
    unsigned char output[16];
    assert(!ti_output(app, output, sizeof(output)));
    close_app(app);
}
static void c019_server_direction_lifecycle(void)
{
    SvApp *app = ti_app();
    uint64_t generation = sv_app_view(app).generation;
    unsigned char output[2048];

    TiFrame confirm = ti_request(187);
    ti_receive(app, confirm.bytes, confirm.size, 1);
    uint64_t request = sv_app_view(app).request.sequence;
    const unsigned char queued[] = {60, END, 60};
    ti_receive(app, queued, sizeof(queued), 3);
    assert(!sv_app_view(app).direction.active &&
        sv_app_view(app).request.sequence == request);
    assert(sv_app_key(app, generation, request, 'n') == SV_OK);
    assert(ti_output(app, output, sizeof(output)) == 9 && output[0] == 187 && output[8] == 0);
    assert(!sv_app_step(app, 32).processed);
    SvDirectionView first = sv_app_view(app).direction;
    assert(first.active && first.server);

    const unsigned char abort = 188;
    ti_receive(app, &abort, 1, 1);
    assert(sv_app_view(app).direction.active && sv_app_view(app).direction.sequence == first.sequence);
    c018_key(app, '*');
    assert(sv_app_view(app).direction.targeting && sv_app_view(app).target_interaction.active);
    size_t before_confirm = 3; /* C018 init already precedes the pings. */
    while (sv_app_send_ping(app, generation) == SV_OK) {
        before_confirm += 15;
        assert(before_confirm < sizeof(output));
    }
    c018_key(app, 't');
    assert(sv_app_view(app).target_interaction.pending);
    assert(ti_output(app, output, sizeof(output)) == before_confirm);
    assert(output[0] == 90 && output[1] == 0 && output[2] == 0);
    /* A live frame can retry after output drains without new ingress. */
    assert(sv_app_tick_map(app, generation, 16) == SV_OK);
    const unsigned char nested_reply[] = {90, 0, 5, 60, 5};
    assert(ti_output(app, output, sizeof(output)) == sizeof(nested_reply) &&
        !memcmp(output, nested_reply, sizeof(nested_reply)));
    assert(!sv_app_step(app, 32).processed && !ti_output(app, output, sizeof(output)));

    SvDirectionView second = sv_app_view(app).direction;
    assert(second.active && second.sequence > first.sequence);
    assert(sv_app_direction_action(app, generation, first.sequence, SV_DIRECTION_SELECT, 2) == SV_STALE);
    c018_key(app, '*');
    c018_output(app, 90, 0, 2);
    c018_key(app, 27);
    assert(!sv_app_view(app).direction.active && !sv_app_view(app).target_interaction.active);
    assert(!ti_output(app, output, sizeof(output)));

    const unsigned char direction = 60;
    ti_receive(app, &direction, 1, 1);
    c018_key(app, 27);
    assert(!sv_app_view(app).direction.active && !ti_output(app, output, sizeof(output)));

    ti_receive(app, &direction, 1, 1);
    c018_key(app, '+');
    assert(ti_output(app, output, sizeof(output)) == 2 && output[0] == 60 && output[1] == 11);
    ti_receive(app, &direction, 1, 1);
    SvDirectionView repeated = sv_app_view(app).direction;
    assert(repeated.active && repeated.sequence > second.sequence);
    assert(sv_app_close(app) == SV_OK && sv_app_open(app, current) == SV_OK);
    assert(sv_app_direction_action(app, generation, repeated.sequence, SV_DIRECTION_CANCEL, 0) == SV_STALE);
    assert(!sv_app_view(app).direction.active && !ti_output(app, output, sizeof(output)));
    close_app(app);
}
static void c020_movement_input(void)
{
    SvApp *app = ti_app();
    uint64_t generation = sv_app_view(app).generation;
    unsigned char output[SV_PROTOCOL_CAPACITY];
    const unsigned char walk_key = '6', run_key = '.';
    const unsigned char walk_prompt = ';', escape = 27;

    SvNativeInput input;
    sv_native_input_begin(&input, app);
    /* A fresh physical event can have an older timestamp than the SDL tick clock. */
    SDL_Event event = {.type = SDL_EVENT_KEY_DOWN};
    event.key.timestamp = 1;
    event.key.key = SDLK_RIGHT;
    event.key.scancode = SDL_SCANCODE_RIGHT;
    assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
    assert(!sv_app_view(app).direction.active);
    assert(ti_output(app, output, sizeof(output)) == 2 && output[0] == 70 && output[1] == 6);

    /* Select the direction while output is full and let a live frame resume it. */
    for (size_t size = 0; size < sizeof(output); size += 2)
        assert(sv_app_raw_key(app, generation, 'x') == SV_OK);
    assert(sv_app_raw_key(app, generation, 'x') == SV_BACKPRESSURE);
    assert(sv_app_physical(app, generation, &run_key, 1) == SV_OK);
    assert(sv_app_view(app).direction.active);
    sv_native_input_begin(&input, app);
    event = (SDL_Event){.type = SDL_EVENT_KEY_DOWN};
    event.key.key = SDLK_4;
    event.key.scancode = SDL_SCANCODE_KP_4;
    event.key.mod = SDL_KMOD_NUM;
    assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
    event = (SDL_Event){.type = SDL_EVENT_TEXT_INPUT};
    event.text.text = "4";
    assert(sv_native_input(&input, app, &event) && input.last_result == SV_WAITING);
    assert(ti_output(app, output, sizeof(output)) == sizeof(output));
    assert(sv_app_tick_map(app, generation, 16) == SV_OK);
    assert(!sv_app_view(app).direction.active);
    assert(sv_app_physical(app, generation, &walk_key, 1) == SV_OK);
    const unsigned char ordered[] = {71, 4, 70, 6};
    assert(ti_output(app, output, sizeof(output)) == sizeof(ordered) &&
        !memcmp(output, ordered, sizeof(ordered)));

    assert(sv_app_physical(app, generation, &walk_prompt, 1) == SV_OK);
    assert(sv_app_view(app).direction.active);
    assert(sv_app_physical(app, generation, &escape, 1) == SV_OK);
    assert(!sv_app_step(app, 32).processed);
    assert(!sv_app_view(app).direction.active && !ti_output(app, output, sizeof(output)));

    /* A resolved local command waiting for transport belongs to this session. */
    while (sv_app_raw_key(app, generation, 'x') == SV_OK) {}
    assert(sv_app_physical(app, generation, &run_key, 1) == SV_OK);
    SvDirectionView older = sv_app_view(app).direction;
    assert(older.active);
    assert(sv_app_direction_action(app, generation, older.sequence, SV_DIRECTION_SELECT, 4) == SV_OK);
    assert(sv_app_close(app) == SV_OK && sv_app_open(app, current) == SV_OK);
    assert(sv_app_direction_action(app, generation, older.sequence, SV_DIRECTION_SELECT, 4) == SV_STALE);
    assert(!sv_app_view(app).direction.active && !ti_output(app, output, sizeof(output)));
    close_app(app);
}
static void c020_map_route(void)
{
    SvApp *app = open_map(current, 2, 2, 22);
    uint64_t generation = sv_app_view(app).generation;
    const uint32_t floor = 306, wall = 401;
    SvVisualDefinitions visuals = {0};
    visuals.features[1].character = floor;
    visuals.features[56].character = wall;
    assert(sv_app_configure_route(app, generation, &visuals) == SV_OK);

    static const struct { int x, y; unsigned direction; } path[] = {
        {10,11,2}, {11,12,3}, {12,11,9}, {13,10,9}
    };
    packet(app, cell(CHAR, 23, 11, 2, true, '@', 0x8c, floor, 1));
    packet(app, cell(CHAR, 24, 11, 2, true, wall, 1, wall, 1));
    /* A visible occupant one cell east and one cell south blocks a shortcut. */
    packet(app, cell(CHAR, 24, 12, 2, true, 'o', 1, floor, 1));
    for (size_t i = 0; i < SDL_arraysize(path); ++i)
        packet(app, cell(CHAR, path[i].x+13, path[i].y+1, 2, true, floor, 1, floor, 1));

    unsigned char output[16];
    assert(sv_app_walk_to_cell(app, generation, 13, 10) == SV_OK);
    for (size_t i = 0; i < SDL_arraysize(path); ++i) {
        assert(sv_app_tick_map(app, generation, i*100) == SV_OK);
        c018_output(app, 70, path[i].direction, 1);
        assert(sv_app_tick_map(app, generation, i*100+10) == SV_OK);
        assert(!ti_output(app, output, sizeof(output)));
        int x = i ? path[i-1].x : 10, y = i ? path[i-1].y : 10;
        packet(app, cell(CHAR, x+13, y+1, 2, true, floor, 1, floor, 1));
        packet(app, cell(CHAR, path[i].x+13, path[i].y+1, 2, true, '@', 0x8c, floor, 1));
    }
    assert(sv_app_tick_map(app, generation, 500) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));

    assert(sv_app_walk_to_cell(app, generation, 14, 10) == SV_OK);
    assert(sv_app_tick_map(app, generation, 600) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));
    assert(!strcmp((char *)sv_app_view(app).message_topline.bytes, "No known path to that cell."));

    assert(sv_app_walk_to_cell(app, generation, 10, 10) == SV_OK);
    assert(sv_app_tick_map(app, generation, 700) == SV_OK);
    c018_output(app, 70, 1, 1);
    c018_key(app, ' ');
    assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 125);
    assert(sv_app_walk_to_cell(app, generation, 10, 10) == SV_OK);
    assert(sv_app_tick_map(app, generation, 750) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));
    assert(sv_app_cancel_route(app, generation) == SV_OK);
    packet(app, cell(CHAR, 25, 12, 2, true, '@', 0x8c, floor, 1));
    assert(sv_app_tick_map(app, generation, 800) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));

    assert(sv_app_walk_to_cell(app, generation, 10, 10) == SV_OK);
    assert(sv_app_tick_map(app, generation, 900) == SV_OK);
    c018_output(app, 70, 1, 1);
    assert(sv_app_tick_map(app, generation, 4000) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));
    assert(!strcmp((char *)sv_app_view(app).message_topline.bytes, "Movement stopped."));

    assert(sv_app_walk_to_cell(app, generation, 10, 10) == SV_OK);
    assert(sv_app_tick_map(app, generation, 4100) == SV_OK);
    c018_output(app, 70, 1, 1);
    packet(app, row(2, true, false, 1, floor, 1, floor, false));
    packet(app, cell(CHAR, 24, 13, 2, true, '@', 0x8c, floor, 1));
    assert(sv_app_tick_map(app, generation, 4200) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));
    close_app(app);
}

static void c020_route_terrain(void)
{
    const uint32_t floor = 306, water = 312, deep_water = 313, mist = 320, stair = 406;
    const uint32_t pit = 612, tree = 707, shallow_lava = 412, deep_lava = 413, lava_wall = 414;
    SvVisualDefinitions visuals = {0};
    visuals.features[1].character = floor;
    visuals.features[84].character = visuals.features[94].character =
        visuals.features[211].character = water; /* Shallow water, mud, fountain. */
    visuals.features[187].character = visuals.features[103].character = deep_water;
    visuals.features[102].character = mist;
    visuals.features[7].character = visuals.features[179].character = stair;
    visuals.features[87].character = pit;
    visuals.features[96].character = tree;
    visuals.features[86].character = visuals.features[266].character = shallow_lava;
    visuals.features[85].character = visuals.features[270].character =
        visuals.features[218].character = deep_lava; /* Deep lava and decorative lava. */
    visuals.features[177].character = lava_wall;
    SvApp *app = open_map(current, 2, 2, 22);
    uint64_t generation = sv_app_view(app).generation;
    assert(sv_app_configure_route(app, generation, &visuals) == SV_OK);

    static const char levitate[] = "\377wYou feel light and your feet take off the ground.";
    static const char land[] = "\377wYou are suddenly a lot heavier.";
    const struct { uint32_t glyph; unsigned attr; bool walks, flies; } cells[] = {
        {water, 14, true, true}, {deep_water, 6, true, true}, {mist, 12, true, true},
        {stair, 1, true, true}, {'<', 2, true, true}, {'>', 10, true, true},
        {'1', 15, true, true}, {'+', 7, true, true},
        {'~', 78, true, true}, {'~', 89, true, true}, {'.', 10, true, true},
        {pit, 8, false, true}, {tree, 13, false, true}, {'~', 8, false, true},
        {'^', 8, false, true}, {':', 2, false, true},
        {shallow_lava, 4, true, true}, {deep_lava, 12, true, true},
        {deep_lava, 91, true, true}, {'~', 94, true, true},
        {'~', 12, true, true}, {'.', 4, true, true},
        {lava_wall, 12, false, false}, {'#', 12, false, false}
    };
    unsigned char output[16];
    unsigned char bonus[44] = {133, 14};
    uint64_t now = 0;
    for (unsigned phase = 0; phase < 4; ++phase) {
        /* Verify that both protocol sources can enable flight, and that
         * clearing the last bonus or ending the spell takes effect immediately. */
        if (phase == 1 || phase == 2) {
            bonus[28] = phase == 1 ? 8 : 0;
            feed(app, bonus, sizeof(bonus), 1);
        }
        if (phase >= 2) {
            Packet message = {0}; byte(&message, 46);
            const char *text = phase == 2 ? levitate : land;
            size_t length = strlen(text) + 1;
            memcpy(message.bytes + message.size, text, length);
            message.size += length;
            packet(app, message);
        }
        for (size_t i = 0; i < SDL_arraysize(cells); ++i) {
            packet(app, cell(CHAR, 23, 11, 2, true, '@', 0x8c, floor, 1));
            packet(app, cell(CHAR, 24, 11, 2, true, cells[i].glyph, cells[i].attr,
                cells[i].glyph, cells[i].attr));
            assert(sv_app_walk_to_cell(app, generation, 11, 10) == SV_OK);
            assert(sv_app_tick_map(app, generation, ++now) == SV_OK);
            if (phase == 1 || phase == 2 ? cells[i].flies : cells[i].walks) {
                c018_output(app, 70, 6, 1);
                packet(app, cell(CHAR, 23, 11, 2, true, floor, 1, floor, 1));
                packet(app, cell(CHAR, 24, 11, 2, true, '@', 0x8c, cells[i].glyph, cells[i].attr));
                assert(sv_app_tick_map(app, generation, ++now) == SV_OK);
            }
            assert(!ti_output(app, output, sizeof(output)));
        }
    }
    close_app(app);
}

static void c020_route_running(void)
{
    const uint32_t floor = 306, wall = 517;
    SvVisualDefinitions visuals = {0};
    visuals.features[1].character = floor;
    visuals.features[56].character = visuals.features[189].character = wall;
    for (unsigned scenario = 0; scenario < 5; ++scenario) {
        SvApp *app = open_map(current, 2, 2, 22);
        uint64_t generation = sv_app_view(app).generation;
        assert(sv_app_configure_route(app, generation, &visuals) == SV_OK);
        packet(app, cell(CHAR, 23, 11, 2, true, '@', 0x8c, floor, 1));
        for (int x = 24; x <= 29; ++x) {
            packet(app, cell(CHAR, x, 11, 2, true, floor, 1, floor, 1));
            const uint32_t adjacent = x < 29 ? wall : floor;
            packet(app, cell(CHAR, x, 10, 2, true, adjacent, 2, adjacent, 2));
            packet(app, cell(CHAR, x, 12, 2, true, adjacent, 2, adjacent, 2));
        }

        if (scenario == 4) {
            const unsigned char wraith[] = {129, 255, 1, 0};
            feed(app, wraith, sizeof(wraith), 1);
        }
        assert(sv_app_walk_to_cell(app, generation, scenario == 3 ? 13 : 16,
            scenario == 3 ? 10 : 9) == SV_OK);
        assert(sv_app_tick_map(app, generation, 0) == SV_OK);
        c018_output(app, scenario >= 3 ? 70 : 71, 6, 1);
        unsigned char output[16];
        const unsigned char stop[] = {123, 125};
        if (scenario == 2) {
            assert(sv_app_cancel_route(app, generation) == SV_OK);
            assert(ti_output(app, output, sizeof(output)) == sizeof(stop) &&
                !memcmp(output, stop, sizeof(stop)));
            assert(sv_app_tick_map(app, generation, 1000) == SV_OK);
            assert(!ti_output(app, output, sizeof(output)));
        } else if (scenario < 2) {
            /* The server can report several running steps in one map update. */
            packet(app, cell(CHAR, 23, 11, 2, true, floor, 1, floor, 1));
            packet(app, cell(CHAR, scenario == 0 ? 28 : 24, 11, 2, true, '@', 0x8c, floor, 1));
            assert(sv_app_tick_map(app, generation, 100) == SV_OK);
            if (scenario == 1) {
                assert(!ti_output(app, output, sizeof(output)));
                assert(sv_app_tick_map(app, generation, 850) == SV_OK);
            }
            assert(ti_output(app, output, sizeof(output)) == sizeof(stop) &&
                !memcmp(output, stop, sizeof(stop)));
            assert(sv_app_tick_map(app, generation, 900) == SV_OK);
            c018_output(app, 70, scenario == 0 ? 9 : 6, 1);
            if (scenario == 0) {
                packet(app, cell(CHAR, 28, 11, 2, true, floor, 1, floor, 1));
                packet(app, cell(CHAR, 29, 10, 2, true, '@', 0x8c, floor, 1));
                assert(sv_app_tick_map(app, generation, 1000) == SV_OK);
                assert(!ti_output(app, output, sizeof(output)));
            }
        }
        close_app(app);
    }
}

static void c020_route_open_run(void)
{
    const uint32_t floor = 306;
    SvVisualDefinitions visuals = {0};
    visuals.features[1].character = floor;
    SvApp *app = open_map(current, 2, 2, 22);
    uint64_t generation = sv_app_view(app).generation;
    assert(sv_app_configure_route(app, generation, &visuals) == SV_OK);
    for (int y = 8; y <= 19; ++y)
        for (int x = 22; x <= 33; ++x)
            packet(app, cell(CHAR, x, y, 2, true, floor, 1, floor, 1));
    packet(app, cell(CHAR, 23, 9, 2, true, '@', 0x8c, floor, 1));
    assert(sv_app_walk_to_cell(app, generation, 18, 16) == SV_OK);
    assert(sv_app_tick_map(app, generation, 0) == SV_OK);
    c018_output(app, 71, 3, 1);

    packet(app, cell(CHAR, 23, 9, 2, true, floor, 1, floor, 1));
    packet(app, cell(CHAR, 29, 15, 2, true, '@', 0x8c, floor, 1));
    assert(sv_app_tick_map(app, generation, 90) == SV_OK);
    unsigned char stop[17], output[32];
    /* On a fast connection keep running with two cells still to go. */
    assert(!ti_output(app, output, sizeof(output)));

    packet(app, cell(CHAR, 29, 15, 2, true, floor, 1, floor, 1));
    packet(app, cell(CHAR, 30, 16, 2, true, '@', 0x8c, floor, 1));
    assert(sv_app_tick_map(app, generation, 100) == SV_OK);
    assert(ti_output(app, stop, sizeof(stop)) == sizeof(stop));
    assert(stop[0] == 123 && stop[1] == 125 && stop[2] == 166 && !stop[3]);
    stop[3] = 1;
    /* A delayed brake can overshoot. Wait for its own pong and plan from
     * the final reported position, even when it is past the goal. */
    packet(app, cell(CHAR, 30, 16, 2, true, floor, 1, floor, 1));
    packet(app, cell(CHAR, 32, 18, 2, true, '@', 0x8c, floor, 1));
    unsigned char unrelated[15];
    memcpy(unrelated, stop+2, sizeof(unrelated));
    unrelated[5] ^= 0x80;
    feed(app, unrelated, sizeof(unrelated), 1);
    assert(sv_app_tick_map(app, generation, 200) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));
    feed(app, stop+2, sizeof(stop)-2, 1);
    assert(sv_app_tick_map(app, generation, 210) == SV_OK);
    c018_output(app, 70, 7, 1);
    packet(app, cell(CHAR, 32, 18, 2, true, floor, 1, floor, 1));
    packet(app, cell(CHAR, 31, 17, 2, true, '@', 0x8c, floor, 1));
    assert(sv_app_tick_map(app, generation, 300) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));
    close_app(app);
}

static void adjacent_native_text(SvNativeInput *input, SvApp *app, const char *key)
{
    SDL_Event event = {.type = SDL_EVENT_TEXT_INPUT};
    event.text.timestamp = 1;
    event.text.text = key;
    assert(sv_native_input(input, app, &event) && input->last_result == SV_OK);
}
static void c020_adjacent_input(void)
{
    static const struct { const char *keys[2]; unsigned packet; SvDirectionalAction command; } actions[] = {
        {{"T", "+"}, 72, SV_DIRECTIONAL_TUNNEL}, {{"o", "o"}, 80, SV_DIRECTIONAL_OPEN},
        {{"c", "c"}, 103, SV_DIRECTIONAL_CLOSE}, {{"B", "f"}, 94, SV_DIRECTIONAL_BASH},
        {{"D", "D"}, 95, SV_DIRECTIONAL_DISARM}
    };
    for (unsigned rogue = 0; rogue < 2; ++rogue) {
        SvSettingsOptions options;
        sv_settings_options_defaults(&options);
        assert(sv_settings_option_set(&options, "rogue_like_commands", rogue));
        SvPreferences *preferences = sv_preferences_create("/tmp", NULL, &options);
        assert(preferences);
        for (size_t i = 0; i < SDL_arraysize(actions); ++i) {
            SvApp *app = ti_app();
            size_t cursor = 0;
            assert(sv_app_keymap_preferences(app, preferences, &cursor, false) == SV_OK);
            assert(sv_app_set_input_preferences(app, sv_app_view(app).generation, preferences) == SV_OK);
            SvNativeInput input;
            sv_native_input_begin(&input, app);
            unsigned char output[16];
            SDL_Event escape = {.type = SDL_EVENT_KEY_DOWN};
            escape.key.key = SDLK_ESCAPE;
            escape.key.scancode = SDL_SCANCODE_ESCAPE;
            const char *key = actions[i].keys[rogue];

            enum { CANCEL_ESCAPE, CANCEL_INVALID, CANCEL_NESTED };
            const char *cancellations[] = {[CANCEL_INVALID] = "!", [CANCEL_NESTED] = "*"};
            for (size_t j = 0; j < SDL_arraysize(cancellations); ++j) {
                adjacent_native_text(&input, app, key);
                assert(sv_app_view(app).direction.active && !ti_output(app, output, sizeof(output)));
                assert(sv_app_view(app).direction.command == actions[i].command);
                if (cancellations[j]) adjacent_native_text(&input, app, cancellations[j]);
                if (j == CANCEL_NESTED) {
                    assert(sv_app_view(app).direction.targeting);
                    c018_output(app, 90, 0, 2);
                }
                if (j == CANCEL_ESCAPE || j == CANCEL_NESTED)
                    assert(sv_native_input(&input, app, &escape) && input.last_result == SV_OK);
                assert(!sv_app_view(app).direction.active && !sv_app_view(app).target_interaction.active);
                assert(sv_app_view(app).direction.command == SV_DIRECTIONAL_NONE);
                assert(!ti_output(app, output, sizeof(output)));
            }

            adjacent_native_text(&input, app, key);
            adjacent_native_text(&input, app, "6");
            c018_output(app, actions[i].packet, 6, 1);
            assert(!sv_app_view(app).direction.active);

            adjacent_native_text(&input, app, key);
            adjacent_native_text(&input, app, "*");
            adjacent_native_text(&input, app, "t");
            const unsigned char targeted[] = {90, 0, 0, 90, 0, 5, actions[i].packet, 5};
            assert(ti_output(app, output, sizeof(output)) == sizeof(targeted) &&
                !memcmp(output, targeted, sizeof(targeted)));

            const char *target_keys[] = {"-", "+"};
            for (size_t j = 0; j < SDL_arraysize(target_keys); ++j) {
                adjacent_native_text(&input, app, key);
                if (actions[i].command == SV_DIRECTIONAL_BASH) {
                    const char *caption = sv_hud_direction_topline(sv_app_view(app).direction);
                    assert(caption && !strncmp(caption, "Bash ", 5));
                }
                adjacent_native_text(&input, app, target_keys[j]);
                c018_output(app, actions[i].packet, 10 + j, 1);
            }
            if (actions[i].packet == 94) {
                for (unsigned cancel = 0; cancel < 2; ++cancel) {
                    if (cancel) {
                        adjacent_native_text(&input, app, key);
                        adjacent_native_text(&input, app, "+");
                        c018_output(app, 94, 11, 1);
                    }
                    const unsigned char direction_request = 60;
                    ti_receive(app, &direction_request, 1, 1);
                    assert(sv_app_view(app).direction.active && sv_app_view(app).direction.server);
                    assert(sv_hud_direction_topline(sv_app_view(app).direction));
                    if (cancel)
                        assert(sv_native_input(&input, app, &escape) && input.last_result == SV_OK);
                    else {
                        adjacent_native_text(&input, app, "4");
                        c018_output(app, 60, 4, 1);
                    }
                    assert(!sv_hud_direction_topline(sv_app_view(app).direction));
                    assert(!sv_app_view(app).direction.active && !ti_output(app, output, sizeof(output)));
                }
            }
            close_app(app);
        }
        sv_preferences_destroy(preferences);
    }
}
static void c020_activity_input(void)
{
    static const struct {
        SDL_Keycode key;
        SDL_Scancode scancode;
        SDL_Keymod mod;
        const char *text;
        unsigned char packet;
    } commands[] = {
        {SDLK_G, SDL_SCANCODE_G, 0, "g", 76},
        {SDLK_5, SDL_SCANCODE_5, 0, "5", 76},
        {SDLK_S, SDL_SCANCODE_S, 0, "s", 84},
        {SDLK_R, SDL_SCANCODE_R, SDL_KMOD_SHIFT, "R", 112}
    };
    char root[] = "/tmp/sv-activity-input-XXXXXX", user[256], file[512];
    assert(mkdtemp(root));
    snprintf(user, sizeof(user), "%s/user", root);
    assert(!mkdir(user, 0700));
    snprintf(file, sizeof(file), "%s/activity.prf", user);
    FILE *fixture = fopen(file, "w");
    /* NumLock KP5 uses the same normal macro as pref-sdl3.prf. */
    assert(fixture && fputs("A:5\nP:^__FFB5\\r\nA:g\nP:s\n", fixture) >= 0);
    assert(!fclose(fixture));
    for (unsigned rogue = 0; rogue < 2; ++rogue) {
        SvApp *app = ti_app();
        uint64_t generation = sv_app_view(app).generation;
        SvSettingsOptions options;
        sv_settings_options_defaults(&options);
        assert(sv_settings_option_set(&options, "rogue_like_commands", rogue));
        SvPreferences *preferences = sv_preferences_create(root, NULL, &options);
        size_t cursor = 0;
        assert(preferences);
        assert(sv_app_keymap_preferences(app, preferences, &cursor, false) == SV_OK);
        assert(sv_app_set_input_preferences(app, generation, preferences) == SV_OK);
        SvNativeInput input;
        sv_native_input_begin(&input, app);
        input.map_entry_only = true; /* Same gameplay entry gate as the native loop. */
        unsigned char output[16];
        /* An obsolete pickup prompt must not take input or answer the server. */
        const unsigned char pickup[] = {56, 'P', 'i', 'c', 'k', '?', 0, END};
        const size_t split = sizeof(pickup) - 2;
        feed(app, pickup, split, 0);
        feed(app, pickup + split, sizeof(pickup) - split, 2);
        assert(!sv_app_view(app).request.pending);
        assert(sv_app_view(app).context == SV_CONTEXT_GAME);
        assert(!ti_output(app, output, sizeof(output)));
        for (size_t i = 0; i < SDL_arraysize(commands); ++i) {
            SDL_Event event = {.type = SDL_EVENT_KEY_DOWN};
            event.key.timestamp = 1;
            event.key.key = commands[i].key;
            event.key.scancode = commands[i].scancode;
            event.key.mod = commands[i].mod;
            assert(sv_native_input(&input, app, &event) && input.last_result == SV_WAITING);
            assert(!ti_output(app, output, sizeof(output)));
            event = (SDL_Event){.type = SDL_EVENT_TEXT_INPUT};
            event.text.timestamp = 2;
            event.text.text = commands[i].text;
            assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
            assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == commands[i].packet);
        }

        SDL_Event event = {.type = SDL_EVENT_KEY_DOWN};
        event.key.key = rogue ? SDLK_Z : SDLK_G;
        event.key.scancode = rogue ? SDL_SCANCODE_Z : SDL_SCANCODE_G;
        event.key.mod = SDL_KMOD_CTRL;
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
        assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 193);

        event = (SDL_Event){.type = SDL_EVENT_TEXT_INPUT};
        event.text.text = rogue ? "#" : "S";
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
        assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 100);
        event.text.text = rogue ? "." : ",";
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
        assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 76);
        assert(sv_app_activity_action(app, generation, SV_ACTIVITY_REST) == SV_OK);
        assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 112);
        assert(!sv_app_view(app).movement.available); /* Commands cannot set server state. */

        event = (SDL_Event){.type = SDL_EVENT_KEY_DOWN};
        event.key.key = SDLK_S;
        event.key.scancode = SDL_SCANCODE_S;
        event.key.repeat = true;
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_WAITING);
        event = (SDL_Event){.type = SDL_EVENT_TEXT_INPUT};
        event.text.text = "s";
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_WAITING);
        assert(!ti_output(app, output, sizeof(output)));

        SvPreferenceContext context = sv_preferences_default_context();
        assert(sv_preferences_load(preferences, SV_OPTION_SHARED, "activity.prf",
            SV_PREF_EXPLICIT, &context).status == SV_PREF_CLEAN);
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
        assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 76);

        event = (SDL_Event){.type = SDL_EVENT_KEY_DOWN};
        event.key.key = SDLK_KP_5;
        event.key.scancode = SDL_SCANCODE_KP_5;
        event.key.mod = SDL_KMOD_NUM;
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
        event = (SDL_Event){.type = SDL_EVENT_TEXT_INPUT};
        event.text.text = "5";
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_WAITING);
        assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 76);

        TiFrame request = ti_request(187);
        request.bytes[request.size - 1] = 0;
        ti_receive(app, request.bytes, request.size, 1);
        assert(sv_app_activity_action(app, generation, SV_ACTIVITY_REST) == SV_BUSY);
        event.text.text = "R";
        assert(sv_native_input(&input, app, &event) && input.last_result == SV_OK);
        assert(sv_app_view(app).request.pending && !ti_output(app, output, sizeof(output)));
        close_app(app);
        sv_preferences_destroy(preferences);
    }
    assert(!unlink(file) && !rmdir(user) && !rmdir(root));
}
static void c020_menu_search(void)
{
    const int boundary[] = {4,4,5,10,0,0};
    const int *versions[] = {boundary, current};
    const unsigned char interrupt[] = {123, 125};
    for (size_t i = 0; i < SDL_arraysize(versions); ++i) {
        SvApp *app = sv_app_create((SvAlertSink){0});
        assert(app && sv_app_open(app, versions[i]) == SV_OK);
        uint64_t generation = sv_app_view(app).generation;
        unsigned char output[SV_PROTOCOL_CAPACITY];
        assert(sv_app_menu_search(app, generation) == SV_OK);
        assert(sv_app_view(app).menu_search_requested);
        assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 84);
        if (i) {
            size_t queued = 0;
            while (sv_app_send_ping(app, generation) == SV_OK) queued += 15;
            while (queued < sizeof(output) - 1) {
                assert(sv_app_activity_action(app, generation, SV_ACTIVITY_SEARCH) == SV_OK);
                ++queued;
            }
            assert(sv_app_menu_search(app, generation) == SV_BACKPRESSURE);
            assert(sv_app_view(app).menu_search_requested);
            assert(ti_output(app, output, sizeof(output)) == SV_PROTOCOL_CAPACITY - 1);
        }
        assert(sv_app_menu_search(app, generation) == SV_OK);
        assert(!sv_app_view(app).menu_search_requested);
        assert(ti_output(app, output, sizeof(output)) == i + 1 && !memcmp(output, interrupt, i + 1));

        SvSettingsOptions options;
        sv_settings_options_defaults(&options);
        assert(sv_settings_option_set(&options, "always_repeat", false));
        SvPreferences *preferences = sv_preferences_create("/tmp", NULL, &options);
        assert(preferences && sv_app_set_input_preferences(app, generation, preferences) == SV_OK);
        for (size_t click = 0; click < 2; ++click) {
            assert(sv_app_menu_search(app, generation) == SV_OK);
            assert(!sv_app_view(app).menu_search_requested);
            assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 84);
        }
        close_app(app);
        sv_preferences_destroy(preferences);
    }
}
static void c020_stairs_input(void)
{
    char root[] = "/tmp/sv-stairs-input-XXXXXX", user[256], file[512];
    assert(mkdtemp(root));
    snprintf(user, sizeof(user), "%s/user", root);
    assert(!mkdir(user, 0700));
    snprintf(file, sizeof(file), "%s/stairs.prf", user);
    FILE *fixture = fopen(file, "w");
    assert(fixture && fputs("A:\\e\\e)>\nH:>\nA:\\e\\e)<\nH:<\n", fixture) >= 0);
    assert(!fclose(fixture));

    SvApp *app = ti_app();
    uint64_t generation = sv_app_view(app).generation;
    SvNativeInput input;
    sv_native_input_begin(&input, app);
    input.map_entry_only = true;
    unsigned char output[SV_PROTOCOL_CAPACITY];
    adjacent_native_text(&input, app, "<");
    assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 105);

    SvPreferences *preferences = sv_preferences_create(root, NULL, NULL);
    SvPreferenceContext context = sv_preferences_default_context();
    assert(preferences && sv_preferences_load(preferences, SV_OPTION_SHARED, "stairs.prf",
        SV_PREF_EXPLICIT, &context).status == SV_PREF_CLEAN);
    assert(sv_app_set_input_preferences(app, generation, preferences) == SV_OK);
    assert(sv_app_physical(app, generation, (const unsigned char *)"o", 1) == SV_OK);
    assert(sv_app_view(app).direction.active);
    adjacent_native_text(&input, app, ">");
    assert(!sv_app_view(app).direction.active);
    assert(ti_output(app, output, sizeof(output)) == 2 && output[0] == 123 && output[1] == 106);

    const unsigned char ask_key[] = {184, 0, 0, 0, 7, 'K', 'e', 'y', '?', 0};
    ti_receive(app, ask_key, sizeof(ask_key), 1);
    adjacent_native_text(&input, app, "<");
    const unsigned char cancelled_then_up[] = {184, 0, 0, 0, 7, 0, 123, 105};
    assert(!sv_app_view(app).request.pending);
    assert(ti_output(app, output, sizeof(output)) == sizeof(cancelled_then_up) &&
        !memcmp(output, cancelled_then_up, sizeof(cancelled_then_up)));

    TcPacket store = tc_fixture(52, 0);
    ti_receive(app, store.data, store.size, 1);
    SDL_Event text = {.type = SDL_EVENT_TEXT_INPUT};
    text.text.text = ">";
    assert(sv_native_input(&input, app, &text));
    assert(sv_app_view(app).temporary.store_open && ti_output(app, output, sizeof(output))==2 && output[0]==156 && output[1]=='>');
    const unsigned char store_leave = 108;
    ti_receive(app, &store_leave, 1, 1);
    assert(ti_output(app,output,sizeof(output))==1 && output[0]==108);

    assert(sv_app_physical(app, generation, (const unsigned char *)"g", 1) == SV_OK);
    while (sv_app_raw_key(app, generation, 'x') == SV_OK) {}
    adjacent_native_text(&input, app, "<");
    assert(ti_output(app, output, sizeof(output)) == sizeof(output) - 1);
    assert(sv_app_tick_map(app, generation, 16) == SV_OK);
    assert(ti_output(app, output, sizeof(output)) == 2 && output[0] == 123 && output[1] == 105);

    fixture = fopen(file, "w");
    assert(fixture && fputs("D:>\n", fixture) >= 0 && !fclose(fixture));
    assert(sv_preferences_load(preferences, SV_OPTION_SHARED, "stairs.prf",
        SV_PREF_EXPLICIT, &context).status == SV_PREF_CLEAN);
    adjacent_native_text(&input, app, ">");
    assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 106);

    fixture = fopen(file, "w");
    assert(fixture && fputs("A:<\nH:>\n", fixture) >= 0 && !fclose(fixture));
    assert(sv_preferences_load(preferences, SV_OPTION_SHARED, "stairs.prf",
        SV_PREF_EXPLICIT, &context).status == SV_PREF_CLEAN);
    adjacent_native_text(&input, app, ">");
    assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 105);

    close_app(app);
    sv_preferences_destroy(preferences);
    assert(!unlink(file) && !rmdir(user) && !rmdir(root));
}
static void c020_command_interrupt(void)
{
    const int versions[][6] = {{4,4,5,9,9,9}, {4,4,5,10,0,0}, {4,4,5,10,0,1}};
    unsigned char output[SV_PROTOCOL_CAPACITY];
    SDL_Event text = {.text = {.type = SDL_EVENT_TEXT_INPUT, .text = " ", .timestamp = 1}};
    SDL_Event shift_zero = {.key = {.type = SDL_EVENT_KEY_DOWN,
        .key = SDLK_0, .scancode = SDL_SCANCODE_0, .mod = SDL_KMOD_SHIFT, .timestamp = 1}};
    for (size_t i = 0; i < SDL_arraysize(versions); ++i) {
        SvApp *app = open_map(versions[i], 1, 0, 22);
        SvNativeInput input;
        sv_native_input_begin(&input, app);
        input.map_entry_only = true;
        assert(sv_native_input(&input, app, &text) && input.last_result == SV_OK);
        if (i == 2) {
            assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 125);
        } else {
            assert(!ti_output(app, output, sizeof(output)));
        }
        assert(sv_native_input(&input, app, &shift_zero));
        text.text.text = ")";
        assert(sv_native_input(&input, app, &text) && input.last_result == SV_OK);
        assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 123);
        text.text.text = " ";
        close_app(app);
    }

    SvApp *app = ti_app();
    uint64_t generation = sv_app_view(app).generation;
    SvNativeInput input;
    sv_native_input_begin(&input, app);
    input.map_entry_only = true;

    adjacent_native_text(&input, app, "o");
    assert(sv_app_view(app).direction.active);
    adjacent_native_text(&input, app, " ");
    assert(!sv_app_view(app).direction.active && !ti_output(app, output, sizeof(output)));
    const unsigned char trigger = '!';
    assert(sv_app_bind_physical(app, &trigger, 1, ')', SV_MACRO_NORMAL) == SV_OK);
    adjacent_native_text(&input, app, "!");
    assert(ti_output(app, output, sizeof(output)) == 1 && output[0] == 123);

    /* A full output retains the accepted gesture and a later frame sends it once. */
    while (sv_app_raw_key(app, generation, 'x') == SV_OK) {}
    adjacent_native_text(&input, app, " ");
    assert(sv_app_tick_map(app, generation, 1) == SV_OK);
    assert(ti_output(app, output, sizeof(output)) == sizeof(output));
    assert(sv_app_tick_map(app, generation, 2) == SV_OK);
    const unsigned char redraw = 18;
    assert(sv_app_map_entry_physical(app, generation, &redraw, 1) == SV_OK);
    assert(sv_app_tick_map(app, generation, 3) == SV_OK);
    const unsigned char interrupted_then_redrawn[] = {125, 111, 0};
    assert(ti_output(app, output, sizeof(output)) == sizeof(interrupted_then_redrawn) &&
        !memcmp(output, interrupted_then_redrawn, sizeof(interrupted_then_redrawn)));
    assert(sv_app_tick_map(app, generation, 4) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));

    /* Closing retires an accepted command still waiting for the old socket. */
    while (sv_app_raw_key(app, generation, 'x') == SV_OK) {}
    adjacent_native_text(&input, app, ")");
    assert(sv_app_close(app) == SV_OK && sv_app_open(app, current) == SV_OK);
    assert(sv_native_input(&input, app, &text) && input.last_result == SV_STALE);
    generation = sv_app_view(app).generation;
    SvMapDecodeConfig config = {1, 1, 44, 0};
    assert(sv_app_configure_map(app, generation, &config) == SV_OK);
    assert(sv_app_tick_map(app, generation, 5) == SV_OK);
    assert(!ti_output(app, output, sizeof(output)));
    sv_native_input_begin(&input, app);
    SDL_Event lost = {.type = SDL_EVENT_WINDOW_FOCUS_LOST};
    assert(!sv_native_input(&input, app, &lost));
    assert(sv_native_input(&input, app, &text) && input.last_result == SV_STALE);
    assert(!ti_output(app, output, sizeof(output)));
    close_app(app);
}
static Packet location(int x, int z, const char *label)
{
    Packet p = {0};
    byte(&p, 34); wide(&p, x, 2); wide(&p, 7, 2); wide(&p, (uint16_t)z, 2);
    byte(&p, z == 0); byte(&p, 5); byte(&p, 13);
    const char *texts[] = {label, "Bree", "in"};
    for (size_t i = 0; i < SDL_arraysize(texts); ++i)
        for (const char *s = texts[i]; ; ++s) { byte(&p, *s); if (!*s) break; }
    return p;
}
static void c020_stairs_location(void)
{
    SvApp *app = open_map(current, 1, 2, 22);
    uint64_t generation = sv_app_view(app).generation;
    unsigned char output[16];
    packet(app, cell(CHAR, 13, 1, 1, true, 'o', 6, '.', 6));
    packet(app, cell(CHAR, 13, 2, 1, true, 'x', 6, ':', 6));
    packet(app, location(4, 0, "Bree"));
    assert(at(app, 0, 0)->foreground.glyph == 'o');
    SvHud hud = sv_app_view(app).hud;
    SvHudLocation level = sv_hud_location(&hud, false), feet = sv_hud_location(&hud, true);
    assert(!strcmp(level.name, "Bree") && !strcmp(level.depth, "Level 0") && !strcmp(feet.depth, "0 ft"));

    c018_key(app, '*');
    assert(sv_app_view(app).target_interaction.active);
    assert(ti_output(app, output, sizeof(output)) == 3 && output[0] == 90);
    packet(app, location(4, 0, "Bree renamed"));
    assert(sv_app_view(app).target_interaction.active && at(app, 0, 0)->foreground.glyph == 'o');
    assert(sv_app_map_hover(app, generation, 0, 0, true) == SV_OK);
    packet(app, cell(DIRECT, 13, 2, 1, true, 'd', 6, ':', 6));

    /* A top-first redraw may straddle both TCP reads and app step budgets. */
    packet(app, row(1, true, false, 1, 'n', 6, 0, false));
    packet(app, row(1, true, false, 2, 0, 6, 0, false));
    Packet next = location(4, -1, "*");
    feed(app, next.bytes, next.size - 1, 0);
    assert(sv_app_view(app).hud.depth.z == 0 && at(app, 0, 1)->foreground.glyph == 'x');
    feed(app, next.bytes + next.size - 1, 1, 1);
    assert(sv_app_view(app).hud.depth.z == -1 && !sv_app_view(app).target_interaction.active);
    assert(!sv_map_indicator(sv_app_map(app), SV_MAP_HOVER).visible);
    assert(at(app, 0, 0)->foreground.glyph == 'n' && at(app, 0, 0)->terrain.glyph != '.');
    assert(!at(app, 0, 1)->foreground.present && !sv_app_map_direct(app, 0, 1, &(SvMapCell){0}));
    assert(!ti_output(app, output, sizeof(output)));
    hud = sv_app_view(app).hud;
    level = sv_hud_location(&hud, false);
    feet = sv_hud_location(&hud, true);
    assert(level.available && level.next_floor && !strcmp(level.sector, "Sector (4, 7)"));
    assert(!strcmp(level.depth, "Level -1") && !strcmp(feet.depth, "-50 ft"));
    assert(!strcmp(level.name, "in Bree") && level.sector_colour.r != level.depth_colour.r);
    packet(app, row(1, true, false, 2, 'b', 6, ':', false));
    assert(at(app, 0, 1)->foreground.glyph == 'b');

    /* A previous batch's redraw belongs to the old floor. */
    packet(app, row(1, true, false, 1, 'q', 6, '.', false));
    const unsigned char end = END;
    feed(app, &end, 1, 1);
    packet(app, location(127, 2, ""));
    assert(sv_app_view(app).hud.depth.x == 127 && sv_app_view(app).hud.depth.z == 2);
    hud = sv_app_view(app).hud;
    level = sv_hud_location(&hud, false);
    assert(!strcmp(level.sector, "Sector (??, ?" "?)") && !level.next_floor);
    assert(!at(app, 0, 0)->foreground.present && !at(app, 0, 1)->foreground.present);
    packet(app, row(1, true, false, 1, 'p', 6, '.', false));
    assert(at(app, 0, 0)->foreground.glyph == 'p');

    assert(sv_app_close(app) == SV_OK && sv_app_open(app, current) == SV_OK);
    SvAppView reopened = sv_app_view(app);
    assert(!sv_hud_has(&reopened.hud, SV_HUD_DEPTH));
    close_app(app);
}
static void c020_activity_status(void)
{
    const unsigned char combined[] = {40, 0,0, 0,1, 0,1};
    const unsigned char paralyzed[] = {40, 0,1, 0,1, 0,1};
    const unsigned char stasis[] = {40, 0,2, 0,0, 0,1};
    const unsigned char suspended[] = {40, 0,3, 0,0, 0,1};
    const unsigned char resting[] = {40, 0,0, 0,0, 0,1};
    const unsigned char cleared[] = {40, 0,0, 0,0, 0,0};
    const unsigned char stun[] = {45, 0, 52};
    const unsigned char knockout[] = {45, 0, 101};
    const unsigned char stun_clear[] = {45, 0, 0};
    const int boundary[] = {4,4,2,0,0,0};
    SvApp *app = ti_app();
    SvHudPresentation hud = {0};
    SvHudPreferences prefs = {.ui_scale_percent = 100};
    const SvHudCondition *activity = &hud.conditions[SV_HUD_CONDITION_ACTIVITY];
    const SvHudCondition *stun_indicator = &hud.conditions[SV_HUD_CONDITION_STUN];

    ti_receive(app, combined, sizeof(combined), 1);
    SvAppView view = sv_app_view(app);
    assert(view.movement.current && view.movement.display == SV_ACTIVITY_SEARCHING);
    assert(view.movement.searching && view.movement.resting);
    assert(sv_hud_prepare(&hud, view, prefs, 1672, 1000, 1, 1));
    assert(activity->active && activity->icon == SV_HUD_ICON_STATUS_SEARCH);

    ti_receive(app, stun, sizeof(stun), 1);
    view = sv_app_view(app);
    assert(!view.movement.current && view.movement.display == SV_ACTIVITY_STUNNED);
    assert(view.movement.available && view.movement.searching && view.movement.resting);
    assert(sv_hud_prepare(&hud, view, prefs, 1672, 1000, 1, 1));
    assert(!activity->active && stun_indicator->active);
    ti_receive(app, stun_clear, sizeof(stun_clear), 1);
    assert(!sv_app_view(app).movement.current && sv_app_view(app).movement.display == SV_ACTIVITY_UNKNOWN);

    ti_receive(app, paralyzed, sizeof(paralyzed), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_PARALYZED);
    ti_receive(app, stun, sizeof(stun), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_STUNNED && !sv_app_view(app).movement.current);
    ti_receive(app, paralyzed, sizeof(paralyzed), 1);
    ti_receive(app, knockout, sizeof(knockout), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_STUNNED && !sv_app_view(app).movement.current);
    ti_receive(app, stasis, sizeof(stasis), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_STASIS && sv_app_view(app).movement.current);
    ti_receive(app, suspended, sizeof(suspended), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_SUSPENDED);
    ti_receive(app, stun, sizeof(stun), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_SUSPENDED && !sv_app_view(app).movement.current);
    ti_receive(app, resting, sizeof(resting), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_RESTING);
    assert(sv_hud_prepare(&hud, sv_app_view(app), prefs, 1672, 1000, 1, 1));
    assert(activity->active && activity->icon == SV_HUD_ICON_STATUS_REST);
    ti_receive(app, cleared, sizeof(cleared), 1);
    assert(sv_app_view(app).movement.current && sv_app_view(app).movement.display == SV_ACTIVITY_CLEAR);
    assert(sv_hud_prepare(&hud, sv_app_view(app), prefs, 1672, 1000, 1, 1) && !activity->active);
    assert(sv_app_close(app) == SV_OK && !sv_app_view(app).movement.available);
    assert(sv_app_open(app, boundary) == SV_OK);
    assert(!sv_app_view(app).movement.available && !sv_app_view(app).movement.current);

    /* At the exact legacy boundary the most recent packet owns the shared slot. */
    ti_receive(app, paralyzed, sizeof(paralyzed), 1);
    ti_receive(app, stun, sizeof(stun), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_STUNNED && sv_app_view(app).movement.current);
    ti_receive(app, paralyzed, sizeof(paralyzed), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_PARALYZED);
    ti_receive(app, stun_clear, sizeof(stun_clear), 1);
    assert(sv_app_view(app).movement.display == SV_ACTIVITY_CLEAR);
    close_app(app);
}
static void hover_empty_map_cell(void)
{
    for(int rows=22;rows<=44;rows+=22) {
        SvApp *a=open_map(current,1,1,rows);uint64_t generation=sv_app_view(a).generation;
        packet(a,cell(CHAR,13,rows-1,1,false,'.',6,0,0));
        packet(a,cell(CHAR,13,rows,1,false,' ',0,0,0));
        assert(sv_app_map_hover(a,generation,0,rows-2,true)==SV_OK);
        assert(sv_map_indicator(sv_app_map(a),SV_MAP_HOVER).visible);
        assert(sv_app_map_hover(a,generation,0,rows-1,true)==SV_OK);
        assert(!sv_map_indicator(sv_app_map(a),SV_MAP_HOVER).visible);
        /* The last row remains selectable when actual map content arrives. */
        packet(a,cell(CHAR,13,rows,1,false,'.',6,0,0));
        assert(sv_app_map_hover(a,generation,0,rows-1,true)==SV_OK);
        assert(sv_map_indicator(sv_app_map(a),SV_MAP_HOVER).visible);
        close_app(a);
    }
}
static void c022_drop_destroy_equip(void)
{
    SvApp *app=ti_app();
    unsigned char out[SV_PROTOCOL_CAPACITY];
    uint64_t generation=sv_app_view(app).generation;
    const unsigned char stack[]={30,'a',6,0,15,0,5,71,3,0,0,0,0,0,
        'P','o','t','i','o','n',' ','{','!','G','2','}',0};
    ti_receive(app,stack,sizeof(stack),1);
    c018_key(app,'d');
    c018_key(app,'a');
    assert(sv_app_quantity_view(app,generation).predef==3);
    c018_key(app,27);
    assert(ti_output(app,out,sizeof(out))==5 && !memcmp(out,(unsigned char[]){74,0,0,0,0},5));
    c018_key(app,'$');
    c018_key(app,' ');
    assert(ti_output(app,out,sizeof(out))==5 && !memcmp(out,(unsigned char[]){110,119,53,148,0},5));

    c018_key(app,'k');
    c018_key(app,'a');
    c018_key(app,13);
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_VERIFY);
    c018_key(app,13);
    assert(!ti_output(app,out,sizeof(out)));
    c018_key(app,'k');
    c018_key(app,'a');
    c018_key(app,13);
    c018_key(app,'y');
    assert(ti_output(app,out,sizeof(out))==5 && !memcmp(out,(unsigned char[]){77,0,0,0,1},5));
    c018_key(app,'d');
    c018_key(app,'a');
    ti_item(app,30,'a',71,"Replacement");
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_CLOSED);
    assert(!ti_output(app,out,sizeof(out)));

    const unsigned char ammo[]={31,'n',6,0,1,0,7,17,0,0,0,0,0,0,'A','r','r','o','w','s',0};
    ti_receive(app,ammo,sizeof(ammo),1);
    c018_key(app,'t');
    c018_key(app,'N');
    c018_key(app,'y');
    assert(sv_app_view(app).quantity_active);
    c018_key(app,27);
    assert(ti_output(app,out,sizeof(out))==5 && !memcmp(out,(unsigned char[]){66,0,37,0,0},5));

    ti_item(app,30,'b',23,"Sword {@x1}");
    ti_item(app,31,'a',23,"Sword {@x2}");
    ti_item(app,31,'b',23,"Sword {@x1}");
    c018_key(app,'x');
    c018_key(app,'1');
    assert(ti_output(app,out,sizeof(out))==3 && !memcmp(out,(unsigned char[]){170,0,1},3));
    ti_item(app,31,'a',23,"Sword {@x1}");
    c018_key(app,'x');
    c018_key(app,'/');
    c018_key(app,'a');
    assert(ti_output(app,out,sizeof(out))==1 && out[0]==194);
    close_app(app);
}
/* C023 data enters the same production app as live startup packets. */
static void c023_string(Packet *p,const char *s)
{ do { byte(p,(unsigned char)*s); } while(*s++); }
static Packet c023_metadata(int id,int father,int order,int mkey,const char *name)
{
    Packet p={0};byte(&p,154);wide(&p,(uint16_t)id,2);wide(&p,(uint16_t)father,2);
    wide(&p,(uint16_t)order,2);wide(&p,(uint16_t)mkey,2);wide(&p,0x80000000u,4);byte(&p,23);
    c023_string(&p,name);c023_string(&p,"Server description");c023_string(&p,"Cast a spell");return p;
}
static Packet c023_state(bool old,int dev,unsigned flags)
{
    Packet p={0};byte(&p,65);wide(&p,1,4);wide(&p,1234,4);wide(&p,500,4);wide(&p,(uint32_t)dev,4);
    if(old){wide(&p,flags&1,4);wide(&p,14,4);wide(&p,flags&4,4);}
    else{byte(&p,flags);wide(&p,14,4);}return p;
}
static void c023_reject(SvApp *a,Packet invalid)
{
    byte(&invalid,END);
    assert(sv_app_receive(a,sv_app_view(a).generation,invalid.bytes,invalid.size)==SV_OK);
    SvStep step=sv_app_step(a,128);
    assert(step.result==SV_DECODE_ERROR && !sv_app_view(a).active);
    /* A rejected record must never advance to the following END sentinel. */
    assert(step.processed<=1);
    close_app(a);
}
static Packet c023_choice_state(int id,int value,int mkey)
{
    Packet p={0};byte(&p,65);wide(&p,id,4);wide(&p,value,4);wide(&p,500,4);
    wide(&p,0,4);byte(&p,0);wide(&p,mkey,4);return p;
}
static Packet c023_choice_metadata(int id,int mkey,const char *name,const char *action)
{
    Packet p=c023_metadata(id,-1,id,mkey,name);
    p.size-=strlen("Cast a spell")+1;c023_string(&p,action);return p;
}
static void c023_choice_live_updates(void)
{
    SvApp *a=open_map(current,1,0,22);
    packet(a,c023_metadata(1,-1,1,14,"Combat"));
    Packet state=c023_state(false,1,0);packet(a,state);
    ti_key(a,'m');ti_key(a,'a');
    SvSkillChoice selected=sv_app_view(a).skills.choice;
    assert(selected.kind==SV_SKILL_CHOICE_SELECTED&&selected.id==1&&selected.mkey==14);
    Packet points={0};byte(&points,160);wide(&points,5,4);packet(a,points);
    assert(sv_app_view(a).skills.choice.sequence==selected.sequence&&
        sv_app_view(a).skills.choice.kind==SV_SKILL_CHOICE_SELECTED);
    uint64_t model_revision=sv_skills_revision(sv_app_skills(a));
    uint64_t input_revision=sv_app_view(a).skills.revision;
    state.bytes[21]=15;packet(a,state);
    assert(sv_skills_revision(sv_app_skills(a))>model_revision&&
        sv_skills_get(sv_app_skills(a),1)->mkey==15);
    const SvSkillsView *view=sv_app_skills_view(a);
    assert(view->choice.kind==SV_SKILL_CHOICE_NONE&&view->choice.id==-1&&
        view->choice.mkey==0&&view->chosen_id==-1&&view->choice.sequence==selected.sequence);
    assert(view->revision>input_revision&&view->surface==SV_SKILLS_ABILITIES);
    unsigned char output[16];assert(!ti_output(a,output,sizeof(output)));

    ti_key(a,'a');selected=sv_app_view(a).skills.choice;
    assert(selected.kind==SV_SKILL_CHOICE_SELECTED&&selected.id==1&&selected.mkey==15);
    /* C024 now owns the selected ability's required direction. Cancel it
     * before continuing the independent C023 identity-expiration checks. */
    ti_key(a,27);assert(sv_app_view(a).skills.surface==SV_SKILLS_ABILITIES);
    packet(a,c023_choice_metadata(1,15,"Renamed","Cast a spell"));
    packet(a,c023_choice_state(1,1400,15));
    packet(a,c023_choice_metadata(2,15,"Duplicate","Other learned ability"));
    packet(a,c023_choice_state(2,1000,15));
    view=sv_app_skills_view(a);
    assert(view->choice.kind==selected.kind&&view->choice.id==selected.id&&
        view->choice.mkey==selected.mkey&&view->choice.sequence==selected.sequence);
    ti_key(a,'@');assert(sv_app_skills_text(a,sv_app_view(a).generation,"Other learned ability")==SV_OK);
    ti_key(a,13);selected=sv_app_view(a).skills.choice;
    assert(selected.kind==SV_SKILL_CHOICE_SELECTED&&selected.id==2&&selected.mkey==15);
    ti_key(a,27);
    /* A metadata packet can change the authoritative action identity too. */
    packet(a,c023_choice_metadata(2,0,"Duplicate","Other learned ability"));
    view=sv_app_skills_view(a);
    assert(view->choice.kind==SV_SKILL_CHOICE_NONE&&view->choice.id==-1&&
        !view->choice.mkey&&view->chosen_id==-1&&view->choice.sequence==selected.sequence);
    packet(a,c023_choice_state(2,1000,0));
    assert(sv_app_view(a).skills.choice.kind==SV_SKILL_CHOICE_NONE);
    /* @ exact action_desc retains the baseline's learned entry with mkey 0. */
    ti_key(a,'@');assert(sv_app_skills_text(a,sv_app_view(a).generation,"Other learned ability")==SV_OK);
    ti_key(a,13);selected=sv_app_view(a).skills.choice;
    assert(selected.kind==SV_SKILL_CHOICE_SELECTED&&selected.id==2&&!selected.mkey);
    ti_key(a,27);
    packet(a,c023_choice_metadata(2,0,"Renamed duplicate","Other learned ability"));
    assert(sv_app_view(a).skills.choice.kind==SV_SKILL_CHOICE_SELECTED&&
        sv_app_view(a).skills.chosen_id==2);
    packet(a,c023_choice_state(2,999,0));
    view=sv_app_skills_view(a);
    assert(view->choice.kind==SV_SKILL_CHOICE_NONE&&view->choice.id==-1&&
        view->chosen_id==-1&&view->choice.sequence==selected.sequence);
    packet(a,c023_choice_state(2,1000,0));
    assert(sv_app_view(a).skills.choice.kind==SV_SKILL_CHOICE_NONE); /* No resurrection. */
    ti_key(a,'@');assert(sv_app_skills_text(a,sv_app_view(a).generation,"Other learned ability")==SV_OK);
    ti_key(a,13);assert(sv_app_view(a).skills.choice.id==2);
    ti_key(a,27); /* Cancel C024 direction, returning to Abilities. */
    ti_key(a,27);view=sv_app_skills_view(a);
    assert(view->choice.kind==SV_SKILL_CHOICE_CANCELLED&&view->choice.id==-1&&view->chosen_id==-1);
    uint64_t stale=sv_app_view(a).generation;
    assert(sv_app_close(a)==SV_OK&&sv_app_open(a,current)==SV_OK);
    assert(sv_app_view(a).skills.choice.kind==SV_SKILL_CHOICE_NONE&&
        sv_app_view(a).skills.chosen_id==-1&&!sv_skills_revision(sv_app_skills(a)));
    assert(sv_app_skills_choose(a,stale,2)==SV_STALE);
    assert(!ti_output(a,output,sizeof(output)));
    close_app(a);
    puts("C023 selected ability live identity: PASS");
}
static void c023_skills_ingress(void)
{
    Packet init=c023_metadata(1,-1,1,11,"Combat");
    for(size_t split=0;split<init.size;++split) {
        SvApp *a=open_map(current,1,0,22);
        assert(!sv_skills_revision(sv_app_skills(a)));
        feed(a,init.bytes,split,0);
        assert(!sv_skills_revision(sv_app_skills(a)));
        Packet tail={0};memcpy(tail.bytes,init.bytes+split,init.size-split);tail.size=init.size-split;
        byte(&tail,END);feed(a,tail.bytes,tail.size,2);
        const SvSkill *skill=sv_skills_get(sv_app_skills(a),1);
        assert(skill&&skill->metadata_available&&skill->father==-1&&skill->order==1&&skill->mkey==11);
        assert(skill->static_flags==0x80000000u&&!strcmp(skill->name,"Combat")&&!strcmp(skill->desc,"Server description"));
        close_app(a);
    }
    const int old[]={4,4,4,1,0,0};
    const int compact[]={4,4,4,1,0,1};
    for(unsigned branch=0;branch<3;++branch) {
        SvApp *a=open_map(branch==0?old:branch==1?compact:current,1,0,22);
        feed(a,init.bytes,init.size,1);
        Packet state=c023_state(branch==0,1,5);feed(a,state.bytes,state.size,1);
        const SvSkill *skill=sv_skills_get(sv_app_skills(a),1);
        assert(skill->state_available&&skill->value==1234&&skill->mod==500&&skill->mkey==14&&skill->flags==5&&skill->dev);
        assert(skill->static_flags==0x80000000u);
        state=c023_state(branch==0,0,0);feed(a,state.bytes,state.size,1);
        state=c023_state(branch==0,-1,0);feed(a,state.bytes,state.size,1);
        assert(sv_skills_get(sv_app_skills(a),1)->dev==(branch<2));
        Packet points={0};byte(&points,160);wide(&points,7,4);feed(a,points.bytes,points.size,1);
        assert(sv_skills_points_available(sv_app_skills(a))&&sv_skills_points(sv_app_skills(a))==7);
        Packet aggregate={0};byte(&aggregate,57);
        for(unsigned i=0;i<12;++i)wide(&aggregate,i==8?0xa3:i==11?0xc5:i,2);
        feed(a,aggregate.bytes,aggregate.size,1);
        SvSkillAggregates stats=sv_skills_aggregates(sv_app_skills(a));
        assert(stats.available&&stats.blows==3&&stats.extra_blows==5&&stats.raw[11]==0xc5);
        assert(stats.infra==(branch<2?0xc5:5)&&stats.infra_boosted==(branch==2)&&stats.infra_maxed==(branch==2));
        uint64_t generation=sv_app_view(a).generation;assert(sv_app_close(a)==SV_OK);
        assert(sv_app_open(a,current)==SV_OK);
        assert(!sv_skills_revision(sv_app_skills(a))&&!sv_skills_points_available(sv_app_skills(a)));
        assert(sv_app_receive(a,generation,points.bytes,points.size)==SV_STALE);
        close_app(a);
    }
    c023_reject(open_map(current,1,0,22),c023_metadata(SV_SKILL_COUNT,-1,1,11,"Invalid ID"));
    Packet bad_state=c023_state(false,1,0);
    for(unsigned i=1;i<5;++i)bad_state.bytes[i]=255; /* signed ID -1 */
    c023_reject(open_map(current,1,0,22),bad_state);
    SvApp *a=open_map(current,1,0,22);
    packet(a,c023_metadata(1,-1,1,11,"Parent"));
    packet(a,c023_metadata(2,1,2,12,"Child"));
    c023_reject(a,c023_metadata(1,2,1,11,"Cycle"));
    char name[SV_SKILL_TEXT];memset(name,'x',sizeof(name)-1);name[sizeof(name)-1]=0;
    a=open_map(current,1,0,22);
    Packet limit=c023_metadata(1,-1,1,11,name);byte(&limit,END);
    feed(a,limit.bytes,limit.size,2);
    assert(strlen(sv_skills_get(sv_app_skills(a),1)->name)==SV_SKILL_TEXT-1);
    close_app(a);
    Packet unterminated={0};byte(&unterminated,154);wide(&unterminated,1,2);
    wide(&unterminated,0xffff,2);wide(&unterminated,1,2);wide(&unterminated,11,2);
    wide(&unterminated,0,4);byte(&unterminated,23);
    for(unsigned i=0;i<SV_SKILL_TEXT;++i)byte(&unterminated,'x');
    c023_reject(open_map(current,1,0,22),unterminated);
    /* A delayed Store suspends Skills and owns the first Escape. */
    a=open_map(current,1,0,22);packet(a,init);ti_key(a,'G');
    assert(sv_app_view(a).skills.surface==SV_SKILLS_TREE);
    TcPacket store=tc_fixture(52,0);ti_receive(a,store.data,store.size,1);
    assert(sv_app_view(a).temporary.store_open);
    ti_key(a,27);
    assert(!sv_app_view(a).temporary.store_open&&sv_app_view(a).skills.surface==SV_SKILLS_TREE);
    unsigned char output[16];
    assert(ti_output(a,output,sizeof(output))==1&&output[0]==108);
    ti_key(a,27);
    assert(sv_app_view(a).skills.surface==SV_SKILLS_CLOSED&&!ti_output(a,output,sizeof(output)));
    close_app(a);
    puts("C023 production skills ingress: PASS (metadata/versions/atomicity/dev/points/aggregates/reset/bounds/store-priority)");
}
/* C025 expectations exercise production dispatch and app-owned item actions. */
static void c025_dispatch(void)
{
    SvItems *items=sv_items_create();assert(items);
    SvItem ring={.tval=45,.count=1},rod={.tval=66,.count=1,.uses_dir=true};
    SvItem book={.tval=111,.count=1},special={.tval=127,.count=1};
    SvItemActionStep step=sv_item_use_dispatch(items,&ring,0,current,false);
    assert(step.kind==SV_ITEM_STEP_SEND&&step.packet==SV_ITEM_PACKET_WIELD);
    step=sv_item_use_dispatch(items,&ring,27,current,false);
    assert(step.kind==SV_ITEM_STEP_SEND&&step.packet==SV_ITEM_PACKET_ACTIVATE);
    step=sv_item_use_dispatch(items,&rod,1,current,false);
    assert(step.kind==SV_ITEM_STEP_DIRECTION&&step.packet==SV_ITEM_PACKET_ZAP_DIR);
    step=sv_item_use_dispatch(items,&rod,300,current,false);
    assert(step.kind==SV_ITEM_STEP_SEND&&step.packet==SV_ITEM_PACKET_ZAP);
    step=sv_item_use_dispatch(items,&book,1,current,true);
    assert(step.kind==SV_ITEM_STEP_SKILL&&step.slot==1);
    step=sv_item_use_dispatch(items,&book,1,current,false);
    assert(step.kind==SV_ITEM_STEP_SEND&&step.packet==SV_ITEM_PACKET_ACTIVATE);
    step=sv_item_use_dispatch(items,&book,300,current,true);
    assert(step.kind==SV_ITEM_STEP_FINISH);
    step=sv_item_use_dispatch(items,&special,0,current,true);
    assert(step.kind==SV_ITEM_STEP_FINISH);
    sv_items_destroy(items);

    SvProtocol *wire=sv_protocol_create(current);assert(wire);
    assert(sv_protocol_send_item_action(wire,SV_ITEM_PACKET_ACTIVATE,301,0)==SV_OK);
    assert(sv_protocol_send_item_action(wire,SV_ITEM_PACKET_ACTIVATE_DIR,24,11)==SV_OK);
    /* A spike sends only direction; its selected slot never appears on wire. */
    assert(sv_protocol_send_item_action(wire,SV_ITEM_PACKET_SPIKE,301,6)==SV_OK);
    const unsigned char expected[]={93,1,45,127,0,24,11,152,6};
    unsigned char bytes[16];SvOutput out=sv_protocol_output(wire,bytes,sizeof(bytes));
    assert(out.result==SV_OK&&out.size==sizeof(expected)&&!memcmp(bytes,expected,sizeof(expected)));
    sv_protocol_destroy(wire);
}
static void c025_item(SvApp *app,unsigned type,unsigned slot,unsigned tval,unsigned flags,const char *name)
{
    TiFrame frame={0};ti_byte(&frame,type);ti_byte(&frame,slot);
    ti_byte(&frame,1);ti_byte(&frame,0);ti_byte(&frame,20);
    ti_byte(&frame,0);ti_byte(&frame,1);ti_byte(&frame,tval);ti_byte(&frame,0);
    ti_byte(&frame,0);ti_byte(&frame,0);ti_byte(&frame,0);ti_byte(&frame,0);ti_byte(&frame,flags);
    ti_text(&frame,name);ti_receive(app,frame.bytes,frame.size,1);
}
static void c025_item_actions(void)
{
    for(unsigned rogue=0;rogue<2;++rogue) {
        char root[]="/tmp/sv-c025-core-XXXXXX";assert(mkdtemp(root));
        SvApp *app=ti_app();uint64_t generation=sv_app_view(app).generation;
        SvSettingsOptions options;sv_settings_options_defaults(&options);
        assert(sv_settings_option_set(&options,"rogue_like_commands",rogue));
        SvPreferences *prefs=sv_preferences_create(root,NULL,&options);assert(prefs);
        size_t cursor=0;assert(sv_app_keymap_preferences(app,prefs,&cursor,false)==SV_OK);
        assert(sv_app_set_input_preferences(app,generation,prefs)==SV_OK);
        unsigned char bytes[64];
        c025_item(app,30,'a',45,0,"Ring");
        c025_item(app,30,'b',45,1,"Directed ring");
        c025_item(app,31,'d',45,0,"Equipped ring");
        c025_item(app,30,'d',127,0,"Special");
        c025_item(app,30,'e',5,0,"Spike");

        c018_key(app,'A');
        assert(sv_app_item_selector_move(app,generation,1)==SV_OK);
        assert(sv_app_view(app).item_selector.focus_slot==0);
        assert(sv_app_item_selector_move(app,generation,-1)==SV_OK);
        assert(sv_app_view(app).item_selector.focus_slot==0);
        for(unsigned i=0;i<8;++i)assert(sv_app_item_selector_move(app,generation,1)==SV_OK);
        assert(sv_app_view(app).item_selector.focus_slot==4);
        assert(sv_app_item_selector_move(app,generation,1)==SV_OK);
        assert(sv_app_view(app).item_selector.focus_slot==4);
        c018_key(app,27);
        c018_key(app,'A');c018_key(app,27);
        assert(!ti_output(app,bytes,sizeof(bytes)));
        c018_key(app,'A');c018_key(app,'a');
        const unsigned char activate[]={93,0,0};
        assert(ti_output(app,bytes,sizeof(bytes))==sizeof(activate)&&!memcmp(bytes,activate,sizeof(activate)));
        c018_key(app,'A');c018_key(app,'b');
        assert(sv_app_view(app).direction.active);c018_key(app,27);
        assert(!sv_app_view(app).direction.sequence&&!ti_output(app,bytes,sizeof(bytes)));
        c018_key(app,'A');c018_key(app,'b');c018_key(app,'6');
        const unsigned char directed[]={127,0,1,6};
        assert(ti_output(app,bytes,sizeof(bytes))==sizeof(directed)&&!memcmp(bytes,directed,sizeof(directed)));
        c018_key(app,'A');c018_key(app,'b');
        uint64_t stale=sv_items_find(sv_app_items(app),1)->revision;
        c025_item(app,30,'b',45,1,"Changed ring");
        assert(!sv_app_view(app).direction.sequence&&!ti_output(app,bytes,sizeof(bytes)));
        assert(sv_app_item_action_at(app,generation,SV_ITEM_ACTION_ACTIVATE,1,stale,false)==SV_STALE);

        c018_key(app,'/');c018_key(app,'a');
        const unsigned char wield[]={88,0,0};
        assert(ti_output(app,bytes,sizeof(bytes))==sizeof(wield)&&!memcmp(bytes,wield,sizeof(wield)));
        uint64_t revision=sv_items_find(sv_app_items(app),27)->revision;
        assert(sv_app_item_action_at(app,generation,SV_ITEM_ACTION_USE_SELECTED,27,revision,false)==SV_OK);
        const unsigned char equipped[]={93,0,27};
        assert(ti_output(app,bytes,sizeof(bytes))==sizeof(equipped)&&!memcmp(bytes,equipped,sizeof(equipped)));
        c018_key(app,'/');c018_key(app,'d');
        assert(!ti_output(app,bytes,sizeof(bytes)));
        c018_key(app,'/');c018_key(app,'e');c018_key(app,'6');
        const unsigned char spike[]={152,6};
        assert(ti_output(app,bytes,sizeof(bytes))==sizeof(spike)&&!memcmp(bytes,spike,sizeof(spike)));
        assert(sv_app_tick_map(app,generation,20)==SV_OK&&!ti_output(app,bytes,sizeof(bytes)));
        close_app(app);sv_preferences_destroy(prefs);assert(!rmdir(root));
    }
    puts("C025 production items: PASS (keysets/activation/cancel/stale/Use priority/no-op/spike wire)");
}
static void c025_async_item_macro(void)
{
    char root[]="/tmp/sv-c025-macro-XXXXXX",user[256],file[288];assert(mkdtemp(root));
    snprintf(user,sizeof(user),"%s/user",root);assert(!mkdir(user,0700));
    snprintf(file,sizeof(file),"%s/item.prf",user);
    FILE *fixture=fopen(file,"w");
    /* b belongs to the delayed ITEM request; 6 must never become gameplay. */
    assert(fixture&&fputs("A:Aab6\nP:!\nA:/a6b6\nP:?\n",fixture)>=0);assert(!fclose(fixture));
    SvPreferences *prefs=sv_preferences_create(root,NULL,NULL);assert(prefs);
    SvPreferenceContext context=sv_preferences_default_context();
    assert(sv_preferences_load(prefs,SV_OPTION_SHARED,"item.prf",SV_PREF_EXPLICIT,&context).status==SV_PREF_CLEAN);
    SvApp *app=ti_app();uint64_t generation=sv_app_view(app).generation;
    assert(sv_app_set_input_preferences(app,generation,prefs)==SV_OK);
    c025_item(app,30,'a',45,0,"Ring");c025_item(app,30,'b',80,0,"Food");
    unsigned char bytes[32];const unsigned char activate[]={93,0,0},child[]={61,0,1};
    c018_key(app,'!');
    assert(ti_output(app,bytes,sizeof(bytes))==sizeof(activate)&&!memcmp(bytes,activate,sizeof(activate)));
    assert(sv_app_tick_map(app,generation,10)==SV_OK&&!ti_output(app,bytes,sizeof(bytes)));
    const unsigned char request[]={61,0};ti_receive(app,request,sizeof(request),1);
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_PICK);
    assert(sv_app_tick_map(app,generation,20)==SV_OK);
    assert(ti_output(app,bytes,sizeof(bytes))==sizeof(child)&&!memcmp(bytes,child,sizeof(child)));
    assert(sv_app_tick_map(app,generation,30)==SV_OK&&!ti_output(app,bytes,sizeof(bytes)));
    /* A fresh physical gesture replaces a no-child remainder without loss. */
    c018_key(app,'!');assert(ti_output(app,bytes,sizeof(bytes))==sizeof(activate));
    c018_key(app,'6');
    assert(ti_output(app,bytes,sizeof(bytes))==2&&bytes[0]==70&&bytes[1]==6);
    c018_key(app,'!');assert(ti_output(app,bytes,sizeof(bytes))==sizeof(activate));
    uint64_t revision=sv_items_find(sv_app_items(app),1)->revision;
    assert(sv_app_item_action_at(app,generation,SV_ITEM_ACTION_ACTIVATE,1,revision,false)==SV_OK);
    const unsigned char selected[]={93,0,1};
    assert(ti_output(app,bytes,sizeof(bytes))==sizeof(selected)&&!memcmp(bytes,selected,sizeof(selected)));
    ti_receive(app,request,sizeof(request),1);
    assert(sv_app_tick_map(app,generation,35)==SV_OK&&!ti_output(app,bytes,sizeof(bytes)));
    c018_key(app,27);
    c018_key(app,'!');assert(ti_output(app,bytes,sizeof(bytes))==sizeof(activate));
    const unsigned char abort=188;ti_receive(app,&abort,1,1);
    assert(sv_app_tick_map(app,generation,40)==SV_OK&&!ti_output(app,bytes,sizeof(bytes)));
    ti_receive(app,request,sizeof(request),1);
    assert(sv_app_tick_map(app,generation,50)==SV_OK&&!ti_output(app,bytes,sizeof(bytes)));
    c018_key(app,27);
    /* A semantic mouse ability entry replaces the no-child remainder too.
     * Cancel its own local direction through the semantic API, then a later
     * server ITEM must wait for new user input rather than consume old b. */
    packet(app,c023_choice_metadata(1,14,"Mouse ability","Use mouse ability"));
    packet(app,c023_choice_state(1,1000,14));
    c018_key(app,'!');assert(ti_output(app,bytes,sizeof(bytes))==sizeof(activate));
    assert(sv_app_use_ability(app,generation,14)==SV_OK&&
           sv_app_spells_view(app)->stage==SV_SPELL_DIRECTION);
    uint64_t local_direction=sv_app_view(app).direction.sequence;
    assert(local_direction&&sv_app_direction_action(app,generation,local_direction,SV_DIRECTION_CANCEL,0)==SV_OK);
    assert(sv_app_spells_view(app)->stage==SV_SPELL_CLOSED);
    ti_receive(app,request,sizeof(request),1);
    assert(sv_app_tick_map(app,generation,60)==SV_OK&&!ti_output(app,bytes,sizeof(bytes))&&
           sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_PICK);
    c018_key(app,27);
    /* Use -> generic C024 activation retains the same single async child. */
    Packet use_skill=c023_choice_metadata(1,14,"Book ability","Use book");
    use_skill.bytes[13]=111;packet(app,use_skill);
    packet(app,c023_choice_state(1,1000,14));
    c025_item(app,30,'a',111,0,"Ability book");
    c018_key(app,'?');
    const unsigned char skill_use[]={155,14,0,0,0,0,6,0,0,0,0};
    assert(ti_output(app,bytes,sizeof(bytes))==sizeof(skill_use)&&!memcmp(bytes,skill_use,sizeof(skill_use)));
    assert(sv_app_tick_map(app,generation,70)==SV_OK&&!ti_output(app,bytes,sizeof(bytes)));
    ti_receive(app,request,sizeof(request),1);
    assert(sv_app_tick_map(app,generation,80)==SV_OK);
    assert(ti_output(app,bytes,sizeof(bytes))==sizeof(child)&&!memcmp(bytes,child,sizeof(child)));
    assert(sv_app_tick_map(app,generation,90)==SV_OK&&!ti_output(app,bytes,sizeof(bytes)));
    close_app(app);sv_preferences_destroy(prefs);
    assert(!unlink(file)&&!rmdir(user)&&!rmdir(root));
    puts("C025 item macro: PASS (delayed child/once-only reply/no gameplay tail/new physical/abort)");
}
/* C026 adds caller coverage to this existing production app/native check. */
static void c026_text(SvNativeInput *input,SvApp *app,const char *text)
{
    SDL_Event event={.type=SDL_EVENT_TEXT_INPUT};event.text.text=text;
    assert(sv_native_input(input,app,&event));
    assert(input->last_result==SV_OK||input->last_result==SV_WAITING);
}
static void c026_control(SvNativeInput *input,SvApp *app,SDL_Keycode key,SDL_Scancode code)
{
    SDL_Event event={.type=SDL_EVENT_KEY_DOWN};
    event.key.key=key;event.key.scancode=code;event.key.mod=SDL_KMOD_CTRL;
    assert(sv_native_input(input,app,&event)&&input->last_result==SV_OK);
}
static void c026_wire(SvApp *app,const unsigned char *expected,size_t size)
{
    unsigned char bytes[SV_PROTOCOL_CAPACITY];
    size_t actual=ti_output(app,bytes,sizeof(bytes));
    if(actual!=size)fprintf(stderr,"C026 wire: got %zu bytes, expected %zu\n",actual,size);
    assert(actual==size);
    if(size)assert(!memcmp(bytes,expected,size));
}
static void c026_callers(void)
{
    for(unsigned rogue=0;rogue<2;++rogue) {
        SvApp *app=ti_app();uint64_t generation=sv_app_view(app).generation;
        SvSettingsOptions options;sv_settings_options_defaults(&options);
        assert(sv_settings_option_set(&options,"rogue_like_commands",rogue));
        SvPreferences *prefs=sv_preferences_create("/tmp",NULL,&options);assert(prefs);
        size_t cursor=0;assert(sv_app_keymap_preferences(app,prefs,&cursor,false)==SV_OK);
        assert(sv_app_set_input_preferences(app,generation,prefs)==SV_OK);
        SvNativeInput input;sv_native_input_begin(&input,app);input.map_entry_only=true;
        ti_item(app,30,'a',23,"Sword {@v1}");
        ti_item(app,31,'a',23,"Equipped sword {@v1}");
        /* Physical entries cover both keysets through the same gate as native-run. */
        for(unsigned action=0;action<3;++action) {
            if(action==0)c026_text(&input,app,rogue?"t":"f");
            else if(action==1&&rogue)c026_control(&input,app,SDLK_A,SDL_SCANCODE_A);
            else if(action==1)c026_text(&input,app,"j");
            else c026_control(&input,app,SDLK_S,SDL_SCANCODE_S);
            assert(sv_app_view(app).direction.active);
            c026_wire(app,NULL,0);c018_key(app,27);c026_wire(app,NULL,0);
            assert(!sv_app_view(app).direction.sequence);
            if(action==0)c026_text(&input,app,rogue?"t":"f");
            else if(action==1&&rogue)c026_control(&input,app,SDLK_A,SDL_SCANCODE_A);
            else if(action==1)c026_text(&input,app,"j");
            else c026_control(&input,app,SDLK_S,SDL_SCANCODE_S);
            c026_text(&input,app,"6");
            unsigned char expected[]={action==0?75:action==1?115:152,6};
            c026_wire(app,expected,sizeof(expected));
        }
        c026_text(&input,app,"_");c026_wire(app,(unsigned char[]){167},1);
        c026_text(&input,app,"p");c026_wire(app,(unsigned char[]){168},1);
        c026_text(&input,app,"V");c026_wire(app,(unsigned char[]){171},1);
        /* An empty learned list still exposes the two appended commands. */
        c026_text(&input,app,"m");
        assert(sv_app_view(app).skills.ability_count==2&&
            sv_app_view(app).skills.ability_ids[0]==SV_ABILITY_OPEN_MIND&&
            sv_app_view(app).skills.ability_ids[1]==SV_ABILITY_CLOAK);
        c026_text(&input,app,"a");c026_wire(app,(unsigned char[]){168},1);
        c026_text(&input,app,"m");c026_text(&input,app,"2");c018_key(app,13);
        c026_wire(app,(unsigned char[]){171},1);
        c026_text(&input,app,"m");c026_text(&input,app,"@");
        assert(sv_app_skills_text(app,generation,"open MIND")==SV_OK);c018_key(app,13);
        c026_wire(app,(unsigned char[]){168},1);
        c026_text(&input,app,"m");c018_key(app,27);c026_wire(app,NULL,0);
        c026_text(&input,app,"v");assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_PICK);
        c018_key(app,27);c026_wire(app,NULL,0);
        c026_text(&input,app,"v");c026_text(&input,app,"a");
        assert(sv_app_view(app).direction.active);c018_key(app,27);c026_wire(app,NULL,0);
        /* Matching inventory/equipment tags retain the inventory-first caller policy. */
        c026_text(&input,app,"v");c026_text(&input,app,"1");c026_text(&input,app,"6");
        c026_wire(app,(unsigned char[]){87,6,0,0},4);
        c026_text(&input,app,"v");c026_text(&input,app,"/");c026_text(&input,app,"a");
        c026_text(&input,app,"6");c026_wire(app,(unsigned char[]){87,6,0,24},4);
        /* NAME is its own child: Esc returns to picker, not gameplay. */
        c026_text(&input,app,"v");c026_text(&input,app,"@");c018_key(app,27);
        assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_PICK);
        c018_key(app,27);c026_wire(app,NULL,0);
        c026_text(&input,app,"v");c026_text(&input,app,"A");
        assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_VERIFY);
        c018_key(app,13);c026_wire(app,NULL,0);
        if(sv_app_view(app).item_selector.phase!=SV_ITEM_SELECT_CLOSED)c018_key(app,27);
        c026_text(&input,app,"v");c026_text(&input,app,"a");
        ti_item(app,30,'a',23,"Changed sword");
        assert(!sv_app_view(app).direction.sequence);c026_wire(app,NULL,0);
        /* A mapped direction survives raw bypass only for Spike. */
        c026_text(&input,app,"6");c026_wire(app,(unsigned char[]){70,6},2);
        c026_text(&input,app,"\\");c026_control(&input,app,SDLK_S,SDL_SCANCODE_S);
        c026_wire(app,(unsigned char[]){152,6},2);assert(!sv_app_view(app).direction.sequence);
        c026_text(&input,app,"6");c026_wire(app,(unsigned char[]){70,6},2);
        c026_text(&input,app,"\\");c026_text(&input,app,"f");
        assert(sv_app_view(app).direction.active);c018_key(app,27);c026_wire(app,NULL,0);
        /* Target effects are separate from a cancelled final combat intent. */
        c026_text(&input,app,rogue?"t":"f");c026_text(&input,app,"*");
        c026_wire(app,(unsigned char[]){90,0,0},3);c018_key(app,27);
        c026_wire(app,NULL,0);assert(!sv_app_view(app).direction.sequence);
        c026_text(&input,app,rogue?"t":"f");c026_text(&input,app,"+");
        c026_wire(app,(unsigned char[]){75,11},2);
        const unsigned char direction=60;ti_receive(app,&direction,1,1);
        assert(sv_app_view(app).direction.server);c018_key(app,27);c026_wire(app,NULL,0);
        close_app(app);sv_preferences_destroy(prefs);
    }
    puts("C026 production native callers: PASS (keysets/raw/seven intents/cancel/selector identity/preset/target child)");
}
static void c026_pointer_path(void)
{
    for(unsigned mode=0;mode<3;++mode) {
        bool throwing=mode==1;
        SvApp *app=ti_app();uint64_t gen=sv_app_view(app).generation;
        packet(app,row(1,false,false,6,'.',1,0,false));
        if(throwing) {ti_item(app,30,'a',23,"Sword");c018_key(app,'v');c018_key(app,'a');}
        else c018_key(app,'f');
        assert(sv_app_direction_cell(app,gen,sv_app_view(app).direction.sequence,8,5)==SV_OK);
        c026_wire(app,(unsigned char[]){90,0,0,90,0,128},6);
        const unsigned char manual[]={53,18,6,'[','<','d','i','r','>',']',0};
        ti_receive(app,manual,sizeof(manual),1);
        if(throwing) {
            unsigned char queued[SV_PROTOCOL_CAPACITY];size_t size=0;
            while(sv_app_send_ping(app,gen)==SV_OK)size+=15;
            assert(sv_app_tick_map(app,gen,0)==SV_OK);
            assert(ti_output(app,queued,sizeof(queued))==size); /* No partial path. */
        }
        assert(sv_app_tick_map(app,gen,1)==SV_OK);
        /* Distance must not add one network round trip per cursor cell. */
        c026_wire(app,(unsigned char[]){90,0,134,90,0,134,90,0,134},9);
        if(mode==2) {
            assert(sv_app_target_cell(app,gen,-1,-1,false)==SV_OK);
            assert(sv_app_target_cell(app,gen,9,5,true)==SV_WAITING);
        }
        unsigned char reply[sizeof(manual)];memcpy(reply,manual,sizeof(reply));
        reply[1]=19;ti_receive(app,reply,sizeof(reply),1);
        assert(sv_app_tick_map(app,gen,2)==SV_OK);c026_wire(app,NULL,0);
        assert(sv_app_target_action(app,gen,SV_TARGET_DIRECTION,4)==SV_WAITING);
        c026_wire(app,NULL,0); /* Keyboard cannot interleave with an admitted burst. */
        reply[1]=21;ti_receive(app,reply,sizeof(reply),1);
        assert(sv_app_tick_map(app,gen,3)==SV_OK);
        SvStep step=sv_app_step(app,8);assert(step.result==SV_OK||step.result==SV_WAITING);
        if(mode==2) {c026_wire(app,NULL,0);c018_key(app,27);c026_wire(app,NULL,0);}
        else if(throwing)c026_wire(app,(unsigned char[]){90,0,133,87,5,0,0},7);
        else c026_wire(app,(unsigned char[]){90,0,133,75,5},5);
        assert(!sv_app_view(app).direction.sequence);close_app(app);
    }
    puts("C026 mouse target path: PASS (one burst, final coordinate acknowledgment, fire/throw)");
}
static void c026_retention(void)
{
    SvApp *app=ti_app();uint64_t generation=sv_app_view(app).generation;
    unsigned char bytes[SV_PROTOCOL_CAPACITY];
    /* Local menu completion retains one command when output is full. */
    for(int local=0;local<2;++local){
        while(sv_app_raw_key(app,generation,'x')==SV_OK){}
        c018_key(app,'m');c018_key(app,local?'b':'a');
        assert(sv_app_view(app).skills.surface==SV_SKILLS_CLOSED&&sv_app_view(app).combat_pending);
        assert(ti_output(app,bytes,sizeof(bytes))==SV_PROTOCOL_CAPACITY);
        assert(sv_app_tick_map(app,generation,2*local+1)==SV_OK);
        c026_wire(app,(unsigned char[]){local?171:168},1);
        assert(sv_app_tick_map(app,generation,2*local+2)==SV_OK);c026_wire(app,NULL,0);
    }
    ti_item(app,30,'a',23,"Sword");
    while(sv_app_raw_key(app,generation,'x')==SV_OK){}
    c018_key(app,'v');c018_key(app,'a');
    c018_key(app,'6');
    assert(ti_output(app,bytes,sizeof(bytes))==SV_PROTOCOL_CAPACITY);
    assert(sv_app_tick_map(app,generation,10)==SV_OK);
    c026_wire(app,(unsigned char[]){87,6,0,0},4);
    assert(sv_app_tick_map(app,generation,20)==SV_OK);c026_wire(app,NULL,0);
    while(sv_app_raw_key(app,generation,'x')==SV_OK){}
    c018_key(app,'v');c018_key(app,'a');
    c018_key(app,'6');ti_item(app,30,'a',23,"Replacement while output is full");
    assert(ti_output(app,bytes,sizeof(bytes))==SV_PROTOCOL_CAPACITY);
    assert(sv_app_tick_map(app,generation,30)==SV_OK);c026_wire(app,NULL,0);
    /* A retained combat intent keeps ownership over the HUD Skills entry. */
    while(sv_app_raw_key(app,generation,'x')==SV_OK){}
    c018_key(app,'f');c018_key(app,'6');assert(sv_app_view(app).combat_pending);
    assert(sv_app_skills_open(app,generation,false)==SV_BUSY);
    SvAppView view=sv_app_view(app);
    SvHudPresentation hud={.valid=true,.generation=generation,.revision=view.hud.revision,
        .level_badge={0,0,100,100}};
    SDL_Event event={.type=SDL_EVENT_MOUSE_BUTTON_DOWN};
    event.button.button=SDL_BUTTON_LEFT;event.button.x=event.button.y=10;
    SvResult result=SV_INVALID;
    bool handled=sv_hud_action_event(&hud,app,NULL,&event,&result);
    assert((!handled||result==SV_BUSY)&&sv_app_view(app).skills.surface==SV_SKILLS_CLOSED);
    assert(ti_output(app,bytes,sizeof(bytes))==SV_PROTOCOL_CAPACITY);
    assert(sv_app_tick_map(app,generation,40)==SV_OK);
    c026_wire(app,(unsigned char[]){75,6},2);
    assert(!sv_app_view(app).combat_pending);
    assert(sv_hud_action_event(&hud,app,NULL,&event,&result)&&result==SV_OK);
    assert(sv_app_view(app).skills.surface==SV_SKILLS_TREE);
    assert(sv_app_skills_key(app,generation,27)==SV_OK);
    c018_key(app,'f');uint64_t sequence=sv_app_view(app).direction.sequence;
    assert(sequence&&sv_app_close(app)==SV_OK&&sv_app_open(app,current)==SV_OK);
    assert(sv_app_direction_action(app,generation,sequence,SV_DIRECTION_SELECT,6)==SV_STALE);
    c026_wire(app,NULL,0);close_app(app);
    /* A signed wire field is independently checked at its real serializer boundary. */
    SvProtocol *protocol=sv_protocol_create(current);assert(protocol);
    assert(sv_protocol_send_combat(protocol,SV_COMBAT_THROW,11,-1)==SV_OK);
    SvOutput out=sv_protocol_output(protocol,bytes,sizeof(bytes));
    assert(out.result==SV_OK&&out.size==4&&!memcmp(bytes,(unsigned char[]){87,11,255,255},4));
    assert(sv_protocol_send_combat(protocol,SV_COMBAT_THROW,6,32768)==SV_INVALID);
    assert(sv_protocol_send_combat(protocol,SV_COMBAT_FIRE,0,0)==SV_INVALID);
    assert(sv_protocol_output(protocol,bytes,sizeof(bytes)).result==SV_WAITING);
    sv_protocol_destroy(protocol);
    puts("C026 production retention: PASS (backpressure/once-only/stale item/generation/signed wire)");
}
static void c026_macros(void)
{
    char root[]="/tmp/sv-c026-macros-XXXXXX",user[256],file[288];assert(mkdtemp(root));
    snprintf(user,sizeof(user),"%s/user",root);assert(!mkdir(user,0700));
    snprintf(file,sizeof(file),"%s/combat.prf",user);
    FILE *fixture=fopen(file,"w");assert(fixture);
    assert(fputs("A:f6\nP:!\nA:va6\nP:?\nA:f\\e6\nP:%\nA:va6p\nP:&\nA:f6p\nP:#\n",fixture)>=0&&!fclose(fixture));
    SvPreferences *prefs=sv_preferences_create(root,NULL,NULL);assert(prefs);
    SvPreferenceContext context=sv_preferences_default_context();
    assert(sv_preferences_load(prefs,SV_OPTION_SHARED,"combat.prf",SV_PREF_EXPLICIT,&context).status==SV_PREF_CLEAN);
    SvApp *app=ti_app();uint64_t generation=sv_app_view(app).generation;
    assert(sv_app_set_input_preferences(app,generation,prefs)==SV_OK);ti_item(app,30,'a',23,"Sword");
    SvNativeInput input;sv_native_input_begin(&input,app);input.map_entry_only=true;
    c026_text(&input,app,"!");c026_wire(app,(unsigned char[]){75,6},2);
    c026_text(&input,app,"?");c026_wire(app,(unsigned char[]){87,6,0,0},4);
    c026_text(&input,app,"%");c026_wire(app,NULL,0);
    assert(!sv_app_view(app).direction.sequence);
    assert(sv_app_tick_map(app,generation,10)==SV_OK);c026_wire(app,NULL,0);
    /* A stale item while THROW waits for output also consumes its owned PRF tail. */
    while(sv_app_raw_key(app,generation,'x')==SV_OK){}
    c026_text(&input,app,"&");ti_item(app,30,'a',23,"Changed during retained macro");
    unsigned char bytes[SV_PROTOCOL_CAPACITY];
    assert(ti_output(app,bytes,sizeof(bytes))==SV_PROTOCOL_CAPACITY);
    assert(sv_app_tick_map(app,generation,20)==SV_OK);c026_wire(app,NULL,0);
    /* Location retirement consumes the retained Fire's PRF tail as well. */
    packet(app,location(4,0,"Bree"));
    while(sv_app_raw_key(app,generation,'x')==SV_OK){}
    c026_text(&input,app,"#");assert(sv_app_view(app).combat_pending);
    packet(app,location(4,-1,"*"));assert(!sv_app_view(app).combat_pending);
    assert(ti_output(app,bytes,sizeof(bytes))==SV_PROTOCOL_CAPACITY);
    assert(sv_app_tick_map(app,generation,30)==SV_OK);c026_wire(app,NULL,0);
    close_app(app);sv_preferences_destroy(prefs);
    assert(!unlink(file)&&!rmdir(user)&&!rmdir(root));
    puts("C026 production scoped macros: PASS (native admission/fire/throw/cancel tail)");
}
int main(void)
{
    c026_callers();c026_pointer_path();c026_retention();c026_macros();
    c025_dispatch();
    c025_item_actions();
    c025_async_item_macro();
    c023_choice_live_updates();
    c023_skills_ingress();
    hover_empty_map_cell();
    split_widths();rows_and_retention();ordered_controls();effects_backpressure();failure_and_reset();
    legacy_status_row_cleanup();
    temporary_social_receive_stubs();
    startup_batch_receivers();
    c021_item_ingress();
    c021_item_chat();
    c022_bulk_inscriptions();
    c022_use_and_split();
    c022_transfer_wire_versions();
    c022_bag_row_action();
    c022_drop_destroy_equip();
    puts("C022 production item actions: PASS (filters, charged tags, direction cancel, split, inspect, transfer wire versions)");
    sv_test_temporary_passive();
    sv_test_temporary_collections();
    sv_test_temporary_interactive();
    c017_abort_and_retry();
    sv_test_target();
    c019_direction_for_caller();
    c019_server_direction_lifecycle();
    puts("C019 production direction: PASS (caller/deferral/target/reply/cancel/reset)");
    c020_movement_input();
    c020_map_route();
    c020_route_terrain();
    c020_route_running();
    c020_route_open_run();
    puts("C020 production movement: PASS (walk/run/direction/route/cancel)");
    c020_adjacent_input();
    puts("C020 production adjacent actions: PASS (normal/rogue/direction/cancel/Bash reply)");
    c020_activity_input();
    c020_menu_search();
    c020_activity_status();
    puts("C020 production activity: PASS (normal/rogue/pickup/search/rest/macro/state/stun)");
    c020_stairs_input();
    c020_stairs_location();
    puts("C020 production stairs: PASS (direct/hybrid/owners/backpressure/location and map)");
    c020_command_interrupt();
    puts("C020 production command interrupt: PASS (version/bindings/once-only retry/relog)");
    temporary_effects_and_surfaces();
    item_document_dismissal();
    puts("C013 production map ingress: PASS (width/RLE/two-mask/atomic/order/backpressure/reset)");
    return 0;
}
