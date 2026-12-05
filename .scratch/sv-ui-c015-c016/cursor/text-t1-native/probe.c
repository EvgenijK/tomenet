#include "login/ui/endpoint-scene.h"
#include "login/ui/login-layout.h"
#include "login/ui/login-shell.h"
#include "login/login-view.h"
#include "ui/cursor.h"
#include "ui/hud.h"
#include "ui/native-map.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <assert.h>
#include <stdio.h>
static void move(SDL_Window *w,float x,float y){SDL_WarpMouseInWindow(w,x,y);for(int i=0;i<5;i++){SDL_Event e;while(SDL_PollEvent(&e)){}SDL_Delay(10);}assert(SDL_GetMouseFocus()==w);}
static void draw(SvHudPresentation *p,SDL_Renderer *r,SvFont *f,SvAppView v){sv_cursor_begin(r);assert(sv_hud_draw(p,r,f,v,(SvHudPreferences){.ui_scale_percent=100},1,1));sv_cursor_end(r);assert(SDL_RenderPresent(r));}
int main(void){
 assert(SDL_Init(SDL_INIT_VIDEO)&&TTF_Init());
 SDL_Window *w=SDL_CreateWindow("Invisible SV cursor preview check",1280,800,0);assert(w);
 SDL_Renderer *r=SDL_CreateRenderer(w,"software");assert(r);sv_cursor_open(r);
 SvFont *f=sv_font_open_file("lib/xtra/font/CascadiaMono-Regular.ttf");assert(f);
 SvApp *a=sv_app_create((SvAlertSink){0});const int ver[]={4,9,2,1,0,0};assert(a&&sv_app_open(a,ver)==SV_OK);
 SvHudPresentation p={0};move(w,620,400);draw(&p,r,f,sv_app_view(a));
 SDL_Cursor *normal=SDL_GetCursor();assert(normal&&normal!=SDL_GetDefaultCursor());
 float x=p.shortcut.x+p.shortcut.w/2,y=p.shortcut.y+p.shortcut.h/2;
 move(w,x,y);draw(&p,r,f,sv_app_view(a));SDL_Cursor *hover=SDL_GetCursor();assert(hover&&hover!=normal);
 move(w,620,400);draw(&p,r,f,sv_app_view(a));assert(SDL_GetCursor()==normal);
 SDL_Event click={.type=SDL_EVENT_MOUSE_BUTTON_DOWN};click.button.windowID=SDL_GetWindowID(w);click.button.button=SDL_BUTTON_LEFT;click.button.x=x;click.button.y=y;
 assert(sv_hud_event(&p,sv_app_view(a),&click));assert(p.character_open);
 move(w,x,y);draw(&p,r,f,sv_app_view(a));assert(SDL_GetCursor()==normal);
 move(w,(p.primary.x+p.primary.w-20)*p.scale,(p.primary.y+20)*p.scale);draw(&p,r,f,sv_app_view(a));assert(SDL_GetCursor()==hover);
 SvAppView paused=sv_app_view(a);paused.paused=true;draw(&p,r,f,paused);assert(SDL_GetCursor()==normal);
 draw(&p,r,f,sv_app_view(a));assert(SDL_GetCursor()==hover);

 assert(sv_login_shell_open_options(r,"lib",(SvLoginShellOptions){.reduced_motion=true}));
 SvEndpoint ep;sv_endpoint_begin(&ep,18348);ep.phase=SV_ENDPOINT_SELECTED;
 SvCredentialPresentation credentials={.account="CursorProbe",.password_mask="******",.focus=0,.vault_status=""};
 SvEndpointView input={.credentials=&credentials};SvEndpointRenderMetrics metrics={0};
 SvLoginLayout layout=sv_login_layout(1280,800,0,0);
 SvLoginFormLayout form=sv_login_form_layout(layout,800);
 move(w,form.account.x+20,form.account.y+20);
 assert(sv_endpoint_render(r,f,&ep,&input,&metrics));
 SDL_Cursor *text=SDL_GetCursor();assert(text&&text!=normal&&text!=hover);
 move(w,form.password.x+20,form.password.y+20);
 assert(sv_endpoint_render(r,f,&ep,&input,&metrics));assert(SDL_GetCursor()==text);
 move(w,form.reveal.x+20,form.reveal.y+20);
 assert(sv_endpoint_render(r,f,&ep,&input,&metrics));assert(SDL_GetCursor()==hover);
 move(w,form.submit.x+20,form.submit.y+15);
 assert(sv_endpoint_render(r,f,&ep,&input,&metrics));assert(SDL_GetCursor()==hover);
 move(w,10,10);assert(sv_endpoint_render(r,f,&ep,&input,&metrics));assert(SDL_GetCursor()==normal);
 ep.phase=SV_ENDPOINT_MANUAL;input=(SvEndpointView){0};
 move(w,form.address.x+20,form.address.y+20);
 assert(sv_endpoint_render(r,f,&ep,&input,&metrics));assert(SDL_GetCursor()==text);
 ep.phase=SV_ENDPOINT_SELECTED;
 SvTextField name;sv_text_begin(&name,"CursorProbe",15,false);
 SvLoginView login={.ordinary_name_entry=true,.name_field=&name};input=(SvEndpointView){.login_view=&login};
 SvLoginLayout shell=sv_character_shell_layout(1280,800,true);
 SvCharacterLayout character=sv_character_content_layout(sv_character_layout(shell,0),0);
 move(w,character.name.x+20,character.name.y+20);
 assert(sv_endpoint_render(r,f,&ep,&input,&metrics));assert(SDL_GetCursor()==text);
 login.pending=true;assert(sv_endpoint_render(r,f,&ep,&input,&metrics));assert(SDL_GetCursor()==normal);
 SvAppView request=sv_app_view(a);request.request.pending=true;request.request.kind=SV_REQUEST_STRING;request.request_draft.editable=true;
 move(w,p.left_width+50*p.scale,150*p.scale);
 draw(&p,r,f,request);assert(SDL_GetCursor()==text);
 request.paused=true;draw(&p,r,f,request);assert(SDL_GetCursor()==normal);
 request.paused=false;draw(&p,r,f,request);assert(SDL_GetCursor()==text);
 SDL_DestroyRenderer(r);assert(SDL_GetCursor()==SDL_GetDefaultCursor());
 assert(sv_app_destroy(a)==SV_OK);sv_font_close(f);SDL_DestroyWindow(w);TTF_Quit();SDL_Quit();
 puts("PASS native steel/W2/T1; login/address/name/request fields; reveal button; pending/paused reset; renderer cleanup");return 0;
}
