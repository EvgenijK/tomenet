#include "ui/native-map.h"
#include "ui/document.h"
#include "ui/cursor.h"
#include "ui/item-lists.h"
#include "ui/store.h"
#include "ui/widget-settings.h"
#include "input/menu-key.h"
#include "login/ui/scale.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { MAP_MENU_LOOK, MAP_MENU_WALK_HERE, MAP_MENU_SEARCH, MAP_MENU_SEARCH_MODE, MAP_MENU_REST,
    MAP_MENU_FIRE, MAP_MENU_THROW, MAP_MENU_STEAL, MAP_MENU_SPIKE, MAP_MENU_SIP,
    MAP_MENU_TELEKINESIS, MAP_MENU_CLOAK, ACTIVITY_MENU_ROWS };
typedef struct {
    uint64_t generation, map_epoch;
    SDL_FRect bounds, rows[ACTIVITY_MENU_ROWS];
    float scale;
    int selected, first, visible, cell_x, cell_y;
    bool open, pointer_selected;
} SvActivityMenu;
struct SvNativeMap {
    SvApp *app;
    SDL_Renderer *renderer;
    SvFont *text_font,*map_font,*skills_serif,*skills_marks;
    char skills_library[SV_FILE_PATH];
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
    uint64_t font_generation,sound_sequence,presented_direction_sequence;
    uint64_t walk_click_generation, walk_click_epoch;
    bool focused,sound_notice,movement_layout_valid;
    SvResult request_result;
    SvTargetLayout target;
    SvActivityMenu activity;
    SvItemLists items;
    SvNativeStore store;
    SvSidebarItems sidebar_items;
    SvSidebarItemStyle sidebar_style;
    SvWidgetSettingsUi settings;
    SvWidgetSettingsConfig widget_ui;
    SvFilePath settings_target;
    unsigned local_widget_visibility, *widget_visibility;
    SvNativeItemSelector item_selector;
    SvNativeSkills skills;
    SvNativeSpells spells;
    SDL_Texture *animation_frame;
    SvAppView animation_key; /* Owned values only; borrowed fields are cleared. */
    uint64_t animation_at;
    int animation_width,animation_height;
    bool animation_valid;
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
    if (sv_widget_settings_config_load(&n->widget_ui, NULL, NULL, 0) != SV_WIDGET_UI_CONFIG_OK) {
        free(n);
        return NULL;
    }
    n->app=app;n->renderer=r;n->text_font=text;n->map_font=map;n->graphics=graphics;
    n->map_renderer=sv_map_renderer_create();n->overview=sv_overview_ui_create(&n->widget_ui.overview);
    n->messages=sv_messages_ui_create(&n->widget_ui.messages);
    if(!n->map_renderer||!n->overview||!n->messages){sv_native_map_destroy(n);return NULL;}
    n->preferences=sv_hud_preferences(config,options);
    n->items.show_weights=flag(options,"show_weights");
    n->items.show_newest=flag(options,"show_newest");
    n->store.weights=n->items.show_weights;
    n->store.colour_numbers=flag(options,"colourize_bignum");
    n->sidebar_style=(SvSidebarItemStyle){.show_weights=n->items.show_weights,
        .equip_set_colour=flag(options,"equip_set_colour"),.equip_text_colour=flag(options,"equip_text_colour")};
    n->local_widget_visibility=config->widget_visibility;
    n->widget_visibility=&n->local_widget_visibility;
    n->filter=sv_resource_filter(config->pcf_filter,SV_RESOURCE_NEAREST);
    memcpy(n->palette,config->palette,sizeof(n->palette));n->font_generation=1;n->focused=true;
    if(!sv_app_map_effects(app)){sv_native_map_destroy(n);return NULL;}
    return n;
}
void sv_native_map_reset(SvNativeMap *n)
{
    if (!n) return;
    SDL_DestroyTexture(n->animation_frame);n->animation_frame=NULL;n->animation_valid=false;
    sv_ui_circle_reset(n->renderer);
    sv_native_store_reset(n->renderer);
    sv_document_draw_reset(n->renderer);
    sv_map_renderer_reset(n->map_renderer);
    sv_overview_ui_reset(n->overview);
    sv_graphics_reset_renderer(n->graphics);
    sv_messages_ui_reset(n->messages);
    n->hud.request.valid = false;
    n->store.valid = false;
    n->target.valid = false;
    n->activity.open = false;
    n->movement_layout_valid = false;
    n->items.layout_valid = false;
    n->items.menu.open = false;
    sv_native_skills_invalidate(&n->skills);
    sv_native_spells_invalidate(&n->spells);
    sv_sidebar_items_invalidate(&n->sidebar_items);
    sv_widget_settings_invalidate_layout(&n->settings);
    memset(&n->item_selector,0,sizeof(n->item_selector));
    n->walk_click_generation = 0;
}
void sv_native_map_set_widget_settings(SvNativeMap *n,unsigned *visibility,const char *profile_root)
{
    if (!n) return;
    n->animation_valid=false;
    if (visibility) n->widget_visibility=visibility;
    (void)sv_file_path(&n->settings_target,profile_root,"sv/tomenet.cfg",SV_FILE_PROFILE);
}
void sv_native_map_set_widget_ui(SvNativeMap *n, const SvWidgetSettingsConfig *config)
{
    n->animation_valid=false;
    bool prose_changed=strcmp(n->widget_ui.skills.prose_font,config->skills.prose_font)!=0;
    bool marks_changed=strcmp(n->widget_ui.skills.node_font,config->skills.node_font)!=0;
    n->widget_ui = *config;
    if(prose_changed&&n->skills_library[0]){
        SvFilePath path;
        sv_font_close(n->skills_serif);n->skills_serif=NULL;
        if(sv_file_path(&path,n->skills_library,n->widget_ui.skills.prose_font,SV_FILE_BUNDLED))
            n->skills_serif=sv_font_open_file(path.path);
    }
    if(marks_changed&&n->skills_library[0]){
        SvFilePath path;
        sv_font_close(n->skills_marks);n->skills_marks=NULL;
        if(sv_file_path(&path,n->skills_library,n->widget_ui.skills.node_font,SV_FILE_BUNDLED))
            n->skills_marks=sv_font_open_file(path.path);
    }
    n->target.valid = false;
    n->activity.open = false;
    n->hud.widths_selected = false;
    n->items.layout_valid = false;
    n->items.menu.open = false;
    n->sidebar_items.model_valid = false;
    sv_native_skills_invalidate(&n->skills);
    sv_native_spells_invalidate(&n->spells);
    sv_sidebar_items_invalidate(&n->sidebar_items);
    sv_widget_settings_invalidate_layout(&n->settings);
}
void sv_native_map_set_library(SvNativeMap *n,const char *library)
{
    if(!n)return;
    n->animation_valid=false;
    sv_font_close(n->skills_serif);n->skills_serif=NULL;
    sv_font_close(n->skills_marks);n->skills_marks=NULL;
    n->skills_library[0]=0;
    SvFilePath path;
    if(library&&SDL_strlcpy(n->skills_library,library,sizeof(n->skills_library))<sizeof(n->skills_library)){
        if(sv_file_path(&path,library,n->widget_ui.skills.prose_font,SV_FILE_BUNDLED))
            n->skills_serif=sv_font_open_file(path.path);
        if(sv_file_path(&path,library,n->widget_ui.skills.node_font,SV_FILE_BUNDLED))
            n->skills_marks=sv_font_open_file(path.path);
    }
}
void sv_native_map_destroy(SvNativeMap *n)
{if(n){SDL_DestroyTexture(n->animation_frame);sv_font_close(n->skills_serif);sv_font_close(n->skills_marks);sv_map_renderer_destroy(n->map_renderer);sv_overview_ui_destroy(n->overview);sv_messages_ui_destroy(n->messages);free(n);}}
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
    const SvTargetUi *ui = &n->widget_ui.map_controls.target;
    float gap = ui->gap*s, inset = ui->side_inset*s, height = ui->button_height*s;
    float width = SDL_min(ui->maximum_button_width*s,(area.w-2*inset-2*gap)/3);
    float y = area.y+area.h-ui->bottom_inset*s-height;
    l->toggle=l->confirm=l->close=(SDL_FRect){0};
    if (width > 0 && y >= area.y) {
        float x = area.x+area.w-inset-3*width-2*gap;
        l->toggle = (SDL_FRect){x,y,width,height};
        l->confirm = (SDL_FRect){x+width+gap,y,width,height};
        l->close = (SDL_FRect){x+2*(width+gap),y,width,height};
    }
    return true;
}
static bool background(void *context,SDL_FRect area)
{
    SvNativeMap *n=context;const SvMap *map=sv_app_map(n->app);SvFontMetrics font;
    if(!map||!sv_font_metrics(n->map_font,&font))return false;
    float scale=sv_login_display_scale(SDL_GetRenderWindow(n->renderer));
    float text_scale=ui_scale(n);
    const SvHudUi *hud=&n->widget_ui.hud;
    SDL_FRect body=area;
    body.h-=SDL_clamp(hud->map.location_height*text_scale,0,SDL_max(0,area.h-1));
    SDL_FRect footer={area.x,body.y+body.h,area.w,area.h-body.h};
    n->topline=(SDL_FRect){area.x,area.y,area.w,
        SDL_clamp(n->widget_ui.messages.topline.height*text_scale,0,SDL_max(0,body.h-1))};
    body.y+=n->topline.h;
    body.h-=n->topline.h;
    if(!target_layout(n,sv_app_view(n->app),body))return false;
    SDL_FRect logical={body.x/scale,body.y/scale,body.w/scale,body.h/scale};
    if(!sv_map_geometry(&n->geometry,logical,scale,sv_map_rows(map),font.width,font.height))return false;
    if(!sv_ui_fill(n->renderer,area,hud->chrome.map_background))return false;
    SvMapRenderProvider provider={.context=n,.visual=visual,.colour=colour,.overlay=overlay,.direct=direct};
    if(!sv_map_renderer_draw(n->map_renderer,n->renderer,map,&n->geometry,n->map_font,
        n->font_generation,n->filter,n->palette,&provider))return false;
    if(!sv_hud_draw_map_location(n->renderer,n->text_font,footer,text_scale,&n->hud.location,
        hud->map.location_inset,&hud->details.location))return false;
    SDL_FRect rim={area.x-1,area.y-1,area.w+2,area.h+2};
    return sv_ui_outline(n->renderer,rim,hud->chrome.map_border);
}
static bool target_hit(SDL_FRect r,float x,float y)
{return r.w>0&&r.h>0&&x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h;}

static bool target_button(SvNativeMap *n, SDL_FRect rect, const char *label, bool enabled,
    const SvTargetUi *ui, float scale, SDL_FPoint pointer)
{
    if (rect.w <= 0 || rect.h <= 0) return true;
    SDL_Color ink;
    bool hover = n->focused && target_hit(rect,pointer.x,pointer.y);
    return sv_ui_control_draw(n->renderer,(SvUiControl){.bounds=rect,.enabled=enabled},
        &ui->button,hover,false,&ink) &&
        sv_ui_label(n->renderer,n->text_font,rect,label,ui->text_size,scale,ink,true);
}
static bool target_draw(SvNativeMap *n,SvAppView v)
{
    if(!v.target_interaction.active||!n->target.valid)return true;
    SvTargetLayout *l=&n->target;
    if(!SDL_SetRenderDrawBlendMode(n->renderer,SDL_BLENDMODE_BLEND))return false;
    const SvTargetUi *ui = &n->widget_ui.map_controls.target;
    float scale = ui_scale(n);
    SDL_Window *window = SDL_GetRenderWindow(n->renderer);
    SDL_FPoint pointer = {-1,-1};
    if (SDL_GetMouseFocus() == window) {
        float density = SDL_GetWindowPixelDensity(window);
        SDL_GetMouseState(&pointer.x,&pointer.y);
        pointer.x *= density;
        pointer.y *= density;
    }
    bool enabled = !l->suspended && !v.target_interaction.pending && !v.target_interaction.cell_inspection;
    bool look = v.target_interaction.look;
    if (!target_button(n,l->toggle,v.target_interaction.manual?"p Automatic":"p Manual",enabled,ui,scale,pointer) ||
        !target_button(n,l->confirm,look?(v.roguelike?"x Inspect":"l Inspect"):"t Select",
            enabled&&(!look||v.target_interaction.manual),ui,scale,pointer) ||
        !target_button(n,l->close,look?"q Close":"q Cancel",!l->suspended,ui,scale,pointer)) return false;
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
        !view.quantity_completed && !view.direction.sequence && !view.combat_pending && !view.target_interaction.pending &&
        !view.map_interaction.pending && !n->hud.character_open && !sv_messages_ui_open(n->messages) &&
        n->items.page.kind == SV_ITEM_LIST_CLOSED;
}
static bool items_suspended(SvAppView view)
{
    return !view.active || view.context != SV_CONTEXT_GAME || view.paused || view.request.pending ||
        view.direction.sequence || view.combat_pending || view.quantity_active || view.quantity_completed ||
        view.temporary.store_open || view.temporary.sell_pending || view.temporary.document_open ||
        view.map_interaction.pending || view.target_interaction.active || view.target_interaction.pending;
}
static bool items_available(const SvNativeMap *n, SvAppView view)
{
    return n->focused && !items_suspended(view) &&
        !n->hud.character_open && !sv_messages_ui_open(n->messages);
}
static bool sidebar_available(const SvNativeMap *n,SvAppView view)
{
    return items_available(n,view) && !view.message_input.active &&
        (!view.spells||view.spells->stage==SV_SPELL_CLOSED)&&
        !view.map_interaction.overview && !view.map_interaction.locate &&
        view.item_selector.phase==SV_ITEM_SELECT_CLOSED &&
        n->items.page.kind==SV_ITEM_LIST_CLOSED && !n->activity.open &&
        view.generation==n->hud.generation;
}
static bool settings_owns_input(const SvNativeMap *n,SvAppView view)
{
    return n->settings.generation==view.generation && sv_widget_settings_active(&n->settings) &&
        sidebar_available(n,view);
}
static bool sidebar_bag_menu_current(const SvNativeMap *n,SvAppView view)
{
    const SvItemActionMenu *menu=&n->items.menu;
    if(!menu->open||menu->slot<SV_ITEM_BAG_MULTIPLIER)return true;
    SvSidebarItemHit hit=sv_sidebar_items_hit(&n->sidebar_items,sv_app_items(n->app),
        menu->anchor.x,menu->anchor.y);
    return hit.target==SV_SIDEBAR_ITEM_ACTION&&hit.generation==view.generation&&
        hit.slot==menu->slot&&hit.revision==menu->revision&&
        hit.bag_generation==menu->bag_generation;
}
bool sv_native_map_settings_open(const SvNativeMap *n)
{
    return n && settings_owns_input(n,sv_app_view(n->app));
}
static bool activity_menu_draw(SvNativeMap *n, SvAppView view)
{
    SvActivityMenu *menu = &n->activity;
    if (!map_actions_available(n,view) || menu->generation != view.generation ||
        menu->map_epoch != view.map_interaction.epoch) menu->open = false;
    if (!menu->open) return true;
    const SvMapActivityMenuUi *ui = &n->widget_ui.map_controls.activity;
    float scale = menu->scale;
    if (!sv_ui_box(n->renderer,menu->bounds,ui->panel.background,ui->panel.border)) return false;

    const char *names[] = {"Look", "Walk here", view.menu_search_requested ? "Stop search" : "Search once", "Search mode", "Rest",
        "Fire", "Throw item", "Steal", "Spike door", "Drink from fountain", "Open / close mind", "Toggle cloak"};
    const char *keys[] = {view.roguelike ? "x" : "l", "", view.menu_search_requested ? "" : "s", view.roguelike ? "#" : "S", "R",
        view.roguelike?"t":"f", "v", view.roguelike?"Ctrl+A":"j", "Ctrl+S", "_", "p", "V"};
    bool modes[] = {false, false, false, view.movement.searching != 0, view.movement.resting != 0};
    for (int i = menu->first; i < menu->first+menu->visible; ++i) {
        SDL_FRect row = menu->rows[i];
        bool mode=i==MAP_MENU_SEARCH_MODE||i==MAP_MENU_REST;
        bool active = mode && view.movement.current && modes[i], selected = menu->selected == i;
        float status_x = row.x+row.w-(ui->status_inset+(mode?ui->status_width:0))*scale;
        float label_x = row.x+ui->label_inset*scale;
        SDL_FRect key = {row.x+ui->key_inset*scale,row.y,ui->key_width*scale,row.h};
        SDL_FRect name = {label_x,row.y,status_x-label_x-ui->label_gap*scale,row.h};
        SDL_FRect status = {status_x,row.y,ui->status_width*scale,row.h};
        SDL_Color ink;
        if (!sv_ui_control_draw(n->renderer,(SvUiControl){.bounds=row,.enabled=true},
                active?&ui->active_row:&ui->row,selected&&menu->pointer_selected,selected&&!menu->pointer_selected,&ink) ||
            (keys[i][0] && !sv_ui_label(n->renderer,n->text_font,key,keys[i],ui->text_size,scale,ui->shortcut_text,true)) ||
            !sv_ui_label(n->renderer,n->text_font,name,names[i],ui->text_size,scale,ink,false)) return false;
        if (mode &&
            !sv_ui_label(n->renderer,n->text_font,status,!view.movement.current?"?":active?"ON":"OFF",
                ui->text_size,scale,ink,true)) return false;
    }
    return true;
}
static bool school_book_primary(SvNativeMap *n,SvAppView view)
{
    return sv_app_spells_choosing_book(n->app) &&
        (view.item_selector.phase==SV_ITEM_SELECT_CLOSED||view.item_selector.phase==SV_ITEM_SELECT_PICK);
}
static bool store_list(const SvNativeMap *n,SvAppView view)
{
    return n->items.store_focus && n->items.store_visit && n->items.page.kind!=SV_ITEM_LIST_CLOSED &&
        view.store_stage==SV_STORE_ROOT && !view.store_chat && !view.store_book &&
        !view.quantity_active && view.item_selector.phase==SV_ITEM_SELECT_CLOSED;
}

/* A focused pack owns its row navigation, not the shop's hotkeys. The
 * selector takes over during a sale and keeps its normal letter bindings. */
static bool store_list_event(SvNativeMap *n,SvAppView view,const SDL_Event *event)
{
    SvItemLists *lists=&n->items;
    if(lists->menu.open)
        return sv_item_lists_menu_event(lists,n->app,view,n->renderer,event);
    if(!store_list(n,view))return false;
    if(event->type==SDL_EVENT_KEY_DOWN){
        /* Physical page shortcuts take priority over keypad arrows, even
         * after focusing a tab with the mouse (Num Lock may be off). */
        SDL_Scancode code=event->key.scancode;
        if(view.store && view.store_input && view.store->stock_num>view.store_input->page_size &&
           code>=SDL_SCANCODE_KP_1 && code<=SDL_SCANCODE_KP_0 &&
           !(event->key.mod&(SDL_KMOD_SHIFT|SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI))){
            lists->store_focus=false;
            return false;
        }
        SDL_Keycode key=sv_menu_key(event->key.key);
        if(key==SDLK_LEFT||key==SDLK_RIGHT){
            int tab=lists->page.kind==SV_ITEM_LIST_INVENTORY?0:lists->page.kind==SV_ITEM_LIST_EQUIPMENT?1:2;
            int next=SDL_clamp(tab+(key==SDLK_LEFT?-1:1),0,2);
            if(next!=tab)sv_item_lists_open(lists,(SvItemListKind)(SV_ITEM_LIST_INVENTORY+next));
            return true;
        }
        if(key==SDLK_UP||key==SDLK_DOWN||key==SDLK_PAGEUP||key==SDLK_PAGEDOWN||
           key==SDLK_ESCAPE||key==SDLK_RETURN||key==SDLK_KP_ENTER)
            return sv_item_lists_event(lists,n->app,view,n->renderer,event,true,false);
        if(key==SDLK_TAB||key==SDLK_SPACE||(key>=SDLK_0&&key<=SDLK_9))lists->store_focus=false;
    }
    if(event->type==SDL_EVENT_TEXT_INPUT&&event->text.text){
        unsigned char key=(unsigned char)event->text.text[0];
        bool reserved=false;
        for(int i=0;i<SV_STORE_ACTIONS;++i)
            if(view.store->actions[i].action&&view.store->actions[i].letter==key)reserved=true;
        if(!reserved&&((lists->page.kind==SV_ITEM_LIST_BAG&&key=='S')||
           (lists->page.kind==SV_ITEM_LIST_BROWSE&&key>='a'&&key<'a'+SV_ITEM_PACK&&
            sv_items_bag_capacity(sv_app_items(n->app),key-'a'))))
            return sv_item_lists_event(lists,n->app,view,n->renderer,event,true,false);
        lists->store_focus=false;
    }
    return false;
}

/* The shop replaces the ordinary primary. Only children started in this
 * visit belong above it. Documents and requests are drawn later by HUD. */
static bool store_foreground(SvNativeMap *n,SvAppView view,float scale)
{
    sv_item_lists_sync(&n->items,n->app,view);
    bool picker=sv_store_pack_picker(view);
    if(view.store_stage!=SV_STORE_ROOT||view.store_book||view.store_chat||view.quantity_active||
       view.item_selector.phase!=SV_ITEM_SELECT_CLOSED)n->items.menu.open=false;
    bool list=n->items.menu.open;
    bool child=list||view.store_book||view.quantity_active||(!picker&&view.item_selector.phase!=SV_ITEM_SELECT_CLOSED);
    n->store.pack=&n->items;
    n->store.library=n->skills_library;
    n->store.serif=n->skills_serif;
    if(!sv_native_store_draw(&n->store,n->app,view,n->renderer,n->text_font,scale,child,&n->widget_ui))
        return false;
    bool suspended=view.paused||view.request.pending||view.temporary.document_open;
    if(view.store_book)
        return sv_native_spells_draw(&n->spells,n->app,view,n->renderer,n->text_font,n->skills_serif,
            scale,suspended,&n->widget_ui.spells);
    if(picker)return true;
    if(list) {
        /* Scale the shared action menu to the text on both store pages.
         * Keep its row spacing, title and hit regions proportional. */
        const SvItemListUi *ui=&n->widget_ui.item_lists;
        float menu_scale=scale*n->widget_ui.store.text_size/ui->key_size;
        return sv_item_lists_draw(&n->items,n->app,view,n->renderer,n->text_font,
            &(SvHudShortcutLayout){0},menu_scale,true,suspended,ui,&n->widget_ui.hud.shortcuts);
    }
    return sv_item_selector_draw(&n->item_selector,n->app,view,n->renderer,n->text_font,scale,
        &n->widget_ui.item_lists,&n->widget_ui.dialogs);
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
    bool settings_open=settings_owns_input(n,view);
    bool book_primary=school_book_primary(n,view);
    bool book_child=sv_app_spells_choosing_book(n->app)&&!book_primary;
    if(!sv_sidebar_items_draw(&n->sidebar_items,n->renderer,n->text_font,n->app,view,
        &n->hud.sidebar,ui_scale,n->sidebar_style,sidebar_available(n,view)&&!settings_open,
        &n->widget_ui.item_widgets,&n->widget_ui.hud.chrome))return false;
    if(!view.temporary.store_open&&n->items.page.kind==SV_ITEM_LIST_CLOSED&&!sidebar_bag_menu_current(n,view))
        n->items.menu.open=false;
    bool overview=view.target_interaction.active||
        sv_overview_ui_draw(n->overview,n->app,n->renderer,n->text_font,n->map_font,
            n->graphics,view,ui_scale,n->filter);
    if(!overview||!sv_messages_ui_draw(n->messages,n->app,n->renderer,n->text_font,view,panel,n->topline,ui_scale,n->hud.character_open,&n->widget_ui.hud.chrome))return false;
    /* Keep the map and feed visible while typing. The active interaction
     * retains its selection but must not accept clicks from the old layout. */
    if(sv_messages_ui_composing(&view)){
        n->store.valid=false;
        n->store.click_id=0;
        n->items.menu.open=false;
        return true;
    }
    if(view.temporary.store_open)return store_foreground(n,view,ui_scale);
    return target_draw(n,view)&&activity_menu_draw(n,view)&&
        sv_item_lists_draw(&n->items,n->app,view,n->renderer,n->text_font,&n->hud.shortcuts,ui_scale,
            items_available(n,view)&&!settings_open,items_suspended(view),&n->widget_ui.item_lists,&n->widget_ui.hud.shortcuts)&&
        sv_native_skills_draw(&n->skills,n->app,view,n->renderer,n->text_font,n->skills_serif,n->skills_marks,
            &n->hud.shortcuts,ui_scale,target_suspended(view)||view.message_input.active||
            view.direction.sequence||view.target_interaction.active||settings_open,
            &n->widget_ui.skills,&n->widget_ui.hud.shortcuts)&&
        sv_native_spells_draw(&n->spells,n->app,view,n->renderer,n->text_font,n->skills_serif,
            ui_scale,target_suspended(view)||view.message_input.active||
            view.direction.sequence||view.target_interaction.active||settings_open||book_child,&n->widget_ui.spells)&&
        (book_primary||sv_item_selector_draw(&n->item_selector,n->app,view,n->renderer,n->text_font,ui_scale,
            &n->widget_ui.item_lists,&n->widget_ui.dialogs))&&
        (!settings_open || sv_widget_settings_draw(&n->settings,&n->widget_ui,n->renderer,n->text_font,ui_scale));
}
static bool draw_scene(void *context,SvAppView view)
{
    SvNativeMap *n=context;if(!n||view.generation!=sv_app_view(n->app).generation)return false;
    /* A new map primary replaces Character; closing it must not resurrect the
     * already-replaced primary. Server requests merely suspend this owner. */
    if(!view.target_interaction.active&&(view.map_interaction.overview||view.map_interaction.locate))n->hud.character_open=false;
    if(view.skills.surface!=SV_SKILLS_CLOSED||(view.spells&&view.spells->stage!=SV_SPELL_CLOSED)){
        n->hud.character_open=false;
        if(!view.temporary.store_open&&n->items.page.kind!=SV_ITEM_LIST_CLOSED&&!view.item_parent_active&&
           !(view.spells&&view.spells->browse))
            sv_item_lists_open(&n->items,SV_ITEM_LIST_CLOSED);
        n->activity.open=false;
    }
    if(sv_widget_settings_active(&n->settings)&&n->settings.generation!=view.generation)
        sv_widget_settings_reset(&n->settings);
    if(!view.temporary.store_open&&n->items.page.kind==SV_ITEM_LIST_CLOSED && !sidebar_available(n,view))n->items.menu.open=false;
    if(sv_widget_settings_active(&n->settings)&&!settings_owns_input(n,view))
        sv_widget_settings_invalidate_layout(&n->settings);
    n->preferences.widget_visibility=sv_widget_settings_visibility(&n->settings,*n->widget_visibility);
    n->preferences.bags_height=sv_sidebar_bags_height(&n->sidebar_items,sv_app_items(n->app),view.generation,&n->widget_ui.item_widgets);
    n->preferences.controls_blocked=sv_widget_settings_active(&n->settings)||view.skills.surface!=SV_SKILLS_CLOSED;
    float scale=sv_login_display_scale(SDL_GetRenderWindow(n->renderer));
    return sv_hud_draw_scene_layered(&n->hud,n->renderer,n->text_font,view,n->preferences,scale,
        n->font_generation,background,n,foreground,n,&n->widget_ui);
}
static bool animation_key(SvNativeMap *n,SvAppView view,SvAppView *key)
{
    if(!view.active||view.context!=SV_CONTEXT_GAME||view.paused||view.request.pending||
       view.quantity_active||view.quantity_completed||view.message_input.active||
       view.temporary.store_open||view.temporary.document_open||view.temporary.sell_pending||
       view.item_selector.phase!=SV_ITEM_SELECT_CLOSED||view.skills.surface!=SV_SKILLS_CLOSED||
       (view.spells&&view.spells->stage!=SV_SPELL_CLOSED)||n->hud.character_open||
       n->items.page.kind!=SV_ITEM_LIST_CLOSED||n->items.menu.open||n->activity.open||
       sv_messages_ui_open(n->messages)||sv_widget_settings_active(&n->settings)||
       n->hud.status_tooltip_visible)return false;
    *key=view;
    key->spells=NULL;key->document=NULL;key->store=NULL;key->store_input=NULL;
    key->item_selector=(SvItemSelectorView){0};
    key->revision=key->flush_sequence=key->flush_due_ms=0;
    key->map_interaction.revision=0;
    return true;
}
static bool animation_scene(SvNativeMap *n,SvAppView view,bool reuse)
{
    SvAppView key;int width,height;
    if(SDL_GetRenderTarget(n->renderer)||SDL_RenderViewportSet(n->renderer)||
       SDL_RenderClipEnabled(n->renderer)||!animation_key(n,view,&key)||
       !SDL_GetCurrentRenderOutputSize(n->renderer,&width,&height)) {
        n->animation_valid=false;return draw_scene(n,view);
    }
    if(!n->animation_frame||width!=n->animation_width||height!=n->animation_height) {
        SDL_DestroyTexture(n->animation_frame);n->animation_valid=false;
        n->animation_frame=SDL_CreateTexture(n->renderer,SDL_PIXELFORMAT_RGBA8888,
            SDL_TEXTUREACCESS_TARGET,width,height);
        if(!n->animation_frame)return draw_scene(n,view);
        n->animation_width=width;n->animation_height=height;
        if(!SDL_SetTextureBlendMode(n->animation_frame,SDL_BLENDMODE_NONE))return false;
    }
    /* Repaint HUD time effects at least every 32ms even during a long burst.
     * Any semantic UI change or native gesture invalidates reuse immediately. */
    bool cached=reuse&&n->animation_valid&&SDL_GetTicks()-n->animation_at<32&&
        !memcmp(&key,&n->animation_key,sizeof(key));
    SDL_Rect viewport,clip;bool explicit_view=SDL_RenderViewportSet(n->renderer);
    bool clipped=SDL_RenderClipEnabled(n->renderer);
    if(!SDL_GetRenderViewport(n->renderer,&viewport)||!SDL_GetRenderClipRect(n->renderer,&clip)||
       !SDL_SetRenderTarget(n->renderer,n->animation_frame))return false;
    bool ok;
    if(cached) {
        SvMapRenderProvider provider={.context=n,.visual=visual,.colour=colour,.overlay=overlay,.direct=direct};
        ok=sv_map_renderer_draw(n->map_renderer,n->renderer,sv_app_map(n->app),&n->geometry,
            n->map_font,n->font_generation,n->filter,n->palette,&provider);
    } else {
        ok=draw_scene(n,view);n->animation_at=SDL_GetTicks();
        n->animation_key=key;
    }
    bool restored=SDL_SetRenderTarget(n->renderer,NULL)&&
        SDL_SetRenderViewport(n->renderer,explicit_view?&viewport:NULL)&&
        SDL_SetRenderClipRect(n->renderer,clipped?&clip:NULL);
    n->animation_valid=ok&&restored;
    return n->animation_valid&&SDL_RenderTexture(n->renderer,n->animation_frame,NULL,NULL);
}
static bool draw_map_frame(void *context,SvAppView view,bool animation)
{
    SvNativeMap *n=context;if(!n)return false;
    sv_cursor_begin(n->renderer);
    bool ok=animation_scene(n,view,animation);
    n->movement_layout_valid=ok;
    n->presented_direction_sequence=ok?view.direction.sequence:0;
    bool input_prompt=view.paused || view.request.pending || view.direction.active || view.quantity_active ||
        view.temporary.store_open || view.temporary.document_open || view.temporary.sell_pending ||
        view.message_input.active||view.item_selector.phase!=SV_ITEM_SELECT_CLOSED||n->items.page.kind!=SV_ITEM_LIST_CLOSED||
        view.skills.surface!=SV_SKILLS_CLOSED;
    sv_cursor_wait(n->renderer,!input_prompt && (view.quantity_completed || view.direction.ready ||
        view.map_interaction.pending||view.target_interaction.pending));
    sv_cursor_end(n->renderer);
    return ok;
}
bool sv_native_map_draw(void *context,SvAppView view)
{return draw_map_frame(context,view,false);}
bool sv_native_map_draw_animation(void *context,SvAppView view)
{return draw_map_frame(context,view,true);}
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
    else if(index>=MAP_MENU_FIRE) {
        static const SvCombatAction actions[]={SV_COMBAT_FIRE,SV_COMBAT_THROW,SV_COMBAT_STEAL,
            SV_COMBAT_SPIKE,SV_COMBAT_SIP,SV_COMBAT_TELEKINESIS,SV_COMBAT_CLOAK};
        n->request_result=sv_app_combat_action(n->app,view.generation,actions[index-MAP_MENU_FIRE]);
    } else
        n->request_result = sv_app_activity_action(n->app, view.generation,
            index == MAP_MENU_SEARCH_MODE ? SV_ACTIVITY_SEARCH_MODE : SV_ACTIVITY_REST);
    /* A click under output pressure leaves its row selected for retry. */
    if (n->request_result != SV_BACKPRESSURE && n->request_result != SV_BUSY)
        n->activity.open = false;
}
static void activity_menu_rows(SvNativeMap *n)
{
    SvActivityMenu *menu=&n->activity;
    const SvMapActivityMenuUi *ui=&n->widget_ui.map_controls.activity;
    if(menu->selected<menu->first)menu->first=menu->selected;
    if(menu->selected>=menu->first+menu->visible)menu->first=menu->selected-menu->visible+1;
    menu->first=SDL_clamp(menu->first,0,ACTIVITY_MENU_ROWS-menu->visible);
    SDL_zero(menu->rows);
    for(int i=menu->first;i<menu->first+menu->visible;++i) {
        float inset=ui->inset*menu->scale,step=(ui->row_height+ui->row_gap)*menu->scale;
        menu->rows[i]=(SDL_FRect){menu->bounds.x+inset,menu->bounds.y+inset+(i-menu->first)*step,
            menu->bounds.w-2*inset,ui->row_height*menu->scale};
    }
}
static bool activity_menu_open(SvNativeMap *n, SvAppView view, SDL_MouseButtonEvent button)
{
    SDL_Window *window = SDL_GetRenderWindow(n->renderer);
    float density = SDL_GetWindowPixelDensity(window), scale = sv_login_display_scale(window);
    float x = button.x*density, y = button.y*density;
    int cell_x, cell_y, width, height;
    if (!map_button_cell(n, x, y, scale, &cell_x, &cell_y) ||
        !SDL_GetCurrentRenderOutputSize(n->renderer, &width, &height)) return false;
    const SvMapActivityMenuUi *ui = &n->widget_ui.map_controls.activity;
    float unit = ui_scale(n), margin = ui->margin*unit, w = ui->width*unit;
    int visible=SDL_min(ACTIVITY_MENU_ROWS,(int)((height-2*margin-2*ui->inset*unit+ui->row_gap*unit)/
        ((ui->row_height+ui->row_gap)*unit)));
    if(visible<1)return false;
    float h = (2*ui->inset + visible*ui->row_height + (visible-1)*ui->row_gap)*unit;
    w=SDL_min(w,width-2*margin);
    if(w<=2*ui->inset*unit)return false;
    SDL_FRect bounds = {SDL_clamp(x,margin,width-w-margin),SDL_clamp(y,margin,height-h-margin),w,h};
    n->activity = (SvActivityMenu){.generation=view.generation,.open=true,.scale=unit,
        .map_epoch=view.map_interaction.epoch,.visible=visible,.cell_x=cell_x,.cell_y=cell_y,.bounds=bounds};
    activity_menu_rows(n);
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
        switch (sv_menu_key(event->key.key)) {
        case SDLK_ESCAPE: menu->open = false; break;
        case SDLK_TAB:
            menu->pointer_selected = false;
            menu->selected = SDL_clamp(menu->selected + (event->key.mod & SDL_KMOD_SHIFT ? -1 : 1),
                0,ACTIVITY_MENU_ROWS-1);
            break;
        case SDLK_UP:
            menu->pointer_selected = false;
            menu->selected = SDL_max(0,menu->selected-1);
            break;
        case SDLK_DOWN:
            menu->pointer_selected = false;
            menu->selected = SDL_min(ACTIVITY_MENU_ROWS-1,menu->selected+1);
            break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
            if (!event->key.repeat) activity_menu_select(n, view, menu->selected);
            break;
        default:
            if(!event->key.repeat&&(event->key.mod&SDL_KMOD_CTRL)) {
                if(event->key.key==SDLK_S)activity_menu_select(n,view,MAP_MENU_SPIKE);
                else if(view.roguelike&&event->key.key==SDLK_A)activity_menu_select(n,view,MAP_MENU_STEAL);
            }
            break;
        }
        activity_menu_rows(n);
        return true;
    }
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        const char *text = event->text.text;
        if(text&&text[0]&&!text[1]) {
            int selected=text[0]==(view.roguelike?'t':'f')?MAP_MENU_FIRE:
                text[0]=='v'?MAP_MENU_THROW:!view.roguelike&&text[0]=='j'?MAP_MENU_STEAL:
                text[0]=='_'?MAP_MENU_SIP:text[0]=='p'?MAP_MENU_TELEKINESIS:
                text[0]=='V'?MAP_MENU_CLOAK:-1;
            if(selected>=0){activity_menu_select(n,view,selected);return true;}
        }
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
    if(event->type==SDL_EVENT_MOUSE_WHEEL) {
        menu->pointer_selected=false;
        menu->selected=SDL_clamp(menu->selected-(int)event->wheel.y,0,ACTIVITY_MENU_ROWS-1);
        activity_menu_rows(n);return true;
    }
    bool motion = event->type == SDL_EVENT_MOUSE_MOTION;
    if (!motion && event->type != SDL_EVENT_MOUSE_BUTTON_DOWN)
        return event->type == SDL_EVENT_MOUSE_BUTTON_UP || event->type == SDL_EVENT_MOUSE_WHEEL;
    SDL_Window *window = SDL_GetRenderWindow(n->renderer);
    float density = SDL_GetWindowPixelDensity(window);
    float x = (motion ? event->motion.x : event->button.x)*density;
    float y = (motion ? event->motion.y : event->button.y)*density;
    if (motion || event->button.button == SDL_BUTTON_LEFT) {
        for (int index = 0; index < ACTIVITY_MENU_ROWS; ++index) {
            if (!target_hit(menu->rows[index],x,y)) continue;
            menu->pointer_selected = true;
            menu->selected = index;
            if (!motion) activity_menu_select(n, view, index);
            return true;
        }
        if (motion || target_hit(menu->bounds, x, y)) return true;
    }
    menu->open = false;
    return true;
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
    if(event->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event->button.button==SDL_BUTTON_RIGHT&&
       v.direction.targeting&&(v.direction.combat||
       (v.spells&&v.spells->stage==SV_SPELL_DIRECTION))) {
        n->request_result=sv_app_target_action(n->app,v.generation,SV_TARGET_CANCEL,0);
        return true;
    }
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
            n->items.page.kind!=SV_ITEM_LIST_CLOSED||n->items.menu.open||
            settings_owns_input(n,view));
}
static void claim_local_input(SvNativeMap *n,SvAppView view)
{
    n->walk_click_generation=0;
    sync_direction_blocker(n,view);
    (void)sv_app_cancel_map_entry(n->app,view.generation);
    (void)sv_app_cancel_route(n->app,view.generation);
    (void)sv_app_map_hover(n->app,view.generation,0,0,false);
}
static bool widget_settings_event(SvNativeMap *n,SvAppView view,const SDL_Event *event)
{
    if(sv_widget_settings_active(&n->settings)&&n->settings.generation!=view.generation)
        sv_widget_settings_reset(&n->settings);
    if(!sidebar_available(n,view))return false;
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(n->renderer));
    if(settings_owns_input(n,view)) {
        SDL_Event local=*event;
        switch(local.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            local.button.x*=density;
            local.button.y*=density;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            local.motion.x*=density;
            local.motion.y*=density;
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        case SDL_EVENT_TEXT_INPUT:
        case SDL_EVENT_TEXT_EDITING:
        case SDL_EVENT_MOUSE_WHEEL:
            break;
        default:
            return false;
        }
        bool click=local.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&local.button.button==SDL_BUTTON_LEFT;
        if(click&&n->items.layout_valid&&n->settings.layer==SV_WIDGET_SETTINGS_MENU&&
           target_hit(n->items.game_menu,local.button.x,local.button.y))
            sv_widget_settings_reset(&n->settings);
        else {
            unsigned before=sv_widget_settings_visibility(&n->settings,*n->widget_visibility);
            sv_widget_settings_event(&n->settings,n->widget_visibility,&n->settings_target,&n->widget_ui,&local);
            if(before!=sv_widget_settings_visibility(&n->settings,*n->widget_visibility)) {
                n->movement_layout_valid=false;
                sv_sidebar_items_invalidate(&n->sidebar_items);
            }
        }
        sync_direction_blocker(n,view);
        return true;
    }
    if(n->items.menu.open)return false;
    bool escape=event->type==SDL_EVENT_KEY_DOWN&&event->key.key==SDLK_ESCAPE&&
        !(event->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI|SDL_KMOD_SHIFT));
    bool click=n->items.layout_valid&&event->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&
        event->button.button==SDL_BUTTON_LEFT&&
        target_hit(n->items.game_menu,event->button.x*density,event->button.y*density);
    if(!escape&&!click)return false;
    if(click||!event->key.repeat) {
        sv_widget_settings_open(&n->settings,view.generation);
        claim_local_input(n,view);
    }
    return true;
}
static bool sidebar_item_event(SvNativeMap *n,SvAppView view,const SDL_Event *event)
{
    if(!sidebar_available(n,view))return false;
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(n->renderer));
    if(event->type==SDL_EVENT_MOUSE_WHEEL)
        return sv_sidebar_items_scroll(&n->sidebar_items,event->wheel.mouse_x*density,
            event->wheel.mouse_y*density,event->wheel.y);
    if(event->type!=SDL_EVENT_MOUSE_BUTTON_DOWN||event->button.button!=SDL_BUTTON_LEFT)return false;
    SDL_FPoint point={event->button.x*density,event->button.y*density};
    if(!target_hit(n->hud.sidebar.inventory,point.x,point.y)&&
       !target_hit(n->hud.sidebar.equipment,point.x,point.y)&&
       !target_hit(n->hud.sidebar.bags,point.x,point.y))return false;
    const SvItems *items=sv_app_items(n->app);
    SvSidebarItemHit hit=sv_sidebar_items_hit(&n->sidebar_items,items,point.x,point.y);
    if(hit.generation!=view.generation)return true;
    bool opened=false;
    switch(hit.target) {
    case SV_SIDEBAR_INVENTORY:
    case SV_SIDEBAR_EQUIPMENT:
        sv_item_lists_open(&n->items,hit.target==SV_SIDEBAR_EQUIPMENT?SV_ITEM_LIST_EQUIPMENT:SV_ITEM_LIST_INVENTORY);
        opened=true;
        break;
    case SV_SIDEBAR_BROWSE:
        opened=sv_item_lists_open_browse(&n->items,n->app);
        break;
    case SV_SIDEBAR_BAG:
        if(hit.bag_generation==sv_items_bag_generation(items,hit.slot))
            opened=sv_item_lists_open_bag(&n->items,n->app,hit.slot);
        break;
    case SV_SIDEBAR_ITEM_ACTION:
        if(hit.slot<SV_ITEM_BAG_MULTIPLIER||
           hit.bag_generation==sv_items_bag_generation(items,hit.slot/SV_ITEM_BAG_MULTIPLIER-1))
            opened=sv_item_lists_open_action(&n->items,n->app,view,
                (SvItemListRow){.slot=hit.slot,.revision=hit.revision},point);
        break;
    case SV_SIDEBAR_NONE:
        break;
    }
    if(opened)claim_local_input(n,view);
    return true;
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
bool sv_native_map_input_event(SvNativeMap *n,SvNativeInput *input,const SDL_Event *event)
{
    if(!n||!input||!event)return false;
    if(sv_native_input_consume_companion(input,event))return true;
    n->spells.companion_text=0;
    bool handled=sv_native_map_event(n,event);
    if(handled&&n->spells.companion_text){
        input->paired_keypad_text=n->spells.companion_text;
        input->paired_window=event->key.windowID;
    }
    if(handled&&event->type==SDL_EVENT_KEY_DOWN&&sv_menu_keypad_text(event->key.scancode)){
        SvAppView view=sv_app_view(n->app);
        bool editing=view.request.pending||view.quantity_active||view.message_input.active||view.store_stage==SV_STORE_QUANTITY||
            view.document_input.edit!=SV_DOCUMENT_EDIT_NONE||view.item_selector.phase==SV_ITEM_SELECT_NAME||
            view.skills.prompt!=SV_SKILLS_PROMPT_NONE||
            (view.spells&&view.spells->stage==SV_SPELL_TEXT)||sv_messages_ui_editing(n->messages);
        if(!editing){input->paired_keypad_text=sv_menu_keypad_text(event->key.scancode);input->paired_window=event->key.windowID;}
    }
    return handled;
}
bool sv_native_map_event(SvNativeMap *n,const SDL_Event *event)
{
    if(!n||!event)return false;
    n->animation_valid=false;
    SvAppView view=sv_app_view(n->app);
    if(event->type==SDL_EVENT_RENDER_DEVICE_RESET){sv_native_map_reset(n);return true;}
    if(event->type==SDL_EVENT_WINDOW_FOCUS_LOST||event->type==SDL_EVENT_WINDOW_MOUSE_LEAVE){
        if(event->type==SDL_EVENT_WINDOW_FOCUS_LOST){
            n->focused=false;
            (void)sv_app_cancel_route(n->app, view.generation);
        }
        n->hud.pointer_known=false;
        n->items.menu.open=false;
        sv_widget_settings_invalidate_layout(&n->settings);
        if(view.target_interaction.active)(void)sv_app_target_cell(n->app,view.generation,-1,-1,false);
        sv_app_map_hover(n->app,view.generation,0,0,false);
    }else if(event->type==SDL_EVENT_WINDOW_FOCUS_GAINED)n->focused=true;
    bool layout_changed =
        event->type == SDL_EVENT_WINDOW_RESIZED || event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
        event->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
        event->type == SDL_EVENT_WINDOW_HIDDEN || event->type == SDL_EVENT_WINDOW_MINIMIZED;
    if (layout_changed) {
        n->activity.open=false;
        n->movement_layout_valid = false;
        n->target.valid = false;
        n->items.layout_valid = false;
        n->items.menu.open = false;
        sv_native_skills_invalidate(&n->skills);
        sv_native_spells_invalidate(&n->spells);
        sv_sidebar_items_invalidate(&n->sidebar_items);
        sv_widget_settings_invalidate_layout(&n->settings);
        sv_overview_ui_invalidate_layout(n->overview);
        n->hud.request.valid=false;
        n->hud.document.bounds=(SDL_FRect){0};
        n->store.valid=false;
        n->hud.widget=(SDL_FRect){0};
        n->hud.character_primary=n->hud.character_widget=(SvHudCharacterLayout){0};
        n->hud.shortcuts=(SvHudShortcutLayout){0};
        memset(&n->item_selector,0,sizeof(n->item_selector));
    }
    bool pointer=event->type==SDL_EVENT_MOUSE_MOTION||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||
        event->type==SDL_EVENT_MOUSE_BUTTON_UP||event->type==SDL_EVENT_MOUSE_WHEEL;
    if(view.temporary.store_open){
        n->walk_click_generation=0;
        n->activity.open=false;
        if(sv_hud_request_event(&n->hud,n->app,n->renderer,event,&n->request_result))return true;
        if(view.request.pending||view.paused||!n->focused||sv_messages_ui_composing(&view))return pointer;
        if(!view.temporary.document_open){
            sv_item_lists_sync(&n->items,n->app,view);
            if(view.store_book)return sv_native_spells_event(&n->spells,n->app,view,n->renderer,event,false)||pointer;
            if(!sv_store_pack_picker(view)&&sv_item_selector_pointer(&n->item_selector,n->app,view,n->renderer,event))return true;
            if(store_list_event(n,view,event))return true;
            if(pointer)n->request_result=sv_native_store_pointer(&n->store,n->app,view,n->renderer,event);
            return pointer;
        }
    }
    if(sv_messages_ui_composing(&view)) {
        n->walk_click_generation=0;
        n->activity.open=false;
        return pointer;
    }
    bool book_primary=school_book_primary(n,view);
    bool book_child=sv_app_spells_choosing_book(n->app)&&!book_primary;
    if(book_primary&&sv_native_spells_event(&n->spells,n->app,view,n->renderer,event,
        !n->focused||target_suspended(view)||view.message_input.active||view.direction.sequence||
        view.target_interaction.active))return true;
    if(!book_primary&&sv_item_selector_pointer(&n->item_selector,n->app,view,n->renderer,event))return true;
    if(!book_primary&&sv_native_spells_event(&n->spells,n->app,view,n->renderer,event,
        !n->focused||target_suspended(view)||view.message_input.active||view.direction.sequence||
        view.target_interaction.active||book_child))return true;
    if(view.spells&&view.spells->stage!=SV_SPELL_CLOSED&&view.spells->stage!=SV_SPELL_DIRECTION&&
       !view.request.pending&&!view.paused&&
       !view.temporary.document_open&&!view.temporary.store_open)return false;
    if(sv_native_skills_event(&n->skills,n->app,view,n->renderer,event,
        !n->focused||target_suspended(view)||view.message_input.active||view.direction.sequence||
        view.target_interaction.active))return true;
    if(view.skills.surface!=SV_SKILLS_CLOSED&&!view.request.pending&&!view.paused&&
       !view.temporary.document_open&&!view.temporary.store_open)return false;
    if(n->movement_layout_valid&&sidebar_available(n,view)&&
       event->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event->button.button==SDL_BUTTON_LEFT){
        float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(n->renderer));
        SDL_FPoint point={event->button.x*density,event->button.y*density};
        const SvUiControl shortcuts[]={
            {0,n->hud.shortcuts.skills,true},{1,n->hud.shortcuts.abilities,true}};
        const SvUiControl *hit=sv_ui_control_at(shortcuts,SDL_arraysize(shortcuts),point);
        if(hit){n->request_result=sv_app_skills_open(n->app,view.generation,hit->id==1);
            claim_local_input(n,view);return true;}
    }
    if(widget_settings_event(n,view,event))return true;
    if(n->items.page.kind==SV_ITEM_LIST_CLOSED && n->items.menu.open) {
        if(!sidebar_available(n,view))n->items.menu.open=false;
        else {
            if(!sidebar_bag_menu_current(n,view)) {
                n->items.menu.open=false;
                sync_direction_blocker(n,view);
                return true;
            }
            bool consumed=sv_item_lists_menu_event(&n->items,n->app,view,n->renderer,event);
            if(!consumed&&n->movement_layout_valid)(void)sidebar_item_event(n,view,event);
            sync_direction_blocker(n,view);
            if(consumed||pointer)return true;
        }
    }
    if (sv_item_lists_event(&n->items,n->app,view,n->renderer,event,items_available(n,view),
                           !n->focused||items_suspended(view))) {
        claim_local_input(n,view);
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
        if(sv_hud_request_event(&n->hud,n->app,n->renderer,event,&n->request_result))return true;
        if(n->focused&&!view.paused&&event->type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
            const SvDocumentViewport *doc=&n->hud.document;
            bool current=doc->valid&&doc->generation==view.generation&&
                doc->sequence==view.temporary.document_sequence;
            float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(n->renderer));
            if(current&&doc->bounds.w>0&&!target_hit(doc->bounds,event->button.x*density,event->button.y*density))
                n->request_result=sv_app_close_temporary(n->app,view.generation,
                    view.temporary.document_sequence,true);
        }
        return true;
    }
    if(view.direction.active&&!view.direction.targeting){
        if(!pointer)return false;
        if(n->focused)sv_app_map_hover(n->app,view.generation,0,0,false);
        /* A direction click is a new C018 target acquisition, never blind5
         * against an older target. The app retains the exact cell through
         * server cursor replies and output pressure before activating. */
        if(n->focused&&n->movement_layout_valid&&
           n->presented_direction_sequence==view.direction.sequence&&
           view.generation==n->hud.generation&&
           (view.direction.combat||(view.spells&&view.spells->stage==SV_SPELL_DIRECTION))&&
           !target_suspended(view)&&event->type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if(event->button.button==SDL_BUTTON_RIGHT)
                n->request_result=sv_app_direction_action(n->app,view.generation,view.direction.sequence,SV_DIRECTION_CANCEL,0);
            else if(event->button.button==SDL_BUTTON_LEFT&&
                (view.direction.combat==SV_COMBAT_FIRE||view.direction.combat==SV_COMBAT_THROW||
                 (view.spells&&view.spells->stage==SV_SPELL_DIRECTION))) {
                SDL_Window *window=SDL_GetRenderWindow(n->renderer);
                float density=SDL_GetWindowPixelDensity(window),scale=sv_login_display_scale(window);
                int x,y;
                if(map_button_cell(n,event->button.x*density,event->button.y*density,scale,&x,&y))
                    n->request_result=sv_app_direction_cell(n->app,view.generation,view.direction.sequence,x,y);
            }
        }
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
    bool sidebar_pointer=false;
    if(event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||event->type==SDL_EVENT_MOUSE_WHEEL) {
        float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(n->renderer));
        float x=event->type==SDL_EVENT_MOUSE_WHEEL?event->wheel.mouse_x:event->button.x;
        float y=event->type==SDL_EVENT_MOUSE_WHEEL?event->wheel.mouse_y:event->button.y;
        sidebar_pointer=target_hit(n->hud.sidebar.panel,x*density,y*density);
    }
    if(sidebar_pointer && sidebar_available(n,view) && !n->movement_layout_valid)return true;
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
    if(sidebar_pointer&&sidebar_item_event(n,view,event))return true;
    if (map_actions && event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_RIGHT && activity_menu_open(n, view, event->button)) return true;
    if(sv_hud_action_event(&n->hud,n->app,n->renderer,event,&n->request_result)||
       sv_hud_event(&n->hud,view,event)){
        sync_direction_blocker(n,view);
        sv_app_map_hover(n->app,view.generation,0,0,false);return true;
    }
    if(sidebar_pointer)return true;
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
    if(view.skills.surface==SV_SKILLS_TREE&&n->skills.visible_rows>0)
        (void)sv_app_skills_page_rows(n->app,view.generation,n->skills.visible_rows);
    sync_direction_blocker(n,view);
    return sv_app_tick_map(n->app,view.generation,now);
}
const SvMapGeometry *sv_native_map_geometry_view(const SvNativeMap *n){return n?&n->geometry:NULL;}
const SvOverviewLayout *sv_native_map_overview_layout(const SvNativeMap *n){return n?sv_overview_ui_layout(n->overview):NULL;}
const SvHudRequestLayout *sv_native_map_request_layout(const SvNativeMap *n){return n?&n->hud.request:NULL;}
const SvTargetLayout *sv_native_map_target_layout(const SvNativeMap *n){return n?&n->target:NULL;}
const SvItemLists *sv_native_map_item_lists(const SvNativeMap *n){return n?&n->items:NULL;}
const SvNativeSkills *sv_native_map_skills_layout(const SvNativeMap *n){return n?&n->skills:NULL;}
const SvNativeSpells *sv_native_map_spells_layout(const SvNativeMap *n){return n?&n->spells:NULL;}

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
