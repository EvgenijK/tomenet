#include "app.h"
#include "protocol/protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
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
    case 30:case 31:fixed=13;strings=1;break;
    case 204:fixed=14;strings=1;break;
    case 135:fixed=2;break;
    default:assert(false);
    }
    for(unsigned i=0;i<fixed;++i)byte(&p,0);
    for(unsigned i=0;i<strings;++i){byte(&p,'x');byte(&p,0);}
    return p;
}
static void startup_batch_receivers(void)
{
    const int version[]={4,9,3,0,2,0};
    const unsigned types[]={65,154,160,57,173,139,133,176,29,148,149,183,30,31,204,135};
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
    /* AUTOINSCRIBE old byte slot versus modern signed-short slot. */
    SvApp *a=open_map(current,1,0,22);const unsigned char old_slot[]={135,255,END};
    feed(a,old_slot,sizeof(old_slot),2);close_app(a);

    a=open_map(version,2,1,44);uint64_t g=sv_app_view(a).generation;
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
#include "temporary-passive.inc"
#include "temporary-collections.inc"
#include "temporary-interactive.inc"
#include "input/native-input.h"
static void temporary_effects_and_surfaces(void)
{
    SvApp *a=ti_app();uint64_t generation=sv_app_view(a).generation;
    unsigned char output[2048];
    const unsigned char page=161,warning=192,macro=219;
    assert(sv_app_set_paging(a,false)==SV_OK);
    ti_receive(a,&page,1,1);assert(!sv_app_view(a).messages.count);
    ti_receive(a,&warning,1,1);assert(sv_app_view(a).messages.count==1);
    assert(sv_app_set_paging(a,true)==SV_OK);
    ti_receive(a,&page,1,1);assert(sv_app_view(a).messages.count==2);
    const unsigned char account[]={179,255,254};
    ti_receive(a,account,sizeof(account),1);
    assert(sv_app_view(a).temporary_data.account_available &&
        sv_app_view(a).temporary_data.account_flags==-2);
    TiFrame item=ti_request(61);ti_receive(a,item.bytes,item.size,1);
    uint64_t request=sv_app_view(a).request.sequence;
    ti_receive(a,&macro,1,1);
    assert(sv_app_view(a).temporary_data.macro_failure_sequence==1 &&
        sv_app_view(a).request.pending && sv_app_view(a).request.sequence==request);
    assert(ti_output(a,output,sizeof(output))==0);
    assert(sv_app_key(a,generation,request,27)==SV_OK);
    TcPacket store=tc_fixture(52,0),offer=tc_fixture(62,0);
    ti_receive(a,store.data,store.size,1);
    uint64_t store_sequence=sv_app_view(a).temporary.store_sequence;
    ti_receive(a,offer.data,offer.size,1);
    assert(sv_app_view(a).temporary.sell_pending && !ti_output(a,output,sizeof(output)));
    const unsigned char escape=27;
    const unsigned char nested_document=50;ti_receive(a,&nested_document,1,1);
    assert(sv_app_physical(a,generation,&escape,1)==SV_OK);
    assert(!sv_app_view(a).temporary.document_open && sv_app_view(a).temporary.sell_pending);
    assert(ti_output(a,output,sizeof(output))==7 && output[0]==64);
    assert(sv_app_physical(a,generation,&escape,1)==SV_OK);
    assert(sv_app_view(a).temporary.store_open && !sv_app_view(a).temporary.sell_pending);
    assert(!ti_output(a,output,sizeof(output))); /* Refusal is not STORE_CONFIRM. */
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
    ti_receive(a,store.data,store.size,1);
    assert(sv_app_view(a).temporary.store_sequence!=store_sequence);
    assert(sv_app_close_temporary(a,generation,store_sequence,false)==SV_STALE);
    const unsigned char server_leave=108;ti_receive(a,&server_leave,1,1);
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
    const unsigned char document=50;ti_receive(a,&document,1,1);
    uint64_t document_sequence=sv_app_view(a).temporary.document_sequence;
    assert(!ti_output(a,output,sizeof(output)));
    assert(sv_app_close_temporary(a,generation,document_sequence,true)==SV_OK);
    const unsigned char close_document[]={64,0,0,0,0,0,0};
    assert(ti_output(a,output,sizeof(output))==sizeof(close_document) &&
        !memcmp(output,close_document,sizeof(close_document)));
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
    /* Selectors share storage but are outside legacy request_pending. */
    SvApp *a=ti_app();TiFrame f=ti_request(61);ti_receive(a,f.bytes,f.size,1);
    SvAppView v=sv_app_view(a);ti_receive(a,&abort,1,1);
    assert(sv_app_view(a).request.pending&&!sv_app_view(a).request.aborted);
    assert(sv_app_key(a,v.generation,v.request.sequence,27)==SV_OK);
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
static void c019_direction_for_caller(void)
{
    SvApp *app = ti_app();
    uint64_t generation = sv_app_view(app).generation, sequence;
    SvDirectionResult direction;
    assert(sv_app_begin_direction(app, generation, 4, &sequence) == SV_OK);
    assert(!sv_app_view(app).direction.active);
    assert(sv_app_take_direction(app, generation, sequence, &direction) == SV_OK);
    assert(!direction.cancelled && direction.direction == 4);
    assert(sv_app_take_direction(app, generation, sequence, &direction) != SV_OK);

    static const struct { unsigned char key; int direction; } cases[] = {
        {'6', 6}, {'5', 5}, {'-', 10}, {'+', 11}, {27, 0}, {'!', 0}
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        assert(sv_app_begin_direction(app, generation, 0, &sequence) == SV_OK);
        assert(sv_app_view(app).direction.active);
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
int main(void)
{
    hover_empty_map_cell();
    split_widths();rows_and_retention();ordered_controls();effects_backpressure();failure_and_reset();
    legacy_status_row_cleanup();
    temporary_social_receive_stubs();
    startup_batch_receivers();
    sv_test_temporary_passive();
    sv_test_temporary_collections();
    sv_test_temporary_interactive();
    c017_abort_and_retry();
    sv_test_target();
    c019_direction_for_caller();
    c019_server_direction_lifecycle();
    puts("C019 production direction: PASS (caller/deferral/target/reply/cancel/reset)");
    temporary_effects_and_surfaces();
    puts("C013 production map ingress: PASS (width/RLE/two-mask/atomic/order/backpressure/reset)");
    return 0;
}
