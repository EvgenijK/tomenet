#include "protocol/map-update.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "../../../common/pack.h"
#include <string.h>

static int compare(const int *a,const int *b)
{
    for(unsigned i=0;i<6;i++)if(a[i]!=b[i])return a[i]>b[i]?1:-1;
    return 0;
}
bool sv_map_decode_config_valid(const SvMapDecodeConfig *c)
{ return c && c->graphics<=2 && c->char_transfer_bytes<=4 &&
    (c->rows==SV_MAP_NORMAL_ROWS || c->rows==SV_MAP_BIG_ROWS); }
bool sv_map_packet_supported(unsigned char type)
{ return type==PKT_CHAR || type==PKT_CHAR_DIRECT || type==PKT_LINE_INFO; }
static uint32_t glyph(const unsigned char *p,unsigned width)
{
    uint32_t value=0;
    for(unsigned i=0;i<width;i++)value=value<<8|p[i];
    return value;
}
SvResult sv_map_decode(const int version[6],const SvMapDecodeConfig *config,
    const void *data,size_t size,SvMapUpdate *out,size_t *consumed)
{
    if(!version || !sv_map_decode_config_valid(config) || !out || !consumed ||
       (size&&!data))return SV_INVALID;
    if(!size)return SV_WAITING;
    const unsigned char *b=data;
    if(!sv_map_packet_supported(b[0]))return SV_INVALID;
    const int wide[]={4,8,1,0,0,0},dual[]={4,9,2,1,0,0};
    const int hilite[]={4,7,3,0,0,0},rle[]={4,4,3,0,0,5};
    unsigned width=compare(version,wide)>=0?
        (config->char_transfer_bytes?config->char_transfer_bytes:1):1;
    SvMapUpdate update={.row=b[0]==PKT_LINE_INFO,.direct=b[0]==PKT_CHAR_DIRECT,
        .two_mask=config->graphics==2&&compare(version,dual)>=0,
        .solid_glyph=config->solid_glyph};
    size_t at=1;
#define NEED(n) do { if((size_t)(n)>size-at)return SV_WAITING; } while(0)
    NEED(2);
    if(update.row) {
        unsigned value=(unsigned)b[1]<<8|b[2];
        update.y=value<32768?(int)value:(int)value-65536;
    } else {
        update.x=b[1]<128?b[1]:(int)b[1]-256;
        update.y=b[2]<128?b[2]:(int)b[2]-256;
    }
    at=3;
    unsigned count=update.row?SV_MAP_WIRE_COLUMNS:1;
    while(update.count<count) {
        NEED((width+1)*(update.two_mask?2u:1u));
        SvMapUpdateCell cell={0};
        if(update.row) {
            cell.foreground.glyph=glyph(b+at,width);at+=width;
            cell.foreground.attribute=b[at++];
            if(update.two_mask) {
                cell.terrain.glyph=glyph(b+at,width);at+=width;
                cell.terrain.attribute=b[at++];
            }
        } else {
            cell.foreground.attribute=b[at++];
            cell.foreground.glyph=glyph(b+at,width);at+=width;
            if(update.two_mask) {
                cell.terrain.attribute=b[at++];
                cell.terrain.glyph=glyph(b+at,width);at+=width;
            }
            if(compare(version,hilite)>=0 && (cell.foreground.attribute&TERM_HILITE_PLAYER)) {
                cell.self=true;cell.foreground.attribute&=~TERM_HILITE_PLAYER;
            }
        }
        unsigned repeat=1;
        if(update.row) {
            if(compare(version,rle)>0) {
                if(cell.foreground.attribute==TERM_RESERVED_RLE) {
                    NEED(2);cell.foreground.attribute=b[at++];repeat=b[at++];
                }
            } else if(cell.foreground.attribute&0x40) {
                cell.foreground.attribute&=~0x40;
                NEED(1);repeat=b[at++];
            }
        }
        if(!repeat || repeat>count-update.count)return SV_DECODE_ERROR;
        cell.foreground.present=!update.row || cell.foreground.glyph!=0;
        cell.terrain.present=update.two_mask && cell.terrain.glyph!=0;
        for(unsigned i=0;i<repeat;i++)update.cells[update.count++]=cell;
    }
#undef NEED
    /* server/cave.c prt_map clears old map artifacts on the terminal status
     * row before PR_EXTRA redraws typed status values. Native HUD has no such
     * raster row. Normalize the confirmed single-mask form for both viewport
     * heights: prt_map uses screen_hgt, including normal22's cleanup row23.
     * This is not a general rule for blanks outside the map. */
    update.legacy_status_clear=config->graphics==1 &&
        !update.row && !update.direct && !update.two_mask && !update.cells[0].self &&
        update.y==config->rows+SCREEN_PAD_TOP &&
        update.x>=SCREEN_PAD_LEFT && update.x<SV_MAP_COLUMNS &&
        update.cells[0].foreground.attribute==TERM_DARK &&
        update.cells[0].foreground.glyph==' ';
    *out=update;*consumed=at;return SV_OK;
}
