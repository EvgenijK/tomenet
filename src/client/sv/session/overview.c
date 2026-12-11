#include "session/overview.h"
#include <stdlib.h>
#include <string.h>

struct SvOverview {
    SvOverviewView view;
    SvMapCell cells[SV_OVERVIEW_BIG_ROWS][SV_OVERVIEW_COLUMNS];
};
SvOverview *sv_overview_create(uint64_t generation)
{
    SvOverview *o=calloc(1,sizeof(*o));
    if(o)o->view.generation=generation;
    return o;
}
void sv_overview_destroy(SvOverview *o){free(o);}
const SvOverviewView *sv_overview_view(const SvOverview *o){return o?&o->view:NULL;}
const SvMapCell *sv_overview_cell(const SvOverview *o,int x,int y)
{
    return o && o->view.open && o->view.ready && x>=0 && x<SV_OVERVIEW_COLUMNS &&
        y>=0 && (unsigned)y<o->view.rows ? &o->cells[y][x] : NULL;
}
SvResult sv_overview_can_request(const SvOverview *o,uint64_t generation)
{
    if(!o)return SV_INVALID;
    if(o->view.generation!=generation)return SV_STALE;
    if(o->view.receiving)return SV_BUSY;
    if(o->view.revision==UINT64_MAX)return SV_EVENT_OVERFLOW;
    return SV_OK;
}
void sv_overview_request_sent(SvOverview *o,uint64_t generation,
    unsigned mode,bool world,int wire_rows)
{
    if(sv_overview_can_request(o,generation)!=SV_OK || mode>1 ||
       (wire_rows!=SV_OVERVIEW_NORMAL_ROWS && wire_rows!=SV_OVERVIEW_BIG_ROWS) ||
       (!world && wire_rows!=SV_OVERVIEW_NORMAL_ROWS))return;
    SvOverviewView next={.generation=generation,.revision=o->view.revision+1,
        .marker_revision=o->view.marker_revision,.open=true,.receiving=true,
        .world=world,.requested_mode=mode,.rows=(unsigned)wire_rows};
    memset(o->cells,0,sizeof(o->cells));o->view=next;
}
void sv_overview_close(SvOverview *o,uint64_t generation)
{
    if(!o || o->view.generation!=generation || !o->view.open)return;
    o->view.open=false;o->view.ready=false;
    o->view.marker=(SvOverviewMarker){0};
    if(o->view.revision<UINT64_MAX)++o->view.revision;
    memset(o->cells,0,sizeof(o->cells));
}
SvResult sv_overview_apply(SvOverview *o,uint64_t generation,const SvOverviewUpdate *u)
{
    if(!o || !u)return SV_INVALID;
    SvOverviewView *v=&o->view;
    if(v->generation!=generation)return SV_STALE;
    /* No payload and no ownership change. In particular an old optional trailer
     * may arrive after the next request was queued, before its first row. */
    if(u->kind==SV_OVERVIEW_TRAILER)return SV_OK;
    if(u->kind==SV_OVERVIEW_MARKER) {
        if(!v->open)return SV_OK;
        if(v->revision==UINT64_MAX || v->marker_revision==UINT64_MAX)return SV_EVENT_OVERFLOW;
        v->marker=u->marker;v->marker.received=true;
        v->marker.available=u->marker.x>=0 && u->marker.x<SV_OVERVIEW_COLUMNS &&
            u->marker.y>=0 && (unsigned)u->marker.y<v->rows;
        ++v->marker_revision;++v->revision;return SV_OK;
    }
    if(u->kind!=SV_OVERVIEW_ROW)return SV_INVALID;
    if(!v->receiving)return SV_OK;
    if(u->row<0 || (unsigned)u->row!=v->received_rows || (unsigned)u->row>=v->rows)
        return SV_DECODE_ERROR;
    if(v->revision==UINT64_MAX)return SV_EVENT_OVERFLOW;
    if(v->open)for(unsigned x=0;x<SV_OVERVIEW_COLUMNS;++x) {
        /* Receive_line_info skips the entire drawing operation for a zero
         * foreground. Overview has no main-map background retention: each
         * nonzero-foreground group with a zero background uses FEAT_SOLID,
         * retaining that group's wire background attribute. */
        if(!u->cells[x].foreground.present)continue;
        o->cells[u->row][x].foreground=u->cells[x].foreground;
        o->cells[u->row][x].terrain=u->cells[x].terrain;
        if(u->two_mask && !o->cells[u->row][x].terrain.present) {
            o->cells[u->row][x].terrain.glyph=u->solid_glyph;
            o->cells[u->row][x].terrain.present=true;
        }
    }
    ++v->received_rows;++v->revision;
    if(v->received_rows==v->rows){v->receiving=false;v->ready=v->open;}
    return SV_OK;
}
