#include "app.h"
#include "ui/hud.h"
#include "ui/native-map.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int sentinel_draws,focus_rects;
SDL_Surface *__real_sv_font_render_surface(SvFont *,const char *,float,float,SDL_Color,bool);
SDL_Surface *__wrap_sv_font_render_surface(SvFont *f,const char *t,float p,float s,SDL_Color c,bool b)
{if(strstr(t,"-9999")){++sentinel_draws;printf("rendered_sentinel=%s\n",t);}return __real_sv_font_render_surface(f,t,p,s,c,b);}
bool __real_SDL_RenderRect(SDL_Renderer *,const SDL_FRect *);
bool __wrap_SDL_RenderRect(SDL_Renderer *r,const SDL_FRect *rect)
{Uint8 a,b,c,d;assert(SDL_GetRenderDrawColor(r,&a,&b,&c,&d));if(a==80&&b==238&&c==235&&d==204)++focus_rects;return __real_SDL_RenderRect(r,rect);}
static Uint64 crop(SDL_Renderer *r,SDL_FRect b)
{SDL_Rect q={(int)b.x,(int)b.y,(int)b.w,(int)b.h};SDL_Surface *s=SDL_RenderReadPixels(r,&q);assert(s);Uint64 hash=1469598103934665603ULL;const Uint8 *p=s->pixels;for(int y=0;y<s->h;y++)for(int x=0;x<s->w*SDL_BYTESPERPIXEL(s->format);x++){hash^=p[y*s->pitch+x];hash*=1099511628211ULL;}SDL_DestroySurface(s);return hash;}
int main(void)
{
 assert(SDL_Init(SDL_INIT_VIDEO)&&TTF_Init());SDL_Window *w=SDL_CreateWindow("SV invisible issue probe",1280,800,SDL_WINDOW_HIDDEN);assert(w);SDL_Renderer *r=SDL_CreateRenderer(w,"software");assert(r);
 SvFont *f=sv_font_open_file("lib/xtra/font/CascadiaMono-Regular.ttf"),*mf=sv_font_open_file("lib/xtra/font/16x24x.pcf");assert(f&&mf);
 SvApp *a=sv_app_create((SvAlertSink){0});const int ver[]={4,9,2,1,0,0};assert(a&&sv_app_open(a,ver)==SV_OK);
 /* PKT_MP max=-9999,current=-9999: server Send_mp sentinel for warrior/archer. */
 const unsigned char no_mana[]={25,0xd8,0xf1,0xd8,0xf1};assert(sv_app_receive(a,sv_app_view(a).generation,no_mana,sizeof(no_mana))==SV_OK);assert(sv_app_step(a,4).processed==1);
 SvHudPreferences prefs={.ui_scale_percent=100};SvHudPresentation p={0};assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));
 printf("mana_decoded=%d/%d sentinel_draws=%d\n",sv_app_view(a).hud.mana.current,sv_app_view(a).hud.mana.maximum,sentinel_draws);
 for(size_t i=0;i<p.row_count;i++)if(!strcmp(p.rows[i].label,"Mana"))printf("mana_row=%s\n",p.rows[i].value);
 SDL_Event motion={.type=SDL_EVENT_MOUSE_MOTION};motion.motion.windowID=SDL_GetWindowID(w);motion.motion.x=640;motion.motion.y=790;sv_hud_event(&p,sv_app_view(a),&motion);assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));Uint64 before=crop(r,p.shortcut);
 motion.motion.x=p.shortcut.x+p.shortcut.w/2;motion.motion.y=p.shortcut.y+p.shortcut.h/2;sv_hud_event(&p,sv_app_view(a),&motion);assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));Uint64 hover=crop(r,p.shortcut);assert(p.pointer_known);printf("pointer_known=%d pointer=[%.0f,%.0f]\n",p.pointer_known,p.pointer_x,p.pointer_y);printf("character_shortcut=[%.0f,%.0f,%.0f,%.0f] outside_hash=%llu hover_hash=%llu changed=%d\n",p.shortcut.x,p.shortcut.y,p.shortcut.w,p.shortcut.h,(unsigned long long)before,(unsigned long long)hover,before!=hover);
 SvSettingsConfig cfg;SvSettingsOptions opt;sv_settings_config_defaults(&cfg);sv_settings_options_defaults(&opt);SvMapDecodeConfig decode={0,1,22,0};assert(sv_app_configure_map(a,sv_app_view(a).generation,&decode)==SV_OK);assert(sv_native_map_configure_effects(a,&cfg,&opt,0)==SV_OK);
 SvNativeMap *n=sv_native_map_create(a,r,f,mf,NULL,&cfg,&opt);assert(n);focus_rects=0;assert(sv_native_map_draw(n,sv_app_view(a)));int focus_before=focus_rects;SDL_Event tab={.type=SDL_EVENT_KEY_DOWN};tab.key.windowID=SDL_GetWindowID(w);tab.key.key=SDLK_TAB;tab.key.scancode=SDL_SCANCODE_TAB;sv_native_map_event(n,&tab);focus_rects=0;assert(sv_native_map_draw(n,sv_app_view(a)));printf("tab_focus_rects_before=%d after=%d\n",focus_before,focus_rects);
 int tab_rects=focus_rects;
 SDL_Event click={.type=SDL_EVENT_MOUSE_BUTTON_DOWN};click.button.button=SDL_BUTTON_RIGHT;sv_native_map_event(n,&click);focus_rects=0;assert(sv_native_map_draw(n,sv_app_view(a)));printf("after_mouse_click_focus_rects=%d\n",focus_rects);
 tab.key.key=SDLK_LEFT;tab.key.scancode=SDL_SCANCODE_LEFT;sv_native_map_event(n,&tab);focus_rects=0;assert(sv_native_map_draw(n,sv_app_view(a)));printf("left_arrow_focus_rects=%d\n",focus_rects);
 int fail=(sentinel_draws>0)+(before==hover)+(tab_rects>focus_before);printf("RESULT: %d reproduced symptoms (expected 0 after fixes)\n",fail);
 sv_native_map_destroy(n);assert(sv_app_destroy(a)==SV_OK);sv_font_close(mf);sv_font_close(f);SDL_DestroyRenderer(r);SDL_DestroyWindow(w);TTF_Quit();SDL_Quit();return fail?1:0;
}
