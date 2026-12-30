#include "protocol/overview.h"
#define CLIENT_SIDE
#include "../../../common/pack.h"
#include <string.h>

static int compare(const int *a,const int *b)
{
    for(unsigned i=0;i<6;++i)if(a[i]!=b[i])return a[i]>b[i]?1:-1;
    return 0;
}
static int short_value(const unsigned char *p)
{
    unsigned n=(unsigned)p[0]<<8|p[1];
    return n<32768?(int)n:(int)n-65536;
}
bool sv_overview_packet_supported(unsigned char type)
{return type==PKT_MINI_MAP || type==PKT_MINI_MAP_POS;}
SvResult sv_overview_decode(const int version[6],const SvMapDecodeConfig *config,
    const void *data,size_t size,SvOverviewUpdate *out,size_t *consumed)
{
    if(!version || !sv_map_decode_config_valid(config) || !out || !consumed ||
       (size&&!data))return SV_INVALID;
    if(!size)return SV_WAITING;
    const unsigned char *b=data;
    if(!sv_overview_packet_supported(b[0]))return SV_INVALID;
    SvOverviewUpdate u={0};size_t used;
    if(b[0]==PKT_MINI_MAP_POS) {
        const int unicode[]={4,8,1,0,0,0},offset[]={4,8,1,2,0,0};
        bool wide=compare(version,unicode)>=0,has_offset=compare(version,offset)>=0;
        used=1+4+(has_offset?2u:0u)+1+(wide?4u:1u);
        if(size<used)return SV_WAITING;
        u.kind=SV_OVERVIEW_MARKER;
        u.marker.x=short_value(b+1);u.marker.y=short_value(b+3);
        size_t at=5;
        if(has_offset){u.marker.y_offset=short_value(b+at);at+=2;}
        u.marker.attribute=b[at++];
        for(unsigned i=0;i<(wide?4u:1u);++i)u.marker.glyph=u.marker.glyph<<8|b[at++];
        u.marker.received=true;
        u.marker.available=u.marker.x>=0;
    } else {
        if(size<3)return SV_WAITING;
        u.row=short_value(b+1);
        if(u.row==-1){u.kind=SV_OVERVIEW_TRAILER;used=3;}
        else {
            if(u.row<0 || u.row>=SV_OVERVIEW_BIG_ROWS)return SV_DECODE_ERROR;
            /* Exactly the production LINE_INFO grammar, with a separate semantic
             * destination. Its maximal legal row is 963 bytes (80*12 + header). */
            unsigned char row[963];size_t n=size<sizeof(row)?size:sizeof(row);
            memcpy(row,b,n);row[0]=PKT_LINE_INFO;
            SvMapUpdate decoded;
            SvResult result=sv_map_decode(version,config,row,n,&decoded,&used);
            if(result!=SV_OK)return result;
            u.kind=SV_OVERVIEW_ROW;u.two_mask=decoded.two_mask;
            u.solid_glyph=decoded.solid_glyph;
            memcpy(u.cells,decoded.cells,sizeof(u.cells));
        }
    }
    *out=u;*consumed=used;return SV_OK;
}
