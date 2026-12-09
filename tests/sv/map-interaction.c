#define _XOPEN_SOURCE 700
#include "app.h"
#include "input/native-input.h"
#include "input/key-encoding.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static const int version[6]={4,9,4,0,0,0};
static uint64_t generation(SvApp *a){return sv_app_view(a).generation;}
static SvApp *create_version(const int peer_version[6],int rows)
{
    SvApp *a=sv_app_create((SvAlertSink){0});assert(a);
    assert(sv_app_open(a,peer_version)==SV_OK);
    SvMapDecodeConfig config={0,1,rows,'.'};
    assert(sv_app_configure_map(a,generation(a),&config)==SV_OK);return a;
}
static SvApp *create(void){return create_version(version,44);}
static void feed(SvApp *a,const unsigned char *bytes,size_t size)
{
    assert(sv_app_receive(a,generation(a),bytes,size)==SV_OK);
    SvStep step=sv_app_step(a,8);
    assert(step.result==SV_OK||step.result==SV_WAITING);assert(step.processed==1);
}
static void depth(SvApp *a,int z,bool town)
{
    const unsigned char bytes[]={34,0,10,0,32,(unsigned char)(z>>8),(unsigned char)z,
        town,1,1,'H','o','m','e',0,0,0};
    feed(a,bytes,sizeof(bytes));
}
static void row(SvApp *a,int y)
{
    const unsigned char bytes[]={55,0,(unsigned char)y,'.',255,1,80};
    feed(a,bytes,sizeof(bytes));
}
static void marker(SvApp *a,int x,int y)
{
    const unsigned char bytes[]={134,0,(unsigned char)x,0,(unsigned char)y,255,238,12,0,0,0,'@'};
    feed(a,bytes,sizeof(bytes));
}
static void complete(SvApp *a,int rows)
{for(int y=0;y<rows;++y)row(a,y);}
static size_t output(SvApp *a,unsigned char *bytes,size_t capacity)
{
    SvOutput o=sv_app_take_output(a,generation(a),bytes,capacity);
    assert(o.result==SV_OK||o.result==SV_WAITING);return o.size;
}
static void expect(SvApp *a,unsigned type,unsigned value)
{
    unsigned char bytes[1024];size_t size=output(a,bytes,sizeof(bytes));
    assert(size==2&&bytes[0]==type&&bytes[1]==value);
}
static void empty(SvApp *a){unsigned char bytes[1024];assert(output(a,bytes,sizeof(bytes))==0);}
static void action(SvApp *a,SvMapAction kind,int x,int y)
{assert(sv_app_map_action(a,generation(a),kind,x,y)==SV_OK);}
static void key(SvApp *a,unsigned char c)
{assert(sv_app_physical(a,generation(a),&c,1)==SV_OK);}
static void overview_selector_and_drain(void)
{
    SvApp *a=create();depth(a,1,false);
    key(a,'M');expect(a,99,0);
    assert(sv_overview_view(sv_app_overview(a))->rows==24);
    assert(!sv_overview_view(sv_app_overview(a))->world);
    marker(a,40,20);complete(a,24);
    /* SDL3 allows the selector for !map_town, including dungeon floor maps. */
    key(a,'s');assert(sv_app_view(a).map_interaction.selecting);
    for(int i=0;i<30;++i)key(a,'2');
    assert(sv_app_view(a).map_interaction.selection_y==44);
    key(a,'r');
    key(a,'6');SvMapInteractionView v=sv_app_view(a).map_interaction;
    assert(v.world_x==11&&v.world_y==32&&v.distance==1);empty(a);
    key(a,'r');assert(sv_app_view(a).map_interaction.selection_x==40);
    action(a,SV_MAP_SELECT_CELL,8,1);v=sv_app_view(a).map_interaction;
    assert(v.world_x==-22&&v.world_y==51&&v.distance==41&&v.distance_attribute==3);
    marker(a,41,20);assert(!sv_app_view(a).map_interaction.selecting);
    marker(a,7,0);key(a,'s');
    assert(sv_app_view(a).map_interaction.selection_x==7&&sv_app_view(a).map_interaction.selection_y==0);
    key(a,'4');key(a,'8');
    assert(sv_app_view(a).map_interaction.selection_x==7&&sv_app_view(a).map_interaction.selection_y==0);
    key(a,'6');key(a,'2');
    assert(sv_app_view(a).map_interaction.selection_x==8&&sv_app_view(a).map_interaction.selection_y==1);
    marker(a,41,20);
    key(a,'s');key(a,27);assert(!sv_app_view(a).map_interaction.selecting);
    assert(sv_app_view(a).map_interaction.overview);key(a,27);empty(a);
    assert(sv_app_view(a).context==SV_CONTEXT_GAME);
    action(a,SV_MAP_OPEN_WORLD,0,0);expect(a,99,1);
    assert(sv_overview_view(sv_app_overview(a))->rows==46);
    /* One MAP is in flight and one action is retained; a third is explicit busy. */
    action(a,SV_MAP_OPEN_LOCAL,0,0);
    assert(sv_app_map_action(a,generation(a),SV_MAP_OPEN_WORLD,0,0)==SV_BUSY);
    assert(!sv_overview_view(sv_app_overview(a))->open);empty(a);
    complete(a,46);expect(a,99,0);
    assert(sv_overview_view(sv_app_overview(a))->rows==24);
    const unsigned char trailer[]={55,255,255};feed(a,trailer,sizeof(trailer));
    assert(sv_overview_view(sv_app_overview(a))->received_rows==0);
    complete(a,24);marker(a,40,20);
    static const unsigned masks[8]={0x12,0x02,0x06,0x10,0x04,0x0c,0x08,0x18};
    const char directions[]="12346789";
    for(unsigned i=0;i<8;++i){key(a,(unsigned char)directions[i]);expect(a,99,masks[i]);complete(a,24);}
    key(a,'5');expect(a,99,0);complete(a,24);
    /* Same-session close/reopen preserves drain boundary; close cancels pending. */
    key(a,'6');expect(a,99,4);row(a,0);
    action(a,SV_MAP_OPEN_WORLD,0,0);key(a,'M');
    assert(!sv_app_view(a).map_interaction.pending);
    action(a,SV_MAP_OPEN_LOCAL,0,0);empty(a);
    for(int y=1;y<24;++y)row(a,y);
    expect(a,99,0);complete(a,24);
    assert(sv_app_destroy(a)==SV_OK);
}
static void pressure_suspend_and_locate(void)
{
    SvApp *a=create();depth(a,0,true);
    for(unsigned i=0;i<512;++i)assert(sv_app_raw_key(a,generation(a),'a')==SV_OK);
    action(a,SV_MAP_OPEN_WORLD,0,0);
    assert(sv_app_view(a).map_interaction.pending);
    assert(!sv_overview_view(sv_app_overview(a))->receiving);
    assert(sv_app_execute_map(a,generation(a))==SV_WAITING);
    unsigned char bytes[1024];assert(output(a,bytes,sizeof(bytes))==1024);
    /* Capacity becoming available before close must not submit its cancelled
     * unsent MAP as a side effect of entering the action handler. */
    action(a,SV_MAP_CLOSE,0,0);empty(a);
    assert(!sv_app_view(a).map_interaction.pending);
    assert(!sv_overview_view(sv_app_overview(a))->receiving);
    for(unsigned i=0;i<512;++i)assert(sv_app_raw_key(a,generation(a),'a')==SV_OK);
    action(a,SV_MAP_OPEN_WORLD,0,0);
    assert(output(a,bytes,sizeof(bytes))==1024);
    assert(sv_app_execute_map(a,generation(a))==SV_OK);expect(a,99,1);
    assert(sv_app_execute_map(a,generation(a))==SV_WAITING);empty(a);
    marker(a,40,20);complete(a,46);key(a,'s');
    const unsigned char request[]={184,0,0,0,7,'K','e','y','?',0};
    feed(a,request,sizeof(request));
    assert(sv_app_view(a).context==SV_CONTEXT_KEY_REQUEST);
    assert(sv_app_view(a).map_interaction.selecting);
    key(a,'r');assert(sv_app_view(a).context==SV_CONTEXT_OVERVIEW);
    assert(sv_app_view(a).map_interaction.selecting);
    assert(output(a,bytes,sizeof(bytes))==6&&bytes[0]==184&&bytes[5]=='r');
    const unsigned char pause[]={58};feed(a,pause,sizeof(pause));
    assert(sv_app_view(a).paused);
    assert(sv_app_ack_pause(a,generation(a),sv_app_view(a).pause_sequence)==SV_OK);
    assert(sv_app_view(a).map_interaction.selecting);empty(a);
    action(a,SV_MAP_LOCATE,0,0);expect(a,98,5);
    assert(sv_app_view(a).context==SV_CONTEXT_LOCATE);
    key(a,'6');expect(a,98,6);
    const unsigned char message[]={46,'M','a','p',' ','s','e','c','t','o','r',0};
    feed(a,message,sizeof(message));assert(!strcmp(sv_app_view(a).map_interaction.status,"Map sector"));
    /* No LOCATE ACK or redraw is needed to leave an unchanged panel. */
    key(a,'L');expect(a,98,0);assert(sv_app_view(a).context==SV_CONTEXT_GAME);
    key(a,'L');expect(a,98,5);
    action(a,SV_MAP_OPEN_WORLD,0,0);
    assert(output(a,bytes,sizeof(bytes))==4&&bytes[0]==98&&bytes[1]==0&&bytes[2]==99&&bytes[3]==1);
    assert(sv_app_view(a).context==SV_CONTEXT_OVERVIEW);
    uint64_t old=generation(a);assert(sv_app_close(a)==SV_OK);assert(sv_app_open(a,version)==SV_OK);
    assert(sv_app_map_action(a,old,SV_MAP_LOCATE,0,0)==SV_STALE);
    assert(!sv_app_view(a).map_interaction.overview&&!sv_app_view(a).map_interaction.locate);
    assert(sv_app_destroy(a)==SV_OK);
}
static void rogue_owner(void)
{
    SvProtocol *p=sv_protocol_create(version);SvOverview *o=sv_overview_create(9);
    SvMapDecodeConfig config={0,1,22,'.'};assert(sv_protocol_configure_map(p,&config)==SV_OK);
    SvMapInteraction m;sv_map_interaction_reset(&m,9);SvKeymap k;sv_keymap_init(&k,true);
    SvHud hud={0};assert(sv_map_interaction_action(&m,o,p,hud,22,SV_MAP_LOCATE,0,0)==SV_OK);
    assert(sv_map_interaction_key(&m,o,p,hud,22,&k,'h')==SV_OK);
    assert(sv_map_interaction_key(&m,o,p,hud,22,&k,'W')==SV_OK);
    unsigned char bytes[16];SvOutput out=sv_protocol_output(p,bytes,sizeof(bytes));
    const unsigned char expected[]={98,5,98,4,98,0};
    assert(out.result==SV_OK&&out.size==sizeof(expected)&&!memcmp(bytes,expected,sizeof(expected)));
    assert(!m.view.locate);sv_overview_destroy(o);sv_protocol_destroy(p);
}
static void coordinate_layouts(void)
{
    const int versions[3][6]={{4,7,1,0,0,0},{4,8,1,0,0,0},{4,8,1,2,0,0}};
    const unsigned char byte_marker[]={134,0,40,0,23,12,'@'};
    const unsigned char wide_marker[]={134,0,40,0,23,12,0,0,0,'@'};
    const unsigned char offset_marker[]={134,0,40,0,23,255,238,12,0,0,0,'@'};
    const unsigned char *markers[]={byte_marker,wide_marker,offset_marker};
    const size_t sizes[]={sizeof(byte_marker),sizeof(wide_marker),sizeof(offset_marker)};
    for(unsigned i=0;i<3;++i){
        SvApp *a=create_version(versions[i],22);depth(a,1,false);
        key(a,'M');expect(a,99,0);feed(a,markers[i],sizes[i]);complete(a,24);
        action(a,SV_MAP_SELECT_CELL,40,1);
        SvMapInteractionView v=sv_app_view(a).map_interaction;
        /* The agreed SDL3 formula gives 54 even in the modern branch whose
         * y_offset could support a different (unapproved) origin transform. */
        assert(v.world_x==10&&v.world_y==54&&v.offset_y==22&&v.distance==22&&v.distance_attribute==11);
        const unsigned char up[]={31,'_','F','F','5','2',13};
        assert(sv_app_physical(a,generation(a),up,sizeof(up))==SV_OK);
        assert(sv_app_view(a).map_interaction.selection_y==1);empty(a);
        assert(sv_app_destroy(a)==SV_OK);
    }
}
static SvResult native_text(SvNativeInput *input,SvApp *app,const char *text)
{
    SDL_Event event={.type=SDL_EVENT_TEXT_INPUT};event.text.text=text;
    assert(sv_native_input(input,app,&event));return input->last_result;
}
static SvResult native_key_mod(SvNativeInput *input,SvApp *app,SDL_Keycode keycode,
    SDL_Scancode scancode,bool repeat,SDL_Keymod mod)
{
    SDL_Event event={.type=SDL_EVENT_KEY_DOWN};event.key.timestamp=1;event.key.key=keycode;
    event.key.scancode=scancode;event.key.repeat=repeat;event.key.mod=mod;
    assert(sv_native_input(input,app,&event));return input->last_result;
}
static SvResult native_key(SvNativeInput *input,SvApp *app,SDL_Keycode keycode,
    SDL_Scancode scancode,bool repeat)
{return native_key_mod(input,app,keycode,scancode,repeat,0);}
static void native_input_parity(void)
{
    assert(SDL_Init(SDL_INIT_EVENTS));
    SvApp *app=create();depth(app,1,false);
    char root[]="/tmp/sv-map-input-XXXXXX",user[256],file[512];assert(mkdtemp(root));
    snprintf(user,sizeof(user),"%s/user",root);assert(!mkdir(user,0700));
    snprintf(file,sizeof(file),"%s/input.prf",user);FILE *out=fopen(file,"w");
    /* Effective bindings from pref-sdl3.prf for Ctrl+Left and Ctrl+KP_6. */
    assert(out&&fputs("Y:rogue_like_commands\n"
        "A:\\e\\e\\\\+4\nP:^_N_FF51\\r\n"
        "A:\\e\\e\\\\+6\nP:^_N_FF98\\r\n",out)>=0&&!fclose(out));
    SvPreferences *prefs=sv_preferences_create(root,NULL,NULL);assert(prefs);
    SvPreferenceContext context=sv_preferences_default_context();
    assert(sv_preferences_load(prefs,SV_OPTION_SHARED,"input.prf",SV_PREF_EXPLICIT,&context).status==SV_PREF_CLEAN);
    size_t cursor=0;assert(sv_app_keymap_preferences(app,prefs,&cursor,true)==SV_OK);
    SvNativeInput input;sv_native_input_begin(&input,app);input.map_entry_only=true;
    assert(sv_app_set_input_preferences(app,generation(app),prefs)==SV_OK);
    assert(native_key_mod(&input,app,SDLK_LEFT,SDL_SCANCODE_LEFT,false,SDL_KMOD_CTRL)==SV_OK);
    expect(app,72,4);
    assert(native_text(&input,app,"o")==SV_OK);
    assert(sv_app_view(app).direction.active);empty(app);
    assert(native_key_mod(&input,app,SDLK_KP_6,SDL_SCANCODE_KP_6,false,SDL_KMOD_CTRL)==SV_OK);
    assert(!sv_app_view(app).direction.active);expect(app,72,6);
    assert(native_text(&input,app,"6")==SV_WAITING);empty(app); /* no paired WALK */
    assert(sv_app_set_input_preferences(app,generation(app),NULL)==SV_OK);
    assert(native_text(&input,app,"\\")==SV_WAITING);
    assert(native_text(&input,app,"L")==SV_OK);expect(app,98,5);
    assert(native_key(&input,app,SDLK_UP,SDL_SCANCODE_UP,false)==SV_OK);expect(app,98,8);
    assert(native_key(&input,app,SDLK_UP,SDL_SCANCODE_UP,true)==SV_OK);expect(app,98,8);
    assert(native_key(&input,app,SDLK_KP_6,SDL_SCANCODE_KP_6,true)==SV_OK);expect(app,98,6);
    assert(native_text(&input,app,"6")==SV_WAITING);empty(app); /* paired keypad text */
    assert(native_key(&input,app,SDLK_ESCAPE,SDL_SCANCODE_ESCAPE,true)==SV_WAITING);
    assert(sv_app_view(app).map_interaction.locate);empty(app);
    assert(native_text(&input,app,"W")==SV_OK);expect(app,98,0);
    assert(native_text(&input,app,"^")==SV_WAITING);
    assert(native_text(&input,app,"W")==SV_OK);expect(app,98,5);
    /* bell flush discards already-queued keyboard, preserving window events. */
    uint64_t discard=sv_app_view(app).map_interaction.input_discard_sequence;
    SDL_Event queued={.type=SDL_EVENT_KEY_DOWN};queued.key.key=SDLK_RIGHT;
    queued.key.scancode=SDL_SCANCODE_RIGHT;assert(SDL_PushEvent(&queued));
    SDL_Event window={.type=SDL_EVENT_WINDOW_EXPOSED};assert(SDL_PushEvent(&window));
    assert(native_text(&input,app,"!")==SV_WAITING);empty(app);
    assert(sv_app_view(app).map_interaction.locate&&
        sv_app_view(app).map_interaction.input_discard_sequence==discard+1);
    assert(!SDL_HasEvent(SDL_EVENT_KEY_DOWN)&&SDL_HasEvent(SDL_EVENT_WINDOW_EXPOSED));
    SDL_FlushEvent(SDL_EVENT_WINDOW_EXPOSED);
    assert(native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,false)==SV_OK);expect(app,98,6);
    key(app,'W');expect(app,98,0);
    /* Unsupported prefix completions cannot reach raw/local command dispatch. */
    assert(native_text(&input,app,"\\")==SV_WAITING);
    assert(native_text(&input,app,"v")==SV_WAITING);empty(app);
    SvCommand command;assert(sv_app_take_command(app,generation(app),&command)==SV_WAITING);
    assert(native_text(&input,app,"^")==SV_WAITING);
    SDL_Event focus={.type=SDL_EVENT_WINDOW_FOCUS_LOST};assert(!sv_native_input(&input,app,&focus));
    assert(native_text(&input,app,"v")==SV_STALE);empty(app);
    focus.type=SDL_EVENT_WINDOW_FOCUS_GAINED;assert(!sv_native_input(&input,app,&focus));
    assert(native_text(&input,app,"v")==SV_WAITING);empty(app);
    assert(native_text(&input,app,"\\")==SV_WAITING);
    assert(native_key(&input,app,SDLK_ESCAPE,SDL_SCANCODE_ESCAPE,false)==SV_OK);
    assert(native_text(&input,app,"L")==SV_OK);expect(app,71,6); /* Rogue run after bypass cancellation. */
    SDL_Event redraw={.type=SDL_EVENT_KEY_DOWN};redraw.key.key=SDLK_R;
    redraw.key.scancode=SDL_SCANCODE_R;redraw.key.mod=SDL_KMOD_CTRL;
    assert(sv_native_input(&input,app,&redraw)&&input.last_result==SV_OK);expect(app,111,0);
    assert(native_text(&input,app,"^")==SV_WAITING);
    assert(sv_native_input(&input,app,&redraw)&&input.last_result==SV_WAITING);empty(app);
    assert(native_text(&input,app,"M")==SV_OK);expect(app,99,0);marker(app,40,20);complete(app,24);
    assert(native_text(&input,app,"s")==SV_OK);
    int x=sv_app_view(app).map_interaction.selection_x;
    /* SDL can expose a NumLock keypad key as a printable digit. Its physical
     * occurrence must work without an IME-generated TEXT_INPUT event. */
    assert(native_key_mod(&input,app,SDLK_6,SDL_SCANCODE_KP_6,false,SDL_KMOD_NUM)==SV_OK);
    assert(native_key_mod(&input,app,SDLK_6,SDL_SCANCODE_KP_6,true,SDL_KMOD_NUM)==SV_OK);
    assert(sv_app_view(app).map_interaction.selection_x==x+2);
    assert(native_text(&input,app,"6")==SV_WAITING);empty(app);
    x+=2;
    assert(native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,true)==SV_OK);
    assert(sv_app_view(app).map_interaction.selection_x==x+1);
    const SDL_Keycode arrows[]={SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT};
    const SDL_Scancode scans[]={SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT};
    const int dx[]={0,0,-1,1},dy[]={-1,1,0,0};
    for(unsigned i=0;i<SDL_arraysize(arrows);++i) {
        SvMapInteractionView before=sv_app_view(app).map_interaction;
        assert(native_key(&input,app,arrows[i],scans[i],false)==SV_OK);
        assert(native_key(&input,app,arrows[i],scans[i],true)==SV_OK);
        assert(sv_app_view(app).map_interaction.selection_x==before.selection_x+2*dx[i]);
        assert(sv_app_view(app).map_interaction.selection_y==before.selection_y+2*dy[i]);
        empty(app); /* Selector movement never moves the character. */
    }
    /* Bindings precede direction fallback, including a disabled command macro. */
    SDL_KeyboardEvent up={.key=SDLK_UP,.scancode=SDL_SCANCODE_UP};SvPhysicalKey physical;
    assert(sv_physical_key(&up,0,&physical));
    assert(sv_app_bind_physical(app,physical.bytes,physical.size,'2',SV_MACRO_COMMAND)==SV_OK);
    int y=sv_app_view(app).map_interaction.selection_y;
    assert(native_key(&input,app,SDLK_UP,SDL_SCANCODE_UP,true)==SV_WAITING);
    assert(sv_app_view(app).map_interaction.selection_y==y);
    assert(sv_app_bind_physical(app,physical.bytes,physical.size,'M',SV_MACRO_NORMAL)==SV_OK);
    assert(native_key(&input,app,SDLK_UP,SDL_SCANCODE_UP,true)==SV_WAITING);
    assert(sv_app_view(app).map_interaction.overview);
    /* A repeated printable toggle is filtered after its text/binding resolution. */
    assert(native_key(&input,app,SDLK_S,SDL_SCANCODE_S,true)==SV_WAITING);
    assert(native_text(&input,app,"s")==SV_WAITING);
    assert(sv_app_view(app).map_interaction.selecting);
    x=sv_app_view(app).map_interaction.selection_x;
    assert(native_key(&input,app,SDLK_6,SDL_SCANCODE_6,false)==SV_OK);
    assert(native_text(&input,app,"6")==SV_WAITING);
    assert(sv_app_view(app).map_interaction.selection_x==x+1);empty(app);
    /* Unlike locate, overview's unknown key leaves queued keyboard intact. */
    discard=sv_app_view(app).map_interaction.input_discard_sequence;
    assert(SDL_PushEvent(&queued));assert(native_text(&input,app,"!")==SV_WAITING);
    assert(SDL_HasEvent(SDL_EVENT_KEY_DOWN)&&
        sv_app_view(app).map_interaction.input_discard_sequence==discard);
    SDL_FlushEvent(SDL_EVENT_KEY_DOWN);
    key(app,'s');assert(!sv_app_view(app).map_interaction.selecting);
    assert(native_key(&input,app,SDLK_KP_6,SDL_SCANCODE_KP_6,false)==SV_OK);expect(app,99,4);
    assert(native_text(&input,app,"6")==SV_WAITING);empty(app);
    assert(!sv_app_view(app).map_interaction.pending); /* delayed text after pan's epoch change */
    assert(native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,true)==SV_OK);empty(app);
    assert(native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,true)==SV_BUSY);empty(app);
    complete(app,24);expect(app,99,4);
    complete(app,24); /* Fresh occurrence retries once after the retained pan. */
    assert(native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,true)==SV_OK);expect(app,99,4);
    assert(sv_app_destroy(app)==SV_OK);sv_preferences_destroy(prefs);
    assert(!unlink(file)&&!rmdir(user)&&!rmdir(root));SDL_Quit();
}
static void wilderness_local_viewport(void)
{
    SvApp *a=create();depth(a,0,false);
    action(a,SV_MAP_OPEN_LOCAL,0,0);empty(a);
    assert(sv_app_view(a).map_interaction.overview);
    assert(!sv_overview_view(sv_app_overview(a))->open);
    assert(sv_app_map_action(a,generation(a),SV_MAP_SELECT_TOGGLE,0,0)==SV_WAITING);
    assert(sv_app_map_action(a,generation(a),SV_MAP_DIRECTION,6,0)==SV_WAITING);
    empty(a);
    action(a,SV_MAP_OPEN_WORLD,0,0);expect(a,99,1);row(a,0);
    action(a,SV_MAP_OPEN_LOCAL,0,0);empty(a);
    assert(!sv_app_view(a).map_interaction.pending);
    for(int y=1;y<46;++y)row(a,y);
    empty(a); /* Closing the world surface retains its reply's drain boundary. */
    action(a,SV_MAP_OPEN_WORLD,0,0);expect(a,99,1);complete(a,46);
    action(a,SV_MAP_CLOSE,0,0);
    assert(sv_app_destroy(a)==SV_OK);
}
/* C023 caller checks use network input and the actual app interaction. */
static void c023_u16(unsigned char *p,int n){p[0]=(unsigned)n>>8;p[1]=(unsigned)n;}
static void c023_u32(unsigned char *p,int n)
{for(unsigned i=0;i<4;++i)p[i]=(unsigned)n>>((3-i)*8);}
static void c023_seed(SvApp *app,int id,int father,int mkey,const char *name,const char *action_name)
{
    unsigned char p[512]={154};c023_u16(p+1,id);c023_u16(p+3,father);c023_u16(p+5,id);c023_u16(p+7,mkey);
    size_t n=14;memcpy(p+n,name,strlen(name)+1);n+=strlen(name)+1;
    p[n++]=0;memcpy(p+n,action_name,strlen(action_name)+1);n+=strlen(action_name)+1;feed(app,p,n);
    memset(p,0,sizeof(p));p[0]=65;c023_u32(p+1,id);c023_u32(p+5,1000);c023_u32(p+9,500);c023_u32(p+18,mkey);feed(app,p,22);
}
static void c023_expect_command(SvApp *app,unsigned type,int id,bool dev)
{
    unsigned char want[6]={(unsigned char)type},got[64];c023_u32(want+1,id);want[5]=dev;
    size_t size=type==128?6:5;assert(output(app,got,sizeof(got))==size&&!memcmp(want,got,size));
}
static void c023_skills_interactions(void)
{
    SvApp *app=create();c023_seed(app,1,-1,14,"Combat","Check parry/block chance");
    c023_seed(app,2,1,11,"Magic","Cast a spell");
    c023_seed(app,3,-1,11,"Duplicate","Other learned ability");
    unsigned char points[]={160,0,0,0,7};feed(app,points,sizeof(points));
    key(app,'G');assert(sv_app_view(app).skills.surface==SV_SKILLS_TREE);
    assert(sv_app_view(app).skills.row_count==2&&sv_app_view(app).skills.selected==1);
    key(app,13);c023_expect_command(app,128,1,true);
    assert(sv_app_view(app).skills.row_count==3);
    key(app,'2');assert(sv_app_view(app).skills.selected==2);
    key(app,'6');c023_expect_command(app,65,2,false);
    assert(sv_skills_points(sv_app_skills(app))==7&&sv_skills_get(sv_app_skills(app),2)->value==1000);
    key(app,'c');c023_expect_command(app,128,-1,false);
    assert(sv_app_view(app).skills.selected==1&&sv_app_view(app).skills.top==0);
    key(app,'s');assert(sv_app_view(app).skills.prompt==SV_SKILLS_PROMPT_SEARCH);
    assert(sv_app_skills_text(app,generation(app),"mAgIc")==SV_OK);
    key(app,13);assert(sv_app_view(app).skills.selected==2);
    unsigned char commands[32];size_t n=output(app,commands,sizeof(commands));
    assert(n==12&&!memcmp(commands,(unsigned char[]){128,0,0,0,2,1,128,0,0,0,1,1},12));
    key(app,'/');key(app,27);assert(sv_app_view(app).skills.surface==SV_SKILLS_TREE&&sv_app_view(app).skills.prompt==SV_SKILLS_PROMPT_NONE);empty(app);
    key(app,'#');assert(sv_app_skills_text(app,generation(app),"999")==SV_OK);key(app,13);
    assert(sv_app_view(app).skills.selected==3);
    key(app,27);assert(sv_app_view(app).skills.surface==SV_SKILLS_CLOSED);
    key(app,'m');assert(sv_app_view(app).skills.surface==SV_SKILLS_ABILITIES&&sv_app_view(app).skills.ability_count==2);
    key(app,'@');assert(!strcmp(sv_app_view(app).skills.text,"Cast a spell"));
    key(app,13);assert(sv_app_view(app).skills.surface==SV_SKILLS_ABILITIES&&sv_app_view(app).skills.selected==2);empty(app);
    key(app,'@');assert(sv_app_skills_text(app,generation(app),"Other learned ability")==SV_OK);key(app,13);
    assert(sv_app_view(app).skills.selected==3);empty(app); /* Full model, not dedup list. */
    key(app,'@');key(app,27);assert(sv_app_view(app).skills.surface==SV_SKILLS_CLOSED);empty(app);key(app,'m');
    key(app,'A');assert(sv_app_view(app).skills.selected==1&&sv_app_view(app).skills.hint[0]);empty(app);
    key(app,27);assert(sv_app_view(app).context==SV_CONTEXT_GAME);empty(app);
    for(int id=4;id<=25;++id)c023_seed(app,id,-1,id+20,"Active","Unique");
    key(app,'m');key(app,'+');assert(sv_app_view(app).skills.page==20);key(app,'a');
    assert(sv_app_view(app).skills.selected==22);empty(app);
    key(app,'8');assert(sv_app_view(app).skills.selected==21&&sv_app_view(app).skills.page==0);empty(app);
    key(app,'2');assert(sv_app_view(app).skills.selected==22&&sv_app_view(app).skills.page==20);empty(app);
    key(app,'+');assert(sv_app_view(app).skills.page==20);key(app,'-');assert(!sv_app_view(app).skills.page);
    key(app,27);key(app,'G');key(app,'s');
    char boundary[82];memset(boundary,'x',sizeof(boundary)-1);boundary[sizeof(boundary)-1]=0;
    assert(sv_app_skills_text(app,generation(app),boundary)==SV_OK&&strlen(sv_app_view(app).skills.text)==80);
    key(app,27);key(app,27);
    uint64_t stale=generation(app);assert(sv_app_close(app)==SV_OK);assert(sv_app_open(app,version)==SV_OK);
    assert(sv_app_skills_open(app,stale,false)==SV_STALE&&sv_app_view(app).skills.surface==SV_SKILLS_CLOSED);
    assert(sv_app_destroy(app)==SV_OK);
    puts("C023 production skills interactions: PASS (tree/fold/search/train/selection/name/cancel/pages/reset)");
}
/* Held Skills gestures reach the real native SDL adapter. One physical
 * occurrence may also carry TEXT_INPUT, but must emit only one MOD. */
static void c023_navigation_edges(SvNativeInput *input,SvApp *app)
{
    for(int repeat=0;repeat<=1;++repeat){
        for(int i=0;i<3;++i){
            (void)native_key(input,app,SDLK_UP,SDL_SCANCODE_UP,repeat);
            assert(sv_app_view(app).skills.selected==1);empty(app);
        }
        for(int i=0;i<4;++i){
            (void)native_key(input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,repeat);
            assert(sv_app_view(app).skills.selected==(i?3:2));empty(app);
        }
        for(int i=0;i<4;++i){
            (void)native_key(input,app,SDLK_UP,SDL_SCANCODE_UP,repeat);
            assert(sv_app_view(app).skills.selected==(i?1:2));empty(app);
        }
    }
}
static void c023_native_skill_repeat(void)
{
    assert(SDL_Init(SDL_INIT_EVENTS));
    SvApp *app=create();c023_seed(app,1,-1,14,"Combat","Check");
    c023_seed(app,2,-1,0,"Magic","");c023_seed(app,3,-1,0,"Device","");
    unsigned char points[]={160,0,0,0,3};feed(app,points,sizeof(points));key(app,'G');
    SvNativeInput input;sv_native_input_begin(&input,app);input.map_entry_only=true;
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,false);
    assert(sv_app_view(app).skills.selected==2);
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,true);
    assert(sv_app_view(app).skills.selected==3);
    (void)native_key(&input,app,SDLK_UP,SDL_SCANCODE_UP,true);
    assert(sv_app_view(app).skills.selected==2);
    (void)native_key(&input,app,SDLK_UP,SDL_SCANCODE_UP,true);
    assert(sv_app_view(app).skills.selected==1);empty(app);
    const SDL_Keycode navigation_keys[]={SDLK_2,SDLK_8,SDLK_J,SDLK_K,SDLK_KP_2,SDLK_KP_8};
    const SDL_Scancode navigation_codes[]={SDL_SCANCODE_2,SDL_SCANCODE_8,SDL_SCANCODE_J,
        SDL_SCANCODE_K,SDL_SCANCODE_KP_2,SDL_SCANCODE_KP_8};
    const char *navigation_text[]={"2","8","j","k","2","8"};
    for(unsigned i=0;i<6;++i) {
        (void)native_key(&input,app,navigation_keys[i],navigation_codes[i],true);
        (void)native_text(&input,app,navigation_text[i]);
        assert(sv_app_view(app).skills.selected==(i%2?1:2));empty(app);
    }
    c023_navigation_edges(&input,app);
    SDL_Event navigation_up={.type=SDL_EVENT_KEY_UP};
    navigation_up.key.key=SDLK_DOWN;navigation_up.key.scancode=SDL_SCANCODE_DOWN;
    (void)sv_native_input(&input,app,&navigation_up);
    assert(sv_app_view(app).skills.selected==1);empty(app);
    SDL_KeyboardEvent down={.key=SDLK_DOWN,.scancode=SDL_SCANCODE_DOWN};SvPhysicalKey down_key;
    assert(sv_physical_key(&down,0,&down_key));
    assert(sv_app_bind_physical(app,down_key.bytes,down_key.size,'2',SV_MACRO_COMMAND)==SV_OK);
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,true);
    assert(sv_app_view(app).skills.selected==1);empty(app);
    assert(sv_app_bind_physical(app,down_key.bytes,down_key.size,'c',SV_MACRO_NORMAL)==SV_OK);
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,true);
    assert(sv_app_view(app).skills.selected==1);empty(app);
    assert(native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,false)==SV_OK);
    c023_expect_command(app,65,1,false);
    assert(native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,true)==SV_OK);
    c023_expect_command(app,65,1,false);
    SDL_Event up={.type=SDL_EVENT_KEY_UP};up.key.key=SDLK_RIGHT;up.key.scancode=SDL_SCANCODE_RIGHT;
    (void)sv_native_input(&input,app,&up);empty(app);
    (void)native_key(&input,app,SDLK_6,SDL_SCANCODE_6,false);
    (void)native_text(&input,app,"6");c023_expect_command(app,65,1,false);
    (void)native_key(&input,app,SDLK_6,SDL_SCANCODE_6,true);
    (void)native_text(&input,app,"6");c023_expect_command(app,65,1,false);
    (void)native_key(&input,app,SDLK_KP_6,SDL_SCANCODE_KP_6,true);
    (void)native_text(&input,app,"6");c023_expect_command(app,65,1,false);
    (void)native_key(&input,app,SDLK_L,SDL_SCANCODE_L,true);
    (void)native_text(&input,app,"l");c023_expect_command(app,65,1,false);
    assert(sv_app_bind_physical(app,(const unsigned char *)"x",1,'6',SV_MACRO_NORMAL)==SV_OK);
    (void)native_key(&input,app,SDLK_X,SDL_SCANCODE_X,true);
    (void)native_text(&input,app,"x");c023_expect_command(app,65,1,false);
    /* Resolve the binding before repeat policy: a remapped arrow must not
     * become another raise or repeatedly collapse the tree. */
    SDL_KeyboardEvent arrow={.key=SDLK_RIGHT,.scancode=SDL_SCANCODE_RIGHT};SvPhysicalKey physical;
    assert(sv_physical_key(&arrow,0,&physical));
    assert(sv_app_bind_physical(app,physical.bytes,physical.size,'6',SV_MACRO_COMMAND)==SV_OK);
    assert(native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,true)==SV_WAITING);empty(app);
    assert(sv_app_bind_physical(app,physical.bytes,physical.size,'c',SV_MACRO_NORMAL)==SV_OK);
    (void)native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,true);empty(app);
    (void)native_key(&input,app,SDLK_RETURN,SDL_SCANCODE_RETURN,true);empty(app);
    key(app,'s');assert(sv_app_view(app).skills.prompt==SV_SKILLS_PROMPT_SEARCH);
    (void)native_key(&input,app,SDLK_RIGHT,SDL_SCANCODE_RIGHT,true);empty(app);
    assert(sv_app_view(app).skills.prompt==SV_SKILLS_PROMPT_SEARCH);key(app,27);key(app,27);
    c023_seed(app,2,-1,15,"Magic","Cast");c023_seed(app,3,-1,16,"Device","Use");
    assert(sv_app_bind_physical(app,down_key.bytes,down_key.size,'2',SV_MACRO_NORMAL)==SV_OK);
    key(app,'m');assert(sv_app_view(app).skills.ability_count==3);
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,false);
    assert(sv_app_view(app).skills.selected==2);empty(app);
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,true);
    assert(sv_app_view(app).skills.selected==3);empty(app);
    (void)native_key(&input,app,SDLK_UP,SDL_SCANCODE_UP,true);
    assert(sv_app_view(app).skills.selected==2);empty(app);
    (void)native_key(&input,app,SDLK_UP,SDL_SCANCODE_UP,false);
    assert(sv_app_view(app).skills.selected==1);empty(app);
    for(unsigned i=0;i<6;++i){
        if(i==2||i==3)continue; /* j/k remain ability letters. */
        (void)native_key(&input,app,navigation_keys[i],navigation_codes[i],true);
        (void)native_text(&input,app,navigation_text[i]);
        assert(sv_app_view(app).skills.selected==(i%2?1:2));empty(app);
    }
    assert(sv_app_bind_physical(app,down_key.bytes,down_key.size,'2',SV_MACRO_COMMAND)==SV_OK);
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,true);
    assert(sv_app_view(app).skills.selected==1);empty(app);
    assert(sv_app_bind_physical(app,down_key.bytes,down_key.size,'c',SV_MACRO_NORMAL)==SV_OK);
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,true);
    assert(sv_app_view(app).skills.selected==1);empty(app);
    assert(sv_app_bind_physical(app,down_key.bytes,down_key.size,'2',SV_MACRO_NORMAL)==SV_OK);
    c023_navigation_edges(&input,app);
    (void)native_key(&input,app,SDLK_DOWN,SDL_SCANCODE_DOWN,true);
    assert(sv_app_view(app).skills.selected==2);
    (void)sv_native_input(&input,app,&navigation_up);empty(app);
    (void)native_key(&input,app,SDLK_RETURN,SDL_SCANCODE_RETURN,false);
    assert(sv_app_view(app).skills.choice.id==2&&sv_app_view(app).skills.hint[0]);empty(app);
    uint64_t choice=sv_app_view(app).skills.choice.sequence;
    (void)native_key(&input,app,SDLK_A,SDL_SCANCODE_A,true);
    (void)native_text(&input,app,"a");empty(app);
    assert(sv_app_view(app).skills.surface==SV_SKILLS_ABILITIES&&sv_app_view(app).skills.choice.sequence==choice);
    assert(sv_skills_points(sv_app_skills(app))==3&&sv_skills_get(sv_app_skills(app),1)->value==1000);
    assert(sv_app_destroy(app)==SV_OK);SDL_Quit();
    puts("C023 native Skills/Abilities hold: PASS (tree navigation/raise; abilities UP/DOWN/2/8/KP2/KP8 and Enter once; bindings, paired text, release, authoritative)");
}
static void c023_skill_wire_edges(void)
{
    const int old[]={4,4,8,2,0,0};
    SvApp *app=create_version(old,22);c023_seed(app,1,-1,14,"Combat","Check");
    key(app,'G');key(app,13);assert(sv_skills_get(sv_app_skills(app),1)->dev);empty(app);
    key(app,'c');assert(!sv_skills_get(sv_app_skills(app),1)->dev);empty(app);
    assert(sv_app_destroy(app)==SV_OK);
    app=create();c023_seed(app,1,-1,14,"Combat","Check");
    for(unsigned i=0;i<512;++i)assert(sv_app_raw_key(app,generation(app),'a')==SV_OK);
    key(app,'G');assert(sv_app_skills_raise(app,generation(app))==SV_OK);
    const unsigned char points[]={160,0,0,0,4};feed(app,points,sizeof(points));
    assert(sv_skills_points(sv_app_skills(app))==4&&sv_skills_get(sv_app_skills(app),1)->value==1000);
    unsigned char bytes[1024];assert(output(app,bytes,sizeof(bytes))==1024);
    assert(sv_app_tick_map(app,generation(app),0)==SV_OK);c023_expect_command(app,65,1,false);
    assert(sv_app_tick_map(app,generation(app),1)==SV_OK);empty(app);
    assert(sv_app_destroy(app)==SV_OK);
    puts("C023 production skills wire edges: PASS (DEV old-peer local fold; retained MOD once while ingress continues)");
}
static void c023_unavailable_filter(void)
{
    SvPreferences *prefs=sv_preferences_create("/tmp",NULL,NULL);assert(prefs);
    SvSettingsOptions *options=sv_preferences_options_mutable(prefs);
    assert(sv_settings_option_set(options,"hide_unusable_skills",true));
    SvApp *app=create();assert(sv_app_set_input_preferences(app,generation(app),prefs)==SV_OK);
    c023_seed(app,1,-1,0,"Combat","");c023_seed(app,2,-1,0,"Unavailable","");
    c023_seed(app,3,-1,0,"Hidden","");
    unsigned char state[22]={65};c023_u32(state+1,2);feed(app,state,sizeof(state));
    c023_u32(state+1,3);c023_u32(state+5,1000);c023_u32(state+9,500);state[17]=1;feed(app,state,sizeof(state));
    key(app,'G');assert(!sv_app_view(app).skills.show_unavailable&&sv_app_view(app).skills.row_count==1);
    uint64_t revision=sv_app_view(app).skills.revision;
    assert(sv_app_skills_toggle_unavailable(app,generation(app))==SV_OK);
    assert(sv_app_view(app).skills.show_unavailable&&sv_app_view(app).skills.row_count==2&&
        sv_app_view(app).skills.selected==1&&sv_app_view(app).skills.revision>revision);empty(app);
    assert(sv_app_skills_pick(app,generation(app),2)==SV_OK);
    assert(sv_app_skills_toggle_unavailable(app,generation(app))==SV_OK);
    assert(!sv_app_view(app).skills.show_unavailable&&sv_app_view(app).skills.row_count==1&&sv_app_view(app).skills.selected==1);empty(app);
    assert(sv_app_skills_toggle_unavailable(app,generation(app))==SV_OK);
    const unsigned char points[]={160,0,0,0,4};feed(app,points,sizeof(points));
    assert(sv_app_view(app).skills.show_unavailable&&sv_app_view(app).skills.row_count==2);empty(app);
    key(app,27);key(app,'G');assert(!sv_app_view(app).skills.show_unavailable&&sv_app_view(app).skills.row_count==1);
    key(app,27);assert(sv_settings_option_set(options,"hide_unusable_skills",false));
    key(app,'G');assert(sv_app_view(app).skills.show_unavailable&&sv_app_view(app).skills.row_count==2);empty(app);
    assert(sv_app_close(app)==SV_OK);assert(sv_settings_option_set(options,"hide_unusable_skills",true));
    assert(sv_app_open(app,version)==SV_OK);assert(sv_app_set_input_preferences(app,generation(app),prefs)==SV_OK);
    c023_seed(app,1,-1,0,"Combat","");
    c023_seed(app,2,-1,0,"Unavailable","");memset(state,0,sizeof(state));state[0]=65;c023_u32(state+1,2);feed(app,state,sizeof(state));
    key(app,'G');assert(!sv_app_view(app).skills.show_unavailable&&sv_app_view(app).skills.row_count==1);empty(app);
    assert(sv_app_destroy(app)==SV_OK);sv_preferences_destroy(prefs);
    puts("C023 unavailable filter: PASS (local toggle, hidden stays hidden, sync, preference on reopen/reset, no wire output)");
}
static void c023_skills_macros(void)
{
    char root[]="/tmp/sv-skills-macro-XXXXXX",user[256],file[512];assert(mkdtemp(root));
    snprintf(user,sizeof(user),"%s/user",root);assert(!mkdir(user,0700));
    snprintf(file,sizeof(file),"%s/skills.prf",user);
    for(int safe=0;safe<=1;++safe) {
        FILE *out=fopen(file,"w");assert(out);
        assert(fprintf(out,"%c:safe_macros\nA:m@Missing ability\\r\nP:Q\nA:m@14\\r\nP:V\n"
            "A:\\e\\em\nP:U\nA:\\e\\em@14\\r\\eG6\nP:W\nA:\\e\\e6\nP:Z\n"
            "A:m@\\em\nP:T\nA:mG\nP:R\nA:6\nH:x\n",safe?'Y':'X')>0&&!fclose(out));
        SvPreferences *prefs=sv_preferences_create(root,NULL,NULL);assert(prefs);
        SvPreferenceContext ctx=sv_preferences_default_context();
        assert(sv_preferences_load(prefs,SV_OPTION_SHARED,"skills.prf",SV_PREF_EXPLICIT,&ctx).status==SV_PREF_CLEAN);
        SvApp *app=create();c023_seed(app,1,-1,14,"Combat","Check parry/block chance");
        assert(sv_app_set_input_preferences(app,generation(app),prefs)==SV_OK);
        /* Owner Escapes in a scoped PRF must reach the next Skills owner;
         * successful unsupported execution still consumes its Esc/G/6 tail. */
        for(int abilities=0;abilities<=1;++abilities) {
            key(app,abilities?'m':'G');key(app,'U');
            assert(sv_app_view(app).skills.surface==SV_SKILLS_ABILITIES);
            assert(sv_app_view(app).skills.choice.kind==SV_SKILL_CHOICE_NONE);empty(app);
            key(app,27);key(app,abilities?'m':'G');key(app,'W');
            assert(sv_app_view(app).skills.surface==SV_SKILLS_ABILITIES);
            assert(sv_app_view(app).skills.choice.kind==SV_SKILL_CHOICE_SELECTED&&
                sv_app_view(app).skills.chosen_id==1);empty(app);
            key(app,27);
        }
        key(app,'G');key(app,'Z');
        assert(sv_app_view(app).context==SV_CONTEXT_GAME);empty(app); /* No gameplay tail escape. */
        key(app,'T');
        assert(sv_app_view(app).skills.surface==(safe?SV_SKILLS_CLOSED:SV_SKILLS_ABILITIES));empty(app);
        if(!safe)key(app,27);
        key(app,'Q');assert(sv_app_view(app).skills.surface==(safe?SV_SKILLS_CLOSED:SV_SKILLS_ABILITIES));empty(app);
        if(!safe)key(app,27);
        key(app,'V');assert(sv_app_view(app).skills.surface==SV_SKILLS_ABILITIES&&sv_app_view(app).skills.chosen_id==1);empty(app);
        key(app,27);key(app,'G');key(app,'s');key(app,'x');
        assert(!strcmp(sv_app_view(app).skills.text,"x"));empty(app); /* Hybrid is suppressed inside search. */
        key(app,27);key(app,27);
        assert(sv_app_destroy(app)==SV_OK);
        app=create();assert(sv_app_set_input_preferences(app,generation(app),prefs)==SV_OK);
        key(app,'R'); /* Empty abilities abort only under safe macros; scoped G may otherwise continue. */
        assert(sv_app_view(app).skills.surface==(safe?SV_SKILLS_CLOSED:SV_SKILLS_TREE));empty(app);
        assert(sv_app_destroy(app)==SV_OK);sv_preferences_destroy(prefs);
    }
    assert(!unlink(file)&&!rmdir(user)&&!rmdir(root));
    puts("C023 production skills PRF caller: PASS (safe on/off, named result, hybrid suppression)");
}
int main(void)
{
    c023_native_skill_repeat();
    c023_skill_wire_edges();
    c023_unavailable_filter();
    c023_skills_macros();
    c023_skills_interactions();
    overview_selector_and_drain();pressure_suspend_and_locate();rogue_owner();coordinate_layouts();native_input_parity();wilderness_local_viewport();
    puts("C015 production map interactions: PASS");return 0;
}
