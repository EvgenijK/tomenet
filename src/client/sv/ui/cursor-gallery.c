#include "ui/cursor-gallery.h"
#include "ui/cursor.h"
#include "ui/window-icon.h"
#include "ui/font.h"
#include "login/ui/scale.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>

static const char *names[SV_CURSOR_COUNT]={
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
    char path[4096];
    if(SDL_snprintf(path,sizeof(path),"%s/xtra/font/CascadiaMono-Regular.ttf",library)>=(int)sizeof(path))goto done;
    font=sv_font_open_file(path);if(!font)goto done;
    window=SDL_CreateWindow("TomeNET SV - Selected cursors",1080,800,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if(window && !sv_window_set_icon(window))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"SV window icon unavailable");
    if(!window || !SDL_SetWindowMinimumSize(window,800,680))goto done;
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
        float cw=(lw-56)/3,ch=(lh-166)/4;
        float mx,my,density=SDL_GetWindowPixelDensity(window);SDL_GetMouseState(&mx,&my);mx*=density;my*=density;
        click_x*=density;click_y*=density;
        hover=-1;sv_cursor_begin(r);
        if(!SDL_SetRenderDrawColor(r,9,18,12,255) || !SDL_RenderClear(r) ||
           !text(r,font,"Selected cursors",20,16,23,scale,(SDL_Color){232,218,173,255}) ||
           !text(r,font,"Hover to try; click to pin. Right-click / Space releases. Left / Right cycles; Esc closes.",20,51,11,scale,(SDL_Color){175,187,163,255}))goto done;
        for(int i=0;i<SV_CURSOR_COUNT;++i){
            float x=16+(i%3)*(cw+12),y=82+(i/3)*(ch+10);
            SDL_FRect card={x*scale,y*scale,cw*scale,ch*scale};
            bool hit=SDL_GetMouseFocus()==window && mx>=card.x && mx<card.x+card.w && my>=card.y && my<card.y+card.h;
            if(pin_click && click_x>=card.x && click_x<card.x+card.w && click_y>=card.y && click_y<card.y+card.h)pinned=i;
            if(hit)hover=i;
            if(!SDL_SetRenderDrawColor(r,hit||pinned==i?37:22,hit||pinned==i?48:33,hit||pinned==i?27:23,255) ||
               !SDL_RenderFillRect(r,&card) || !SDL_SetRenderDrawColor(r,pinned==i?210:80,pinned==i?170:96,65,255) ||
               !SDL_RenderRect(r,&card) || !text(r,font,names[i],x+10,y+9,11,scale,(SDL_Color){223,211,170,255}))goto done;
            for(int j=0;j<3;++j){
                int n=32+j*8;float px=x+24+j*(cw-35)/3;
                SDL_FRect icon={px*scale,(y+35)*scale,n*scale,n*scale};
                if(!sv_cursor_draw_preview(r,(SvCursorKind)i,icon))goto done;
                char value[16];SDL_snprintf(value,sizeof(value),"%d px",n);
                if(!text(r,font,value,px,y+90,10,scale,(SDL_Color){170,186,157,255}))goto done;
            }
        }
        int selected=pinned>=0?pinned:hover>=0?hover:SV_CURSOR_NORMAL;
        sv_cursor_select(r,(SvCursorKind)selected);sv_cursor_end(r);
        char status[160];SDL_snprintf(status,sizeof(status),"%s: %s",pinned>=0?"Pinned":"Pointer",names[selected]);
        if(!text(r,font,status,20,lh-36,12,scale,(SDL_Color){229,211,158,255}))goto done;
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
