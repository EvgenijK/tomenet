#include "protocol/protocol.h"
#include "protocol/overview.h"
#include "ui/overview.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Independent wire fixtures, always decoded by the production protocol and
 * committed through SvSession. No SDL, server, or test-only behavior owner. */
enum { MINI=55, POSITION=134, END=11 };
static const int modern[6]={4,9,4,0,0,0};
typedef struct { unsigned char bytes[1024];size_t size; } Packet;
typedef struct { SvProtocol *protocol;SvSession *session;SvOverview *overview; } Owner;
static void byte(Packet *p,unsigned n)
{assert(p->size<sizeof(p->bytes));p->bytes[p->size++]=(unsigned char)n;}
static void word(Packet *p,uint32_t n,unsigned width)
{for(unsigned i=width;i;i--)byte(p,n>>((i-1)*8));}
static Packet row(unsigned width,bool dual,bool old,int y,bool maximal)
{
    Packet p={0};byte(&p,MINI);word(&p,(uint16_t)y,2);
    for(unsigned x=0;x<80;) {
        unsigned repeat=maximal?1:80;
        word(&p,width==1?'.':0x12345678,width);byte(&p,old?0x45:255);
        if(dual){word(&p,',',width);byte(&p,3);}
        if(!old)byte(&p,5);
        byte(&p,repeat);x+=repeat;
    }
    return p;
}
static Packet marker(unsigned layout,int x)
{
    Packet p={0};byte(&p,POSITION);word(&p,(uint16_t)x,2);word(&p,3,2);
    if(layout==2)word(&p,(uint16_t)-9,2);
    byte(&p,12);word(&p,layout?0x12345678:'@',layout?4:1);return p;
}
static Owner owner(const int version[6],unsigned width,unsigned graphics,int rows)
{
    Owner o={sv_protocol_create(version),sv_session_create(),NULL};
    assert(o.protocol && o.session);
    SvMapDecodeConfig config={graphics,width,rows,0x123456};
    assert(sv_protocol_configure_map(o.protocol,&config)==SV_OK);
    assert(sv_session_configure_map(o.session,7,rows,version)==SV_OK);
    o.overview=sv_session_overview(o.session);assert(o.overview);return o;
}
static void destroy(Owner o)
{sv_protocol_destroy(o.protocol);sv_session_destroy(o.session);}
static void begin(Owner o,unsigned mode,bool world,int rows)
{
    assert(sv_overview_can_request(o.overview,7)==SV_OK);
    assert(sv_protocol_send_map(o.protocol,(uint8_t)mode)==SV_OK);
    sv_overview_request_sent(o.overview,7,mode,world,rows);
    unsigned char output[2];SvOutput sent=sv_protocol_output(o.protocol,output,sizeof(output));
    assert(sent.result==SV_OK && sent.size==2 && output[0]==99 && output[1]==mode);
}
static void packet(Owner o,Packet p)
{
    assert(sv_protocol_receive(o.protocol,p.bytes,p.size)==SV_OK);
    SvChange change;
    assert(sv_protocol_next(o.protocol,&change)==SV_OK);
    assert(change.kind==SV_CHANGE_OVERVIEW);
    assert(sv_session_apply(o.session,&change).result==SV_OK);
    assert(!sv_protocol_pending(o.protocol));
}
static void rows(Owner o,unsigned width,bool dual,bool old,int first,int after)
{for(int y=first;y<after;y++)packet(o,row(width,dual,old,y,false));}
static void split_rows_and_versions(void)
{
    for(unsigned width=1;width<=4;++width)for(unsigned dual=0;dual<2;++dual) {
        Packet p=row(width,dual,false,0,false);
        for(size_t split=0;split<p.size;++split) {
            Owner o=owner(modern,width,dual?2:0,44);begin(o,0,false,24);
            uint64_t revision=sv_overview_view(o.overview)->revision;
            uint64_t main_revision=sv_map_revision(sv_session_map(o.session));
            assert(sv_protocol_receive(o.protocol,p.bytes,split)==SV_OK);
            SvChange change;
            assert(sv_protocol_next(o.protocol,&change)==SV_WAITING);
            assert(sv_protocol_pending(o.protocol)==split);
            assert(sv_overview_view(o.overview)->revision==revision);
            assert(sv_protocol_receive(o.protocol,p.bytes+split,p.size-split)==SV_OK);
            const unsigned char end=END;
            assert(sv_protocol_receive(o.protocol,&end,1)==SV_OK);
            assert(sv_protocol_next(o.protocol,&change)==SV_OK && change.kind==SV_CHANGE_OVERVIEW);
            assert(sv_session_apply(o.session,&change).result==SV_OK);
            assert(sv_protocol_pending(o.protocol)==1);
            assert(sv_protocol_next(o.protocol,&change)==SV_OK && change.kind==SV_CHANGE_NOOP);
            assert(!sv_overview_view(o.overview)->ready && !sv_overview_cell(o.overview,0,0));
            rows(o,width,dual,false,1,24);
            const SvOverviewView *v=sv_overview_view(o.overview);
            assert(v->ready && !v->receiving && v->received_rows==24 && !v->marker.received);
            const SvMapCell *cell=sv_overview_cell(o.overview,0,0);assert(cell);
            uint32_t expected=width==1?'.':width==2?0x5678:width==3?0x345678:0x12345678;
            assert(cell->foreground.glyph==expected && cell->foreground.attribute==5);
            assert(cell->terrain.present==(bool)dual);
            if(dual)assert(cell->terrain.glyph==',');
            assert(sv_map_revision(sv_session_map(o.session))==main_revision);
            destroy(o);
        }
    }
    const int old[6]={4,4,3,0,0,5};Owner o=owner(old,4,2,44);
    begin(o,0,false,24);rows(o,1,false,true,0,24);
    assert(sv_overview_view(o.overview)->ready);
    assert(sv_overview_cell(o.overview,0,0)->foreground.attribute==5);destroy(o);
}
static void marker_layouts(void)
{
    const int versions[3][6]={{4,7,1,0,0,0},{4,8,1,0,0,0},{4,8,1,2,0,0}};
    for(unsigned layout=0;layout<3;++layout) {
        Packet p=marker(layout,15);
        for(size_t split=0;split<p.size;++split) {
            Owner o=owner(versions[layout],1,0,22);begin(o,1,true,24);
            const uint64_t revision=sv_overview_view(o.overview)->revision;
            assert(sv_protocol_receive(o.protocol,p.bytes,split)==SV_OK);
            SvChange change;assert(sv_protocol_next(o.protocol,&change)==SV_WAITING);
            assert(sv_overview_view(o.overview)->revision==revision);
            Packet tail={0};memcpy(tail.bytes,p.bytes+split,p.size-split);tail.size=p.size-split;
            packet(o,tail);
            const SvOverviewView *v=sv_overview_view(o.overview);
            assert(v->marker.received && v->marker.available && v->marker.x==15 &&
                v->marker.y==3 && v->marker.attribute==12 && v->marker_revision==1);
            assert(v->marker.glyph==(layout?0x12345678:'@'));
            assert(v->marker.y_offset==(layout==2?-9:0));
            packet(o,marker(layout,-1));v=sv_overview_view(o.overview);
            assert(v->marker.received && !v->marker.available && v->marker_revision==2);
            destroy(o);
        }
    }
}
static void completion_drain_and_errors(void)
{
    Owner o=owner(modern,4,2,44);begin(o,1,true,46);
    Packet p=row(4,true,false,0,true);assert(p.size==963);
    assert(sv_protocol_receive(o.protocol,p.bytes,p.size-1)==SV_OK);
    SvChange change;assert(sv_protocol_next(o.protocol,&change)==SV_WAITING);
    assert(sv_overview_view(o.overview)->received_rows==0);
    Packet tail={0};byte(&tail,p.bytes[p.size-1]);packet(o,tail);
    rows(o,4,true,false,1,5);
    sv_overview_close(o.overview,7);
    assert(sv_overview_can_request(o.overview,7)==SV_BUSY);
    assert(!sv_overview_view(o.overview)->open && !sv_overview_cell(o.overview,0,0));
    rows(o,4,true,false,5,46);
    assert(!sv_overview_view(o.overview)->open && !sv_overview_view(o.overview)->ready);
    begin(o,0,false,24);
    uint64_t revision=sv_overview_view(o.overview)->revision;
    Packet trailer={0};byte(&trailer,MINI);word(&trailer,65535,2);
    packet(o,trailer);
    assert(sv_overview_view(o.overview)->revision==revision &&
        sv_overview_view(o.overview)->received_rows==0 && sv_overview_view(o.overview)->receiving);
    rows(o,4,true,false,0,24);assert(sv_overview_view(o.overview)->ready);
    revision=sv_overview_view(o.overview)->revision;
    packet(o,trailer);assert(sv_overview_view(o.overview)->revision==revision);
    packet(o,marker(2,20));assert(sv_overview_view(o.overview)->marker_revision==1);
    sv_overview_close(o.overview,7);revision=sv_overview_view(o.overview)->revision;
    packet(o,marker(2,30));assert(sv_overview_view(o.overview)->revision==revision);
    assert(sv_overview_can_request(o.overview,8)==SV_STALE);
    SvOverviewUpdate stale={.kind=SV_OVERVIEW_MARKER};
    assert(sv_overview_apply(o.overview,8,&stale)==SV_STALE);
    begin(o,1,true,46);
    Packet wrong=row(4,true,false,2,false);
    assert(sv_protocol_receive(o.protocol,wrong.bytes,wrong.size)==SV_OK);
    assert(sv_protocol_next(o.protocol,&change)==SV_OK);
    revision=sv_overview_view(o.overview)->revision;
    assert(sv_session_apply(o.session,&change).result==SV_DECODE_ERROR);
    assert(sv_overview_view(o.overview)->revision==revision);
    destroy(o);
    /* Invalid RLE cannot mutate the session or consume a partial packet. */
    o=owner(modern,1,0,22);begin(o,0,false,24);p=row(1,false,false,0,false);
    p.bytes[p.size-1]=81;
    assert(sv_protocol_receive(o.protocol,p.bytes,p.size)==SV_OK);
    assert(sv_protocol_next(o.protocol,&change)==SV_DECODE_ERROR);
    assert(sv_overview_view(o.overview)->received_rows==0);
    destroy(o);
}
static void output_pressure(void)
{
    Owner o=owner(modern,1,0,22);
    for(unsigned i=0;i<SV_PROTOCOL_CAPACITY/2;++i)assert(sv_protocol_send_locate(o.protocol,5)==SV_OK);
    assert(sv_protocol_send_map(o.protocol,1)==SV_BACKPRESSURE);
    assert(sv_protocol_send_locate(o.protocol,0)==SV_BACKPRESSURE);
    unsigned char output[SV_PROTOCOL_CAPACITY];SvOutput sent=sv_protocol_output(o.protocol,output,sizeof(output));
    assert(sent.result==SV_OK && sent.size==sizeof(output));
    for(unsigned i=0;i<sizeof(output);i+=2)assert(output[i]==98 && output[i+1]==5);
    assert(sv_protocol_send_locate(o.protocol,0)==SV_OK);
    assert(sv_protocol_send_map(o.protocol,1)==SV_OK);
    sent=sv_protocol_output(o.protocol,output,sizeof(output));
    assert(sent.result==SV_OK && sent.size==4 && output[0]==98 && output[1]==0 && output[2]==99 && output[3]==1);
    destroy(o);
}
static void zero_background_and_foreground(void)
{
    Owner o=owner(modern,4,2,44);begin(o,0,false,24);
    for(unsigned y=0;y<2;++y) {
        Packet p={0};byte(&p,MINI);word(&p,y,2);
        word(&p,y?0:'.',4);byte(&p,255);
        word(&p,y?',':0,4);byte(&p,3);byte(&p,5);byte(&p,80);
        packet(o,p);
    }
    rows(o,4,true,false,2,24);
    for(int x=0;x<80;++x) {
        const SvMapCell *solid=sv_overview_cell(o.overview,x,0);
        assert(solid->foreground.present && solid->foreground.glyph=='.');
        assert(solid->terrain.present && solid->terrain.glyph==0x123456 && solid->terrain.attribute==3);
        const SvMapCell *skip=sv_overview_cell(o.overview,x,1);
        assert(!skip->foreground.present && !skip->terrain.present);
    }
    destroy(o);
}
static void world_information(void)
{
    Owner o=owner(modern,1,0,44);begin(o,1,true,46);
    SvHud hud={.generation=7,.available=UINT64_C(1)<<SV_HUD_DEPTH};
    packet(o,marker(2,40));
    assert(!sv_overview_information(sv_overview_view(o.overview),&hud).current_sector_available);
    rows(o,1,false,false,0,46); /* No optional trailer is sent. */
    SvOverviewInformation info=sv_overview_information(sv_overview_view(o.overview),&hud);
    assert(info.current_sector_available&&info.full_key&&info.x==0&&info.y==0);
    hud.depth.x=32;hud.depth.y=17;
    info=sv_overview_information(sv_overview_view(o.overview),&hud);
    assert(info.current_sector_available&&info.x==32&&info.y==17);
    hud.available=0;assert(!sv_overview_information(sv_overview_view(o.overview),&hud).full_key);
    hud.available=UINT64_C(1)<<SV_HUD_DEPTH;hud.generation=8;
    assert(!sv_overview_information(sv_overview_view(o.overview),&hud).current_sector_available);
    hud.generation=7;packet(o,marker(2,-1));
    assert(sv_overview_view(o.overview)->ready);
    assert(!sv_overview_information(sv_overview_view(o.overview),&hud).current_sector_available);
    begin(o,1,true,24);rows(o,1,false,false,0,24);
    assert(!sv_overview_information(sv_overview_view(o.overview),&hud).current_sector_available);
    packet(o,marker(2,40));info=sv_overview_information(sv_overview_view(o.overview),&hud);
    assert(info.current_sector_available&&!info.full_key);
    sv_overview_close(o.overview,7);
    assert(!sv_overview_information(sv_overview_view(o.overview),&hud).current_sector_available);
    begin(o,0,false,24);packet(o,marker(2,40));rows(o,1,false,false,0,24);
    assert(!sv_overview_information(sv_overview_view(o.overview),&hud).current_sector_available);
    destroy(o);
}
int main(void)
{
    split_rows_and_versions();marker_layouts();completion_drain_and_errors();output_pressure();
    zero_background_and_foreground();world_information();
    puts("C015 production overview decode/model: PASS");return 0;
}
