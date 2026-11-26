/* Focused observation of production cursor + real native UI, on Xvfb only.
 * Clock/display scale are injected platform inputs; SDL pointers remain real. */
#include "ui/cursor.h"
#include "ui/hud.h"
#include "login/ui/endpoint-scene.h"
#include "login/ui/login-layout.h"
#include "login/ui/login-shell.h"
#include "login/ui/scale.h"
#include "login/login-view.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <assert.h>
#include <stdio.h>

static Uint64 now=1000;
static float display_scale=1;
static unsigned made;
static int fail_after;
static bool fail_all;
static struct { int size,hx,hy; } creations[4096];
Uint64 __wrap_SDL_GetTicks(void){return now;}
float __wrap_SDL_GetWindowDisplayScale(SDL_Window *window){(void)window;return display_scale;}
SDL_Cursor *__real_SDL_CreateColorCursor(SDL_Surface *,int,int);
SDL_Cursor *__wrap_SDL_CreateColorCursor(SDL_Surface *image,int hx,int hy)
{
    assert(made<SDL_arraysize(creations));
    creations[made].size=image->w;creations[made].hx=hx;creations[made++].hy=hy;
    assert(image->w==image->h);
    if(fail_all || (fail_after>0 && --fail_after==0)){SDL_SetError("Injected optional cursor failure");return NULL;}
    return __real_SDL_CreateColorCursor(image,hx,hy);
}
static void move(SDL_Window *window,float x,float y)
{
    SDL_WarpMouseInWindow(window,x,y);
    for(int i=0;i<5;++i){SDL_Event event;while(SDL_PollEvent(&event)){}SDL_Delay(5);}
    assert(SDL_GetMouseFocus()==window);
}
static SDL_Cursor *choose(SDL_Renderer *r,SvCursorKind kind)
{sv_cursor_begin(r);sv_cursor_select(r,kind);sv_cursor_end(r);return SDL_GetCursor();}
static void hud(SvHudPresentation *p,SDL_Renderer *r,SvFont *font,SvAppView view)
{
    sv_cursor_begin(r);assert(sv_hud_draw(p,r,font,view,(SvHudPreferences){.ui_scale_percent=100},1,1));
    sv_cursor_end(r);
}
int main(void)
{
    assert(SDL_Init(SDL_INIT_VIDEO) && TTF_Init());
    SDL_Window *window=SDL_CreateWindow("SV cursor production check",1280,800,0);assert(window);
    SDL_Renderer *r=SDL_CreateRenderer(window,"software");assert(r);
    move(window,120,100);
    const int hotspots[SV_CURSOR_COUNT][2]={
        {4,3},{4,3},{20,20},{20,20},{20,21},{20,21},
        {20,20},{20,20},{20,20},{20,20},{4,3},{4,3}};
    const float scales[]={1,1.25f,1.5f,2};
    for(unsigned s=0;s<SDL_arraysize(scales);++s){
        display_scale=scales[s];
        SDL_Cursor *seen[SV_CURSOR_COUNT]={0};
        for(int kind=0;kind<SV_CURSOR_COUNT;++kind){
            sv_cursor_begin(r); /* unavailable prewarms before any hover */
            unsigned before=made;
            sv_cursor_select(r,(SvCursorKind)kind);sv_cursor_end(r);seen[kind]=SDL_GetCursor();
            assert(seen[kind] && seen[kind]!=SDL_GetDefaultCursor());
            assert(made-before==(kind==SV_CURSOR_BUSY?48u:kind==SV_CURSOR_UNAVAILABLE?0u:1u));
            for(unsigned i=before;i<made;++i){
                int size=(int)(32*scales[s]);assert(creations[i].size==size);
                assert(creations[i].hx==(int)SDL_roundf(size*hotspots[kind][0]/40.f));
                assert(creations[i].hy==(int)SDL_roundf(size*hotspots[kind][1]/40.f));
            }
            for(int other=0;other<kind;++other)assert(seen[kind]!=seen[other]);
        }
    }
    display_scale=1;
    SDL_Cursor *normal=choose(r,SV_CURSOR_NORMAL);
    unsigned before=made;
    assert(sv_login_ui_set_scale(window,50));assert(choose(r,SV_CURSOR_NORMAL)==normal);
    assert(sv_login_ui_set_scale(window,200));assert(choose(r,SV_CURSOR_NORMAL)==normal);
    assert(made==before);assert(sv_login_ui_set_scale(window,100));
    display_scale=2;assert(sv_login_ui_ignore_dpi(window,true));
    assert(choose(r,SV_CURSOR_NORMAL)==normal);
    assert(sv_login_ui_ignore_dpi(window,false));assert(choose(r,SV_CURSOR_NORMAL)!=normal);
    display_scale=1;normal=choose(r,SV_CURSOR_NORMAL);

    SDL_Cursor *styles[SV_CURSOR_COUNT];
    for(int kind=0;kind<SV_CURSOR_COUNT;++kind)styles[kind]=choose(r,(SvCursorKind)kind);
    normal=styles[SV_CURSOR_NORMAL];
    sv_cursor_begin(r);sv_cursor_interactive(r,(SDL_FRect){100,80,80,60});
    sv_cursor_text(r,(SDL_FRect){110,90,40,30});sv_cursor_end(r);
    assert(SDL_GetCursor()==styles[SV_CURSOR_TEXT]);
    sv_cursor_begin(r);sv_cursor_text(r,(SDL_FRect){100,80,80,60});
    sv_cursor_interactive(r,(SDL_FRect){110,90,40,30});sv_cursor_end(r);
    assert(SDL_GetCursor()==styles[SV_CURSOR_INTERACTIVE]);
    sv_cursor_begin(r);sv_cursor_unavailable(r,(SDL_FRect){100,80,80,60});sv_cursor_end(r);
    assert(SDL_GetCursor()==styles[SV_CURSOR_UNAVAILABLE]);
    assert(choose(r,(SvCursorKind)-1)==normal);

    now=10000;choose(r,SV_CURSOR_NORMAL);
    SDL_Cursor *busy[48];before=made;
    for(unsigned frame=0;frame<48;++frame){
        now=10000+frame*40;busy[frame]=choose(r,SV_CURSOR_BUSY);
        for(unsigned j=0;j<frame;++j)assert(busy[frame]!=busy[j]);
    }
    now=11920;assert(choose(r,SV_CURSOR_BUSY)==busy[0]);assert(made==before);
    choose(r,SV_CURSOR_NORMAL);
    now=20000;sv_cursor_begin(r);sv_cursor_wait(r,true);sv_cursor_end(r);assert(SDL_GetCursor()==normal);
    now=20199;sv_cursor_begin(r);sv_cursor_wait(r,true);sv_cursor_end(r);assert(SDL_GetCursor()==normal);
    now=20200;sv_cursor_begin(r);sv_cursor_wait(r,true);sv_cursor_end(r);assert(SDL_GetCursor()==busy[0]);
    now=20240;sv_cursor_begin(r);sv_cursor_wait(r,true);sv_cursor_end(r);assert(SDL_GetCursor()==busy[1]);
    sv_cursor_begin(r);sv_cursor_wait(r,true);sv_cursor_interactive(r,(SDL_FRect){100,80,80,60});sv_cursor_end(r);
    assert(SDL_GetCursor()==styles[SV_CURSOR_INTERACTIVE]);
    assert(choose(r,SV_CURSOR_NORMAL)==normal);
    now=25000;sv_cursor_begin(r);sv_cursor_wait(r,true);sv_cursor_end(r);assert(SDL_GetCursor()==normal);
    choose(r,SV_CURSOR_NORMAL);

    SvFont *font=sv_font_open_file("lib/xtra/font/CascadiaMono-Regular.ttf");assert(font);
    assert(sv_login_shell_open_options(r,"lib",(SvLoginShellOptions){.reduced_motion=true}));
    SvEndpoint ep;sv_endpoint_begin(&ep,18348);ep.phase=SV_ENDPOINT_SELECTED;
    SvLoginView login={.overview=true,.creation_supported=true,.first_run=true};
    SvEndpointView scene={.login_view=&login};SvEndpointRenderMetrics metrics={0};
    SvLoginLayout shell=sv_character_shell_layout(1280,800,false);
    SvCharacterLayout character=sv_character_content_layout(sv_character_layout(shell,0),0);
    move(window,character.exclusive.x+20,character.exclusive.y+10);
    assert(sv_endpoint_render(r,font,&ep,&scene,&metrics));assert(SDL_GetCursor()==styles[SV_CURSOR_UNAVAILABLE]);
    move(window,character.quit.x+20,character.quit.y+10);
    assert(sv_endpoint_render(r,font,&ep,&scene,&metrics));assert(SDL_GetCursor()==styles[SV_CURSOR_INTERACTIVE]);
    SvCredentialPresentation credentials={.account="CursorCheck",.password_mask="******",.lookup_pending=true,.vault_status=""};
    scene=(SvEndpointView){.credentials=&credentials};
    SvLoginFormLayout form=sv_login_form_layout(sv_login_layout(1280,800,0,0),800);
    move(window,form.account.x+20,form.account.y+15);
    assert(sv_endpoint_render(r,font,&ep,&scene,&metrics));assert(SDL_GetCursor()==styles[SV_CURSOR_TEXT]);
    move(window,form.reveal.x+15,form.reveal.y+15);
    assert(sv_endpoint_render(r,font,&ep,&scene,&metrics));assert(SDL_GetCursor()==styles[SV_CURSOR_INTERACTIVE]);
    move(window,10,10);scene=(SvEndpointView){.blocking_wait=true};
    now=30000;assert(sv_endpoint_render(r,font,&ep,&scene,&metrics));assert(SDL_GetCursor()==normal);
    now=30200;assert(sv_endpoint_render(r,font,&ep,&scene,&metrics));assert(SDL_GetCursor()==busy[0]);
    now=30240;assert(sv_endpoint_render(r,font,&ep,&scene,&metrics));assert(SDL_GetCursor()==busy[1]);
    scene.contact_failed=true;scene.blocking_wait=false;
    assert(sv_endpoint_render(r,font,&ep,&scene,&metrics));assert(SDL_GetCursor()==normal);

    SvApp *app=sv_app_create((SvAlertSink){0});int version[]={4,9,2,1,0,0};assert(app && sv_app_open(app,version)==SV_OK);
    SvAppView view=sv_app_view(app);SvHudPresentation p={0};hud(&p,r,font,view);
    move(window,p.shortcut.x+p.shortcut.w/2,p.shortcut.y+p.shortcut.h/2);
    hud(&p,r,font,view);assert(SDL_GetCursor()==styles[SV_CURSOR_INTERACTIVE]);
    SDL_Event click={.type=SDL_EVENT_MOUSE_BUTTON_DOWN};click.button.windowID=SDL_GetWindowID(window);
    click.button.button=SDL_BUTTON_LEFT;click.button.x=p.shortcut.x+p.shortcut.w/2;click.button.y=p.shortcut.y+p.shortcut.h/2;
    assert(sv_hud_event(&p,view,&click) && p.character_open);hud(&p,r,font,view);
    move(window,(p.primary.x+p.primary.w-68)*p.scale,(p.primary.y+20)*p.scale);
    hud(&p,r,font,view);assert(SDL_GetCursor()==styles[SV_CURSOR_UNAVAILABLE]);
    view.paused=true;hud(&p,r,font,view);assert(SDL_GetCursor()==normal);
    assert(sv_app_destroy(app)==SV_OK);

    SDL_Window *other=SDL_CreateWindow("SV cursor failure check",500,400,0);assert(other);
    SDL_Renderer *second=SDL_CreateRenderer(other,"software");assert(second);move(other,100,100);
    sv_cursor_begin(second); /* keep failure targeted to TARGET */
    fail_after=1;SDL_Cursor *fallback=choose(second,SV_CURSOR_TARGET);
    assert(fallback && fallback!=SDL_GetDefaultCursor());
    fail_after=3;assert(choose(second,SV_CURSOR_BUSY)==fallback);
    before=made;assert(choose(second,SV_CURSOR_BUSY)==fallback && made==before);
    /* An unfocused renderer cannot steal the focused window's pointer. */
    choose(r,SV_CURSOR_TEXT);assert(SDL_GetCursor()==fallback);
    SDL_DestroyRenderer(r);assert(SDL_GetCursor()==fallback);r=NULL;
    display_scale=1.25f;assert(choose(second,SV_CURSOR_BUSY)!=fallback);
    SDL_DestroyRenderer(second);assert(SDL_GetCursor()==SDL_GetDefaultCursor());
    SDL_DestroyWindow(other);
    SDL_Window *last=SDL_CreateWindow("SV no optional pointers",400,300,0);assert(last);
    SDL_Renderer *third=SDL_CreateRenderer(last,"software");assert(third);move(last,100,100);
    fail_all=true;assert(choose(third,SV_CURSOR_TEXT)==SDL_GetDefaultCursor());fail_all=false;
    SDL_DestroyRenderer(third);SDL_DestroyWindow(last);
    sv_font_close(font);SDL_DestroyWindow(window);TTF_Quit();SDL_Quit();
    puts("PASS: 12 real SDL cursor kinds; 32/40/48/64 hotspots; UI-scale independence; all 48 busy frames and wrap; wait delay/reset; live login/HUD precedence; optional failure fallback; focus and renderer cleanup");
    return 0;
}
