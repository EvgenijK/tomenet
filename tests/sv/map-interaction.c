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
int main(void)
{
    overview_selector_and_drain();pressure_suspend_and_locate();rogue_owner();coordinate_layouts();native_input_parity();wilderness_local_viewport();
    puts("C015 production map interactions: PASS");return 0;
}
