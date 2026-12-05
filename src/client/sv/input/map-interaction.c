#include "input/map-interaction.h"
#include <stdlib.h>
#include <string.h>

static void changed(SvMapInteraction *m) { ++m->view.revision; }
static void context_changed(SvMapInteraction *m) { ++m->view.epoch; changed(m); }
void sv_map_interaction_reset(SvMapInteraction *m,uint64_t generation)
{ *m=(SvMapInteraction){.view={.generation=generation,.selection_x=-1,.selection_y=-1}}; }
void sv_map_interaction_location_changed(SvMapInteraction *m)
{
    *m=(SvMapInteraction){.view={.generation=m->view.generation,
        .revision=m->view.revision+1,.epoch=m->view.epoch+1,
        .input_discard_sequence=m->view.input_discard_sequence,.selection_x=-1,.selection_y=-1}};
}
static void selection_position(SvMapInteraction *m,const SvOverviewView *v,SvHud hud)
{
    if(!m->view.selecting||!v||!v->marker.available)return;
    /* Active SDL3 branch for every negotiated version. y_offset is retained by
     * the decoder, but does not opt into the disabled scrolling alternative. */
    m->view.offset_x=m->view.selection_x-v->marker.x;
    m->view.offset_y=v->marker.y-m->view.selection_y;
    if(sv_hud_has(&hud,SV_HUD_DEPTH)&&hud.depth.x!=127) {
        m->view.world_x=hud.depth.x+m->view.offset_x;
        m->view.world_y=hud.depth.y+m->view.offset_y;
    }
    int dx=abs(m->view.offset_x),dy=abs(m->view.offset_y);
    m->view.distance=dx>dy?dx+(dy>>1):dy+(dx>>1);
    m->view.distance_attribute=m->view.distance<=16?1:m->view.distance<=24?11:3;
}
static void clear_selection(SvMapInteraction *m)
{ m->view.selecting=false;m->view.selection_x=m->view.selection_y=-1; }
static unsigned overview_direction(int direction)
{
    /* Preserve c-cmd.c's two northern diagonal wire masks, including their
     * historical difference from the bounded selector's ordinary directions. */
    static const unsigned masks[10]={0,0x12,0x02,0x06,0x10,0,0x04,0x0c,0x08,0x18};
    return direction>=1&&direction<=9?masks[direction]:0;
}
void sv_map_interaction_sync(SvMapInteraction *m,const SvOverview *overview,SvHud hud)
{
    if(!m||!overview)return;
    const SvOverviewView *v=sv_overview_view(overview);
    if(v->marker_revision!=m->marker_revision) {
        m->marker_revision=v->marker_revision;
        if(m->view.selecting){clear_selection(m);changed(m);}
    }
    selection_position(m,v,hud);
}
SvResult sv_map_interaction_tick(SvMapInteraction *m,SvOverview *overview,
    SvProtocol *protocol,SvHud hud,int map_rows)
{
    if(!m||!overview||!protocol)return SV_INVALID;
    sv_map_interaction_sync(m,overview,hud);
    if(!m->view.pending)return SV_WAITING;
    SvResult result;
    /* The old locate owner leaves through the same ordered output queue. No
     * ACK exists; successful append, rather than a new map, advances ownership. */
    if(m->view.locate && m->pending_action!=SV_MAP_DIRECTION) {
        result=sv_protocol_send_locate(protocol,0);
        if(result!=SV_OK)return result;
        m->view.locate=false;m->view.status[0]=0;context_changed(m);
        if(m->pending_action==SV_MAP_CLOSE){m->view.pending=false;return SV_OK;}
    }
    if(m->pending_action==SV_MAP_CLOSE){m->view.pending=false;changed(m);return SV_OK;}
    if(m->pending_action==SV_MAP_LOCATE) {
        result=sv_protocol_send_locate(protocol,5);
        if(result!=SV_OK)return result;
        m->view.locate=true;m->view.overview=false;m->view.pending=false;
        m->view.status[0]=0;context_changed(m);return SV_OK;
    }
    if(m->pending_action==SV_MAP_DIRECTION&&m->view.locate) {
        result=sv_protocol_send_locate(protocol,(unsigned char)m->pending_x);
        if(result!=SV_OK)return result;
        m->view.pending=false;changed(m);return SV_OK;
    }
    /* MAP mode 0 is a world map on wilderness sectors. The local surface
     * there uses only the current main-map viewport; do not request or label
     * the server's world reply as local. An earlier reply still drains in
     * SvOverview after close, independently of this local presentation. */
    if(m->pending_action==SV_MAP_OPEN_LOCAL && sv_hud_has(&hud,SV_HUD_DEPTH) &&
       hud.depth.z==0 && !hud.depth.town) {
        sv_overview_close(overview,m->view.generation);
        m->view.overview=true;m->view.mode=0;m->view.pending=false;clear_selection(m);
        context_changed(m);return SV_OK;
    }
    result=sv_overview_can_request(overview,m->view.generation);
    if(result!=SV_OK)return result;
    unsigned mode=m->pending_action==SV_MAP_OPEN_WORLD?1:
        m->pending_action==SV_MAP_OPEN_LOCAL?0:m->view.mode;
    bool world=mode==1||(hud.depth.z==0&&!hud.depth.town);
    int rows=world?map_rows+2:24;
    unsigned mask=m->pending_action==SV_MAP_DIRECTION?overview_direction(m->pending_x):0;
    result=sv_protocol_send_map(protocol,(unsigned char)(mode+mask));
    if(result!=SV_OK)return result;
    sv_overview_request_sent(overview,m->view.generation,mode,world,rows);
    m->marker_revision=sv_overview_view(overview)->marker_revision;
    m->view.overview=true;m->view.locate=false;m->view.pending=false;m->view.mode=mode;
    clear_selection(m);context_changed(m);return SV_OK;
}
SvResult sv_map_interaction_action(SvMapInteraction *m,SvOverview *overview,
    SvProtocol *protocol,SvHud hud,int rows,SvMapAction action,int x,int y)
{
    if(!m||!overview||!protocol)return SV_INVALID;
    const SvOverviewView *v=sv_overview_view(overview);
    /* Cancellation must retire an unsent action before newly available output
     * capacity can submit it. Sync model changes without pumping the queue. */
    sv_map_interaction_sync(m,overview,hud);
    if(action==SV_MAP_ESCAPE && m->view.selecting) {
        clear_selection(m);changed(m);return SV_OK;
    }
    if(action==SV_MAP_ESCAPE)action=SV_MAP_CLOSE;
    if(action==SV_MAP_CLOSE) {
        m->view.pending=false;clear_selection(m);
        if(m->view.overview){sv_overview_close(overview,m->view.generation);m->view.overview=false;}
        if(m->view.locate){m->pending_action=SV_MAP_CLOSE;m->view.pending=true;}
        context_changed(m);
        SvResult r=sv_map_interaction_tick(m,overview,protocol,hud,rows);
        return r==SV_OK||r==SV_WAITING||r==SV_BACKPRESSURE||r==SV_BUSY?SV_OK:r;
    }
    (void)sv_map_interaction_tick(m,overview,protocol,hud,rows);
    if(m->view.pending)return SV_BUSY;
    bool viewport=m->view.overview && m->view.mode==0 && !v->open;
    if(viewport && (action==SV_MAP_SELECT_TOGGLE || action==SV_MAP_SELECT_CELL ||
       action==SV_MAP_DIRECTION || action==SV_MAP_RECENTER))return SV_WAITING;
    if(action==SV_MAP_SELECT_TOGGLE||action==SV_MAP_SELECT_CELL) {
        if(!m->view.overview||!v->ready||(!m->view.mode&&hud.depth.town)||!v->marker.available)return SV_WAITING;
        if(action==SV_MAP_SELECT_TOGGLE && m->view.selecting)clear_selection(m);
        else {
            int sx=action==SV_MAP_SELECT_CELL?x:v->marker.x;
            int sy=action==SV_MAP_SELECT_CELL?y:v->marker.y;
            if(action==SV_MAP_SELECT_CELL&&(sx<8||sx>71||sy<1||sy>rows))return SV_INVALID;
            m->view.selecting=true;m->view.selection_x=sx;m->view.selection_y=sy;
            selection_position(m,v,hud);
        }
        changed(m);return SV_OK;
    }
    if(action==SV_MAP_RECENTER && m->view.selecting) {
        m->view.selection_x=v->marker.x;m->view.selection_y=v->marker.y;
        selection_position(m,v,hud);changed(m);return SV_OK;
    }
    if(action==SV_MAP_DIRECTION) {
        if(x<1||x>9)return SV_INVALID;
        if(m->view.selecting) {
            static const int dx[10]={0,-1,0,1,-1,0,1,-1,0,1};
            static const int dy[10]={0,1,1,1,0,0,0,-1,-1,-1};
            int sx=m->view.selection_x,sy=m->view.selection_y;
            /* CL_WINDOW_HGT - 2 is negotiated gameplay height, even when a
             * big dungeon's floor overview has only 24 received rows. Entry
             * and recenter retain the actual border marker without clamping. */
            if(dx[x]<0&&sx>8)--sx;
            if(dx[x]>0&&sx<71)++sx;
            if(dy[x]<0&&sy>1)--sy;
            if(dy[x]>0&&sy<rows)++sy;
            m->view.selection_x=sx;m->view.selection_y=sy;
            selection_position(m,v,hud);changed(m);return SV_OK;
        }
        if(!m->view.overview&&!m->view.locate)return SV_WAITING;
    } else if(action==SV_MAP_RECENTER) {
        if(!m->view.overview)return SV_WAITING;
    } else if(action!=SV_MAP_OPEN_LOCAL&&action!=SV_MAP_OPEN_WORLD&&action!=SV_MAP_LOCATE)return SV_INVALID;
    if(action==SV_MAP_LOCATE && m->view.locate)return SV_WAITING;
    if(action==SV_MAP_OPEN_LOCAL||action==SV_MAP_OPEN_WORLD||action==SV_MAP_LOCATE) {
        clear_selection(m);
        if(m->view.overview)sv_overview_close(overview,m->view.generation);
        m->view.overview=action!=SV_MAP_LOCATE;
        if(action!=SV_MAP_LOCATE)m->view.mode=action==SV_MAP_OPEN_WORLD?1:0;
        context_changed(m);
    }
    m->view.pending=true;m->pending_action=action;m->pending_x=x;changed(m);
    SvResult result=sv_map_interaction_tick(m,overview,protocol,hud,rows);
    /* Accepted actions remain owned across transport pressure or burst drain. */
    return result==SV_OK||result==SV_WAITING||result==SV_BACKPRESSURE||result==SV_BUSY?SV_OK:result;
}
bool sv_map_interaction_key_action(const SvMapInteraction *m,const SvKeymap *keymap,
    unsigned char key,SvMapAction *action,int *direction)
{
    if(!m||!keymap||!action||!direction||!key)return false;
    *direction=0;
    if(key==27)*action=SV_MAP_ESCAPE;
    else if(m->view.overview) {
        if(key=='M')*action=SV_MAP_CLOSE;
        else if(key=='s')*action=SV_MAP_SELECT_TOGGLE;
        else if(key=='5'||key==' '||key=='r')*action=SV_MAP_RECENTER;
        else {
            if(key>='1'&&key<='9')*direction=key-'0';
            else {const char *letters="bjnh.lyku",*p=strchr(letters,key);if(p)*direction=(int)(p-letters)+1;}
            if(!*direction||*direction==5)return false;
            *action=SV_MAP_DIRECTION;
        }
    } else if(m->view.locate) {
        if(key==' '||key==(keymap->rogue?'W':'L'))*action=SV_MAP_CLOSE;
        else if(key=='M')*action=SV_MAP_OPEN_LOCAL;
        else {*direction=keymap->directions[key&0x7f];if(!*direction)return false;*action=SV_MAP_DIRECTION;}
    } else return false;
    return true;
}
SvResult sv_map_interaction_key(SvMapInteraction *m,SvOverview *overview,SvProtocol *protocol,
    SvHud hud,int rows,const SvKeymap *keymap,unsigned char key)
{
    SvMapAction action;int direction;
    if(!sv_map_interaction_key_action(m,keymap,key,&action,&direction)) {
        if(m->view.locate) {
            /* bell() flushes input even when no audible bell is configured. */
            ++m->view.input_discard_sequence;changed(m);
        }
        return SV_WAITING;
    }
    return sv_map_interaction_action(m,overview,protocol,hud,rows,action,direction,0);
}
void sv_map_interaction_message(SvMapInteraction *m,const unsigned char *text,size_t size)
{
    if(!m->view.locate||!size||size>=sizeof(m->view.status)||memchr(text,0,size))return;
    if(size==1&&text[0]==255){m->view.status[0]=0;changed(m);return;}
    memcpy(m->view.status,text,size);m->view.status[size]=0;changed(m);
}
