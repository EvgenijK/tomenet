#include "ui/cursor-gallery.h"
#include "ui/cursor.h"
#include "ui/window-icon.h"
#include "ui/font.h"
#include "ui/widget-settings-config.h"
#include "login/ui/scale.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>

enum { CARD_COLUMNS = 3, CARD_ROWS = 4 };

static const char *const names[SV_CURSOR_COUNT]={
    "Default / forged steel", "Interactive / W2", "Text / smooth T1",
    "Target / G3-B", "Grab / P1 A", "Grabbing / P1 A",
    "Resize horizontal / R1", "Resize vertical / R1",
    "Resize diagonal NW-SE / R1", "Resize diagonal NE-SW / R1",
    "Unavailable / red N1", "Wait / metallic V3"
};
static bool text(SDL_Renderer *r,SvFont *font,const char *value,float x,float y,float size,float scale,SDL_Color colour)
{
    SDL_Surface *image=sv_font_render_surface(font,value,size,scale,colour,false);
    if(!image)return false;
    SDL_FRect rect={x*scale,y*scale,image->w,image->h};
    SDL_Texture *texture=SDL_CreateTextureFromSurface(r,image);SDL_DestroySurface(image);
    bool ok=texture && SDL_RenderTexture(r,texture,NULL,&rect);SDL_DestroyTexture(texture);return ok;
}

static bool draw_card(SDL_Renderer *r, SvFont *font, const SvCursorGalleryUi *ui,
    SDL_FRect logical, float scale, SvCursorKind cursor, const SvUiPaint *paint)
{
    SDL_FRect card = {logical.x*scale, logical.y*scale, logical.w*scale, logical.h*scale};
    if (!sv_ui_box(r, card, paint->background, paint->border) ||
        !text(r,font,names[cursor],logical.x+ui->label_inset,logical.y+ui->label_top,11,scale,paint->text))
        return false;
    for (int j = 0; j < 3; ++j) {
        int size = 32 + j*8;
        float x = logical.x + ui->previews_inset + j*(logical.w-ui->previews_inset-11)/3;
        SDL_FRect icon = {x*scale, (logical.y+ui->previews_top)*scale, size*scale, size*scale};
        if (!sv_cursor_draw_preview(r, cursor, icon)) return false;
        char value[16];
        SDL_snprintf(value, sizeof(value), "%d px", size);
        if (!text(r,font,value,x,logical.y+ui->preview_label_top,10,scale,ui->sample_text)) return false;
    }
    return true;
}

int sv_cursor_gallery_main(int argc,char **argv)
{
    const char *library="lib",*capture=NULL;int limit=0;
    for(int i=1;i<argc;++i){
        if(!SDL_strcmp(argv[i],"--library") && i+1<argc)library=argv[++i];
        else if(!SDL_strcmp(argv[i],"--capture") && i+1<argc)capture=argv[++i];
        else if(!SDL_strcmp(argv[i],"--frames") && i+1<argc){
            char *tail;long n=strtol(argv[++i],&tail,10);
            if(*tail || n<1 || n>100000)return 2;
            limit=(int)n;
        }else{
            fprintf(stderr,"Usage: tomenet-sv --cursor-preview [--library PATH] [--frames N] [--capture FILE.bmp]\n");
            return 2;
        }
    }
    SDL_Window *window=NULL;SDL_Renderer *r=NULL;SvFont *font=NULL;int result=1;
    SDL_SetAppMetadata("TomeNET SV",NULL,"org.tomenet.sv");
    if(!SDL_Init(SDL_INIT_VIDEO) || !TTF_Init())goto done;
    SvWidgetSettingsConfig config;
    char reason[SV_FILE_PATH+256];
    SvWidgetUiConfigResult loaded = sv_widget_settings_config_load(&config, library, reason, sizeof(reason));
    if (loaded == SV_WIDGET_UI_CONFIG_ERROR) {
        SDL_SetError("%s", reason);
        goto done;
    }
    bool fallback = loaded == SV_WIDGET_UI_CONFIG_FALLBACK;
    if (fallback)
        fprintf(stderr, "SV UI: %s; using built-in interface settings\n", reason);
    const SvCursorGalleryUi *ui = &config.cursor_gallery;
    char path[4096];
    if(SDL_snprintf(path,sizeof(path),"%s/xtra/font/CascadiaMono-Regular.ttf",library)>=(int)sizeof(path))goto done;
    font=sv_font_open_file(path);if(!font)goto done;
    window=SDL_CreateWindow("TomeNET SV - Selected cursors",ui->window.width,ui->window.height,
        SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if(window && !sv_window_set_icon(window))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"SV window icon unavailable");
    if(!window || !SDL_SetWindowMinimumSize(window,ui->window.min_width,ui->window.min_height))goto done;
    r=SDL_CreateRenderer(window,NULL);if(!r)goto done;
    int pinned=-1,hover=-1;bool quit=false;unsigned submitted=0;
    while(!quit){
        Uint64 start=SDL_GetTicks();SDL_Event event;
        bool pin_click=false;float click_x=0,click_y=0;
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_EVENT_QUIT || event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
               (event.type==SDL_EVENT_KEY_DOWN && event.key.key==SDLK_ESCAPE))quit=true;
            if(event.type==SDL_EVENT_KEY_DOWN && !event.key.repeat){
                if(event.key.key==SDLK_LEFT || event.key.key==SDLK_RIGHT)
                    pinned=((pinned<0?0:pinned)+(event.key.key==SDLK_LEFT?SV_CURSOR_COUNT-1:1))%SV_CURSOR_COUNT;
                if(event.key.key==SDLK_SPACE){pinned=-1;pin_click=false;}
            }
            if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN){
                if(event.button.button==SDL_BUTTON_RIGHT){pinned=-1;pin_click=false;}
                else if(event.button.button==SDL_BUTTON_LEFT){
                    pin_click=true;click_x=event.button.x;click_y=event.button.y;
                }
            }
        }
        if(quit)break;
        int w,h;if(!SDL_GetRenderOutputSize(r,&w,&h))goto done;
        float scale=sv_login_display_scale(window),lw=w/scale,lh=h/scale;
        float cw=(lw-2*ui->inset-(CARD_COLUMNS-1)*ui->column_gap)/CARD_COLUMNS;
        float ch=(lh-ui->top-ui->footer_height-(CARD_ROWS-1)*ui->row_gap)/CARD_ROWS;
        float mx,my,density=SDL_GetWindowPixelDensity(window);SDL_GetMouseState(&mx,&my);mx*=density;my*=density;
        click_x*=density;click_y*=density;
        SDL_FPoint pointer={mx/scale,my/scale}, click={click_x/scale,click_y/scale};
        hover=-1;sv_cursor_begin(r);
        if(!sv_ui_fill(r,(SDL_FRect){0,0,w,h},ui->frame.background) ||
           !text(r,font,"Selected cursors",ui->inset+4,16,23,scale,ui->title) ||
           !text(r,font,"Hover to try; click to pin. Right-click / Space releases. Left / Right cycles; Esc closes.",
                ui->inset+4,51,11,scale,ui->frame.text))goto done;
        for(int i=0;i<SV_CURSOR_COUNT;++i){
            SDL_FRect card = {
                ui->inset+(i%CARD_COLUMNS)*(cw+ui->column_gap),
                ui->top+(i/CARD_COLUMNS)*(ch+ui->row_gap), cw, ch
            };
            bool hit = SDL_GetMouseFocus()==window && SDL_PointInRectFloat(&pointer,&card);
            if (pin_click && SDL_PointInRectFloat(&click,&card)) pinned=i;
            if (hit) hover=i;
            const SvUiPaint *paint = pinned==i ? &ui->pinned : sv_ui_control_paint(&ui->card,true,hit,false);
            if (!draw_card(r,font,ui,card,scale,(SvCursorKind)i,paint)) goto done;
        }
        int selected=pinned>=0?pinned:hover>=0?hover:SV_CURSOR_NORMAL;
        sv_cursor_select(r,(SvCursorKind)selected);sv_cursor_end(r);
        char status[160];SDL_snprintf(status,sizeof(status),"%s: %s",pinned>=0?"Pinned":"Pointer",names[selected]);
        if(!text(r,font,status,ui->inset+4,lh-ui->footer_height+18,12,scale,ui->status))goto done;
        if (fallback) {
            SDL_FRect notice = {(lw-ui->inset-170)*scale, (lh-ui->footer_height+18)*scale,
                170*scale, 20*scale};
            if (!sv_ui_label_top(r, font, notice, "Built-in UI settings", 12, scale, config.notice))
                goto done;
        }
        ++submitted;
        if(limit && submitted==(unsigned)limit && capture){
            SDL_Surface *image=SDL_RenderReadPixels(r,NULL);
            bool saved=image && SDL_SaveBMP(image,capture);SDL_DestroySurface(image);if(!saved)goto done;
        }
        if(!SDL_RenderPresent(r))goto done;
        if(limit && submitted>=(unsigned)limit)break;
        Uint64 elapsed=SDL_GetTicks()-start;if(elapsed<16)SDL_Delay((Uint32)(16-elapsed));
    }
    printf("SV cursor preview: %u frames, %d cursor forms; result=0\n",submitted,SV_CURSOR_COUNT);
    result=0;
done:
    if(result)fprintf(stderr,"SV cursor preview: %s\n",SDL_GetError());
    SDL_DestroyRenderer(r);SDL_DestroyWindow(window);sv_font_close(font);TTF_Quit();SDL_Quit();return result;
}
