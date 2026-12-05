#include "ui/widget-settings.h"
#include "ui/cursor.h"

enum {
    MENU_SETTING, MENU_CLOSE, MENU_FOCUS_COUNT
};
enum {
    PANEL_SAVE = SV_WIDGET_COUNT, PANEL_CANCEL, PANEL_CLOSE, PANEL_FOCUS_COUNT
};
enum {
    DIRTY_SAVE, DIRTY_DISCARD, DIRTY_BACK, DIRTY_CLOSE, DIRTY_FOCUS_COUNT
};
enum {
    PANEL_ROWS_TOP = 87, PANEL_ROW_HEIGHT = 35, PANEL_ROW_GAP = 4,
    PANEL_ROW_STEP = PANEL_ROW_HEIGHT + PANEL_ROW_GAP,
    PANEL_STATUS_TOP = PANEL_ROWS_TOP + SV_WIDGET_COUNT * PANEL_ROW_STEP,
    PANEL_STATUS_HEIGHT = 23,
    PANEL_BUTTON_TOP = PANEL_STATUS_TOP + PANEL_STATUS_HEIGHT + 5,
    PANEL_BUTTON_HEIGHT = 34,
    PANEL_HEIGHT = PANEL_BUTTON_TOP + PANEL_BUTTON_HEIGHT + 12
};

static const SDL_Color gold = {228,196,83,255};
static const SDL_Color ink = {224,219,202,255};
static const SDL_Color muted = {154,160,151,255};
static const SDL_Color border = {139,111,57,255};

void sv_widget_settings_reset(SvWidgetSettingsUi *ui)
{
    *ui=(SvWidgetSettingsUi){0};
}

void sv_widget_settings_open(SvWidgetSettingsUi *ui,uint64_t generation)
{
    *ui=(SvWidgetSettingsUi){.layer=SV_WIDGET_SETTINGS_MENU,.generation=generation};
}

void sv_widget_settings_invalidate_layout(SvWidgetSettingsUi *ui)
{
    ui->layout_valid=false;
    ui->pointer_valid=false;
}

bool sv_widget_settings_active(const SvWidgetSettingsUi *ui)
{
    return ui->layer!=SV_WIDGET_SETTINGS_CLOSED;
}

unsigned sv_widget_settings_visibility(const SvWidgetSettingsUi *ui,unsigned committed)
{
    return (ui->layer==SV_WIDGET_SETTINGS_PANEL || ui->layer==SV_WIDGET_SETTINGS_DIRTY)
        ? ui->draft : committed;
}

static void show_layer(SvWidgetSettingsUi *ui,SvWidgetSettingsLayer layer,int focus)
{
    ui->layer=layer;
    ui->focus=focus;
    ui->layout_valid=false;
}

static void close_panel(SvWidgetSettingsUi *ui)
{
    ui->status=NULL;
    show_layer(ui,SV_WIDGET_SETTINGS_MENU,MENU_SETTING);
}

static unsigned changed(const SvWidgetSettingsUi *ui)
{
    return ui->opening ^ ui->draft;
}

static void save_panel(SvWidgetSettingsUi *ui,unsigned *committed,const SvFilePath *target)
{
    if (!changed(ui)) return;
    if (!ui->file_opening_valid)
        ui->file_opening_valid=sv_settings_config_read_widget_visibility(target,&ui->file_opening);
    SvFileResult result=ui->file_opening_valid
        ? sv_settings_config_save_widget_visibility(target,ui->file_opening,ui->draft,changed(ui))
        : SV_FILE_IO;
    if (result==SV_FILE_OK) {
        *committed=ui->draft;
        close_panel(ui);
    } else {
        ui->status=result==SV_FILE_CONFLICT
            ? "CFG changed elsewhere. Changes were not saved."
            : "Could not save right panel settings.";
    }
}

static void activate(SvWidgetSettingsUi *ui,unsigned *committed,const SvFilePath *target,int control)
{
    switch (ui->layer) {
    case SV_WIDGET_SETTINGS_MENU:
        if (control==MENU_CLOSE) {
            sv_widget_settings_reset(ui);
        } else {
            ui->opening=ui->draft=*committed;
            ui->file_opening_valid=sv_settings_config_read_widget_visibility(target,&ui->file_opening);
            ui->status=ui->file_opening_valid?NULL:"Could not read the client CFG.";
            show_layer(ui,SV_WIDGET_SETTINGS_PANEL,SV_WIDGET_MESSAGES);
        }
        break;
    case SV_WIDGET_SETTINGS_PANEL:
        if (control<PANEL_SAVE) {
            ui->draft^=1u<<control;
            if (ui->file_opening_valid) ui->status=NULL;
        } else if (control==PANEL_SAVE) {
            save_panel(ui,committed,target);
        } else if (control==PANEL_CANCEL || !changed(ui)) {
            close_panel(ui);
        } else {
            show_layer(ui,SV_WIDGET_SETTINGS_DIRTY,DIRTY_BACK);
        }
        break;
    case SV_WIDGET_SETTINGS_DIRTY:
        if (control==DIRTY_SAVE) save_panel(ui,committed,target);
        else if (control==DIRTY_DISCARD) close_panel(ui);
        else show_layer(ui,SV_WIDGET_SETTINGS_PANEL,PANEL_CLOSE);
        break;
    case SV_WIDGET_SETTINGS_CLOSED:
        break;
    }
}

static int close_control(SvWidgetSettingsLayer layer)
{
    switch (layer) {
    case SV_WIDGET_SETTINGS_MENU: return MENU_CLOSE;
    case SV_WIDGET_SETTINGS_PANEL: return PANEL_CLOSE;
    case SV_WIDGET_SETTINGS_DIRTY: return DIRTY_CLOSE;
    default: return -1;
    }
}

static int focus_count(SvWidgetSettingsLayer layer)
{
    switch (layer) {
    case SV_WIDGET_SETTINGS_MENU: return MENU_FOCUS_COUNT;
    case SV_WIDGET_SETTINGS_PANEL: return PANEL_FOCUS_COUNT;
    case SV_WIDGET_SETTINGS_DIRTY: return DIRTY_FOCUS_COUNT;
    default: return 0;
    }
}

static int pointed_control(const SvWidgetSettingsUi *ui)
{
    const SvWidgetSettingsLayout *box=&ui->layout;
    const SDL_FPoint *pointer=&ui->pointer;
    if (!ui->pointer_valid || !ui->layout_valid) return -1;
    if (SDL_PointInRectFloat(pointer,&box->close)) return close_control(ui->layer);
    switch (ui->layer) {
    case SV_WIDGET_SETTINGS_MENU:
        if (SDL_PointInRectFloat(pointer,&box->setting)) return MENU_SETTING;
        break;
    case SV_WIDGET_SETTINGS_PANEL:
        for (int i=0;i<SV_WIDGET_COUNT;++i)
            if (SDL_PointInRectFloat(pointer,&box->rows[i])) return i;
        if (changed(ui) && SDL_PointInRectFloat(pointer,&box->save)) return PANEL_SAVE;
        if (SDL_PointInRectFloat(pointer,&box->cancel)) return PANEL_CANCEL;
        break;
    case SV_WIDGET_SETTINGS_DIRTY:
        if (SDL_PointInRectFloat(pointer,&box->save)) return DIRTY_SAVE;
        if (SDL_PointInRectFloat(pointer,&box->discard)) return DIRTY_DISCARD;
        if (SDL_PointInRectFloat(pointer,&box->back)) return DIRTY_BACK;
        break;
    case SV_WIDGET_SETTINGS_CLOSED:
        break;
    }
    return -1;
}

void sv_widget_settings_event(SvWidgetSettingsUi *ui,unsigned *committed,
    const SvFilePath *target,const SDL_Event *event)
{
    if (!sv_widget_settings_active(ui)) return;
    if (event->type==SDL_EVENT_MOUSE_MOTION) {
        ui->pointer=(SDL_FPoint){event->motion.x,event->motion.y};
        ui->pointer_valid=true;
        return;
    }
    if (event->type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
        ui->pointer=(SDL_FPoint){event->button.x,event->button.y};
        ui->pointer_valid=true;
        if(ui->layout_valid&&!SDL_PointInRectFloat(&ui->pointer,&ui->layout.frame)) {
            if(ui->layer==SV_WIDGET_SETTINGS_PANEL&&!changed(ui))sv_widget_settings_reset(ui);
            else activate(ui,committed,target,close_control(ui->layer));
            return;
        }
        int control=pointed_control(ui);
        if (event->button.button==SDL_BUTTON_LEFT && control>=0) {
            ui->focus=control;
            activate(ui,committed,target,control);
        }
        return;
    }
    if (event->type!=SDL_EVENT_KEY_DOWN) return;

    SDL_Keycode key=event->key.key;
    SDL_Keymod mod=event->key.mod;
    if (mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI)) return;
    if (key==SDLK_TAB || key==SDLK_UP || key==SDLK_DOWN || key==SDLK_LEFT || key==SDLK_RIGHT) {
        int count=focus_count(ui->layer);
        int step=(key==SDLK_UP || key==SDLK_LEFT || (key==SDLK_TAB && (mod&SDL_KMOD_SHIFT))) ? -1 : 1;
        do {
            ui->focus=(ui->focus+step+count)%count;
        } while (ui->layer==SV_WIDGET_SETTINGS_PANEL && ui->focus==PANEL_SAVE && !changed(ui));
    } else if (!event->key.repeat) {
        if (key==SDLK_ESCAPE) activate(ui,committed,target,close_control(ui->layer));
        else if (key==SDLK_RETURN || key==SDLK_KP_ENTER || key==SDLK_SPACE)
            activate(ui,committed,target,ui->focus);
        else if (ui->layer==SV_WIDGET_SETTINGS_MENU && key==SDLK_E)
            activate(ui,committed,target,MENU_SETTING);
    }
}

static bool colour(SDL_Renderer *renderer,SDL_Color value)
{
    return SDL_SetRenderDrawColor(renderer,value.r,value.g,value.b,value.a);
}

static bool fill(SDL_Renderer *renderer,SDL_FRect bounds,SDL_Color value)
{
    return colour(renderer,value) && SDL_RenderFillRect(renderer,&bounds);
}

static bool outline(SDL_Renderer *renderer,SDL_FRect bounds,SDL_Color value)
{
    return colour(renderer,value) && SDL_RenderRect(renderer,&bounds);
}

static bool caption(SDL_Renderer *renderer,SvFont *font,SDL_FRect bounds,const char *label,
    float points,float scale,SDL_Color value,bool centered)
{
    SDL_Surface *surface=sv_font_render_surface(font,label,points,scale,value,false);
    if (!surface) return false;
    SDL_FRect source={0,0,SDL_min((float)surface->w,bounds.w),SDL_min((float)surface->h,bounds.h)};
    SDL_FRect destination={bounds.x+(centered?(bounds.w-source.w)/2:0),
        bounds.y+(bounds.h-source.h)/2,source.w,source.h};
    SDL_Texture *texture=SDL_CreateTextureFromSurface(renderer,surface);
    SDL_DestroySurface(surface);
    bool ok=texture && SDL_RenderTexture(renderer,texture,&source,&destination);
    SDL_DestroyTexture(texture);
    return ok;
}

static SDL_FRect area(const SvWidgetSettingsLayout *box,float scale,float x,float y,float w,float h)
{
    return (SDL_FRect){box->frame.x+x*scale,box->frame.y+y*scale,w*scale,h*scale};
}

static bool button(const SvWidgetSettingsUi *ui,SDL_Renderer *renderer,SvFont *font,
    SDL_FRect box,int control,const char *label,float scale,bool enabled)
{
    bool highlighted=enabled && (ui->focus==control || pointed_control(ui)==control);
    if (enabled) sv_cursor_interactive(renderer,box);
    return fill(renderer,box,highlighted?(SDL_Color){63,48,20,255}:(SDL_Color){15,18,14,255}) &&
        outline(renderer,box,highlighted?gold:border) &&
        caption(renderer,font,box,label,12,scale,enabled?ink:muted,true);
}

static bool backdrop(SDL_Renderer *renderer,int width,int height,SvWidgetSettingsLayer layer)
{
    SDL_BlendMode blend;
    if (!SDL_GetRenderDrawBlendMode(renderer,&blend) ||
        !SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND)) return false;
    /* The settings layer leaves the live sidebar readable during preview. */
    Uint8 opacity=layer==SV_WIDGET_SETTINGS_MENU?187:105;
    bool ok=fill(renderer,(SDL_FRect){0,0,width,height},(SDL_Color){0,2,1,opacity});
    return SDL_SetRenderDrawBlendMode(renderer,blend) && ok;
}

static bool frame(const SvWidgetSettingsUi *ui,SDL_Renderer *renderer,SvFont *font,
    float scale,const char *title)
{
    const SvWidgetSettingsLayout *box=&ui->layout;
    float w=box->frame.w/scale;
    return fill(renderer,box->frame,(SDL_Color){10,14,10,255}) &&
        fill(renderer,area(box,scale,1,1,w-2,37),(SDL_Color){28,27,17,255}) &&
        fill(renderer,area(box,scale,1,38,w-2,1),border) &&
        outline(renderer,box->frame,border) &&
        caption(renderer,font,area(box,scale,13,0,w-56,38),title,14,scale,gold,false) &&
        button(ui,renderer,font,box->close,close_control(ui->layer),"X",scale,true);
}

static bool draw_menu(SvWidgetSettingsUi *ui,SDL_Renderer *renderer,SvFont *font,float scale)
{
    SvWidgetSettingsLayout *box=&ui->layout;
    box->setting=area(box,scale,11,50,404,38);
    bool active=ui->focus==MENU_SETTING || pointed_control(ui)==MENU_SETTING;
    sv_cursor_interactive(renderer,box->setting);
    return frame(ui,renderer,font,scale,"GAME MENU") &&
        caption(renderer,font,area(box,scale,223,1,153,37),
            "ONLINE / GAME CONTINUES",10,scale,(SDL_Color){117,198,138,255},true) &&
        fill(renderer,box->setting,active?(SDL_Color){59,45,20,255}:(SDL_Color){17,20,15,255}) &&
        outline(renderer,box->setting,active?gold:border) &&
        caption(renderer,font,area(box,scale,20,50,29,38),"e",13,scale,gold,true) &&
        caption(renderer,font,area(box,scale,60,50,260,38),"Setting",13,scale,ink,false) &&
        caption(renderer,font,area(box,scale,356,50,55,38),"OPEN",10,scale,muted,true) &&
        caption(renderer,font,area(box,scale,14,97,399,29),"Enter opens / Esc closes",10,scale,muted,false);
}

static bool draw_panel(SvWidgetSettingsUi *ui,SDL_Renderer *renderer,SvFont *font,float scale)
{
    SvWidgetSettingsLayout *box=&ui->layout;
    for (int i=0;i<SV_WIDGET_COUNT;++i)
        box->rows[i]=area(box,scale,11,PANEL_ROWS_TOP+PANEL_ROW_STEP*i,404,PANEL_ROW_HEIGHT);
    box->save=area(box,scale,242,PANEL_BUTTON_TOP,80,PANEL_BUTTON_HEIGHT);
    box->cancel=area(box,scale,330,PANEL_BUTTON_TOP,85,PANEL_BUTTON_HEIGHT);
    SDL_FRect tab=area(box,scale,11,50,122,29);
    bool ok=frame(ui,renderer,font,scale,"Settings") &&
        fill(renderer,tab,(SDL_Color){51,41,20,255}) && outline(renderer,tab,border) &&
        caption(renderer,font,tab,"Right panel",12,scale,gold,true);
    for (int i=0;ok && i<SV_WIDGET_COUNT;++i) {
        bool on=(ui->draft&(1u<<i))!=0;
        SDL_FRect row=box->rows[i];
        SDL_FRect toggle={box->frame.x+350*scale,row.y+6*scale,55*scale,23*scale};
        SDL_FRect label={row.x+9*scale,row.y,310*scale,row.h};
        bool active=ui->focus==i || pointed_control(ui)==i;
        sv_cursor_interactive(renderer,row);
        ok=fill(renderer,row,active?(SDL_Color){44,35,18,255}:(SDL_Color){15,18,14,255}) &&
            outline(renderer,row,active?gold:(SDL_Color){62,51,30,255}) &&
            caption(renderer,font,label,sv_widget_fields[i].label,13,scale,ink,false) &&
            fill(renderer,toggle,on?(SDL_Color){35,59,39,255}:(SDL_Color){26,30,25,255}) &&
            outline(renderer,toggle,on?(SDL_Color){100,151,106,255}:border) &&
            caption(renderer,font,toggle,on?"On":"Off",11,scale,on?ink:muted,true);
    }
    SDL_FRect status=area(box,scale,12,PANEL_STATUS_TOP,403,PANEL_STATUS_HEIGHT);
    return ok && (!ui->status || caption(renderer,font,status,
        ui->status,11,scale,(SDL_Color){236,173,110,255},false)) &&
        button(ui,renderer,font,box->save,PANEL_SAVE,"Save",scale,changed(ui)!=0) &&
        button(ui,renderer,font,box->cancel,PANEL_CANCEL,"Cancel",scale,true);
}

static bool draw_dirty(SvWidgetSettingsUi *ui,SDL_Renderer *renderer,SvFont *font,float scale)
{
    SvWidgetSettingsLayout *box=&ui->layout;
    box->save=area(box,scale,11,102,128,34);
    box->discard=area(box,scale,149,102,128,34);
    box->back=area(box,scale,287,102,128,34);
    return frame(ui,renderer,font,scale,"Unsaved settings") &&
        caption(renderer,font,area(box,scale,13,48,400,43),
            ui->status?ui->status:"Save changes before closing Settings?",12,scale,ink,false) &&
        button(ui,renderer,font,box->save,DIRTY_SAVE,"Save",scale,true) &&
        button(ui,renderer,font,box->discard,DIRTY_DISCARD,"Discard changes",scale,true) &&
        button(ui,renderer,font,box->back,DIRTY_BACK,"Back",scale,true);
}

bool sv_widget_settings_draw(SvWidgetSettingsUi *ui,SDL_Renderer *renderer,SvFont *font,float scale)
{
    if (!sv_widget_settings_active(ui)) return true;
    int width,height;
    if (!SDL_GetCurrentRenderOutputSize(renderer,&width,&height)) return false;
    float dialog_width=426;
    float dialog_height=ui->layer==SV_WIDGET_SETTINGS_PANEL?PANEL_HEIGHT:
        ui->layer==SV_WIDGET_SETTINGS_DIRTY?148:135;
    scale=SDL_min(scale,SDL_min((width-20)/dialog_width,(height-20)/dialog_height));
    if (scale<=0) return true;
    float w=dialog_width*scale,h=dialog_height*scale;
    ui->layout=(SvWidgetSettingsLayout){
        .frame={(width-w)/2,(height-h)/2,w,h},
        .close={(width+w)/2-39*scale,(height-h)/2+scale,38*scale,37*scale}
    };
    ui->layout_valid=true;
    if (!backdrop(renderer,width,height,ui->layer)) return false;
    switch (ui->layer) {
    case SV_WIDGET_SETTINGS_MENU: return draw_menu(ui,renderer,font,scale);
    case SV_WIDGET_SETTINGS_PANEL: return draw_panel(ui,renderer,font,scale);
    case SV_WIDGET_SETTINGS_DIRTY: return draw_dirty(ui,renderer,font,scale);
    default: return true;
    }
}
