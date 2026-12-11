/* Included by the existing map-ingress core. Wire fixtures are independent of
 * the decoder and traverse the actual SvProtocol path after integration. */
#include "protocol/temporary-collections.h"
typedef struct { unsigned char data[1024];size_t size; } TcPacket;
static void tc_byte(TcPacket *p,unsigned value)
{ assert(p->size<sizeof(p->data));p->data[p->size++]=(unsigned char)value; }
static void tc_word(TcPacket *p,uint32_t value,unsigned count)
{ for(unsigned i=count;i;i--)tc_byte(p,value>>((i-1)*8)); }
static void tc_zeros(TcPacket *p,unsigned count)
{ while(count--)tc_byte(p,0); }
static void tc_string(TcPacket *p,const char *value)
{ do {tc_byte(p,(unsigned char)*value);}while(*value++); }
static TcPacket tc_fixture(unsigned type,unsigned layout)
{
    TcPacket p={0};tc_byte(&p,type);
    switch(type) {
    case 50:case 108:break;
    case 51:case 181:
        tc_zeros(&p,10);tc_string(&p,"Book");tc_zeros(&p,layout==0?6:4);
        if(type==181)tc_zeros(&p,layout<2?18:9);
        else if(layout<2)tc_string(&p,"powers");
        break;
    case 52:
        tc_word(&p,1,2);tc_string(&p,"Store");tc_string(&p,"Owner");
        tc_zeros(&p,layout<2?9:layout==2?8:6);break;
    case 62:tc_word(&p,1234,4);break;
    case 64:tc_zeros(&p,layout<2?9:5);tc_string(&p,"Line");break;
    case 157:if(layout<2)tc_string(&p,"-death");break;
    case 158:
        tc_zeros(&p,5);tc_string(&p,"Action");tc_zeros(&p,layout==0?10:layout==1?6:5);break;
    case 189:tc_zeros(&p,3);tc_string(&p,"Text");break;
    case 190:tc_zeros(&p,4);break;
    case 191:tc_zeros(&p,2);break;
    case 196:tc_zeros(&p,5);tc_string(&p,"Guide");break;
    case 198:case 206:tc_zeros(&p,4);break;
    case 217:tc_zeros(&p,8);break;
    default:assert(0);
    }
    return p;
}
static void tc_splits(TcPacket frame,const int version[6],unsigned graphics,unsigned width)
{
    SvStartupPrefixConfig cfg={0};memcpy(cfg.version,version,sizeof(cfg.version));
    cfg.graphics=graphics;cfg.char_transfer_bytes=width;
    for(size_t split=0;split<frame.size;split++) {
        SvTemporaryCollections state={0},before=state;
        SvTemporaryUpdate update={.kind=SV_TEMP_WARNING,.value=123};
        size_t consumed=99;
        assert(sv_temporary_collections_decode(&state,&cfg,frame.data,split,&update,&consumed)==SV_WAITING);
        assert(consumed==0 && !memcmp(&state,&before,sizeof(state)) &&
            update.kind==SV_TEMP_WARNING && update.value==123);
        SvProtocol *p=sv_protocol_create(version);assert(p);
        SvMapDecodeConfig map={graphics,width,44,0};assert(sv_protocol_configure_map(p,&map)==SV_OK);
        SvChange change;
        assert(sv_protocol_supports_configured_packet(p,frame.data[0]));
        assert(sv_protocol_receive(p,frame.data,split)==SV_OK);
        assert(sv_protocol_next(p,&change)==SV_WAITING);
        assert(sv_protocol_pending(p)==split);
        assert(sv_protocol_receive(p,frame.data+split,frame.size-split)==SV_OK);
        const unsigned char end=11;assert(sv_protocol_receive(p,&end,1)==SV_OK);
        assert(sv_protocol_next(p,&change)==SV_OK && sv_protocol_pending(p)==1);
        assert(sv_protocol_next(p,&change)==SV_OK && sv_protocol_pending(p)==0);
        sv_protocol_destroy(p);
    }
}
static void tc_playerlist_stream(void)
{
    const int version[6]={4,9,4,0,0,0};
    SvProtocol *p=sv_protocol_create(version);assert(p);
    SvMapDecodeConfig map={1,1,44,0};assert(sv_protocol_configure_map(p,&map)==SV_OK);
    unsigned char stream[4096];size_t size=0;
    stream[size++]=198;stream[size++]=0;stream[size++]=0;stream[size++]=0;stream[size++]=1;
    for(unsigned i=0;i<300;i++) {
        /* Embedded FILE/QUIT-looking bytes are fields inside the collection. */
        stream[size++]=i%2?14:3;stream[size++]='n';stream[size++]=0;
        stream[size++]='i';stream[size++]='n';stream[size++]='f';stream[size++]='o';stream[size++]=0;
    }
    stream[size++]=0;stream[size++]=0;stream[size++]=11;
    size_t processed=0;
    for(size_t at=0;at<size;) {
        size_t n=size-at;if(n>97)n=97;
        assert(sv_protocol_receive(p,stream+at,n)==SV_OK);at+=n;
        for(;;) {
            SvChange change;SvResult result=sv_protocol_next(p,&change);
            if(result==SV_WAITING)break;
            assert(result==SV_OK);processed++;
        }
        if(at<size)assert(!sv_protocol_at_packet_boundary(p));
    }
    assert(processed==303 && !sv_protocol_pending(p) && sv_protocol_at_packet_boundary(p));
    sv_protocol_destroy(p);
    /* Direct mode2/3 frames and malformed limits exercise the same reader. */
    SvStartupPrefixConfig cfg={{4,9,4,0,0,0},1,1};SvTemporaryCollections state={0};
    SvTemporaryUpdate update;size_t used;
    TcPacket item={0};tc_byte(&item,198);tc_word(&item,2,4);tc_string(&item,"Name");tc_string(&item,"Info");
    tc_splits(item,version,1,1);
    item.size=0;tc_byte(&item,198);tc_word(&item,3,4);tc_string(&item,"Name");tc_splits(item,version,1,1);
    item.data[4]=4;
    assert(sv_temporary_collections_decode(&state,&cfg,item.data,item.size,&update,&used)==SV_DECODE_ERROR);
    item.size=0;tc_byte(&item,198);tc_word(&item,1,4);
    assert(sv_temporary_collections_decode(&state,&cfg,item.data,item.size,&update,&used)==SV_OK && state.playerlist_active);
    unsigned char overlong[80];memset(overlong,'a',sizeof(overlong));
    assert(sv_temporary_collections_decode(&state,&cfg,overlong,sizeof(overlong),&update,&used)==SV_DECODE_ERROR && !used);
    memset(&state,0,sizeof(state));assert(sv_temporary_collections_at_boundary(&state));
}
static void sv_test_temporary_collections(void)
{
    const int modern[6]={4,9,4,0,0,0};
    const unsigned types[]={50,51,52,62,64,108,157,158,181,189,190,191,196,198,206,217};
    for(size_t i=0;i<sizeof(types)/sizeof(types[0]);i++)tc_splits(tc_fixture(types[i],0),modern,1,1);
    const int previous[6]={4,9,2,1,0,1},early[6]={4,4,2,0,0,0};
    tc_splits(tc_fixture(51,1),previous,0,1);tc_splits(tc_fixture(181,1),previous,0,1);
    tc_splits(tc_fixture(158,1),previous,0,1);
    tc_splits(tc_fixture(51,2),early,0,1);tc_splits(tc_fixture(181,2),early,0,1);
    tc_splits(tc_fixture(52,3),early,0,1);tc_splits(tc_fixture(64,2),early,0,1);
    tc_splits(tc_fixture(157,2),early,0,1);
    tc_splits(tc_fixture(158,2),early,0,1);
    tc_playerlist_stream();
}
