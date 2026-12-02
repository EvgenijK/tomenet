#include "ui/overview.h"
#include "ui/cursor.h"
#include "input/map-interaction.h"
#include "login/ui/scale.h"
#include "ui/message-text.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    SDL_Renderer *renderer;
    SvFont *font;
    SvResourceFilter filter;
    int glyph_width,glyph_height;
    SDL_Texture *glyphs[257];
} SvOverviewGlyphs;
typedef struct { unsigned char glyph,attribute;const char *label; } SvOverviewKey;
static const SvOverviewKey world_key[]={
    {'@',1,"You"},{'T',11,"Town"},{'>',1,"Dungeon"},{'<',1,"Tower"},
    {'.',7,"Waste"},{'.',5,"Grass"},{'*',5,"Woods"},{'#',5,"Thick woods"},
    {'%',10,"Swamp"},{'~',14,"Lake/river"},{',',15,"Coast"},{'%',6,"Ocean"},
    {'^',8,"Mountain"},{'^',4,"Volcano"},{'.',11,"Desert"},{'.',1,"Icy waste"}
};
struct SvOverviewUi {
    SvOverviewLayout layout;
    uint64_t generation,epoch,entered_ns;
    int focus,hover_x,hover_y;
    bool hover,open,suspended,viewport;
    uint64_t hint_until;
    SvOverviewGlyphs map_glyphs,key_glyphs;
    SDL_FRect key_items[16];
};
static SDL_Color rgb(uint32_t v){return (SDL_Color){v>>16,v>>8,v,255};}
static SDL_Color effect_colour(const SvMapEffects *effects,unsigned char attr,int x,int y,SvEffectScope scope)
{SvMapColour c=sv_map_effects_colour(effects,attr,x,y,scope);return (SDL_Color){c.r,c.g,c.b,255};}
SvOverviewInformation sv_overview_information(const SvOverviewView *v,const SvHud *hud)
{
    SvOverviewInformation info={0};
    if(v&&hud&&v->generation==hud->generation&&v->open&&v->ready&&v->world&&
        v->marker.available&&sv_hud_has(hud,SV_HUD_DEPTH)){
        info.current_sector_available=true;info.sector_known=hud->depth.x!=127;
        info.x=hud->depth.x;info.y=hud->depth.y;info.sector_colour=hud->depth.sector_colour;
        info.full_key=v->rows==SV_OVERVIEW_BIG_ROWS;
    }
    return info;
}
static bool fill(SDL_Renderer *r,SDL_FRect b,SDL_Color c)
{return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderFillRect(r,&b);}
static bool rim(SDL_Renderer *r,SDL_FRect b,SDL_Color c)
{return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderRect(r,&b);}
static bool text(SDL_Renderer *r,SvFont *font,float x,float y,float points,float scale,const char *value,SDL_Color c)
{
    if(!value||!*value)return true;
    SDL_Surface *s=sv_font_render_surface(font,value,points,scale,c,false);if(!s)return false;
    SDL_Texture *t=SDL_CreateTextureFromSurface(r,s);SDL_FRect b={x,y,s->w,s->h};SDL_DestroySurface(s);
    bool ok=t&&SDL_RenderTexture(r,t,NULL,&b);SDL_DestroyTexture(t);return ok;
}
static bool clipped_text(SDL_Renderer *r,SvFont *font,SDL_FRect area,float x,float y,
    float points,float scale,const char *value,SDL_Color colour)
{
    SDL_Rect old,clip={(int)area.x,(int)area.y,(int)area.w,(int)area.h};
    bool clipped=SDL_RenderClipEnabled(r);SDL_GetRenderClipRect(r,&old);
    if(clipped){SDL_Rect intersection;if(!SDL_GetRectIntersection(&old,&clip,&intersection))return true;clip=intersection;}
    bool ok=SDL_SetRenderClipRect(r,&clip)&&text(r,font,x,y,points,scale,value,colour);
    return SDL_SetRenderClipRect(r,clipped?&old:NULL)&&ok;
}
static bool centered_text(SDL_Renderer *r,SvFont *font,SDL_FRect area,float points,
    float scale,const char *value,SDL_Color colour)
{
    if(!value||!*value)return true;
    int width,height;if(!sv_font_measure(font,value,points,scale,&width,&height,false))return false;
    return clipped_text(r,font,area,area.x+(area.w-width)/2,area.y+(area.h-height)/2,
        points,scale,value,colour);
}
static bool source_text(SDL_Renderer *r,SvFont *font,float x,float y,float points,float scale,
    const char *value,const SvMapEffects *effects)
{
    SvMessage message={0};message.length=SDL_min(strlen(value),sizeof(message.bytes)-1);
    memcpy(message.bytes,value,message.length);SvMessageText v=sv_message_text(&message);
    for(size_t a=0;a<v.length;){size_t b=a+1;while(b<v.length&&v.colors[b]==v.colors[a])++b;
        char run[257];size_t length=SDL_min(b-a,sizeof(run)-1);memcpy(run,v.text+a,length);run[length]=0;
        int w,h;if(!text(r,font,x,y,points,scale,run,effect_colour(effects,v.colors[a],(int)a,0,SV_EFFECT_MESSAGE))||
            !sv_font_measure(font,run,points,scale,&w,&h,false))return false;
        x+=w;a=b;
    }return true;
}
SvOverviewUi *sv_overview_ui_create(void){return calloc(1,sizeof(SvOverviewUi));}
void sv_overview_ui_reset(SvOverviewUi *ui)
{if(ui){for(unsigned i=0;i<257;++i){SDL_DestroyTexture(ui->map_glyphs.glyphs[i]);
    SDL_DestroyTexture(ui->key_glyphs.glyphs[i]);}memset(ui,0,sizeof(*ui));}}
void sv_overview_ui_destroy(SvOverviewUi *ui){if(ui){sv_overview_ui_reset(ui);free(ui);}}
const SvOverviewLayout *sv_overview_ui_layout(const SvOverviewUi *ui){return ui?&ui->layout:NULL;}
static bool inside(SDL_FRect b,float x,float y){return x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h;}
static void action(SvOverviewUi *ui,SvApp *app,uint64_t generation,SvMapAction kind,int x,int y)
{
    SvResult result=sv_app_map_action(app,generation,kind,x,y);
    ui->hint_until=result==SV_BUSY?SDL_GetTicks()+1200:0;
}
static bool pointer_cell(const SvOverviewView *map,int x,int y)
{
    /* World replies include side padding and a one-cell frame. Match the
     * bounded selector's sector area, retaining unknown cells inside it. */
    return !map->world||(x>=8&&x<=71&&y>=1&&(unsigned)y+1<map->rows);
}
static SDL_FRect cell_rect(const SvOverviewLayout *l,int x,int y)
{return (SDL_FRect){l->cells.x+x*l->cell_width,l->cells.y+y*l->cell_height,l->cell_width,l->cell_height};}
static bool glyph(SvOverviewGlyphs *ui,SDL_Renderer *r,SvFont *font,SvGraphics *graphics,
    const SvMapVisual *visual,SDL_FRect rect,SDL_Color colour,SvResourceFilter filter)
{
    if(!visual->present)return true;if(visual->solid)return fill(r,rect,colour);
    int drawn=sv_graphics_draw(graphics,r,visual->glyph,&rect,colour,(SDL_Color){0,0,0,255});
    if(drawn)return drawn>0;
    int width=SDL_max(1,(int)ceilf(rect.w)),height=SDL_max(1,(int)ceilf(rect.h));
    if(ui->renderer!=r||ui->font!=font||ui->glyph_width!=width||ui->glyph_height!=height||ui->filter!=filter){
        for(unsigned i=0;i<257;++i){SDL_DestroyTexture(ui->glyphs[i]);ui->glyphs[i]=NULL;}
        ui->renderer=r;ui->font=font;ui->glyph_width=width;ui->glyph_height=height;ui->filter=filter;
    }
    unsigned slot=visual->glyph>255?256:visual->glyph;
    if(!ui->glyphs[slot]){
        SvFontMetrics m;if(!sv_font_metrics(font,&m))return false;
        if(slot==256&&!m.has_default)return rim(r,rect,colour);
        uint32_t id=slot==256?m.default_id:slot;
        SDL_Surface *s=sv_font_render_glyph(font,id,m.pcf?m.width:width,m.pcf?m.height:height,
            (SDL_Color){255,255,255,255},NULL);if(!s)return false;
        if(m.pcf){SvPreparedResource prepared={0};
            SvResourceResult result=sv_resource_prepare_coverage(s,width,height,filter,&prepared);
            SDL_DestroySurface(s);s=result==SV_RESOURCE_OK?sv_resource_composite(&prepared,
                (SDL_Color){255,255,255,255},(SDL_Color){0,0,0,255}):NULL;
            sv_resource_prepared_dispose(&prepared);if(!s)return false;
        }
        ui->glyphs[slot]=SDL_CreateTextureFromSurface(r,s);SDL_DestroySurface(s);
        if(!ui->glyphs[slot])return false;SDL_SetTextureBlendMode(ui->glyphs[slot],SDL_BLENDMODE_BLEND);
    }
    return SDL_SetTextureColorMod(ui->glyphs[slot],colour.r,colour.g,colour.b)&&
        SDL_RenderTexture(r,ui->glyphs[slot],NULL,&rect);
}
static bool button(SvOverviewUi *ui,SDL_Renderer *r,SvFont *font,SDL_FRect b,
    const char *label,bool selected,int focus,float scale,bool enabled)
{
    float x,y,density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(r));
    SDL_GetMouseState(&x,&y);
    bool hover=enabled && SDL_GetMouseFocus()==SDL_GetRenderWindow(r) && inside(b,x*density,y*density);
    SDL_Color border=ui->focus==focus?(SDL_Color){224,189,84,255}:hover?(SDL_Color){178,147,71,255}:(SDL_Color){94,78,44,255};
    return fill(r,b,hover?(selected?(SDL_Color){91,73,33,245}:(SDL_Color){27,31,20,245}):selected?(SDL_Color){72,59,28,235}:(SDL_Color){7,10,7,225})&&rim(r,b,border)&&
        text(r,font,b.x+12*scale,b.y+7*scale,10,scale,label,
            selected?(SDL_Color){241,207,93,255}:(SDL_Color){174,178,164,255});
}
static bool geometry(SvOverviewUi *ui,int width,int height,float s,const SvOverviewView *v,
    SvFont *font,SvFont *map_font,SvOverviewInformation info,bool has_notice,int columns)
{
    SvFontMetrics m={.width=8,.height=12};sv_font_metrics(map_font,&m);
    float margin=22*s,w=SDL_min((v&&v->world?960:990)*s,width-2*margin);
    unsigned rows=v&&v->rows?v->rows:24;
    float aspect=(float)m.width/SDL_max(1,m.height),key_height=26*s;
    float line_height=0,key_y=0,key_x=12*s;
    if(info.full_key){
        int text_width,text_height;
        if(!sv_font_measure(font,"Thick woods",9,s,&text_width,&text_height,false))return false;
        line_height=SDL_max(text_height,12*s)+6*s;
        for(unsigned i=0;i<SDL_arraysize(world_key);++i){
            if(!sv_font_measure(font,world_key[i].label,9,s,&text_width,&text_height,false))return false;
            float item_width=12*s*aspect+5*s+text_width+16*s;
            if(key_x>12*s&&key_x+item_width>w-12*s){key_x=12*s;key_y+=line_height;}
            ui->key_items[i]=(SDL_FRect){key_x,key_y,item_width,line_height};key_x+=item_width;
        }
        key_height=key_y+line_height+8*s;
    }
    float current_height=info.current_sector_available?26*s:0;
    float notice_height=has_notice?28*s:0;
    float reserved=key_height+current_height,fixed=134*s+notice_height;
    float body=SDL_min(w*rows/(columns*aspect)+reserved,height-2*margin-fixed);
    body=SDL_max(reserved+1,body);
    float h=body+fixed,x=(width-w)/2,y=(height-h)/2;
    SvOverviewLayout l={.window={x,y,w,h},.body={x,y+72*s+notice_height,w,body},.columns=columns,.rows=rows,.scale=s};
    float map_height=SDL_max(1,body-reserved);
    l.cell_width=SDL_min(w/columns,map_height*aspect/rows);l.cell_height=l.cell_width/aspect;
    l.cells=(SDL_FRect){x+(w-l.cell_width*columns)/2,l.body.y+(map_height-l.cell_height*rows)/2,
        l.cell_width*columns,l.cell_height*rows};
    l.key=(SDL_FRect){x,l.body.y+map_height,w,key_height};
    l.current_sector=(SDL_FRect){x,l.key.y+key_height,w,current_height};
    if(info.full_key)for(unsigned i=0;i<SDL_arraysize(world_key);++i){
        ui->key_items[i].x+=l.key.x;ui->key_items[i].y+=l.key.y+4*s;
    }
    l.close=(SDL_FRect){x+w-38*s,y,38*s,38*s};
    l.local=(SDL_FRect){x+12*s,y+42*s,92*s,26*s};l.world=(SDL_FRect){x+112*s,y+42*s,92*s,26*s};ui->layout=l;
    return true;
}
bool sv_overview_ui_draw(SvOverviewUi *ui,SvApp *app,SDL_Renderer *r,SvFont *font,
    SvFont *map_font,SvGraphics *graphics,SvAppView view,float scale,SvResourceFilter filter)
{
    if(!ui||!app||!r)return false;
    SvMapInteractionView interaction=view.map_interaction;
    if(!interaction.overview){ui->open=false;ui->hover=false;ui->suspended=false;return true;}
    if(!ui->open||ui->generation!=view.generation||ui->epoch!=interaction.epoch){
        ui->focus=0;ui->hover=false;ui->hint_until=0;ui->entered_ns=SDL_GetTicksNS();
        ui->generation=view.generation;ui->epoch=interaction.epoch;ui->open=true;
    }
    const SvOverview *map=sv_app_overview(app);const SvOverviewView *v=sv_overview_view(map);
    bool suspended=view.paused||view.request.pending||view.quantity_active||view.quantity_completed||
        view.temporary.store_open||view.temporary.document_open||view.temporary.sell_pending;
    if(ui->suspended&&!suspended)ui->entered_ns=SDL_GetTicksNS();
    ui->suspended=suspended;
    ui->viewport=!interaction.pending && interaction.mode==0 && (!v || !v->open);
    SvOverviewView local={0};
    if(ui->viewport){
        SvMapIndicator self=sv_map_indicator(sv_app_map(app),SV_MAP_SELF);
        local=(SvOverviewView){.generation=view.generation,.open=true,.ready=true,
            .rows=(unsigned)sv_map_rows(sv_app_map(app)),
            .marker={.available=self.visible,.x=self.x,.y=self.y,.glyph='@',.attribute=1}};
        v=&local;
    }
    SvOverviewView presentation=v?*v:(SvOverviewView){0};
    if(!v||!v->open)presentation.world=interaction.mode==1;
    int width,height;if(!SDL_GetRenderOutputSize(r,&width,&height))return false;
    SvOverviewInformation info=sv_overview_information(v,&view.hud);
    if(!geometry(ui,width,height,scale,&presentation,font,map_font,info,view.notice[0]!=0,ui->viewport?SV_MAP_COLUMNS:SV_OVERVIEW_COLUMNS))return false;
    SvOverviewLayout *l=&ui->layout;const SvMapEffects *effects=sv_app_map_effects(app);
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(r,&old);SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    bool ok=fill(r,(SDL_FRect){0,0,width,height},(SDL_Color){0,2,1,194})&&sv_hud_surface(r,l->window,scale)&&
        rim(r,l->window,(SDL_Color){154,123,61,255})&&
        fill(r,(SDL_FRect){l->window.x,l->window.y,l->window.w,38*scale},(SDL_Color){8,11,8,240})&&
        text(r,font,l->window.x+13*scale,l->window.y+12*scale,12,scale,
            presentation.world?"WILDERNESS MAP":"LOCAL MINI-MAP",(SDL_Color){228,196,83,255})&&
        button(ui,r,font,l->close,"x",false,3,scale,!suspended&&!interaction.pending)&&
        button(ui,r,font,l->local,"Local",interaction.mode==0,1,scale,!suspended&&!interaction.pending)&&
        button(ui,r,font,l->world,"World",interaction.mode==1,2,scale,!suspended&&!interaction.pending)&&
        fill(r,l->body,(SDL_Color){0,0,0,255});
    /* Session/local feedback belongs to this surface while it is open. Reserve
     * its own band so a notice cannot overlap the title, controls or map. */
    if(ok&&view.notice[0]){
        SDL_FRect band={l->window.x,l->window.y+72*scale,l->window.w,28*scale};
        SDL_FRect content={band.x+12*scale,band.y,band.w-24*scale,band.h};
        ok=fill(r,band,(SDL_Color){7,9,7,255})&&
            clipped_text(r,font,content,content.x,band.y+9*scale,10,scale,
                view.notice,(SDL_Color){235,209,92,255});
    }
    SDL_Rect oldclip;bool clipped=SDL_RenderClipEnabled(r);SDL_GetRenderClipRect(r,&oldclip);
    SDL_Rect clip={(int)l->body.x,(int)l->body.y,(int)l->body.w,(int)l->body.h};SDL_SetRenderClipRect(r,&clip);
    if(ok&&v&&v->ready){
        for(int y=0;ok&&y<l->rows;++y)for(int x=0;ok&&x<l->columns;++x){const SvMapCell *cell=ui->viewport?sv_map_cell(sv_app_map(app),x,y):sv_overview_cell(map,x,y);
            if(!cell)continue;SDL_FRect b=cell_rect(l,x,y);
            SvMapColour tc=sv_map_effects_colour(sv_app_map_effects(app),cell->terrain.attribute,x,y,SV_EFFECT_AUXILIARY);
            SvMapColour fc=sv_map_effects_colour(sv_app_map_effects(app),cell->foreground.attribute,x,y,SV_EFFECT_AUXILIARY);
            ok=fill(r,b,rgb(cell->background_rgb))&&glyph(&ui->map_glyphs,r,map_font,graphics,&cell->terrain,b,(SDL_Color){tc.r,tc.g,tc.b,255},filter)&&
                glyph(&ui->map_glyphs,r,map_font,graphics,&cell->foreground,b,(SDL_Color){fc.r,fc.g,fc.b,255},filter);
        }
        if(ok&&v->marker.available&&v->marker.x>=0&&v->marker.x<l->columns&&v->marker.y>=0&&v->marker.y<l->rows){
            SDL_FRect b=cell_rect(l,v->marker.x,v->marker.y);
            bool blink=(SDL_GetTicks()/100)%6<3;l->marker_blink=blink;
            SvMapVisual player={.glyph=blink?'@':v->marker.glyph,.attribute=blink?1:v->marker.attribute,.present=true};
            ok=glyph(&ui->map_glyphs,r,map_font,graphics,&player,b,
                effect_colour(effects,player.attribute,v->marker.x,v->marker.y,SV_EFFECT_AUXILIARY),filter);
        }
        if(ok&&ui->hover)ok=rim(r,cell_rect(l,ui->hover_x,ui->hover_y),(SDL_Color){102,238,232,230});
        if(ok&&ui->focus==0)ok=rim(r,l->cells,(SDL_Color){224,189,84,190});
        if(ok&&interaction.selecting){SDL_FRect b=cell_rect(l,interaction.selection_x,interaction.selection_y);
            ok=rim(r,b,(SDL_Color){255,219,89,255});b.x+=scale;b.y+=scale;b.w-=2*scale;b.h-=2*scale;
            if(b.w>0&&b.h>0)ok=ok&&rim(r,b,(SDL_Color){255,219,89,255});}
        if(ok&&info.full_key){
            SvFontMetrics metrics={.width=8,.height=12};sv_font_metrics(map_font,&metrics);
            float gh=12*scale,gw=gh*metrics.width/SDL_max(1,metrics.height);
            for(unsigned i=0;ok&&i<SDL_arraysize(world_key);++i){
                SDL_FRect item=ui->key_items[i],g={item.x,item.y+(item.h-gh)/2,gw,gh};
                SvMapVisual visual={.glyph=world_key[i].glyph,.attribute=world_key[i].attribute,.present=true};
                int tw,th;ok=sv_font_measure(font,world_key[i].label,9,scale,&tw,&th,false)&&
                    glyph(&ui->key_glyphs,r,map_font,graphics,&visual,g,
                        effect_colour(effects,visual.attribute,0,0,SV_EFFECT_AUXILIARY),filter)&&
                    text(r,font,item.x+gw+5*scale,item.y+(item.h-th)/2,9,scale,
                        world_key[i].label,effect_colour(effects,1,0,0,SV_EFFECT_AUXILIARY));
            }
        }else if(ok)ok=centered_text(r,font,l->key,9,scale,
            interaction.selecting?"@ player    [ ] selected sector":v->marker.available?"@ player":"",
            (SDL_Color){168,173,165,255});
        if(ok&&info.current_sector_available){char current[80];
            if(info.sector_known)SDL_snprintf(current,sizeof(current),"Your Sector (%d, %d)",info.x,info.y);
            else SDL_strlcpy(current,"Your Sector (??, ?" "?)",sizeof(current));
            ok=centered_text(r,font,l->current_sector,10,scale,current,
                effect_colour(effects,info.sector_colour,0,0,SV_EFFECT_AUXILIARY));
        }
    }else if(ok){
        const char *message=v&&v->receiving?"Loading mini-map data...":"Waiting for mini-map data...";
        int width,height;ok=sv_font_measure(font,message,12,scale,&width,&height,false);
        if(ok)ok=text(r,font,l->body.x+(l->body.w-width)/2,
            l->body.y+(l->body.h-26*scale-height)/2,12,scale,message,(SDL_Color){156,161,153,255});
    }
    SDL_SetRenderClipRect(r,clipped?&oldclip:NULL);
    float status_y=l->body.y+l->body.h;char status[256],distance[32]="";
    if(ui->hint_until>SDL_GetTicks())SDL_strlcpy(status,"Map request busy - try again",sizeof(status));
    else if(interaction.selecting){
        if(info.sector_known)SDL_snprintf(status,sizeof(status),"Selector %d, %d   Offset %+d, %+d   Dist ",
            interaction.world_x,interaction.world_y,interaction.offset_x,interaction.offset_y);
        else SDL_snprintf(status,sizeof(status),"Offset %+d, %+d   Dist ",
            interaction.offset_x,interaction.offset_y);
        SDL_snprintf(distance,sizeof(distance),"%d",interaction.distance);
    }
    else if(ui->hover&&info.sector_known)
        /* Hover uses the same marker-relative world coordinates as selector;
         * wire cell indices include padding and run north-to-south. */
        SDL_snprintf(status,sizeof(status),"Sector %d, %d",
            info.x+ui->hover_x-v->marker.x,info.y-ui->hover_y+v->marker.y);
    else if(ui->hover&&v&&v->ready&&!v->world)
        SDL_snprintf(status,sizeof(status),"Map cell %d, %d",ui->hover_x,ui->hover_y);
    else SDL_strlcpy(status,ui->viewport?"Current viewport":interaction.pending?"Map transition pending...":v&&v->ready?"Complete server map":"Receiving server map",sizeof(status));
    SDL_FRect status_area={l->window.x+6*scale,status_y,l->window.w-12*scale,34*scale};
    ok=ok&&fill(r,(SDL_FRect){l->window.x,status_y,l->window.w,34*scale},(SDL_Color){7,9,7,255})&&
        clipped_text(r,font,status_area,
            l->window.x+12*scale,status_y+10*scale,10,scale,status,
            distance[0]?effect_colour(effects,1,0,0,SV_EFFECT_AUXILIARY):(SDL_Color){174,177,168,255});
    if(ok&&distance[0]){int width,height;ok=sv_font_measure(font,status,10,scale,&width,&height,false);
        if(ok)ok=clipped_text(r,font,status_area,l->window.x+12*scale+width,status_y+10*scale,
            10,scale,distance,effect_colour(effects,interaction.distance_attribute,0,0,SV_EFFECT_AUXILIARY));}
    bool selector_eligible=!ui->viewport && (interaction.mode==1||!view.hud.depth.town);
    char help[160];SDL_snprintf(help,sizeof(help),"%s%s%sM / Esc close",
        presentation.world?"Directions pan | ":"",selector_eligible?"s selector | ":"",
        ui->viewport?"":"5 / Space / r player | ");
    ok=ok&&fill(r,(SDL_FRect){l->window.x,status_y+34*scale,l->window.w,28*scale},(SDL_Color){5,7,5,255})&&
        centered_text(r,font,(SDL_FRect){l->window.x+6*scale,status_y+34*scale,l->window.w-12*scale,28*scale},
            9,scale,help,(SDL_Color){112,118,111,255})&&
        rim(r,l->window,(SDL_Color){154,123,61,255});
    if(!suspended && !interaction.pending){
        sv_cursor_interactive(r,l->close);
        sv_cursor_interactive(r,l->local);
        sv_cursor_interactive(r,l->world);
    }
    SDL_SetRenderDrawBlendMode(r,old);return ok;
}
bool sv_overview_ui_locate(SvOverviewUi *ui,SvAppView view,SDL_Renderer *r,SvFont *font,SDL_FRect b,float s,const SvMapEffects *effects)
{
    (void)ui;if(!view.map_interaction.locate)return true;
    const char *help="Directions examine panels | Space / Esc close";
    int help_width,help_height;if(!sv_font_measure(font,help,9,s,&help_width,&help_height,false))return false;
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(r,&old);SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    bool ok=rim(r,b,(SDL_Color){224,189,84,255})&&fill(r,(SDL_FRect){b.x,b.y,b.w,31*s},(SDL_Color){7,10,7,235})&&
        text(r,font,b.x+10*s,b.y+10*s,10,s,"LOCATE",(SDL_Color){229,198,86,255})&&
        fill(r,(SDL_FRect){b.x,b.y+b.h-27*s,b.w,27*s},(SDL_Color){3,6,4,238})&&
        clipped_text(r,font,(SDL_FRect){b.x+4*s,b.y+b.h-27*s,b.w-8*s,27*s},
            b.x+(b.w-help_width)/2,b.y+b.h-(27*s+help_height)/2,9,s,help,(SDL_Color){140,147,138,255});
    if(ok&&b.w>420*s)ok=text(r,font,b.x+b.w-191*s,b.y+12*s,8,s,
        "ONLINE - GAME CONTINUES",(SDL_Color){115,191,132,255});
    if(view.map_interaction.status[0]){float y=b.y+39*s;
        SvMessage message={0};message.length=SDL_min(strlen(view.map_interaction.status),sizeof(message.bytes)-1);
        memcpy(message.bytes,view.map_interaction.status,message.length);SvMessageText visual=sv_message_text(&message);
        int width,height;if(!sv_font_measure(font,visual.text,10,s,&width,&height,false))return false;
        float w=SDL_min(width+18*s,b.w-18*s);SDL_FRect box={b.x+(b.w-w)/2,y,w,27*s};
        ok=ok&&fill(r,box,(SDL_Color){2,5,3,230})&&rim(r,box,(SDL_Color){103,88,49,220});
        SDL_Rect previous,clip={(int)box.x,(int)box.y,(int)box.w,(int)box.h};bool clipped=SDL_RenderClipEnabled(r);SDL_GetRenderClipRect(r,&previous);
        ok=ok&&SDL_SetRenderClipRect(r,&clip)&&source_text(r,font,box.x+8*s,y+7*s,10,s,view.map_interaction.status,effects);
        SDL_SetRenderClipRect(r,clipped?&previous:NULL);
    }SDL_SetRenderDrawBlendMode(r,old);return ok;
}
bool sv_overview_ui_event(SvOverviewUi *ui,SvApp *app,SDL_Renderer *r,const SDL_Event *event)
{
    if(!ui||!ui->open)return false;SvAppView v=sv_app_view(app);
    if(!v.map_interaction.overview||v.generation!=ui->generation||v.map_interaction.epoch!=ui->epoch)return false;
    if(v.paused||v.request.pending||v.quantity_active||v.quantity_completed||
       v.temporary.store_open||v.temporary.document_open||v.temporary.sell_pending){ui->suspended=true;return false;}
    if(ui->suspended){ui->entered_ns=SDL_GetTicksNS();ui->suspended=false;ui->hover=false;}
    bool pointer=event->type==SDL_EVENT_MOUSE_MOTION||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||event->type==SDL_EVENT_MOUSE_BUTTON_UP||event->type==SDL_EVENT_MOUSE_WHEEL;
    if((pointer||event->type==SDL_EVENT_KEY_DOWN)&&event->common.timestamp&&event->common.timestamp<ui->entered_ns)return true;
    if(event->type==SDL_EVENT_WINDOW_MOUSE_LEAVE||event->type==SDL_EVENT_WINDOW_FOCUS_LOST){ui->hover=false;return false;}
    if(event->type==SDL_EVENT_KEY_DOWN&&event->key.repeat&&
       (event->key.key==SDLK_TAB||event->key.key==SDLK_RETURN||event->key.key==SDLK_KP_ENTER))return true;
    if(event->type==SDL_EVENT_KEY_DOWN&&event->key.key==SDLK_TAB){ui->focus=(ui->focus+((event->key.mod&SDL_KMOD_SHIFT)?3:1))%4;return true;}
    if(event->type==SDL_EVENT_KEY_DOWN&&(event->key.key==SDLK_RETURN||event->key.key==SDLK_KP_ENTER)&&ui->focus){
        SvMapAction a=ui->focus==1?SV_MAP_OPEN_LOCAL:ui->focus==2?SV_MAP_OPEN_WORLD:SV_MAP_CLOSE;
        action(ui,app,v.generation,a,0,0);return true;}
    if(!pointer)return false;
    if(event->type==SDL_EVENT_MOUSE_WHEEL)return true;
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(r));
    float x=(event->type==SDL_EVENT_MOUSE_MOTION?event->motion.x:event->button.x)*density;
    float y=(event->type==SDL_EVENT_MOUSE_MOTION?event->motion.y:event->button.y)*density;
    const SvOverviewView *map=sv_overview_view(sv_app_overview(app));
    ui->hover=event->type==SDL_EVENT_MOUSE_MOTION&&(ui->viewport||(map&&map->ready))&&inside(ui->layout.cells,x,y);
    if(ui->hover){
        ui->hover_x=(x-ui->layout.cells.x)/ui->layout.cell_width;
        ui->hover_y=(y-ui->layout.cells.y)/ui->layout.cell_height;
        ui->hover=ui->viewport||pointer_cell(map,ui->hover_x,ui->hover_y);
    }
    if(event->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event->button.button==SDL_BUTTON_LEFT){
        SvMapAction a;bool dispatch=true;
        if(inside(ui->layout.close,x,y)||!inside(ui->layout.window,x,y)){a=SV_MAP_CLOSE;ui->focus=3;}
        else if(inside(ui->layout.local,x,y)){a=SV_MAP_OPEN_LOCAL;ui->focus=1;}
        else if(inside(ui->layout.world,x,y)){a=SV_MAP_OPEN_WORLD;ui->focus=2;}
        else if(!ui->viewport&&map&&map->ready&&inside(ui->layout.cells,x,y)){
            int sx=(x-ui->layout.cells.x)/ui->layout.cell_width;
            int sy=(y-ui->layout.cells.y)/ui->layout.cell_height;
            if(pointer_cell(map,sx,sy)){
                ui->focus=0;action(ui,app,v.generation,SV_MAP_SELECT_CELL,sx,sy);
            }
            dispatch=false;
        }else dispatch=false;
        if(dispatch)action(ui,app,v.generation,a,0,0);
    }return true;
}
