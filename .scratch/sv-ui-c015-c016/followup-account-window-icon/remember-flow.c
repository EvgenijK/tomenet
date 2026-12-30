#define __wrap_sv_endpoint_draw stock_endpoint_draw
#define main stock_first_session_main
#include "../../../tests/sv/first-session.c"
#undef main
#undef __wrap_sv_endpoint_draw
static unsigned surface_previous, motd_visits, wait_after_motd;
static bool seen_motd;
bool __wrap_sv_endpoint_draw(SDL_Renderer *r,SvFont *f,const SvEndpoint *e,
 const SvEndpointView *v,SvEndpointRenderMetrics *m)
{
 bool okay=stock_endpoint_draw(r,f,e,v,m);
 unsigned kind=v->contact_failed?4:v->login_view&&v->login_view->motd?1:
  v->contact_status&&strstr(v->contact_status,"authoritative play")?2:3;
 if(okay && kind!=surface_previous) {
  printf("PRESENT surface=%s status=%s\n",kind==1?"MotD":kind==2?"WAIT_PLAY":kind==4?"ERROR":"OTHER",v->contact_status?v->contact_status:"");fflush(stdout);
  if(kind==1) {seen_motd=true;++motd_visits;}
  if(kind==2 && seen_motd)++wait_after_motd;
  surface_previous=kind;
 }
 return okay;
}
extern ssize_t __real_send(int,const void *,size_t,int);
ssize_t __wrap_send(int s,const void *p,size_t n,int f)
{
 const unsigned char *b=p;
 if(n>=3 && b[0]==PKT_REPLY && b[1]==PKT_PLAY && b[2]==PKT_SUCCESS)SDL_Delay(220);
 return __real_send(s,p,n,f);
}
int main(int argc,char **argv)
{
 assert(argc==4);
 if(!strcmp(argv[3],"c011-birth"))return stock_first_session_main(argc,argv);
 char folder[4096];snprintf(folder,sizeof(folder),"%s/sv",argv[1]);assert(!mkdir(folder,0700));
 write_setting(argv[1],"tomenet.cfg","svSchemaVersion 1\nsound 0\n");
 write_setting(argv[1],"global.opt","Y:rogue_like_commands\nY:censor_swearing\n");
 write_setting(argv[1],"Hero.opt","X:rogue_like_commands\nX:censor_swearing\nX:thin_down_flush\nY:disable_flush\n");
 Peer peer={.listener=socket(AF_INET,SOCK_STREAM,0),.mode=PEER_C011,.root=argv[1],.library=argv[2],.case_name="c011-preparation"};
 assert(peer.listener>=0);
 snprintf(folder,sizeof(folder),"%s/motd-peer.log",getenv("SV_C011_NATIVE_EVIDENCE"));peer.transcript=fopen(folder,"w");assert(peer.transcript);
 struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
 assert(!bind(peer.listener,(struct sockaddr *)&addr,sizeof(addr))&&!listen(peer.listener,1));
 socklen_t size=sizeof(addr);assert(!getsockname(peer.listener,(struct sockaddr *)&addr,&size));
 SDL_Thread *thread=SDL_CreateThread(peer_run,"motd-peer",&peer);assert(thread);
 SvSessionPreparation *prepared=NULL;SvEndpointOutcome outcome={0};
 int result=sv_endpoint_run((SvEndpointOptions){.root=argv[1],.library=argv[2],.server="127.0.0.1",
  .width=1024,.height=768,.windowed=1,.port=ntohs(addr.sin_port),.real_name="PLAYER",
  .character="hero",.account="Test",.password="pw",.preparation=&prepared,.outcome=&outcome});
 SvSettingsConfig remembered;sv_settings_config_defaults(&remembered);assert(sv_settings_startup_load(&remembered,argv[1]));assert(!strcmp(remembered.nick,"Test"));assert(!remembered.sound);sv_settings_config_dispose(&remembered);puts("native authenticated account remembered in existing profile; other settings preserved");
 int status;SDL_WaitThread(thread,&status);close(peer.listener);fclose(peer.transcript);
 printf("MOTD_CHECK result=%d peer=%d closed=%d prepared=%d visits=%u wait_after=%u phase=%s\n",result,status,peer.closed,prepared!=NULL,motd_visits,wait_after_motd,sv_pregame_phase_name(outcome.phase));
 bool okay=getenv("SV_C015_PLAY_SILENT")?
   result==1&&peer.closed&&!prepared&&c015_play_timeout_seen&&motd_visits==1&&!wait_after_motd:
   !result&&!status&&prepared&&motd_visits==1&&!wait_after_motd;
 sv_session_preparation_destroy(prepared);
 return okay?0:1;
}
