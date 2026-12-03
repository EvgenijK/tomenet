#include "ui/native-map.h"
#include "ui/document.h"
#include "ui/cursor.h"
#include "ui/item-lists.h"
#include "ui/message-text.h"
#include "login/ui/scale.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { MAP_MENU_LOOK, MAP_MENU_WALK_HERE, MAP_MENU_SEARCH, MAP_MENU_SEARCH_MODE, MAP_MENU_REST, ACTIVITY_MENU_ROWS };
typedef struct {
    uint64_t generation, map_epoch;
    SDL_FRect bounds;
    int selected, cell_x, cell_y;
    bool open;
} SvActivityMenu;
struct SvNativeMap {
    SvApp *app;
    SDL_Renderer *renderer;
    SvFont *text_font,*map_font;
    SvGraphics *graphics;
    SvMapRenderer *map_renderer;
    SvOverviewUi *overview;
    SvMessagesUi *messages;
    SvMapGeometry geometry;
    SDL_FRect topline;
    SvHudPresentation hud;
    SvHudPreferences preferences;
    SvResourceFilter filter;
    uint32_t palette[16];
    uint64_t font_generation,sound_sequence;
    uint64_t walk_click_generation, walk_click_epoch;
    bool focused,sound_notice,movement_layout_valid;
    SvResult request_result;
    SvTargetLayout target;
    SvActivityMenu activity;
    SvItemLists items;
    SvNativeItemSelector item_selector;
};
static bool flag(const SvSettingsOptions *o,const char *name)
{ int slot=sv_settings_option_slot(name);return o&&slot>=0&&o->values[slot]; }
SvResult sv_native_map_configure_effects(SvApp *app,const SvSettingsConfig *config,
    const SvSettingsOptions *options,int graphics_mode)
{
    SvMapEffects *effects=sv_app_map_effects(app);
    if(!config||!effects)return SV_INVALID;
    SvMapEffectOptions e={.palette_animation=flag(options,"palette_animation"),
        .use_colour=flag(options,"use_color"),.no_flicker=flag(options,"no_flicker"),
        .subterm_flicker=flag(options,"subterm_flicker"),.misc_no_flicker=flag(options,"misc_no_flicker"),
        .ascii_weather=flag(options,"ascii_weather"),.no2mask_weather=flag(options,"no2mask_weather"),
        .no_weather=flag(options,"no_weather"),.disable_lightning=flag(options,"disable_lightning"),
        .lighter_dark_blue=config->lighter_dark_blue,.graphics_mode=graphics_mode};
    sv_map_effects_options(effects,&e);
    return sv_map_effects_base_palette(effects,config->palette);
}
SvNativeMap *sv_native_map_create(SvApp *app,SDL_Renderer *r,SvFont *text,SvFont *map,
    SvGraphics *graphics,const SvSettingsConfig *config,const SvSettingsOptions *options)
{
    if(!app||!r||!text||!map||!config)return NULL;
    SvNativeMap *n=calloc(1,sizeof(*n));if(!n)return NULL;
    n->app=app;n->renderer=r;n->text_font=text;n->map_font=map;n->graphics=graphics;
    n->map_renderer=sv_map_renderer_create();n->overview=sv_overview_ui_create();n->messages=sv_messages_ui_create();
    if(!n->map_renderer||!n->overview||!n->messages){sv_native_map_destroy(n);return NULL;}
    n->preferences=sv_hud_preferences(config,options);
    n->items.show_weights=flag(options,"show_weights");
    n->items.show_newest=flag(options,"show_newest");
    n->filter=sv_resource_filter(config->pcf_filter,SV_RESOURCE_NEAREST);
    memcpy(n->palette,config->palette,sizeof(n->palette));n->font_generation=1;n->focused=true;
    if(!sv_app_map_effects(app)){sv_native_map_destroy(n);return NULL;}
    return n;
}
void sv_native_map_reset(SvNativeMap *n)
{
    if (!n) return;
    sv_document_draw_reset(n->renderer);
    sv_map_renderer_reset(n->map_renderer);
    sv_overview_ui_reset(n->overview);
    sv_graphics_reset_renderer(n->graphics);
    sv_messages_ui_reset(n->messages);
    n->hud.request.valid = false;
    n->target.valid = false;
    n->activity.open = false;
    n->movement_layout_valid = false;
    n->items.layout_valid = false;
    memset(&n->item_selector,0,sizeof(n->item_selector));
    n->walk_click_generation = 0;
}
void sv_native_map_destroy(SvNativeMap *n)
{if(n){sv_map_renderer_destroy(n->map_renderer);sv_overview_ui_destroy(n->overview);sv_messages_ui_destroy(n->messages);free(n);}}
static int visual(void *context,SDL_Renderer *r,const SvMapVisual *v,const SDL_FRect *rect,SDL_Color colour)
{SvNativeMap *n=context;return sv_graphics_draw(n->graphics,r,v->glyph,rect,colour,(SDL_Color){0,0,0,255});}
static SDL_Color colour(void *context,unsigned char attribute,int x,int y,bool terrain)
{
    (void)terrain;SvNativeMap *n=context;
    SvMapColour c=sv_map_effects_colour(sv_app_map_effects(n->app),attribute,x,y,SV_EFFECT_MAP);
    return (SDL_Color){c.r,c.g,c.b,255};
}
static bool overlay(void *context,int x,int y,SvMapVisual *v)
{
    SvNativeMap *n=context;SvEffectVisual e;
    if(!sv_map_effects_overlay(sv_app_map_effects(n->app),x,y,&e))return false;
    *v=(SvMapVisual){.glyph=e.glyph,.attribute=e.attribute,.present=true,.overlay_mode=(SvMapOverlayMode)e.mode};return true;
}
static bool direct(void *context,int x,int y,SvMapCell *cell)
{SvNativeMap *n=context;return sv_app_map_direct(n->app,x,y,cell);}
static float ui_scale(SvNativeMap *n)
{
    float scale=sv_login_display_scale(SDL_GetRenderWindow(n->renderer));
    return scale*(n->preferences.ui_scale_percent>0?n->preferences.ui_scale_percent/100.f:1);
}
static bool target_suspended(SvAppView v)
{return v.paused||v.request.pending||v.quantity_active||v.temporary.store_open||v.temporary.document_open||v.temporary.sell_pending;}
/* Controls overlay the existing map area; entering a targeting interaction
 * must not change the fit or move any map cell. */
static bool target_layout(SvNativeMap *n,SvAppView v,SDL_FRect area)
{
    SvTargetLayout *l=&n->target;
    if(!v.target_interaction.active){l->valid=false;return true;}
    float s=ui_scale(n);
    /* Pointer cell intents have the same meaning on both sides of p. Fence
     * owner/geometry/resume boundaries, without dropping a click queued while
     * hover switched into manual mode before this frame was drawn. */
    if(!l->valid||l->generation!=v.generation||
       l->completion_sequence!=v.target_interaction.completion_sequence||
       (l->suspended&&!target_suspended(v)))l->entered_ns=SDL_GetTicksNS();
    l->generation=v.generation;l->epoch=v.target_interaction.epoch;
    l->completion_sequence=v.target_interaction.completion_sequence;
    l->valid=true;l->suspended=target_suspended(v);
    l->frame=l->head=l->description=(SDL_FRect){0};SDL_zero(l->directions);
    float gap=4*s,width=SDL_min(150*s,(area.w-16*s-2*gap)/3);
    float y=area.y+area.h-32*s,x=area.x+area.w-8*s-3*width-2*gap;
    l->toggle=(SDL_FRect){x,y,width,26*s};
    l->confirm=(SDL_FRect){x+width+gap,y,width,26*s};
    l->close=(SDL_FRect){x+2*(width+gap),y,width,26*s};
    return true;
}
static bool background(void *context,SDL_FRect area)
{
    SvNativeMap *n=context;const SvMap *map=sv_app_map(n->app);SvFontMetrics font;
    if(!map||!sv_font_metrics(n->map_font,&font))return false;
    float scale=sv_login_display_scale(SDL_GetRenderWindow(n->renderer));
    float text_scale=ui_scale(n);
    SDL_FRect body=area;
    body.h-=SDL_clamp(26*text_scale,0,SDL_max(0,area.h-1));
    SDL_FRect footer={area.x,body.y+body.h,area.w,area.h-body.h};
    n->topline=(SDL_FRect){area.x,area.y,area.w,SDL_clamp(32*text_scale,0,SDL_max(0,body.h-1))};
    body.y+=n->topline.h;
    body.h-=n->topline.h;
    if(!target_layout(n,sv_app_view(n->app),body))return false;
    SDL_FRect logical={body.x/scale,body.y/scale,body.w/scale,body.h/scale};
    if(!sv_map_geometry(&n->geometry,logical,scale,sv_map_rows(map),font.width,font.height))return false;
    if(!SDL_SetRenderDrawColor(n->renderer,0,0,0,255)||!SDL_RenderFillRect(n->renderer,&area))return false;
    SvMapRenderProvider provider={.context=n,.visual=visual,.colour=colour,.overlay=overlay,.direct=direct};
    if(!sv_map_renderer_draw(n->map_renderer,n->renderer,map,&n->geometry,n->map_font,
        n->font_generation,n->filter,n->palette,&provider))return false;
    if(!sv_hud_draw_map_location(n->renderer,n->text_font,footer,text_scale,&n->hud.location))return false;
    SDL_FRect rim={area.x-1,area.y-1,area.w+2,area.h+2};
    return SDL_SetRenderDrawColor(n->renderer,115,101,65,255)&&SDL_RenderRect(n->renderer,&rim);
}
static bool fill_rect(SvNativeMap *n,SDL_FRect rect,SDL_Color c)
{return SDL_SetRenderDrawColor(n->renderer,c.r,c.g,c.b,c.a)&&SDL_RenderFillRect(n->renderer,&rect);}
static bool box_label(SvNativeMap *n,const char *label,SDL_FRect box,SDL_Color c,bool center)
{
    SDL_Surface *surface=sv_font_render_surface(n->text_font,label,12,ui_scale(n),c,false);
    if(!surface)return false;
    SDL_Texture *texture=SDL_CreateTextureFromSurface(n->renderer,surface);
    SDL_FRect rect={box.x+(center?(box.w-surface->w)/2:0),box.y+(box.h-surface->h)/2,surface->w,surface->h};
    SDL_DestroySurface(surface);
    SDL_Rect clip={(int)box.x,(int)box.y,(int)box.w,(int)box.h};
    bool ok=texture&&SDL_SetRenderClipRect(n->renderer,&clip)&&SDL_RenderTexture(n->renderer,texture,NULL,&rect);
    SDL_SetRenderClipRect(n->renderer,NULL);SDL_DestroyTexture(texture);return ok;
}
static bool target_button(SvNativeMap *n,SDL_FRect rect,const char *label,bool enabled)
{
    if(!fill_rect(n,rect,(SDL_Color){5,15,13,255})||
       !SDL_SetRenderDrawColor(n->renderer,enabled?75:38,enabled?145:58,enabled?139:53,255)||
       !SDL_RenderRect(n->renderer,&rect)||
       !box_label(n,label,rect,enabled?(SDL_Color){177,219,207,255}:(SDL_Color){91,108,100,255},true))return false;
    if(enabled)sv_cursor_interactive(n->renderer,rect);return true;
}
static bool target_draw(SvNativeMap *n,SvAppView v)
{
    if(!v.target_interaction.active||!n->target.valid)return true;
    SvTargetLayout *l=&n->target;
    if(!SDL_SetRenderDrawBlendMode(n->renderer,SDL_BLENDMODE_BLEND))return false;
    bool enabled=!l->suspended&&!v.target_interaction.pending&&!v.target_interaction.cell_inspection;
    if(!target_button(n,l->toggle,v.target_interaction.manual?"p Automatic":"p Manual",enabled)||
       !target_button(n,l->confirm,v.target_interaction.look?(v.roguelike?"x Inspect":"l Inspect"):"t Select",enabled&&(!v.target_interaction.look||v.target_interaction.manual))||
       !target_button(n,l->close,v.target_interaction.look?"q Close":"q Cancel",!l->suspended))return false;
    if(v.target_interaction.look&&(v.target_interaction.pointer_visible||
       (v.target_interaction.cursor_visible&&v.target_interaction.cell_valid))){
        int x=v.target_interaction.pointer_visible?v.target_interaction.pointer_x:v.target_interaction.cell_x;
        int y=v.target_interaction.pointer_visible?v.target_interaction.pointer_y:v.target_interaction.cell_y;
        if(x>=0&&x<n->geometry.columns&&y>=0&&y<n->geometry.rows){
            if(!sv_map_selection_draw(n->renderer,&n->geometry,x,y))return false;
        }
    }
    return true;
}
static bool map_actions_available(const SvNativeMap *n, SvAppView view)
{
    return n->focused && view.active && view.generation == n->hud.generation &&
        view.context == SV_CONTEXT_GAME && !target_suspended(view) && !view.message_input.active &&
        !view.quantity_completed && !view.direction.sequence && !view.target_interaction.pending &&
        !view.map_interaction.pending && !n->hud.character_open && !sv_messages_ui_open(n->messages) &&
        n->items.page.kind == SV_ITEM_LIST_CLOSED;
}
static bool items_suspended(SvAppView view)
{
    return !view.active || view.context != SV_CONTEXT_GAME || view.paused || view.request.pending ||
        view.direction.sequence || view.quantity_active || view.quantity_completed ||
        view.temporary.store_open || view.temporary.sell_pending || view.temporary.document_open ||
        view.map_interaction.pending || view.target_interaction.active || view.target_interaction.pending;
}
static bool items_available(const SvNativeMap *n, SvAppView view)
{
    return n->focused && !items_suspended(view) &&
        !n->hud.character_open && !sv_messages_ui_open(n->messages);
}
static SDL_FRect activity_row(SvActivityMenu menu, int index, float scale)
{
    return (SDL_FRect){menu.bounds.x + 4*scale, menu.bounds.y + (4 + 30*index)*scale,
        menu.bounds.w - 8*scale, 30*scale};
}
static bool activity_menu_draw(SvNativeMap *n, SvAppView view)
{
    SvActivityMenu *menu = &n->activity;
    if (!map_actions_available(n, view) || menu->generation != view.generation ||
        menu->map_epoch != view.map_interaction.epoch) menu->open = false;
    if (!menu->open) return true;
    float scale = ui_scale(n);
    if (!fill_rect(n, menu->bounds, (SDL_Color){8,11,8,255}) ||
        !SDL_SetRenderDrawColor(n->renderer,120,96,51,255) ||
        !SDL_RenderRect(n->renderer,&menu->bounds)) return false;
    const char *names[] = {"Look", "Walk here", view.menu_search_requested ? "Stop search" : "Search once", "Search mode", "Rest"};
    const char *keys[] = {view.roguelike ? "x" : "l", "", view.menu_search_requested ? "" : "s", view.roguelike ? "#" : "S", "R"};
    bool modes[] = {false, false, false, view.movement.searching != 0, view.movement.resting != 0};
    for (int i = 0; i < ACTIVITY_MENU_ROWS; ++i) {
        SDL_FRect row = activity_row(*menu, i, scale);
        bool active = view.movement.current && modes[i], selected = menu->selected == i;
        if (selected || active) {
            SDL_Color highlight = active ? (SDL_Color){24,55,33,255} : (SDL_Color){24,42,40,255};
            if (!fill_rect(n, row, highlight)) return false;
        }
        if (selected && (!SDL_SetRenderDrawColor(n->renderer,86,143,135,255) ||
            !SDL_RenderRect(n->renderer,&row))) return false;
        SDL_FRect key = {row.x + 3*scale, row.y, 26*scale, row.h};
        SDL_FRect name = {row.x + 35*scale, row.y, row.w - 73*scale, row.h};
        SDL_FRect status = {row.x+row.w-37*scale, row.y, 35*scale, row.h};
        SDL_Color color = active ? (SDL_Color){114,231,128,255} : (SDL_Color){200,201,191,255};
        if ((keys[i][0] && !box_label(n, keys[i], key, (SDL_Color){226,198,90,255}, true)) ||
            !box_label(n, names[i], name, color, false)) return false;
        if (i >= MAP_MENU_SEARCH_MODE && !box_label(n, !view.movement.current ? "?" : active ? "ON" : "OFF",
            status, color, true)) return false;
        sv_cursor_interactive(n->renderer, row);
    }
    return true;
}
/* Local nonfatal notices share the existing map status-text treatment. They
 * are presentation state, never server messages or file/history sink input. */
static bool notice(SvNativeMap *n,const char *value,float scale,float y)
{
    SvMessage encoded={.length=strlen(value)};
    memcpy(encoded.bytes,value,encoded.length);
    SvMessageText display=sv_message_text(&encoded);
    value=display.text;
    size_t length=display.length,begin=0;float width=SDL_max(1,n->geometry.bounds.w-16);
    while(begin<length){size_t end=begin;char part[160];int w,h;
        do{++end;memcpy(part,value+begin,end-begin);part[end-begin]=0;
            if(!sv_font_measure(n->text_font,part,12,scale,&w,&h,false))return false;
        }while(end<length&&w<=width);
        if(w>width&&end>begin+1)--end;
        memcpy(part,value+begin,end-begin);part[end-begin]=0;
        SDL_Surface *surface=sv_font_render_surface(n->text_font,part,12,scale,(SDL_Color){235,209,92,255},false);if(!surface)return false;
        SDL_Texture *texture=SDL_CreateTextureFromSurface(n->renderer,surface);
        SDL_FRect rect={(float)n->geometry.bounds.x+8,y,(float)surface->w,(float)surface->h};SDL_DestroySurface(surface);
        bool ok=texture&&SDL_RenderTexture(n->renderer,texture,NULL,&rect);SDL_DestroyTexture(texture);if(!ok)return false;
        y+=rect.h+2*scale;begin=end;
    }
    return true;
}
static bool foreground(void *context,SvAppView view)
{
    SvNativeMap *n=context;
    float scale=sv_login_display_scale(SDL_GetRenderWindow(n->renderer));
    float ui_scale=scale*(n->preferences.ui_scale_percent>0?n->preferences.ui_scale_percent/100.f:1);
    /* Overview is a full primary and can cross the persistent right panel.
     * Keep its complete grid visible; the live history owner still draws its
     * separate surface above overview, below a server request child. */
    SDL_FRect panel=view.map_interaction.overview&&!view.target_interaction.active?(SDL_FRect){0}:n->hud.messages;
    bool overview=view.target_interaction.active||
        sv_overview_ui_draw(n->overview,n->app,n->renderer,n->text_font,n->map_font,
            n->graphics,view,ui_scale,n->filter);
    return overview&&sv_messages_ui_draw(n->messages,n->app,n->renderer,n->text_font,view,panel,n->topline,ui_scale,n->hud.character_open)&&
        target_draw(n,view)&&activity_menu_draw(n,view)&&
        sv_item_lists_draw(&n->items,n->app,view,n->renderer,n->text_font,n->hud.shortcut,ui_scale,
            items_available(n,view),items_suspended(view))&&
        sv_item_selector_draw(&n->item_selector,n->app,view,n->renderer,n->text_font,ui_scale);
}
static bool draw_scene(void *context,SvAppView view)
{
    SvNativeMap *n=context;if(!n||view.generation!=sv_app_view(n->app).generation)return false;
    /* A new map primary replaces Character; closing it must not resurrect the
     * already-replaced primary. Server requests merely suspend this owner. */
    if(!view.target_interaction.active&&(view.map_interaction.overview||view.map_interaction.locate))n->hud.character_open=false;
    float scale=sv_login_display_scale(SDL_GetRenderWindow(n->renderer));
    if(!sv_hud_draw_scene_layered(&n->hud,n->renderer,n->text_font,view,n->preferences,scale,
        n->font_generation,background,n,foreground,n))return false;
    /* Overview lays out its own feedback band; other map contexts retain the
     * ordinary notice owner. Do not paint through the overview title. */
    if(view.notice[0]&&!view.map_interaction.overview&&!view.target_interaction.active&&!view.direction.active&&
       !view.temporary.document_open&&!view.message_input.active&&view.item_selector.phase==SV_ITEM_SELECT_CLOSED&&
       n->items.page.kind==SV_ITEM_LIST_CLOSED&&
       !notice(n,view.notice,scale,n->geometry.bounds.y+8+(view.paused?24*scale:0)))return false;
    if(view.paused) {
        SDL_Surface *s=sv_font_render_surface(n->text_font,"Paused - press a key to continue",12,
            scale,(SDL_Color){235,235,235,255},false);
        if(!s)return false;
        SDL_Texture *t=SDL_CreateTextureFromSurface(n->renderer,s);
        SDL_FRect rect={(float)n->geometry.bounds.x+8,(float)n->geometry.bounds.y+8,(float)s->w,(float)s->h};
        SDL_DestroySurface(s);bool ok=t&&SDL_RenderTexture(n->renderer,t,NULL,&rect);SDL_DestroyTexture(t);return ok;
    }
    return true;
}
bool sv_native_map_draw(void *context,SvAppView view)
{
    SvNativeMap *n=context;if(!n)return false;
    sv_cursor_begin(n->renderer);
    bool ok=draw_scene(context,view);
    n->movement_layout_valid=ok;
    bool input_prompt=view.paused || view.request.pending || view.direction.active || view.quantity_active ||
        view.temporary.store_open || view.temporary.document_open || view.temporary.sell_pending ||
        view.message_input.active||view.item_selector.phase!=SV_ITEM_SELECT_CLOSED||n->items.page.kind!=SV_ITEM_LIST_CLOSED;
    sv_cursor_wait(n->renderer,!input_prompt && (view.quantity_completed || view.direction.ready ||
        view.map_interaction.pending||view.target_interaction.pending));
    sv_cursor_end(n->renderer);
    return ok;
}
static bool target_hit(SDL_FRect r,float x,float y)
{return r.w>0&&r.h>0&&x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h;}
static bool map_button_cell(const SvNativeMap *n, float x, float y, float scale, int *cell_x, int *cell_y)
{
    const SvMessagesLayout *messages = sv_messages_ui_layout(n->messages);
    return (!messages || !target_hit(messages->topline, x, y)) &&
        sv_map_hit(&n->geometry, x/scale, y/scale, cell_x, cell_y);
}
static void activity_menu_select(SvNativeMap *n, SvAppView view, int index)
{
    n->activity.selected = index;
    if (index == MAP_MENU_LOOK)
        n->request_result = sv_app_look_cell(n->app, view.generation, n->activity.cell_x, n->activity.cell_y);
    else if (index == MAP_MENU_WALK_HERE)
        n->request_result = sv_app_walk_to_cell(n->app, view.generation, n->activity.cell_x, n->activity.cell_y);
    else if (index == MAP_MENU_SEARCH)
        n->request_result = sv_app_menu_search(n->app, view.generation);
    else
        n->request_result = sv_app_activity_action(n->app, view.generation,
            index == MAP_MENU_SEARCH_MODE ? SV_ACTIVITY_SEARCH_MODE : SV_ACTIVITY_REST);
    /* A click under output pressure leaves its row selected for retry. */
    if (n->request_result != SV_BACKPRESSURE && n->request_result != SV_BUSY)
        n->activity.open = false;
}
static bool activity_menu_open(SvNativeMap *n, SvAppView view, SDL_MouseButtonEvent button)
{
    SDL_Window *window = SDL_GetRenderWindow(n->renderer);
    float density = SDL_GetWindowPixelDensity(window), scale = sv_login_display_scale(window);
    float x = button.x*density, y = button.y*density;
    int cell_x, cell_y, width, height;
    if (!map_button_cell(n, x, y, scale, &cell_x, &cell_y) ||
        !SDL_GetCurrentRenderOutputSize(n->renderer, &width, &height)) return false;
    float unit = ui_scale(n), margin = 6*unit, w = 210*unit, h = (8 + 30*ACTIVITY_MENU_ROWS)*unit;
    if (w + 2*margin > width || h + 2*margin > height) return false;
    n->activity = (SvActivityMenu){.generation = view.generation, .open = true,
        .map_epoch = view.map_interaction.epoch, .cell_x = cell_x, .cell_y = cell_y,
        .bounds = {SDL_clamp(x, margin, width - w - margin),
                   SDL_clamp(y, margin, height - h - margin), w, h}};
    n->hud.pointer_known = false;
    (void)sv_app_cancel_route(n->app, view.generation);
    (void)sv_app_cancel_map_entry(n->app, view.generation);
    (void)sv_app_map_hover(n->app, view.generation, 0, 0, false);
    return true;
}
static bool activity_menu_event(SvNativeMap *n, SvAppView view, const SDL_Event *event)
{
    SvActivityMenu *menu = &n->activity;
    if (!menu->open) return false;
    if (event->type == SDL_EVENT_KEY_DOWN) {
        switch (event->key.key) {
        case SDLK_ESCAPE: menu->open = false; break;
        case SDLK_TAB:
            menu->selected = (menu->selected + (event->key.mod & SDL_KMOD_SHIFT ?
                ACTIVITY_MENU_ROWS - 1 : 1)) % ACTIVITY_MENU_ROWS;
            break;
        case SDLK_UP:
            menu->selected = (menu->selected + ACTIVITY_MENU_ROWS - 1) % ACTIVITY_MENU_ROWS;
            break;
        case SDLK_DOWN: menu->selected = (menu->selected + 1) % ACTIVITY_MENU_ROWS; break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
            if (!event->key.repeat) activity_menu_select(n, view, menu->selected);
            break;
        }
        return true;
    }
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        const char *text = event->text.text;
        if (text && text[0] && !text[1] && text[0] == (view.roguelike ? 'x' : 'l')) {
            activity_menu_select(n, view, MAP_MENU_LOOK);
        } else if (text && text[0] && !text[1] &&
                   (text[0] == 's' || text[0] == 'R' || text[0] == (view.roguelike ? '#' : 'S'))) {
            /* Keep this gesture on the ordinary keyboard/macro path. */
            menu->open = false;
            return false;
        }
        return true;
    }
    bool motion = event->type == SDL_EVENT_MOUSE_MOTION;
    if (!motion && event->type != SDL_EVENT_MOUSE_BUTTON_DOWN)
        return event->type == SDL_EVENT_MOUSE_BUTTON_UP || event->type == SDL_EVENT_MOUSE_WHEEL;
    SDL_Window *window = SDL_GetRenderWindow(n->renderer);
    float density = SDL_GetWindowPixelDensity(window), scale = ui_scale(n);
    float x = (motion ? event->motion.x : event->button.x)*density;
    float y = (motion ? event->motion.y : event->button.y)*density;
    if (motion || event->button.button == SDL_BUTTON_LEFT) {
        for (int index = 0; index < ACTIVITY_MENU_ROWS; ++index) {
            if (!target_hit(activity_row(*menu,index,scale), x, y)) continue;
            menu->selected = index;
            if (!motion) activity_menu_select(n, view, index);
            return true;
        }
        if (motion || target_hit(menu->bounds, x, y)) return true;
    }
    menu->open = false;
    return false;
}
static bool target_event(SvNativeMap *n,SvAppView v,const SDL_Event *event)
{
    if(!v.target_interaction.active)return false;
    sv_app_map_hover(n->app,v.generation,0,0,false);
    if(event->type==SDL_EVENT_WINDOW_RESIZED||event->type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED){
        (void)sv_app_target_cell(n->app,v.generation,-1,-1,false);n->target.valid=false;return false;
    }
    bool pointer=event->type==SDL_EVENT_MOUSE_MOTION||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||
        event->type==SDL_EVENT_MOUSE_BUTTON_UP||event->type==SDL_EVENT_MOUSE_WHEEL;
    if(!pointer)return false;
    SvTargetLayout *l=&n->target;
    if(!n->focused||target_suspended(v)||!l->valid||l->suspended||
       l->generation!=v.generation||l->epoch!=v.target_interaction.epoch||
       (event->common.timestamp&&event->common.timestamp<l->entered_ns))return true;
    bool click=event->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event->button.button==SDL_BUTTON_LEFT;
    if(!click&&event->type!=SDL_EVENT_MOUSE_MOTION)return true;
    SDL_Window *window=SDL_GetRenderWindow(n->renderer);
    float density=SDL_GetWindowPixelDensity(window),scale=sv_login_display_scale(window);
    float x=(click?event->button.x:event->motion.x)*density;
    float y=(click?event->button.y:event->motion.y)*density;
    if(!click&&(target_hit(l->close,x,y)||target_hit(l->toggle,x,y)||target_hit(l->confirm,x,y)))return true;
    if(!target_hit(l->close,x,y)&&!target_hit(l->toggle,x,y)&&!target_hit(l->confirm,x,y)){
        int cell_x,cell_y;
        const SvMessagesLayout *messages=sv_messages_ui_layout(n->messages);
        if(!target_hit(messages->topline,x,y)&&sv_map_hit(&n->geometry,x/scale,y/scale,&cell_x,&cell_y))
            n->request_result=sv_app_target_cell(n->app,v.generation,cell_x,cell_y,click);
        return true;
    }
    SvTargetAction action;int direction=0;bool chosen=true;
    if(target_hit(l->close,x,y))action=SV_TARGET_CANCEL;
    else if(v.target_interaction.pending||v.target_interaction.cell_inspection)return true;
    else if(target_hit(l->toggle,x,y))action=SV_TARGET_TOGGLE;
    else if(target_hit(l->confirm,x,y)&&(!v.target_interaction.look||v.target_interaction.manual))action=SV_TARGET_CONFIRM;
    else chosen=false;
    if(chosen)n->request_result=sv_app_target_action(n->app,v.generation,action,direction);
    return true;
}
static void sync_direction_blocker(SvNativeMap *n,SvAppView view)
{
    if(view.active)
        (void)sv_app_set_direction_blocked(n->app,view.generation,
            n->hud.character_open||sv_messages_ui_open(n->messages)||
            n->items.page.kind!=SV_ITEM_LIST_CLOSED);
}
static bool movement_click(SvNativeMap *n, SvAppView view, SDL_MouseButtonEvent button, bool first_click)
{
    SDL_Keymod mod = SDL_GetModState();
    if (!n->movement_layout_valid || (mod & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
        return false;

    SDL_Window *window = SDL_GetRenderWindow(n->renderer);
    float density = SDL_GetWindowPixelDensity(window), scale = sv_login_display_scale(window);
    int x, y;
    if (!map_button_cell(n, button.x * density, button.y * density, scale, &x, &y))
        return false;

    /* SDL counts the whole uninterrupted series. Each eligible pair selects a destination. */
    if (button.clicks > 1 && first_click) {
        n->request_result = sv_app_walk_to_cell(n->app, view.generation, x, y);
        return true;
    }
    if (button.clicks > 0) {
        n->walk_click_generation = view.generation;
        n->walk_click_epoch = view.map_interaction.epoch;
    }
    return false;
}
bool sv_native_map_event(SvNativeMap *n,const SDL_Event *event)
{
    if(!n||!event)return false;
    SvAppView view=sv_app_view(n->app);
    if(event->type==SDL_EVENT_RENDER_DEVICE_RESET){sv_native_map_reset(n);return true;}
    if(event->type==SDL_EVENT_WINDOW_FOCUS_LOST||event->type==SDL_EVENT_WINDOW_MOUSE_LEAVE){
        if(event->type==SDL_EVENT_WINDOW_FOCUS_LOST){
            n->focused=false;
            (void)sv_app_cancel_route(n->app, view.generation);
        }
        n->hud.pointer_known=false;
        if(view.target_interaction.active)(void)sv_app_target_cell(n->app,view.generation,-1,-1,false);
        sv_app_map_hover(n->app,view.generation,0,0,false);
    }else if(event->type==SDL_EVENT_WINDOW_FOCUS_GAINED)n->focused=true;
    bool layout_changed =
        event->type == SDL_EVENT_WINDOW_RESIZED || event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
        event->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
        event->type == SDL_EVENT_WINDOW_HIDDEN || event->type == SDL_EVENT_WINDOW_MINIMIZED;
    if (layout_changed) {
        n->movement_layout_valid = false;
        n->items.layout_valid = false;
        n->hud.document.bounds=(SDL_FRect){0};
        memset(&n->item_selector,0,sizeof(n->item_selector));
    }
    bool pointer=event->type==SDL_EVENT_MOUSE_MOTION||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||
        event->type==SDL_EVENT_MOUSE_BUTTON_UP||event->type==SDL_EVENT_MOUSE_WHEEL;
    if(view.message_input.active&&!target_suspended(view)) {
        n->walk_click_generation=0;
        n->activity.open=false;
        return pointer;
    }
    if (sv_item_selector_pointer(&n->item_selector,n->app,view,n->renderer,event)) return true;
    if (sv_item_lists_event(&n->items,n->app,view,n->renderer,event,items_available(n,view),
                           !n->focused||items_suspended(view))) {
        sync_direction_blocker(n,view);
        (void)sv_app_cancel_map_entry(n->app,view.generation);
        (void)sv_app_cancel_route(n->app,view.generation);
        (void)sv_app_map_hover(n->app,view.generation,0,0,false);
        return true;
    }
    bool map_actions = map_actions_available(n, view);
    bool first_click = n->walk_click_generation == view.generation &&
        n->walk_click_epoch == view.map_interaction.epoch;
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_KEY_DOWN ||
        event->type == SDL_EVENT_TEXT_INPUT || event->type == SDL_EVENT_WINDOW_MOUSE_LEAVE ||
        !map_actions || layout_changed)
        n->walk_click_generation = 0;
    if (!map_actions || n->activity.generation != view.generation ||
        n->activity.map_epoch != view.map_interaction.epoch || layout_changed)
        n->activity.open = false;
    bool movement_allowed = map_actions && !n->activity.open;
    if (activity_menu_event(n, view, event)) return true;
    if(n->focused&&sv_document_scroll_event(&n->hud.document,n->app,view,n->renderer,
        event,&n->request_result))return true;
    if(view.temporary.document_open&&pointer) {
        if(view.request.pending)
            (void)sv_hud_request_event(&n->hud,n->app,n->renderer,event,&n->request_result);
        return true;
    }
    if(view.direction.active){
        /* The topline takes direction keys and keeps map controls suspended. */
        if(!pointer)return false;
        if(n->focused)sv_app_map_hover(n->app,view.generation,0,0,false);
        return true;
    }
    if(view.direction.ready&&pointer&&!view.request.pending&&!view.temporary.store_open&&
       !view.temporary.document_open&&!view.temporary.sell_pending)return true;
    if(view.target_interaction.active){
        /* Server children own their controls above the suspended map owner;
         * hidden history/Character regions never consume a target gesture. */
        if(sv_hud_request_event(&n->hud,n->app,n->renderer,event,&n->request_result))return true;
        if(target_event(n,view,event))return true;
        return false;
    }
    bool covered_feed=view.map_interaction.overview&&!sv_messages_ui_open(n->messages)&&pointer;
    if(!n->hud.character_open&&!covered_feed&&sv_messages_ui_event(n->messages,n->app,n->renderer,event)){
        if(sv_messages_ui_open(n->messages))n->hud.character_open=false;
        sync_direction_blocker(n,view);
        sv_app_map_hover(n->app,view.generation,0,0,false);return true;
    }
    if(sv_overview_ui_event(n->overview,n->app,n->renderer,event)){
        sv_app_map_hover(n->app,view.generation,0,0,false);return true;
    }
    if(sv_hud_request_event(&n->hud,n->app,n->renderer,event,&n->request_result)){
        sv_app_map_hover(n->app,view.generation,0,0,false);return true;
    }
    if(view.map_interaction.overview||view.map_interaction.locate){
        if(event->type==SDL_EVENT_MOUSE_MOTION)sv_app_map_hover(n->app,view.generation,0,0,false);
        return false;
    }
    if (map_actions && event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_RIGHT && activity_menu_open(n, view, event->button)) return true;
    if(sv_hud_event(&n->hud,view,event)){
        sync_direction_blocker(n,view);
        sv_app_map_hover(n->app,view.generation,0,0,false);return true;
    }
    if (movement_allowed && event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_LEFT)
        return movement_click(n, view, event->button, first_click);
    if(event->type==SDL_EVENT_MOUSE_MOTION){
        SDL_Window *window=SDL_GetRenderWindow(n->renderer);
        float density=SDL_GetWindowPixelDensity(window),scale=sv_login_display_scale(window);
        int x=0,y=0;bool hit=n->focused&&!n->hud.character_open&&
            sv_map_hit(&n->geometry,event->motion.x*density/scale,event->motion.y*density/scale,&x,&y);
        sv_app_map_hover(n->app,view.generation,x,y,hit);return true;
    }
    return false;
}
SvResult sv_native_map_tick(SvNativeMap *n,uint64_t now)
{
    if(!n)return SV_INVALID;
    if(n->request_result!=SV_OK&&n->request_result!=SV_WAITING&&n->request_result!=SV_STALE&&
       n->request_result!=SV_BUSY&&n->request_result!=SV_BACKPRESSURE)return n->request_result;
    SvMapEffects *e=sv_app_map_effects(n->app);SvWeatherSound sound;
    /* C055 playback is optional and not active in this host. Consume every
     * occurrence explicitly so a bounded audio queue cannot freeze visuals. */
    while(sv_map_effects_sound(e,&sound,false)==SV_OK){
        if(!n->sound_notice){fprintf(stderr,"SV map weather audio unavailable: C055 consumer pending; acknowledging optional intents\n");n->sound_notice=true;}
        n->sound_sequence=sound.sequence;
        if(sv_map_effects_sound(e,&sound,true)!=SV_OK)return SV_INVALID;
    }
    SvAppView view=sv_app_view(n->app);
    sv_item_lists_sync(&n->items,n->app,view);
    sync_direction_blocker(n,view);
    return sv_app_tick_map(n->app,view.generation,now);
}
const SvMapGeometry *sv_native_map_geometry_view(const SvNativeMap *n){return n?&n->geometry:NULL;}
const SvOverviewLayout *sv_native_map_overview_layout(const SvNativeMap *n){return n?sv_overview_ui_layout(n->overview):NULL;}
const SvHudRequestLayout *sv_native_map_request_layout(const SvNativeMap *n){return n?&n->hud.request:NULL;}
const SvTargetLayout *sv_native_map_target_layout(const SvNativeMap *n){return n?&n->target:NULL;}
const SvItemLists *sv_native_map_item_lists(const SvNativeMap *n){return n?&n->items:NULL;}

bool sv_native_map_message_text_input(const SvNativeMap *n)
{
    if(!n||!sv_messages_ui_open(n->messages))return false;
    SvAppView view=sv_app_view(n->app);
    return !view.direction.active&&!view.direction.ready&&!view.target_interaction.active;
}
const SvMessagesLayout *sv_native_map_messages_layout(const SvNativeMap *n)
{return n?sv_messages_ui_layout(n->messages):NULL;}
const SvRecall *sv_native_map_recall(const SvNativeMap *n)
{return n?sv_messages_ui_recall(n->messages):NULL;}
