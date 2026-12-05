#include "app.h"
#include "ui/hud.h"
#include "ui/native-map.h"
#include "input/key-encoding.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int sentinel_draws,focus_rects,backdrop_reads,dim_calls;
bool __real_SDL_RenderFillRect(SDL_Renderer *,const SDL_FRect *);
bool __wrap_SDL_RenderFillRect(SDL_Renderer *r,const SDL_FRect *q)
{Uint8 a,b,c,d;assert(SDL_GetRenderDrawColor(r,&a,&b,&c,&d));if(a==0&&b==2&&c==1&&d==194)++dim_calls;return __real_SDL_RenderFillRect(r,q);}
SDL_Surface *__real_SDL_RenderReadPixels(SDL_Renderer *,const SDL_Rect *);
SDL_Surface *__wrap_SDL_RenderReadPixels(SDL_Renderer *r,const SDL_Rect *q)
{if(!q)++backdrop_reads;return __real_SDL_RenderReadPixels(r,q);}
static bool moving_background(void *context,SDL_FRect area)
{SDL_Renderer *r=((SDL_Renderer **)context)[0];int *phase=(int *)((SDL_Renderer **)context)[1];return SDL_SetRenderDrawColor(r,*phase?15:200,*phase?220:30,90,255)&&SDL_RenderFillRect(r,&area);}
SDL_Surface *__real_sv_font_render_surface(SvFont *,const char *,float,float,SDL_Color,bool);
SDL_Surface *__wrap_sv_font_render_surface(SvFont *f,const char *t,float p,float s,SDL_Color c,bool b)
{if(strstr(t,"-9999")){++sentinel_draws;printf("rendered_sentinel=%s\n",t);}return __real_sv_font_render_surface(f,t,p,s,c,b);}
bool __real_SDL_RenderRect(SDL_Renderer *,const SDL_FRect *);
bool __wrap_SDL_RenderRect(SDL_Renderer *r,const SDL_FRect *rect)
{Uint8 a,b,c,d;assert(SDL_GetRenderDrawColor(r,&a,&b,&c,&d));if(a==80&&b==238&&c==235&&d==204)++focus_rects;return __real_SDL_RenderRect(r,rect);}
static Uint64 crop(SDL_Renderer *r,SDL_FRect b)
{SDL_Rect q={(int)b.x,(int)b.y,(int)b.w,(int)b.h};SDL_Surface *s=SDL_RenderReadPixels(r,&q);assert(s);Uint64 hash=1469598103934665603ULL;const Uint8 *p=s->pixels;for(int y=0;y<s->h;y++)for(int x=0;x<(int)(s->w*SDL_BYTESPERPIXEL(s->format));x++){hash^=p[y*s->pitch+x];hash*=1099511628211ULL;}SDL_DestroySurface(s);return hash;}
static void mana_packet(SvApp *a,int maximum,int current)
{
 unsigned char b[]={25,(unsigned char)(maximum>>8),(unsigned char)maximum,(unsigned char)(current>>8),(unsigned char)current};
 assert(sv_app_receive(a,sv_app_view(a).generation,b,sizeof(b))==SV_OK);assert(sv_app_step(a,4).processed==1);
}
static const char *mana_row(const SvHudPresentation *p)
{for(size_t i=0;i<p->row_count;i++)if(!strcmp(p->rows[i].label,"Mana"))return p->rows[i].value;assert(false);return "";}
static Uint64 hover_draw(SvHudPresentation *p,SDL_Renderer *r,SvFont *f,SvAppView view,SvHudPreferences prefs,SDL_FRect q,float x,float y)
{
 SDL_Event e={.type=SDL_EVENT_MOUSE_MOTION};e.motion.windowID=SDL_GetWindowID(SDL_GetRenderWindow(r));e.motion.x=x;e.motion.y=y;
 (void)sv_hud_event(p,view,&e);assert(sv_hud_draw(p,r,f,view,prefs,1,1));return crop(r,q);
}
static void check_hover(SvHudPresentation *p,SDL_Renderer *r,SvFont *f,SvAppView view,SvHudPreferences prefs,SDL_FRect q,const char *name)
{
 Uint64 outside=hover_draw(p,r,f,view,prefs,q,600,80);
 Uint64 inside=hover_draw(p,r,f,view,prefs,q,q.x+q.w/2,q.y+q.h/2);
 Uint64 returned=hover_draw(p,r,f,view,prefs,q,600,80);
 printf("hover %s changed=%d removed=%d\n",name,outside!=inside,returned==outside);assert(outside!=inside&&returned==outside);
}
static void put32(unsigned char *b,int value)
{unsigned v=(unsigned)value;b[0]=v>>24;b[1]=v>>16;b[2]=v>>8;b[3]=v;}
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
 p.character_open=true;p.pointer_known=false;
 int phase=0;void *ctx[]={r,&phase};backdrop_reads=0;
 Uint64 begin=SDL_GetPerformanceCounter();assert(sv_hud_draw_scene(&p,r,f,sv_app_view(a),prefs,1,1,moving_background,ctx));
 Uint64 backdrop_before=crop(r,(SDL_FRect){600,80,20,20});phase=1;
 assert(sv_hud_draw_scene(&p,r,f,sv_app_view(a),prefs,1,1,moving_background,ctx));Uint64 backdrop_after=crop(r,(SDL_FRect){600,80,20,20});
 double elapsed=1000.0*(SDL_GetPerformanceCounter()-begin)/SDL_GetPerformanceFrequency();
 printf("character_backdrop full_readbacks=%d moving_background_changed=%d two_frames_ms=%.2f\n",backdrop_reads,backdrop_before!=backdrop_after,elapsed);
 int fail=(backdrop_reads>0)+(backdrop_before==backdrop_after)+(sentinel_draws>0)+(before==hover)+(tab_rects>focus_before);printf("RESULT: %d reproduced symptoms (expected 0 after fixes)\n",fail);

 /* The signed wire model survives numeric/nonapplicable transitions. */
 prefs.huge[1]=true;p.character_open=true;assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));assert(!strcmp(mana_row(&p),"--"));
 mana_packet(a,50,25);assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));assert(!strcmp(mana_row(&p),"25 / 50"));
 mana_packet(a,50,0);assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));assert(!strcmp(mana_row(&p),"0 / 50"));
 mana_packet(a,-9999,-9999);assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));assert(!strcmp(mana_row(&p),"--")&&sv_app_view(a).hud.mana.current==-9999);
 printf("mana ordinary/huge/Character sentinel->25/50->0/50->sentinel no_technical_text=%d\n",sentinel_draws==0);assert(!sentinel_draws);
 prefs.huge[1]=false;p.character_open=false;assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));
 for(int size=0;size<2;size++){
  if(size){assert(SDL_SetWindowSize(w,1000,700));assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));}
  check_hover(&p,r,f,sv_app_view(a),prefs,p.shortcut,"shortcut");
  SDL_FRect q=p.widget;q.h=30*p.left_scale;q.w-=152*p.left_scale;check_hover(&p,r,f,sv_app_view(a),prefs,q,"widget title");
  q=p.widget;q.h=30*p.left_scale;q.x+=q.w-152*p.left_scale;q.w=98*p.left_scale;check_hover(&p,r,f,sv_app_view(a),prefs,q,"widget profile/skills");
  q.x+=q.w;q.w=50*p.left_scale;check_hover(&p,r,f,sv_app_view(a),prefs,q,"widget resists");
  p.character_open=true;assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));
  float rx=p.primary.x+1,ry=p.primary.y+1,rw=p.primary.w-2,tw=rw<600?SDL_max(48,(rw-256)/3):104;
  /* use the actual tab geometry from production's width contract */
  for(int page=0;page<3;page++){q=(SDL_FRect){(rx+rw-96-3*tw+page*tw)*p.scale,ry*p.scale,tw*p.scale,38*p.scale};check_hover(&p,r,f,sv_app_view(a),prefs,q,"primary tab");}
  q=(SDL_FRect){(rx+rw-38)*p.scale,ry*p.scale,38*p.scale,38*p.scale};check_hover(&p,r,f,sv_app_view(a),prefs,q,"primary close");
  SDL_Event lost={.type=SDL_EVENT_WINDOW_MOUSE_LEAVE};sv_hud_event(&p,sv_app_view(a),&lost);assert(!p.pointer_known);
  lost.type=SDL_EVENT_WINDOW_FOCUS_LOST;p.pointer_known=true;sv_hud_event(&p,sv_app_view(a),&lost);assert(!p.pointer_known);
  p.character_open=false;
 }
 /* Each server-owned modal suspends Character and dims only once. */
 for(int modal_kind=0;modal_kind<4;modal_kind++){
  SvAppView modal=sv_app_view(a);p.character_open=true;int dim_before=dim_calls;
  if(modal_kind==1){modal.request.pending=true;modal.request.kind=SV_REQUEST_KEY;}
  if(modal_kind==2)modal.temporary.store_open=true;
  if(modal_kind==3)modal.temporary.document_open=true;
  assert(sv_hud_draw_scene(&p,r,f,modal,prefs,1,1,moving_background,ctx));assert(dim_calls==dim_before+1&&p.character_open);
 }
 p.character_open=false;int dim_before=dim_calls;assert(sv_hud_draw_scene(&p,r,f,sv_app_view(a),prefs,1,1,moving_background,ctx));assert(dim_calls==dim_before);
 printf("modal Character/request/store/document single_dim=1 close_removes_dim=1 full_readbacks=%d\n",backdrop_reads);assert(!backdrop_reads);
 /* Physical Tab still retains the baseline input encoding. */
 SvPhysicalKey encoded;assert(sv_physical_key(&tab.key,SDL_KMOD_NONE,&encoded));tab.key.key=SDLK_TAB;tab.key.scancode=SDL_SCANCODE_TAB;
 assert(sv_physical_key(&tab.key,SDL_KMOD_NONE,&encoded)&&encoded.size==1&&encoded.bytes[0]==9);
 printf("Tab physical encoding preserved=9\n");
 /* Drive real weather through wire -> app tick -> native map with Character open. */
 assert(SDL_SetWindowSize(w,1280,800));assert(sv_native_map_draw(n,sv_app_view(a)));
 unsigned char rain[33]={SV_RENDER_WEATHER};int vals[]={211,3,1,80,1,0,0,-1};for(int i=0;i<8;i++)put32(rain+1+4*i,vals[i]);
 assert(sv_app_receive(a,sv_app_view(a).generation,rain,sizeof(rain))==SV_OK);assert(sv_app_step(a,4).processed==1);
 SDL_Event open={.type=SDL_EVENT_KEY_DOWN};open.key.key=SDLK_C;open.key.mod=SDL_KMOD_SHIFT;assert(sv_native_map_event(n,&open));
 assert(sv_native_map_tick(n,1000)==SV_OK);assert(sv_native_map_tick(n,1200)==SV_OK);assert(sv_native_map_draw(n,sv_app_view(a)));
 const SvMapGeometry *g=sv_native_map_geometry_view(n);SDL_FRect strip={g->bounds.x+1,g->bounds.y+1,15,g->bounds.h-2};
 printf("weather geometry=%d,%d %dx%d strip=%.0f,%.0f %.0fx%.0f\n",g->bounds.x,g->bounds.y,g->bounds.w,g->bounds.h,strip.x,strip.y,strip.w,strip.h);SDL_Surface *shot=__real_SDL_RenderReadPixels(r,NULL);assert(shot&&SDL_SaveBMP(shot,".scratch/sv-ui-c015-c016/fixes-ingame/weather.bmp"));SDL_DestroySurface(shot);Uint64 first_weather=crop(r,strip);uint64_t effect_revision=sv_map_effects_revision(sv_app_map_effects(a));
 assert(sv_native_map_tick(n,1400)==SV_OK);assert(sv_native_map_draw(n,sv_app_view(a)));Uint64 next_weather=crop(r,strip);
 printf("native Character weather particles=%zu effect_advanced=%d visible_background_advanced=%d\n",sv_map_effects_particles(sv_app_map_effects(a)),sv_map_effects_revision(sv_app_map_effects(a))>effect_revision,first_weather!=next_weather);
 assert(sv_map_effects_particles(sv_app_map_effects(a))>0&&sv_map_effects_revision(sv_app_map_effects(a))>effect_revision&&first_weather!=next_weather);
 printf("ALL FOCUSED CHECKS PASSED\n");
 sv_native_map_destroy(n);assert(sv_app_destroy(a)==SV_OK);sv_font_close(mf);sv_font_close(f);SDL_DestroyRenderer(r);SDL_DestroyWindow(w);TTF_Quit();SDL_Quit();return fail?1:0;
}
