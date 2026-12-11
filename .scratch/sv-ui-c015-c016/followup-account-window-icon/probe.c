#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "ui/hud.h"
#include "login/account/credentials.h"
#include "login/options.h"
#include "login/native-run.h"
#include "settings/startup.h"
#include "ui/window-icon.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <assert.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
static int token,lookups,icon_calls,polls;
static bool missing;
SvVaultRequest *__wrap_sv_vault_lookup(const char *key,uint64_t generation)
{(void)key;(void)generation;++lookups;return (SvVaultRequest *)&token;}
SvVaultResult __wrap_sv_vault_poll(SvVaultRequest **p,uint64_t generation,void *secret,size_t capacity,size_t *size)
{(void)generation;if(!*p)return SV_VAULT_INVALID;if(!polls++){return SV_VAULT_PENDING;}*p=NULL;if(missing)return SV_VAULT_MISSING;assert(capacity>=6);memcpy(secret,"secret",6);if(size)*size=6;return SV_VAULT_FOUND;}
void __wrap_sv_vault_cancel(SvVaultRequest **p){*p=NULL;}
bool __real_SDL_SetWindowIcon(SDL_Window *,SDL_Surface *);
bool __wrap_SDL_SetWindowIcon(SDL_Window *w,SDL_Surface *s)
{
 ++icon_calls;assert(s&&s->w==48&&s->h==48);bool okay=__real_SDL_SetWindowIcon(w,s);
 if(!strcmp(SDL_GetCurrentVideoDriver(),"x11")){
  SDL_PropertiesID props=SDL_GetWindowProperties(w);Display *d=SDL_GetPointerProperty(props,SDL_PROP_WINDOW_X11_DISPLAY_POINTER,NULL);Window id=SDL_GetNumberProperty(props,SDL_PROP_WINDOW_X11_WINDOW_NUMBER,0);
  Atom type;int format;unsigned long n,left;unsigned char *bytes=NULL;
  assert(okay&&d&&id);assert(XGetWindowProperty(d,id,XInternAtom(d,"_NET_WM_ICON",False),0,2306,False,XA_CARDINAL,&type,&format,&n,&left,&bytes)==Success);
  assert(bytes&&format==32&&n==2306);unsigned long *data=(unsigned long *)bytes;assert(data[0]==48&&data[1]==48);
  for(int y=0;y<48;y++)for(int x=0;x<48;x++){const unsigned char *p=(const unsigned char *)s->pixels+y*s->pitch+x*4;unsigned long argb=((unsigned long)p[3]<<24)|(p[0]<<16)|(p[1]<<8)|p[2];if((data[2+y*48+x]&0xffffffffUL)!=argb){fprintf(stderr,"icon mismatch x=%d y=%d actual=%lx expected=%lx\n",x,y,data[2+y*48+x],argb);abort();}}
  XFree(bytes);puts("X11 _NET_WM_ICON 48x48 exact RGBA match");
 }
 return okay;
}
static int credentials(void)
{
 assert(SDL_Init(SDL_INIT_VIDEO));SvEndpoint e;sv_endpoint_begin(&e,18348);assert(sv_endpoint_argument(&e,"fixture.example:18348"));
 char account[80]="Remembered",password[80]={0};SvCredentialInput in;sv_credentials_begin(&in,&e,account,password);
 bool eager=lookups==1;for(int n=0;n<3;n++)sv_credentials_poll(&in);
 SDL_Event enter={.type=SDL_EVENT_KEY_DOWN};enter.key.key=SDLK_RETURN;
 bool accepted=sv_credentials_event(&in,&enter)==SV_CREDENTIAL_ACCEPTED;
 printf("credential eager_lookup=%d restored=%d single_enter=%d\n",eager,in.restored_password,accepted);
 sv_credentials_end(&in);
 /* A single Enter can wait for the provider, but never auto-submits without it. */
 password[0]=0;polls=0;sv_credentials_begin(&in,&e,account,password);
 assert(sv_credentials_event(&in,&enter)==SV_CREDENTIAL_EDITING);
 assert(sv_credentials_poll(&in)==SV_CREDENTIAL_EDITING);
 assert(sv_credentials_poll(&in)==SV_CREDENTIAL_ACCEPTED);sv_credentials_end(&in);
 password[0]=0;polls=0;sv_credentials_begin(&in,&e,account,password);assert(in.lookup);
 assert(sv_credentials_event(&in,&enter)==SV_CREDENTIAL_EDITING);
 SDL_Event text={.type=SDL_EVENT_TEXT_INPUT};text.text.text="manual";
 assert(sv_credentials_event(&in,&text)==SV_CREDENTIAL_EDITING);assert(!in.lookup&&!in.submit_pending&&!strcmp(password,"manual"));
 assert(sv_credentials_poll(&in)==SV_CREDENTIAL_EDITING);sv_credentials_end(&in);
 password[0]=0;polls=0;missing=true;sv_credentials_begin(&in,&e,account,password);assert(sv_credentials_event(&in,&enter)==SV_CREDENTIAL_EDITING);
 assert(sv_credentials_poll(&in)==SV_CREDENTIAL_EDITING);assert(sv_credentials_poll(&in)==SV_CREDENTIAL_EDITING);assert(!password[0]&&!in.submit_pending);sv_credentials_end(&in);missing=false;
 password[0]=0;polls=0;sv_credentials_begin(&in,&e,account,password);assert(sv_credentials_event(&in,&enter)==SV_CREDENTIAL_EDITING);
 sv_credentials_focus(&in,0);assert(!in.submit_pending);sv_credentials_end(&in);
 strcpy(password,"manual");sv_credentials_begin(&in,&e,account,password);assert(!in.lookup);assert(sv_credentials_event(&in,&enter)==SV_CREDENTIAL_ACCEPTED);sv_credentials_end(&in);
 account[0]=password[0]=0;sv_credentials_begin(&in,&e,account,password);assert(!in.lookup&&in.focus==0);assert(sv_credentials_event(&in,&enter)==SV_CREDENTIAL_EDITING);sv_credentials_end(&in);
 puts("credential pending Enter/manual override/missing/cancel/empty/manual password PASS");
 SDL_Quit();return eager&&accepted?0:1;
}
static int geometry(void)
{
 assert(SDL_Init(SDL_INIT_VIDEO)&&TTF_Init());SDL_Window *w=SDL_CreateWindow("SV geometry",1280,800,SDL_WINDOW_HIDDEN);assert(w);SDL_Renderer *r=SDL_CreateRenderer(w,"software");assert(r);
 SvFont *f=sv_font_open_file("lib/xtra/font/CascadiaMono-Regular.ttf");assert(f);SvApp *a=sv_app_create((SvAlertSink){0});const int ver[]={4,9,2,1,0,0};assert(sv_app_open(a,ver)==SV_OK);
 SvHudPresentation p={0};SvHudPreferences prefs={.ui_scale_percent=100};assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));p.character_open=true;
 p.character_page=SV_HUD_CHARACTER_PROFILE;assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));float top=p.primary.y;
 p.character_page=SV_HUD_CHARACTER_RESISTS;assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));bool fixed=SDL_fabsf(p.primary.y-top)<.01f;
 printf("character profile_top=%.2f resists_top=%.2f fixed=%d\n",top,p.primary.y,fixed);
 for(int i=0;i<4;i++){
  assert(SDL_SetWindowSize(w,i&1?1024:1932,i&1?768:1208));prefs.ui_scale_percent=i<2?100:150;
  p.character_page=SV_HUD_CHARACTER_PROFILE;assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));float y=p.primary.y;
  p.character_page=SV_HUD_CHARACTER_RESISTS;assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));assert(p.primary.y<=y+.01f&&p.primary.y>=0);
  float resists=p.primary.y;p.character_page=SV_HUD_CHARACTER_SKILLS;assert(sv_hud_draw(&p,r,f,sv_app_view(a),prefs,1,1));assert(SDL_fabsf(p.primary.y-y)<.01f);
  printf("character resize/scale=%d normal_top=%.2f resist_top=%.2f restored=1\n",prefs.ui_scale_percent,y,resists);
 }
 sv_app_close(a);sv_app_destroy(a);sv_font_close(f);SDL_DestroyRenderer(r);SDL_DestroyWindow(w);TTF_Quit();SDL_Quit();return fixed?0:1;
}
static int icon(void)
{
 char root[]="/tmp/sv-icon-check-XXXXXX";assert(mkdtemp(root));
 int result=sv_endpoint_run((SvEndpointOptions){.root=root,.library="lib",.frames=1,.windowed=1,.width=1024,.height=768});
 printf("primary result=%d standard_icon_calls=%d\n",result,icon_calls);return !result&&icon_calls==1?0:1;
}
static int remember(void)
{
 char root[]="/tmp/sv-remember-check-XXXXXX";assert(mkdtemp(root));
 SvFilePath path;assert(sv_file_path(&path,root,"sv/tomenet.cfg",SV_FILE_PROFILE));
 FILE *f=sv_file_open(&path,"wb");assert(f);const char original[]="# preserved\nsvSchemaVersion 1\nsvLayout small\nsvTextFont CascadiaMono-Regular.ttf\nnick Prior\n";assert(fwrite(original,1,sizeof(original)-1,f)==sizeof(original)-1);assert(!fclose(f));
 assert(sv_settings_config_remember_account(root,"Remembered")==SV_FILE_OK);
 SvSettingsConfig cfg;sv_settings_config_defaults(&cfg);assert(sv_settings_startup_load(&cfg,root));assert(!strcmp(cfg.nick,"Remembered")&&!strcmp(cfg.layout,"small"));sv_settings_config_dispose(&cfg);
 assert(sv_settings_config_remember_account(root,"Latest")==SV_FILE_OK);assert(sv_settings_startup_load(&cfg,root));assert(!strcmp(cfg.nick,"Latest"));sv_settings_config_dispose(&cfg);
 f=sv_file_open(&path,"wb");assert(f);fputs("svSchemaVersion 999\nnick Protected\n",f);fclose(f);
 assert(sv_settings_config_remember_account(root,"Other")==SV_FILE_INVALID);f=sv_file_open(&path,"rb");char b[200]={0};assert(fread(b,1,sizeof(b)-1,f)>0);fclose(f);assert(strstr(b,"Protected")&&!strstr(b,"Other"));
 assert(sv_file_remove(&path)==0);char folder[4096];snprintf(folder,sizeof(folder),"%s/sv",root);assert(!rmdir(folder)&&!rmdir(root));
 puts("last confirmed account persisted; other settings and protected schema preserved");return 0;
}
static int icon_x11(void)
{
 assert(SDL_Init(SDL_INIT_VIDEO));SDL_Window *w=SDL_CreateWindow("SV standard icon",400,300,0);assert(w);assert(sv_window_set_icon(w));SDL_DestroyWindow(w);SDL_Quit();return icon_calls==1?0:1;
}
int main(int argc,char **argv)
{assert(argc==2);return !strcmp(argv[1],"credentials")?credentials():!strcmp(argv[1],"geometry")?geometry():!strcmp(argv[1],"remember")?remember():!strcmp(argv[1],"icon-x11")?icon_x11():icon();}
