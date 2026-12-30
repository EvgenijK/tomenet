#include "login/ui/character-creation-layout.h"
#include "login/ui/login-shell.h"
#include "login/ui/scale.h"
#include "login/ui/login-layout.h"
#include "login/ui/login-shell-layout.h"
#include "login/ui/character-selection-layout.h"
#include "login/native-run.h"
#include "login/close.h"
#include "login/flow-internal.h"
#include "app.h"
#include "login/ui/native-endpoint.h"
#include "login/ui/pregame-events.h"
#include "login/account/credentials.h"
#include "login/servers/metaserver.h"
#include "login/chronicle.h"
#include "login/characters/login-interaction.h"
#include "login/characters/native-login.h"
#include "login/characters/native-name.h"
#include "login/creation/native-birth.h"
#include "login/ui/endpoint-scene.h"
#include "protocol/contact-socket.h"
#include "protocol/login.h"
#include "transfer/startup.h"
#include "protocol/login-identity.h"
#include "settings/startup.h"
#include "settings/audio.h"
#include "lua/reload.h"
#include "ui/font-editor.h"
#include "ui/native-map.h"
#include "ui/cursor.h"
#include "ui/window-icon.h"
#include "settings/graphics.h"
#include "session/map-effects.h"
#include "login/login-view.h"
#include "login/pregame.h"
#include "../../../temporary/sv/stubs/pregame-ui.h"
#include "../../../common/pack.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <stdio.h>
#include <string.h>

static void lua_diagnostic(void *context, const SvLuaResult *result)
{
    (void)context;
    fprintf(stderr,"SV Lua%s%s: %s\n",*result->path ? " " : "",
        result->path,result->diagnostic);
}

/* FPS0 retains the baseline uncapped mode. This is pacing, not a network
 * budget: measured work is subtracted before yielding the remainder. */
static void limit_frame(Uint64 start, int fps)
{
    if (fps <= 0) return;
    Uint64 interval = 1000u / (unsigned)fps;
    Uint64 spent = SDL_GetTicks() - start;
    if (spent < interval) SDL_Delay((Uint32)(interval - spent));
}

static bool draw_scene(SDL_Renderer *renderer, SvFont *font, const SvEndpoint *endpoint,
                       const SvEndpointInput *input, SvEndpointView *view,
                       SvBirthViewport *viewport)
{
    sv_endpoint_view_native(view, input);
    SvEndpointRenderMetrics metrics = {0};
    if (!sv_endpoint_draw(renderer, font, endpoint, view, &metrics)) return false;
    if (viewport) {
        viewport->summary_max = metrics.summary_max;
        viewport->detail_max = metrics.detail_max;
        if (viewport->summary_scroll > viewport->summary_max) viewport->summary_scroll = viewport->summary_max;
        if (viewport->detail_scroll > viewport->detail_max) viewport->detail_scroll = viewport->detail_max;
    }
    return true;
}

static bool exit_clicked(SDL_Window *window, const SvEndpointView *scene,
                         const SDL_Event *event, Uint64 since_ns)
{
    if (!scene->show_exit || event->type != SDL_EVENT_MOUSE_BUTTON_DOWN ||
        event->button.button != SDL_BUTTON_LEFT ||
        (event->common.timestamp && event->common.timestamp < since_ns)) return false;
    float scale = sv_login_ui_scale(window), density = SDL_GetWindowPixelDensity(window);
    int width,height;
    if (scale <= 0 || density <= 0 || !SDL_GetWindowSizeInPixels(window,&width,&height)) return false;
    SvLoginRect button = sv_login_exit_button(&scene->ui->login_shell,width/scale,height/scale);
    return sv_login_contains(button,event->button.x*density/scale,event->button.y*density/scale);
}

static void wipe_password(char *password, size_t size)
{
    volatile char *bytes = password;
    while (size--) *bytes++ = 0;
}

static bool profile_first_run(const char *root)
{
    char path[4096];
    int length = SDL_snprintf(path, sizeof(path), "%s/sv/tomenet.cfg", root);
    if (length < 0 || (size_t)length >= sizeof(path))
        return true;
    SDL_PathInfo info;
    return !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE;
}

enum { SV_CREDENTIAL_SCENE_ERROR=-1, SV_CREDENTIAL_SCENE_QUIT=0,
       SV_CREDENTIAL_SCENE_ACCEPTED=1, SV_CREDENTIAL_SCENE_BACK=2 };


/* The endpoint scene only drives the private input interaction and drawing. */
static int enter_credentials(SDL_Renderer *renderer, SvFont *font, SvEndpoint *endpoint,
                             SvEndpointInput *input, SvChronicle *chronicle,
                             SvChronicleSnapshot *chronicle_view, int frame_limit,
                             char account[80], char password[80], int fps)
{
    SDL_Window *window=SDL_GetRenderWindow(renderer);
    /* Retire input queued by server selection before giving this editor an
     * owner. Native keyboard clocks may lag SDL_GetTicksNS (e.g. Wayland), so
     * their timestamps cannot identify whether a freshly polled key is stale. */
    if (!SDL_StopTextInput(window)) return -1;
    sv_pregame_input_boundary();
    if (!SDL_StartTextInput(window)) return -1;
    float field_scale=sv_login_ui_scale(SDL_GetRenderWindow(renderer));
    if(field_scale<=0)field_scale=1;
    input->text_cell=sv_font_cell_width(font,field_scale)/field_scale;
    SvEndpointView scene = {.chronicle = chronicle_view, .show_exit = true};
    SvCredentialPresentation credential_view;
    SvCredentialInput credentials;
    sv_credentials_begin(&credentials, endpoint, account, password);
    const uint64_t input_since_ns=SDL_GetTicksNS();
    int outcome = 0, frames = 0;
    for (;;) {
        Uint64 frame_start = SDL_GetTicks();
        (void)sv_chronicle_poll(chronicle, chronicle_view);
        char status[180];
        sv_credentials_status(&credentials, status);
        scene.contact_status = status;
        input->text_error = credentials.text_error;
        input->clipboard_unavailable = credentials.clipboard_unavailable;
        sv_credentials_view(&credentials, &credential_view);
        scene.credentials = &credential_view;
        scene.private_password = sv_credentials_private_password(&credentials);
        bool drawn = draw_scene(renderer, font, endpoint, input, &scene, NULL);
        scene.credentials = NULL;
        scene.private_password = NULL;
        if (!drawn) {
            outcome = -1;
            break;
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_MOUSE_WHEEL &&
                (!event.common.timestamp || event.common.timestamp >= input_since_ns) &&
                sv_endpoint_chronicle_event(input, &event)) continue;
            bool pointer_gesture=event.type==SDL_EVENT_MOUSE_BUTTON_DOWN ||
                event.type==SDL_EVENT_MOUSE_BUTTON_UP;
            if(pointer_gesture && event.common.timestamp && event.common.timestamp<input_since_ns)continue;
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                exit_clicked(window,&scene,&event,input_since_ns)) {
                outcome=SV_CREDENTIAL_SCENE_QUIT;goto done;
            }
            if (event.type == SDL_EVENT_RENDER_DEVICE_RESET && !sv_login_shell_reset(renderer)) {
                outcome=-1;goto done;
            }
            if(sv_endpoint_links_event(input,&event))continue;
            if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) credentials.reveal=false;
            SvCredentialAction action = SV_CREDENTIAL_EDITING;
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
                SDL_Window *window=SDL_GetRenderWindow(renderer);
                int w,h;
                float scale=sv_login_ui_scale(window),density=SDL_GetWindowPixelDensity(window);
                if(scale<=0 || density<=0 || !SDL_GetCurrentRenderOutputSize(renderer,&w,&h))continue;
                SvLoginLayout layout=sv_login_layout(&input->ui->login_shell,w/scale,h/scale);
                SvLoginFormLayout form=sv_login_form_layout(&input->ui->account_login,layout,h/scale);
                float x=event.button.x*density/scale,y=event.button.y*density/scale;
                int field=sv_login_contains(form.account,x,y)?0:sv_login_contains(form.password,x,y)?1:-1;
                if(sv_login_contains(form.guide,x,y)) {
                    if(!SDL_OpenURL("https://www.tomenet.eu/guide.php"))
                        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Cannot open account guide: %s",SDL_GetError());
                } else if(sv_login_contains(form.reveal,x,y)) {
                    sv_credentials_focus(&credentials,2);
                    sv_credentials_toggle_reveal(&credentials);
                } else if(field>=0) {
                    SvLoginRect rect=field?form.password:form.account;
                    float cell=sv_font_cell_width(font,scale)/scale;
                    float text_left=rect.x+input->ui->account_login.text_inset;
                    size_t caret=cell>0 && x>text_left?(size_t)((x-text_left)/cell+.5f):0;
                    sv_credentials_select(&credentials,field,caret,(SDL_GetModState()&SDL_KMOD_SHIFT)!=0);
                } else if(sv_login_contains(form.submit,x,y)) {
                    sv_credentials_focus(&credentials,3);
                    action=sv_credentials_submit(&credentials);
                } else if(sv_login_contains(form.account_back,x,y)) {
                    action=sv_credentials_cancel(&credentials);
                }
            } else action = sv_credentials_event(&credentials, &event);
            if (action != SV_CREDENTIAL_EDITING) {
                outcome = action == SV_CREDENTIAL_ACCEPTED ? SV_CREDENTIAL_SCENE_ACCEPTED : SV_CREDENTIAL_SCENE_BACK;
                goto done;
            }
        }
        /* Edits already queued by the user take precedence over an Enter
         * waiting for the asynchronous password lookup. */
        if(sv_credentials_poll(&credentials)==SV_CREDENTIAL_ACCEPTED) {
            outcome=SV_CREDENTIAL_SCENE_ACCEPTED;goto done;
        }
        if (frame_limit && ++frames >= frame_limit) break;
        limit_frame(frame_start, fps);
    }
done:
    sv_credentials_end(&credentials);
    scene.contact_status = NULL;
    scene.credentials = NULL;
    input->text_error = SV_TEXT_OK;
    input->clipboard_unavailable = false;
    SDL_StopTextInput(SDL_GetRenderWindow(renderer));
    return outcome;
}

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SvFont *font;
    SvFontSelection *fonts;
    SvSettingsAudio *audio;
    SvGraphics *graphics;
    SvFont *map_font;
    SvNativeMap *map;
    bool owns;
} SvPreparationNative;
static void destroy_preparation_native(void *context)
{
    SvPreparationNative *native=context;
    sv_native_map_destroy(native->map);
    if(native->owns) {
        sv_settings_audio_destroy(native->audio);
        sv_graphics_destroy(native->graphics);
        SDL_DestroyRenderer(native->renderer);SDL_DestroyWindow(native->window);
        sv_font_selection_destroy(native->fonts);TTF_Quit();SDL_Quit();
    }
    SDL_free(native);
}
static bool draw_preparation(void *context,SvAppView view)
{
    SvPreparationNative *native=context;
    if(native->map)return sv_native_map_draw(native->map,view);
    const SvCharacterIdentity *identity=&view.identity;
    char text[512];
    SDL_snprintf(text,sizeof(text),"%s  race %d  class %d  trait %d  sex %d  mode %u  lives %d",
        identity->available?identity->name:"Preparing session",identity->race,
        identity->class_id,identity->trait,identity->sex,identity->mode,identity->lives);
    return SDL_SetRenderDrawColor(native->renderer,12,15,24,255) &&
        SDL_RenderClear(native->renderer) && sv_font_draw(native->font,native->renderer,
        text,20,40,1.0f,(SDL_Color){235,235,235,255}) &&
        (!view.notice[0] || sv_font_draw(native->font,native->renderer,
            view.notice,20,80,1.0f,(SDL_Color){235,209,92,255})) &&
        (!view.paused || sv_font_draw(native->font,native->renderer,
            "Paused - press a key to continue",20,view.notice[0]?110:80,1.0f,(SDL_Color){235,235,235,255}));
}
static bool draw_preparation_control(void *context,SvAppView view)
{
    SvPreparationNative *native=context;
    return native->map?sv_native_map_draw_animation(native->map,view):draw_preparation(context,view);
}
static bool bind_preparation_native(SvLoginFlow *flow,SDL_Window *window,
    SDL_Renderer *renderer,SvFont *font,SvFont *map_font,const SvWidgetSettingsConfig *ui_config)
{
    SvSessionPreparation *p=flow->preparation;
    if(!p)return true;
    if(p->native_owner)return p->native_bound;
    SvPreparationNative *native=SDL_calloc(1,sizeof(*native));
    if(!native)return false;
    *native=(SvPreparationNative){.window=window,.renderer=renderer,.font=font};
    if(flow->options.live_map) {
        /* Borrow the exact prepared font/profile owner. Its resource path and
         * requested display name are intentionally different identities. */
        native->map_font=map_font;
        SvSettingsOptions effective_options;
        const SvSettingsOptions *options=sv_preferences_options(sv_session_preparation_preferences(p,false));
        if(options)effective_options=*options;else sv_settings_options_defaults(&effective_options);
        if(flow->options.invocation&&flow->options.invocation->no_weather)
            sv_settings_option_set(&effective_options,"no_weather",true);
        native->map=sv_native_map_create(p->app,renderer,font,native->map_font,p->graphics,
            flow->options.client_config,&effective_options);
        if(!native->map){SDL_free(native);return false;}
        sv_native_map_set_library(native->map,flow->options.library);
        sv_native_map_set_widget_settings(native->map,flow->options.widget_visibility,p->root);
        sv_native_map_set_widget_ui(native->map,ui_config);
        uint32_t rain[5];
        for(unsigned i=0;i<5;++i)rain[i]=p->resources.map_font.definitions.kinds[822+i].character;
        sv_map_effects_weather_glyphs(sv_app_map_effects(p->app),rain,
            p->resources.map_font.definitions.kinds[827].character,
            p->resources.map_font.definitions.kinds[828].character);
    }
    p->native_owner=native;p->destroy_native=destroy_preparation_native;
    SDL_strlcpy(p->resources.effective_text_font,sv_font_resource(font),
        sizeof(p->resources.effective_text_font));
    p->controls=(SvNativeControls){.renderer=renderer,.input=&p->native_input,
        .context=native,.draw=draw_preparation_control,.retain_batch=true};
    p->native_bound=sv_native_controls_bind(&p->controls,p->app)==SV_OK;
    return p->native_bound;
}
/* One physical event can wait for output capacity. Its owner and epoch are
 * fixed at acceptance; a new PAUSE/request/session retires it, rather than
 * rebinding an old gesture to a new interaction. SDL text storage is borrowed
 * until the next poll, so the retained event owns a bounded exact copy. */
typedef struct {
    SDL_Event event;
    char text[256];
    uint64_t generation,request,direction,pause,epoch,map_epoch,target_epoch;
    uint64_t store_sequence,document_sequence,item_sequence;
    uint64_t store_revision;
    SvStoreStage store_stage;
    SvItemSelectPhase item_phase;
    SvInputContext context;
    bool active,paused,store_open,document_open,sell_pending,message_input;
} SvLiveNativePending;
static void live_input_boundary(SvSessionPreparation *p,SvAppView before,bool retire_queue)
{
    SvAppView after=sv_app_view(p->app);
    bool direction=sv_native_input_sync_direction(&p->native_input,after);
    bool owner_change=before.request.pending!=after.request.pending||
        before.message_input.active!=after.message_input.active||
        before.item_selector.phase!=after.item_selector.phase||
        before.item_selector.sequence!=after.item_selector.sequence||
        before.request.sequence!=after.request.sequence||
        before.target_interaction.active!=after.target_interaction.active||
        before.target_interaction.epoch!=after.target_interaction.epoch||
        before.temporary.store_open!=after.temporary.store_open||
        before.temporary.store_sequence!=after.temporary.store_sequence||
        before.store_stage!=after.store_stage||before.store_book!=after.store_book||
        before.temporary.document_open!=after.temporary.document_open||
        before.temporary.document_sequence!=after.temporary.document_sequence||
        before.document_input.edit!=after.document_input.edit||
        before.temporary.sell_pending!=after.temporary.sell_pending||
        before.quantity_active!=after.quantity_active||before.quantity_completed!=after.quantity_completed||
        before.map_interaction.overview!=after.map_interaction.overview||
        before.map_interaction.locate!=after.map_interaction.locate;
    if(retire_queue&&(owner_change||direction)) {
        SDL_PumpEvents();
        sv_native_input_discard(&p->native_input);
        if(direction)SDL_FlushEvents(SDL_EVENT_MOUSE_MOTION,SDL_EVENT_MOUSE_WHEEL);
    }else if(owner_change) {
        /* Text from the same key remains paired across its synchronous action. */
        unsigned char paired=p->native_input.paired_keypad_text;
        sv_native_input_boundary(&p->native_input);
        p->native_input.paired_keypad_text=paired;
    }
}
static SvResult live_native_input(SvSessionPreparation *p,SvLiveNativePending *pending,
    const SDL_Event *event)
{
    SvAppView view=sv_app_view(p->app);
    if(!pending->active){
        pending->event=*event;
        if(event->type==SDL_EVENT_TEXT_INPUT && event->text.text){
            size_t length=SDL_strlen(event->text.text);
            if(length>=sizeof(pending->text))return SV_INPUT_OVERFLOW;
            memcpy(pending->text,event->text.text,length+1);
            pending->event.text.text=pending->text;
        }
        pending->generation=view.generation;pending->request=view.request.pending?view.request.sequence:0;
        pending->direction=view.direction.sequence;
        pending->pause=view.pause_sequence;pending->paused=view.paused;pending->context=view.context;
        pending->store_sequence=view.temporary.store_sequence;
        pending->store_revision=view.store_revision;
        pending->store_stage=view.store_stage;
        pending->document_sequence=view.temporary.document_sequence;
        pending->item_phase=view.item_selector.phase;
        pending->item_sequence=view.item_selector.sequence;
        pending->message_input=view.message_input.active;
        pending->store_open=view.temporary.store_open;
        pending->document_open=view.temporary.document_open;
        pending->sell_pending=view.temporary.sell_pending;
        pending->epoch=p->native_input.epoch;pending->active=true;
        pending->map_epoch=view.map_interaction.epoch;
        pending->target_epoch=view.target_interaction.epoch;
    }
    if(view.generation!=pending->generation || view.context!=pending->context ||
       (view.request.pending?view.request.sequence:0)!=pending->request ||
       view.direction.sequence!=pending->direction ||
       view.temporary.store_sequence!=pending->store_sequence ||
       (pending->store_open&&(view.store_revision!=pending->store_revision||
        view.store_stage!=pending->store_stage)) ||
       view.temporary.document_sequence!=pending->document_sequence ||
       view.item_selector.phase!=pending->item_phase ||
       view.item_selector.sequence!=pending->item_sequence ||
       view.message_input.active!=pending->message_input ||
       view.temporary.store_open!=pending->store_open ||
       view.temporary.document_open!=pending->document_open ||
       view.temporary.sell_pending!=pending->sell_pending ||
       (bool)view.paused!=pending->paused || view.pause_sequence!=pending->pause ||
       p->native_input.epoch!=pending->epoch||view.map_interaction.epoch!=pending->map_epoch||
       view.target_interaction.epoch!=pending->target_epoch){pending->active=false;return SV_STALE;}
    SDL_Keymod latch=p->native_input.latch;
    p->native_input.map_entry_only=true;
    if(!sv_native_input(&p->native_input,p->app,&pending->event)){
        pending->active=false;return SV_WAITING;
    }
    SvResult result=p->native_input.last_result;
    live_input_boundary(p,view,false);
    SvAppView after=sv_app_view(p->app);
    if(result==SV_OK&&!view.message_input.active&&!after.message_input.active&&
       view.message_topline_revision==after.message_topline_revision&&
       (view.context==SV_CONTEXT_GAME||view.context==SV_CONTEXT_LOCATE)&&
       !(pending->event.type==SDL_EVENT_KEY_DOWN&&pending->event.key.key==SDLK_R&&(pending->event.key.mod&SDL_KMOD_CTRL)))
        (void)sv_app_clear_message_topline(p->app,view.generation,false);
    if(result==SV_BACKPRESSURE||result==SV_BUSY)p->native_input.latch=latch;
    else pending->active=false;
    return result;
}
static bool live_input_result(SvResult result)
{
    return result==SV_OK||result==SV_WAITING||result==SV_STALE||result==SV_INVALID||
        result==SV_BACKPRESSURE||result==SV_BUSY;
}
static bool live_request_owns_control(SvAppView view, const SvNativeMap *map)
{
    const SvItemLists *items=sv_native_map_item_lists(map);
    return sv_native_map_settings_open(map)||view.temporary.store_open||
        (view.spells&&view.spells->stage!=SV_SPELL_CLOSED)||
        view.temporary.document_open||view.item_selector.phase!=SV_ITEM_SELECT_CLOSED||
        view.message_input.active||
        (items&&(items->page.kind!=SV_ITEM_LIST_CLOSED||items->menu.open))||
        view.direction.active||view.direction.ready||view.target_interaction.active||
        (view.request.pending&&(view.request.kind==SV_REQUEST_KEY||
        view.request.kind==SV_REQUEST_CONFIRM||sv_server_request_editable(view.request.kind)));
}
typedef struct { bool quit; } SvLiveQuit;
static bool take_lifecycle_quit(void *context,SDL_Event *event)
{
    SvLiveQuit *quit=context;
    if(event->type==SDL_EVENT_KEY_DOWN && event->key.key==SDLK_Q &&
       (event->key.mod&SDL_KMOD_CTRL) && !event->key.repeat) {
        quit->quit=true;
        return false;
    }
    return true;
}
static bool live_text_input(SDL_Window *window,SvAppView view,SvNativeMap *map)
{
    /* Map and direction are command owners. An active IME
     * can capture arrows and turn held keypad digits into character choices.
     * Suspended requests, quantity fields and PAUSE retain their text path. */
    bool command=view.context==SV_CONTEXT_OVERVIEW||view.context==SV_CONTEXT_LOCATE||
        view.target_interaction.active||view.direction.active||view.direction.ready;
    bool text=!command||view.paused||view.request.pending||view.quantity_active||sv_native_map_message_text_input(map);
    if(view.temporary.document_open&&!view.request.pending&&!view.paused)
        text=view.document_input.edit!=SV_DOCUMENT_EDIT_NONE;
    else if(view.item_selector.phase!=SV_ITEM_SELECT_CLOSED&&!view.request.pending&&!view.paused)
        text=true;
    if(sv_native_map_settings_open(map))text=false;
    if(SDL_TextInputActive(window)==text)return true;
    return text?SDL_StartTextInput(window):SDL_StopTextInput(window);
}
static int live_native_loop(SvSessionPreparation *p,int frames,const char *capture)
{
    if(!p||!p->moved||!p->owner||!p->native_bound||!p->view.complete||frames<0)return 1;
    SvPreparationNative *native=p->native_owner;
    if(!native||!native->map){SDL_SetError("Prepared session has no native map consumer");return 1;}
    SvLoginFlow *flow=p->owner;
    uint64_t generation=p->view.app_generation;
    /* Deferred frames precede the retained raw tail. A known late consumer is
     * an explicit unsupported outcome, never unknown recovery or silent skip. */
    unsigned char bytes[SV_PREPARATION_DEFERRED_BYTES];
    while(p->frame_at<p->frame_count){
        SvPreparationFrame frame;
        SvOutput taken=sv_session_preparation_take_deferred(p,&frame,bytes,sizeof(bytes));
        if(taken.result!=SV_OK||!taken.size||!sv_app_supports_packet(p->app,bytes[0])){
            SDL_SetError("Deferred packet %u has no live consumer",frame.packet);return 1;
        }
        if(taken.size>sv_app_receive_capacity(p->app)||
           sv_app_receive(p->app,generation,bytes,taken.size)!=SV_OK)return 1;
        SvStep step=sv_native_controls_step(&p->controls,p->app,1);
        if(step.processed!=1||step.result!=SV_OK){SDL_SetError("Cannot apply deferred live frame");return 1;}
    }
    p->live_active=true;
    if(sv_app_set_form_macros_ready(p->app,generation,true)!=SV_OK)return 1;
    /* Mouse events queued for a previous surface cannot own this map. Keep
     * window/quit events serviceable; do not change the global pregame helper. */
    SDL_FlushEvents(SDL_EVENT_MOUSE_MOTION,SDL_EVENT_MOUSE_WHEEL);
    /* Retire the previous surface's keys before accepting lifecycle commands.
     * Fresh native keyboard timestamps need not share SDL_GetTicksNS's clock. */
    sv_pregame_input_boundary();
    /* Rebind freshness/deadlines at the actual handoff. No effects are replayed. */
    if(sv_native_controls_bind(&p->controls,p->app)!=SV_OK)return 1;
    if(!live_text_input(native->window,sv_app_view(p->app),native->map))return 1;
    unsigned char output[32*1024];size_t output_size=0,output_at=0;
    SvLiveNativePending pending_event={0};
    bool quit=false;int submitted=0,result=0;
    p->control.end=SV_LIVE_RUNNING;
    printf("SV C013 native activated generation=%llu retained=%zu deferred=%zu\n",
        (unsigned long long)generation,p->input_size,p->frame_count-p->frame_at);fflush(stdout);
    while(!quit&&(!frames||submitted<frames)){
        Uint64 started=SDL_GetTicks();SDL_Event event;
        /* PollEvent may be deferred by output pressure. Pump the native queue
         * so lifecycle gestures still arrive while a gameplay event is held. */
        if(!live_text_input(native->window,sv_app_view(p->app),native->map)){result=1;break;}
        SDL_PumpEvents();
        SvAppView before_dispatch=sv_app_view(p->app);
        SvInputStep dispatched=sv_app_dispatch_input(p->app,16);
        live_input_boundary(p,before_dispatch,true);
        if(dispatched.result!=SV_OK&&dispatched.result!=SV_BACKPRESSURE){result=1;break;}
        if(pending_event.active&&!live_input_result(live_native_input(p,&pending_event,NULL))){result=1;break;}
        /* A retained input leaves later gestures queued in SDL. Window close
         * remains serviceable while network/output capacity is unavailable. */
        if(pending_event.active){
            SvLiveQuit keyboard_quit={0};
            if(!live_request_owns_control(sv_app_view(p->app),native->map))
                SDL_FilterEvents(take_lifecycle_quit,&keyboard_quit);
            if(keyboard_quit.quit) {
                p->control.end=sv_live_user_quit_policy(flow->options.retry_login_disabled);quit=true;
            }
            if(SDL_PeepEvents(&event,1,SDL_GETEVENT,SDL_EVENT_QUIT,SDL_EVENT_QUIT)>0 ||
               SDL_PeepEvents(&event,1,SDL_GETEVENT,SDL_EVENT_WINDOW_CLOSE_REQUESTED,SDL_EVENT_WINDOW_CLOSE_REQUESTED)>0)
                {p->control.end=SV_LIVE_EXIT;quit=true;}
        }
        while(!pending_event.active&&!quit){
            /* A previous event may have opened/closed the map or its child. */
            if(!live_text_input(native->window,sv_app_view(p->app),native->map)){result=1;break;}
            if(!SDL_PollEvent(&event))break;
            if(event.type==SDL_EVENT_QUIT||event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED){
                p->control.end=SV_LIVE_EXIT;quit=true;break;
            }
            if(event.type==SDL_EVENT_KEY_DOWN && event.key.key==SDLK_Q &&
               (event.key.mod&SDL_KMOD_CTRL) && !event.key.repeat &&
               !live_request_owns_control(sv_app_view(p->app),native->map)&&
               !(sv_native_map_recall(native->map)&&sv_native_map_recall(native->map)->open)){
                p->control.end=sv_live_user_quit_policy(flow->options.retry_login_disabled);
                quit=true;break;
            }
            SvAppView view=sv_app_view(p->app);
            /* GAME filters ordinary printable KEY_DOWN in favor of text.
             * Retain its repeat classification so paired TEXT cannot reopen
             * a map or repeat a toggle after an owner transition. */
            if(event.type==SDL_EVENT_KEY_DOWN) {
                p->native_input.paired_keypad_text=0;
                p->native_input.repeated_text=event.key.repeat&&event.key.key>=32&&event.key.key<=255&&
                    !(event.key.mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT));
            }
            /* Focus events retire a pending gameplay prefix before UI dispatch. */
            if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST||event.type==SDL_EVENT_WINDOW_FOCUS_GAINED)
                (void)sv_native_input(&p->native_input,p->app,&event);
            const SvRecall *message_owner=sv_native_map_recall(native->map);
            bool history_open=message_owner&&message_owner->open;
            SvRecallQuery query=message_owner?message_owner->query:SV_RECALL_QUERY_NONE;
            bool settings_open=sv_native_map_settings_open(native->map);
            bool document_press=sv_native_document_press(view,&event);
            if(!document_press&&sv_native_map_input_event(native->map,&p->native_input,&event)){
                message_owner=sv_native_map_recall(native->map);
                bool message_boundary=message_owner&&(history_open!=message_owner->open||query!=message_owner->query);
                live_input_boundary(p,view,event.type!=SDL_EVENT_KEY_DOWN&&event.type!=SDL_EVENT_TEXT_INPUT);
                if(message_boundary||settings_open!=sv_native_map_settings_open(native->map))
                    sv_native_input_boundary(&p->native_input);
                continue;
            }
            if(document_press||event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_TEXT_INPUT){
                SvResult accepted=live_native_input(p,&pending_event,&event);
                if(!live_input_result(accepted)){result=1;break;}
            }
        }
        if(quit||result)break;
        /* Printable input is queued by the production router. Complete that
         * semantic input before decoding the next network update; BP retains
         * the router queue until the ordered output below has room. */
        before_dispatch=sv_app_view(p->app);
        dispatched=sv_app_dispatch_input(p->app,16);
        live_input_boundary(p,before_dispatch,true);
        if(dispatched.result!=SV_OK&&dispatched.result!=SV_BACKPRESSURE){result=1;break;}
        SvResult map_command=sv_app_execute_map(p->app,generation);
        if(map_command!=SV_OK&&map_command!=SV_WAITING){result=1;break;}
        SvAppView before_tick=sv_app_view(p->app);
        SvResult tick=sv_native_map_tick(native->map,started);
        live_input_boundary(p,before_tick,true);
        if(tick!=SV_OK&&tick!=SV_BACKPRESSURE){result=1;break;}
        SvAppView before_poll=sv_app_view(p->app);
        SvResult polled=sv_preparation_poll(p);
        bool flushed=sv_app_view(p->app).flush_sequence!=before_poll.flush_sequence;
        live_input_boundary(p,before_poll,true);
        if(polled!=SV_OK&&polled!=SV_WAITING&&polled!=SV_BACKPRESSURE&&polled!=SV_RECOVERED){
            if(polled==SV_CLOSED && p->control.end!=SV_LIVE_RUNNING)break;
            fprintf(stderr,"SV C013 live ingress stopped: %s%s%s\n",sv_result_text(polled),
                *p->view.failure_reason?": ":"",p->view.failure_reason);result=1;break;
        }
        if(p->message_file_failed) {
            if(sv_app_notice(p->app,generation,"Could not write message file; see diagnostics.")!=SV_OK){result=1;break;}
            p->message_file_failed=false;
        }
        SvMapUpdate auxiliary;
        if(sv_app_take_map_aux(p->app,generation,&auxiliary)==SV_OK){
            fprintf(stderr,"SV C013 unsupported %s display destination (%d,%d) sequence=%llu; explicit session failure\n",
                auxiliary.direct?"direct":"non-map",auxiliary.x,auxiliary.y,(unsigned long long)auxiliary.sequence);
            result=1;break;
        }
        /* Partial writes retain the exact unsent tail. Preparation output also
         * includes pre-handoff login/file replies in their original order. */
        if(output_at==output_size){
            if(SDL_GetTicks()-sv_contact_socket_last_sent(flow->attempt.connection)>=2000u){
                SvResult keepalive=sv_login_keepalive(flow->attempt.login);
                if(keepalive!=SV_OK&&keepalive!=SV_BACKPRESSURE){result=1;break;}
            }
            SvOutput pending=sv_session_preparation_take_output(p,output,sizeof(output));
            if(pending.result==SV_OK){output_size=pending.size;output_at=0;}
            else if(pending.result!=SV_WAITING&&pending.result!=SV_BACKPRESSURE){result=1;break;}
        }
        if(output_at<output_size){
            SvOutput sent=sv_contact_socket_write(flow->attempt.connection,output+output_at,output_size-output_at);
            if(sent.result==SV_OK)output_at+=sent.size;
            else if(sent.result!=SV_WAITING){result=1;break;}
        }
        SvAppView frame=sv_app_view(p->app);
        /* FLUSH already presented this exact state. Do not redraw the whole
         * HUD or stretch its one-ms protocol pause to the normal FPS cap. */
        if((!flushed||frame.revision!=p->controls.presented_revision)&&
           (!sv_native_map_draw(native->map,frame)||!SDL_RenderPresent(native->renderer))){result=1;break;}
        ++submitted;
        if(flushed) {
            Uint64 now=SDL_GetTicksNS();
            if(now<p->controls.due_ns)SDL_DelayPrecise(p->controls.due_ns-now);
        } else limit_frame(started,flow->options.fps>0?flow->options.fps:60);
    }
    if(quit && (output_at==output_size || output_at==0)) {
        /* Best effort baseline Net_cleanup notification. Never interleave QUIT
         * into a partly-written frame; closing the transport remains final. */
        const unsigned char goodbye=PKT_QUIT;
        (void)sv_contact_socket_write(flow->attempt.connection,&goodbye,1);
    }
    if(capture&&*capture&&submitted){
        SDL_Surface *image=SDL_RenderReadPixels(native->renderer,NULL);
        bool saved=image&&SDL_SaveBMP(image,capture);SDL_DestroySurface(image);
        if(!saved)result=1;
    }
    const SvMapGeometry *g=sv_native_map_geometry_view(native->map);
    printf("SV C013 native submitted=%d rows=%d map_revision=%llu bounds=%d,%d,%d,%d cell=%d,%d result=%d\n",
        submitted,g->rows,(unsigned long long)sv_map_revision(sv_app_map(p->app)),
        g->bounds.x,g->bounds.y,g->bounds.w,g->bounds.h,g->cell_width,g->cell_height,result);fflush(stdout);
    SDL_StopTextInput(native->window);
    if(result) {
        p->control.end=SV_LIVE_FAILURE;
        if(!*p->control.reason)SDL_strlcpy(p->control.reason,
            *p->view.failure_reason?p->view.failure_reason:"Session transport or protocol failure",sizeof(p->control.reason));
    }
    else if(p->control.end==SV_LIVE_RUNNING)p->control.end=SV_LIVE_LIMIT;
    /* Revoke input/control ownership before returning to an application parent.
     * A bounded capture is an observation boundary, not a user quit. */
    if(p->control.end!=SV_LIVE_LIMIT) {
        p->close_messages=sv_app_view(p->app).messages;
        pending_event.active=false;(void)sv_app_close(p->app);
    }
    return result;
}
SvLiveControl sv_session_preparation_run_live(SvSessionPreparation *p,int frames,const char *capture)
{
    if(!p)return (SvLiveControl){.end=SV_LIVE_FAILURE};
    if(live_native_loop(p,frames,capture))p->control.end=SV_LIVE_FAILURE;
    return p->control;
}
int sv_session_preparation_run_native(SvSessionPreparation *p,int frames,const char *capture)
{
    SvLiveControl control=sv_session_preparation_run_live(p,frames,capture);
    bool failed=control.end==SV_LIVE_FAILURE;
    sv_live_control_clear(&control);
    return failed?1:0;
}
static int run_contact(SDL_Window *window, SDL_Renderer *renderer, SvFont *font,
                       SvFont *map_font, const SvWidgetSettingsConfig *ui_config,
                       SvEndpointInput *input, SvChronicle *chronicle,
                       SvChronicleSnapshot *chronicle_view, SvLoginFlow *flow,
                       const char *profile_root, bool first_run)
{
    /* Command surfaces must not generate text for the key that opens an editor. */
    if (!SDL_StopTextInput(window)) return 1;
    sv_pregame_input_boundary();
    if (!sv_login_flow_begin(flow, profile_root, first_run, sv_font_resource(font))) return 1;
    SvEndpointView scene = {.chronicle = chronicle_view};
    SvLoginView login_view = {0};
    SvCharacterViewport character_viewport = {0};
    SvBirthView birth_view = {0};
    const SvCreationLayoutUi *creation = &input->ui->character_creation.layout;
    SvBirthViewport birth_viewport = {.ui=input->ui};
    SvBirthSnapshot birth_before_placeholder = {0};
    int frames = 0;
    bool quit = false;
    uint64_t input_epoch = flow->input_epoch;
    while (!quit) {
        Uint64 frame_start = SDL_GetTicks();
        (void)sv_chronicle_poll(chronicle, chronicle_view);
        sv_login_flow_poll(flow);
        if(!bind_preparation_native(flow,window,renderer,font,map_font,ui_config)) {
            flow->attempt.result=1;
            flow->attempt.session_error=SV_INVALID;
            flow->attempt.state=SV_SOCKET_PROTOCOL_ERROR;
            fprintf(stderr,"SV cannot bind session preparation controls: %s\n",SDL_GetError());
            break;
        }
        SvBirthSnapshot birth_snapshot;
        sv_birth_snapshot_prepare(&birth_snapshot, flow->attempt.birth);
        SvLoginFlowView flow_view;
        sv_login_flow_view(flow, &flow_view);
        scene.contact_status = flow_view.status;
        scene.preparation_identity=flow->preparation && flow->preparation->view.identity_ready &&
            flow_view.characters.live_handoff && !flow_view.failed;
        char identity_status[512];
        if(flow->preparation && flow->preparation->view.identity_ready) {
            SvCharacterIdentity identity=flow->preparation->view.presentation.identity;
            SDL_snprintf(identity_status,sizeof(identity_status),
                "%s — race %d, class %d, trait %d, sex %d, mode %u, lives %d",
                identity.name,identity.race,identity.class_id,identity.trait,
                identity.sex,identity.mode,identity.lives);
            if(scene.preparation_identity)scene.contact_status=identity_status;
            if(!flow->preparation->identity_reported) {
                printf("SV C011 prepared identity=%s race=%d class=%d trait=%d profile=%d runtime=%d\n",
                    identity.name,identity.race,identity.class_id,identity.trait,
                    flow->preparation->view.profile_ready,flow->preparation->view.runtime_ready);
                fflush(stdout);flow->preparation->identity_reported=true;
            }
        }
        if(!flow_view.failed && flow->preparation && sv_app_view(flow->preparation->app).paused)
            scene.contact_status="Paused - press a key to continue";
        scene.temporary_surface_text = flow->attempt.temporary_surface_text;
        if (input_epoch != flow->input_epoch) {
            sv_pregame_input_boundary();
            if (flow_view.phase == SV_PREGAME_MOTD)
                SDL_FlushEvents(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP);
            input_epoch = flow->input_epoch;
            if (flow->attempt.login_input.ordinary_name_active) {
                if (!SDL_StartTextInput(window)) return 1;
            } else SDL_StopTextInput(window);
        }
        /* Printable PAUSE acknowledgement arrives as TEXT_INPUT. Credential
         * and name scenes have their own ownership; this temporary readiness
         * ends immediately after the pause or attempt closes. */
        bool pause_text=flow->preparation && sv_app_view(flow->preparation->app).paused;
        if(pause_text && !SDL_TextInputActive(window)) {
            if(!SDL_StartTextInput(window)) {
                flow->attempt.result=1;flow->attempt.session_error=SV_INVALID;
                flow->attempt.state=SV_SOCKET_PROTOCOL_ERROR;break;
            }
        } else if(!pause_text && !flow->attempt.login_input.ordinary_name_active && SDL_TextInputActive(window))
            SDL_StopTextInput(window);
        scene.login_view = NULL;
        scene.birth_view = NULL;
        scene.birth_viewport = NULL;
        if (flow_view.has_login) {
            login_view = flow_view.characters;
            int cw,ch;
            if(!SDL_GetCurrentRenderOutputSize(renderer,&cw,&ch))break;
            float cs=sv_login_ui_scale(window);if(cs<=0)cs=1;
            SvCharacterLayout cl=sv_character_selection_layout(&input->ui->character_selection,
                sv_login_layout(&input->ui->login_shell,cw/cs,ch/cs).panel,character_viewport.first);
            sv_character_viewport_sync(&character_viewport,cl,login_view.count,login_view.count+login_view.free_slots[0]+login_view.free_slots[1]+login_view.free_slots[2]);
            login_view.selected=character_viewport.selected;
            login_view.first=character_viewport.first;
            login_view.focus=character_viewport.focus;
            scene.login_view = &login_view;
            if (flow_view.has_birth && !scene.preparation_identity) {
                birth_view = flow_view.birth;
                scene.birth_view = &birth_view;
                birth_viewport.logical_width=cw/cs;
                sv_birth_viewport_sync(&birth_viewport,flow->attempt.birth,ch/cs);
                scene.birth_viewport = &birth_viewport;
            }
        }
        scene.contact_failed = flow_view.failed;
        scene.retry_available = flow_view.retry_available;
        if (flow_view.character_wait && !scene.character_wait) {
            sv_pregame_input_boundary();
            SDL_FlushEvents(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP);
        }
        scene.character_wait = flow_view.character_wait;
        scene.show_exit = !flow_view.characters.ordinary_name_entry && !flow_view.has_birth &&
            (flow_view.phase == SV_PREGAME_CONTACT || flow_view.phase == SV_PREGAME_AUTHENTICATING ||
             flow_view.characters.overview || (flow_view.failed && !flow->attempt.play_started));
        scene.blocking_wait=!flow_view.failed && !pause_text && !scene.temporary_surface_text &&
            (flow_view.phase==SV_PREGAME_CONTACT || flow_view.phase==SV_PREGAME_AUTHENTICATING ||
             flow_view.phase==SV_PREGAME_CHARACTER_PENDING || flow_view.phase==SV_PREGAME_PLAY_PENDING ||
             flow_view.phase==SV_PREGAME_PLAY_ACKNOWLEDGED || flow_view.phase==SV_PREGAME_LIVE_HANDOFF ||
             (scene.birth_view && scene.birth_view->owner==SV_BIRTH_READY));
        if (flow_view.failed) SDL_StopTextInput(window);
        if (!draw_scene(renderer, font, &flow->endpoint, input, &scene, scene.birth_viewport ? &birth_viewport : NULL)) {
            fprintf(stderr,"SV contact rendering failed: %s\n",SDL_GetError());
            flow->attempt.result=1;
            break;
        }
        if (flow->attempt.birth_placeholder_open && !flow->attempt.birth_placeholder_drawn) {
            flow->attempt.birth_placeholder.open_count++;
            flow->attempt.birth_placeholder.owner_mask |= 1u << (unsigned)flow->attempt.birth_placeholder_owner;
            SDL_strlcpy(flow->attempt.birth_placeholder.text, flow->attempt.temporary_surface_text,
                        sizeof(flow->attempt.birth_placeholder.text));
            flow->attempt.birth_placeholder_drawn = true;
        }
        bool motd_visible = scene.login_view && scene.login_view->motd &&
            !scene.contact_failed && !scene.temporary_surface_text;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                exit_clicked(window,&scene,&event,flow->generation)) {
                sv_login_flow_command(flow, SV_LOGIN_FLOW_EXIT);
                quit = true;
                break;
            }
            if (scene.character_wait) {
                if ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) ||
                    event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                    sv_login_flow_command(flow, SV_LOGIN_FLOW_BACK_TO_CHARACTERS);
                    quit = true;
                    break;
                }
                continue;
            }
            if (motd_visible) {
                bool pressed = event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat;
                bool clicked = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                    (!event.common.timestamp || event.common.timestamp >= flow->generation);
                if (pressed || clicked) {
                    sv_login_flow_login_result(flow, sv_login_interaction_command(
                        &flow->attempt.login_input, (SvLoginCommand){SV_LOGIN_COMMAND_ACK_MOTD, 0}));
                    sv_pregame_input_boundary();
                    SDL_FlushEvents(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP);
                    break;
                }
                continue;
            }
            if (event.type == SDL_EVENT_MOUSE_WHEEL &&
                (!event.common.timestamp || event.common.timestamp >= flow->generation) &&
                !scene.birth_view && !flow->attempt.login_input.ordinary_name_active &&
                sv_endpoint_chronicle_event(input, &event)) continue;
            if((!event.common.timestamp || event.common.timestamp>=flow->generation) &&
               !scene.birth_view && !flow->attempt.login_input.ordinary_name_active &&
               (!scene.login_view || !scene.login_view->motd || scene.contact_failed ||
                flow->attempt.temporary_surface_text) &&
               sv_endpoint_links_event(input,&event))continue;
            /* Scene geometry is expressed in UI units, while SDL mouse
             * coordinates are window units. Match the renderer's display
             * scale without changing the native adapters' layout contract. */
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                event.type == SDL_EVENT_MOUSE_BUTTON_UP ||
                event.type == SDL_EVENT_WINDOW_RESIZED || event.type == SDL_EVENT_MOUSE_MOTION ||
                event.type == SDL_EVENT_MOUSE_WHEEL) {
                float scale = sv_login_ui_scale(window) /
                              SDL_GetWindowPixelDensity(window);
                if (scale > 0) {
                    if (event.type == SDL_EVENT_WINDOW_RESIZED) {
                        event.window.data1 = (int)(event.window.data1 / scale);
                        event.window.data2 = (int)(event.window.data2 / scale);
                    } else if(event.type==SDL_EVENT_MOUSE_MOTION) {
                        event.motion.x/=scale;event.motion.y/=scale;
                    } else if(event.type==SDL_EVENT_MOUSE_WHEEL) {
                        event.wheel.mouse_x/=scale;event.wheel.mouse_y/=scale;
                    } else {
                        event.button.x /= scale;
                        event.button.y /= scale;
                    }
                }
            }
            if(flow->preparation) {
                SvAppView prepared_view=sv_app_view(flow->preparation->app);
                bool redraw=(event.type==SDL_EVENT_KEY_DOWN && event.key.key==SDLK_R &&
                    (event.key.mod&SDL_KMOD_CTRL)) ||
                    (event.type==SDL_EVENT_TEXT_INPUT && event.text.text &&
                     event.text.text[0]==18 && !event.text.text[1]);
                /* This preparation surface executes redraw and pause only.
                 * General gameplay routing/adoption remains the live owner. */
                if((prepared_view.paused || (redraw && scene.preparation_identity && flow->preparation->view.complete)) &&
                   sv_native_input(&flow->preparation->native_input,flow->preparation->app,&event))continue;
            }
            /* Queue barriers retire keyboard/text at owner changes. Pointer
             * gestures retain their SDL scene-time guard. */
            bool session_input = event.type == SDL_EVENT_KEY_DOWN ||
                event.type == SDL_EVENT_KEY_UP || event.type == SDL_EVENT_TEXT_INPUT ||
                event.type == SDL_EVENT_TEXT_EDITING ||
                event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                event.type == SDL_EVENT_MOUSE_BUTTON_UP || event.type == SDL_EVENT_MOUSE_WHEEL;
            if (session_input && !sv_pregame_keyboard_event(&event) && event.common.timestamp &&
                event.common.timestamp < flow->generation) continue;
            if (flow->attempt.birth_placeholder_open) {
                if ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) ||
                    event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                    sv_birth_snapshot_prepare(&birth_snapshot, flow->attempt.birth);
                    flow->attempt.birth_placeholder.draft_preserved &=
                        !memcmp(&birth_snapshot, &birth_before_placeholder, sizeof(birth_snapshot));
                    flow->attempt.birth_placeholder_open = false;
                    sv_pregame_input_boundary();
                    flow->attempt.temporary_surface_text = NULL;
                    flow->attempt.birth_placeholder.close_count++;
                }
                continue;
            }
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT &&
                (scene.contact_failed || !scene.login_view ||
                 (!scene.login_view->overview && !scene.login_view->birth && !scene.login_view->motd))) {
                int w,h;float scale=sv_login_ui_scale(window),density=SDL_GetWindowPixelDensity(window);
                if(scale>0 && density>0 && SDL_GetCurrentRenderOutputSize(renderer,&w,&h)) {
                    SvLoginLayout layout=sv_login_layout(&input->ui->login_shell,w/scale,h/scale);
                    SvLoginFormLayout form=sv_login_form_layout(&input->ui->account_login,layout,h/scale);
                    SvContactLayout contact=sv_login_contact_layout(&input->ui->login_shell.states,form);
                    float x=event.button.x,y=event.button.y;
                    if(sv_login_contains(contact.cancel,x,y)) {
                        if(flow_view.character_back_available)
                            sv_login_flow_command(flow,SV_LOGIN_FLOW_BACK_TO_CHARACTERS);
                        quit=true;break;
                    }
                    if(scene.retry_available && sv_login_contains(contact.retry,x,y)) {sv_login_flow_command(flow,SV_LOGIN_FLOW_RETRY);quit=flow->attempt.finished;break;}
                }
            }
            if (flow_view.retry_available &&
                event.type == SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && event.key.key == SDLK_R) {
                sv_login_flow_command(flow, SV_LOGIN_FLOW_RETRY);
                quit = flow->attempt.finished;
                break;
            }
            if (flow->attempt.state == SV_SOCKET_READY && flow->attempt.login) {
                if (flow_view.has_birth && flow_view.birth_pending) {
                    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)
                        quit = true;
                    if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button==SDL_BUTTON_LEFT) {
                        SvBirthLayout bl=sv_birth_layout(&input->ui->login_shell,creation,birth_viewport.logical_width,birth_viewport.logical_height,SV_BIRTH_READY);
                        if(sv_login_contains(bl.quit,event.button.x,event.button.y))quit=true;
                    }
                    continue;
                }
                if (flow_view.has_birth && !flow_view.birth_pending) {
                    SvBirthInputResult birth_result =
                        sv_native_birth_event(flow->attempt.birth, flow->generation,
                                              flow->attempt.birth_input_since_ns,
                                              &birth_viewport, &event);
                    sv_login_flow_birth_result(flow, birth_result);
                    if (flow->attempt.finished) { quit = true; break; }
                    if (birth_result == SV_BIRTH_INPUT_PLACEHOLDER) {
                        sv_native_birth_release(&birth_viewport);
                        sv_pregame_input_boundary();
                        flow->attempt.birth_placeholder_open = true;
                        flow->attempt.birth_placeholder_drawn = false;
                        sv_birth_snapshot_prepare(&birth_before_placeholder, flow->attempt.birth);
                        flow->attempt.birth_placeholder_owner = birth_before_placeholder.owner;
                        flow->attempt.temporary_surface_text =
                            SV_STUB_BIRTH_GUIDE_TEXT;
                        break;
                    }
                    continue;
                }
                int cw,ch;
                if(!SDL_GetCurrentRenderOutputSize(renderer,&cw,&ch))break;
                float cs=sv_login_ui_scale(window);if(cs<=0)cs=1;
                bool name_entry=flow->attempt.login_input.ordinary_name_active;
                SvCharacterLayout cl=name_entry?
                    sv_character_name_layout(creation,sv_creation_shell_layout(&input->ui->login_shell,creation,cw/cs,ch/cs),
                        input->ui->account_login.text_inset):
                    sv_character_selection_layout(&input->ui->character_selection,
                        sv_login_layout(&input->ui->login_shell,cw/cs,ch/cs).panel,character_viewport.first);
                SvLoginInputResult handled=SV_LOGIN_INPUT_IGNORED;
                if(!flow->attempt.login_input.ordinary_name_active && sv_login_state(flow->attempt.login)==SV_LOGIN_OVERVIEW) {
                    SvLoginCommand command;
                    size_t slots[3];sv_login_interaction_free_slots(&flow->attempt.login_input,slots);
                    if(sv_native_character_command(&event,cl,&character_viewport,sv_login_count(flow->attempt.login),
                        sv_login_count(flow->attempt.login)+slots[0]+slots[1]+slots[2],&command))
                        handled=sv_login_interaction_command(&flow->attempt.login_input,command);
                } else handled=sv_native_name_event_at(&flow->attempt.login_input,&event,cl,
                    sv_font_cell_width(font,cs)/cs,&input->text_error,&input->clipboard_unavailable);
                sv_login_flow_login_result(flow, handled);
                if (handled == SV_LOGIN_INPUT_NAME_STARTED ||
                    handled == SV_LOGIN_INPUT_NAME_CANCELLED ||
                    handled == SV_LOGIN_INPUT_NAME_SUBMITTED) {
                    sv_pregame_input_boundary();
                    input_epoch = flow->input_epoch;
                    if (flow->attempt.login_input.ordinary_name_active) {
                        if (!SDL_StartTextInput(window)) {
                            flow->attempt.session_error = SV_INVALID;
                            flow->attempt.state = SV_SOCKET_PROTOCOL_ERROR;
                        }
                    } else SDL_StopTextInput(window);
                }
                if (flow->attempt.finished) { quit = true; break; }
                if (handled != SV_LOGIN_INPUT_IGNORED) continue;

            }
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
                if (flow_view.character_back_available)
                    sv_login_flow_command(flow, SV_LOGIN_FLOW_BACK_TO_CHARACTERS);
                quit = true;
                break;
            }
        }
        if(flow->attempt.birth_started && !flow->attempt.birth_placeholder_open && flow->attempt.state==SV_SOCKET_READY && flow->attempt.login &&
           sv_login_state(flow->attempt.login)==SV_LOGIN_SELECTED)
            (void)sv_native_birth_tick(flow->attempt.birth,flow->generation,&birth_viewport,SDL_GetTicks());
        sv_login_flow_finish_tick(flow);
        if(flow->preparation && flow->preparation->view.identity_ready) {
            (void)sv_native_controls_step(&flow->preparation->controls,flow->preparation->app,16);
            flow->preparation->view.presentation=sv_app_view(flow->preparation->app);
        }
        if (flow->attempt.finished) break;
        /* Network preparation may finish while MOTD still owns user input.
         * Leave only after the login interaction has accepted the handoff. */
        if(flow->options.live_map && flow->preparation && flow->preparation->view.complete &&
           flow->attempt.result==0)break;
        if (flow->options.frames && ++frames >= flow->options.frames) break;
        limit_frame(frame_start, flow->options.fps);
    }
    if(flow->options.preparation && flow->preparation && flow->preparation->native_bound &&
       flow->preparation->view.startup_complete && flow->attempt.result==0 &&
       (!flow->application_owned || (!quit && !flow->attempt.finished && flow->preparation->view.complete))) {
        SvSessionPreparation **output=flow->options.preparation;
        *output=sv_login_flow_take_preparation(flow);
    }
    sv_login_flow_end_attempt(flow);
    SDL_StopTextInput(window);
    scene.login_view = NULL;
    scene.birth_view = NULL;
    scene.birth_viewport = NULL;
    flow->attempt.temporary_surface_text = NULL;
    flow->attempt.status = NULL;
    scene.contact_failed = scene.retry_available = false;
    (void)window;
    return flow->attempt.result;
}

static bool load_list(SvEndpoint *endpoint, const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file) return SDL_SetError("Cannot read selected server list");
    SvServer servers[SV_SERVER_COUNT] = {{0}};
    size_t count = 0;
    char line[512];
    bool ok = true;
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (count == SV_SERVER_COUNT || !strchr(line, '\n')) { ok = false; break; }
        unsigned port;
        int parsed = sscanf(line, "%79s %u %95[^\n]", servers[count].host,
                            &port, servers[count].label);
        if (parsed < 2 || port < 1 || port > 65535) { ok = false; break; }
        servers[count].port = (uint16_t)port;
        servers[count].ping_ms = -1;
        ++count;
    }
    if (ferror(file)) ok = false;
    fclose(file);
    if (!ok || !sv_endpoint_servers(endpoint, servers, count))
        return SDL_SetError("Invalid server list row or capacity");
    return true;
}

typedef struct {
    SvPreferences **preferences;
    SvMapFont *map;
    SvLoginFlow *flow;
    SvFontSelection *fonts;
    SvGraphics **graphics;
    const SvSettingsConfig *config;
    SvSettingsConfig preview_config;
    const SvSettingsInvocation *invocation;
    SvGraphics *original_graphics;
    SvMapEffects *effects;
    SvMapEffectOptions effect_options;
    SvFont *original_font;
    SvPreferences *original_preferences;
    SvPreferences **font_base;
    size_t *graphics_tail_record;
    SvPreferences *original_font_base;
    size_t original_tail_record;
    SvMapFont original_map;
} SvNativeFontOwner;
static void publish_font_options(SvNativeFontOwner *owner)
{
    if(!owner->flow)return;
    owner->flow->options.preferences=*owner->preferences;
    owner->flow->options.settings=sv_preferences_options(*owner->preferences);
    owner->flow->options.graphics_mode=sv_graphics_mode(*owner->graphics);
    owner->flow->options.graphics_tiles=sv_graphics_name(*owner->graphics);
    owner->flow->options.graphics_owner=*owner->graphics;
    owner->flow->options.graphics_font_base=*owner->font_base;
    owner->flow->options.graphics_tail_record=*owner->graphics_tail_record;
    owner->flow->options.effective_text_font=sv_font_resource(
        sv_font_selection_font(owner->fonts,SV_FONT_TEXT));
    if(owner->effects) {
        owner->effect_options.graphics_mode=sv_graphics_mode(*owner->graphics);
        sv_map_effects_options(owner->effects,&owner->effect_options);
    }
}
static bool preference_flag(const SvPreferences *preferences,const char *name)
{
    int slot=sv_settings_option_slot(name);
    const SvSettingsOptions *options=sv_preferences_options(preferences);
    return options && slot>=0 && options->values[slot];
}
static bool apply_map_font(void *opaque,SvFontRole role,SvFont *font)
{
    if(role==SV_FONT_TEXT)return true;
    SvNativeFontOwner *owner=opaque;
    if(font==owner->original_font && owner->original_preferences) {
        /* Cancel restores the prepared opening stack even when its source has
         * since disappeared. Restoring a view never reexecutes its PRF. */
        if(owner->flow && owner->flow->attempt.login &&
            sv_login_state(owner->flow->attempt.login)==SV_LOGIN_PLAY_ACKNOWLEDGED &&
            sv_login_update_rendering(owner->flow->attempt.login,
                &owner->original_map.definitions,sv_graphics_mode(owner->original_graphics),
                sv_graphics_name(owner->original_graphics),owner->original_map.effective)!=SV_OK)
            return false;
        sv_preferences_destroy(*owner->preferences);
        sv_graphics_destroy(*owner->graphics);
        *owner->graphics=owner->original_graphics;owner->original_graphics=NULL;
        *owner->preferences=owner->original_preferences;
        sv_preferences_destroy(*owner->font_base);
        *owner->font_base=owner->original_font_base;owner->original_font_base=NULL;
        *owner->graphics_tail_record=owner->original_tail_record;
        *owner->map=owner->original_map;
        owner->original_preferences=NULL;owner->original_font=NULL;
        publish_font_options(owner);
        return true;
    }
    if(owner->flow && owner->flow->attempt.login &&
       !sv_visual_graphics_supported(sv_login_version(owner->flow->attempt.login),owner->config->graphics))
        return SDL_SetError("Server does not support the requested graphics mode; previous resources retained");
    SvMapFont candidate=*owner->map;
    SvPreferenceContext context=sv_preferences_default_context();
    context.generation=owner->flow?owner->flow->generation:0;
    SvPreferences *preferences=sv_map_font_reload(&candidate,*owner->preferences,
        sv_font_resource(font),&context);
    if(!preferences)return false;
    SvPreferences *font_base=sv_preferences_clone(preferences,false);
    if(!font_base){sv_preferences_destroy(preferences);return false;}
    SvFontMetrics metrics;
    if(!sv_font_metrics(font,&metrics)) { sv_preferences_destroy(font_base);sv_preferences_destroy(preferences);return false; }
    char graphics_error[256];
    SvGraphics *graphics=sv_graphics_prepare(candidate.user,candidate.library,owner->config,
        preferences,&context,metrics.width,metrics.height,graphics_error,sizeof(graphics_error));
    if(!graphics) {
        SDL_SetError("%s",graphics_error);sv_preferences_destroy(font_base);sv_preferences_destroy(preferences);return false;
    }
    sv_graphics_cache_policy(graphics,owner->invocation->disable_tile_cache,
        owner->invocation->disable_tileset_cache);
    if(*graphics_error)fprintf(stderr,"SV graphics: %s\n",graphics_error);
    sv_map_font_definitions(&candidate.definitions,preferences);
    /* No pending session operation is reissued by the renderer. A playing
     * owner can publish setup+font in one atomic protocol append. */
    if(owner->flow && owner->flow->attempt.login &&
        sv_login_state(owner->flow->attempt.login)==SV_LOGIN_PLAY_ACKNOWLEDGED &&
        sv_login_update_rendering(owner->flow->attempt.login,&candidate.definitions,
            sv_graphics_mode(graphics),sv_graphics_name(graphics),candidate.effective)!=SV_OK) {
        SDL_SetError("Server graphics update was rejected; previous resources retained");
        sv_graphics_destroy(graphics);sv_preferences_destroy(font_base);sv_preferences_destroy(preferences);return false;
    }
    SvPreferences *old=*owner->preferences;
    if(!owner->original_preferences) {
        owner->original_preferences=old;
        owner->original_font=sv_font_selection_font(owner->fonts,SV_FONT_MAP);
        owner->original_map=*owner->map;
        owner->original_font_base=*owner->font_base;
        owner->original_tail_record=*owner->graphics_tail_record;
        if(!owner->original_graphics)owner->original_graphics=*owner->graphics;
    }
    SvGraphics *old_graphics=*owner->graphics;
    *owner->graphics=graphics;
    if(*owner->font_base!=owner->original_font_base)sv_preferences_destroy(*owner->font_base);
    *owner->font_base=font_base;
    *owner->graphics_tail_record=sv_preferences_record_count(preferences);
    *owner->preferences=preferences;*owner->map=candidate;
    publish_font_options(owner);
    if(old!=owner->original_preferences)sv_preferences_destroy(old);
    if(old_graphics!=owner->original_graphics)sv_graphics_destroy(old_graphics);
    return true;
}
static void resource_fields(SvSettingsConfig *out,const SvSettingsConfig *in)
{
    SDL_strlcpy(out->graphics_filter,in->graphics_filter,sizeof(out->graphics_filter));
    SDL_strlcpy(out->pcf_filter,in->pcf_filter,sizeof(out->pcf_filter));
    out->graphics_force_outline=in->graphics_force_outline;
}
static bool prepare_editor_resources(void *opaque,const SvSettingsConfig *config,
    SvFontRole role,SvFontEditorResourceAction action)
{
    SvNativeFontOwner *owner=opaque;
    SvFontMetrics metrics;
    if(!sv_font_metrics(sv_font_selection_font(owner->fonts,SV_FONT_MAP),&metrics))return false;
    SvGraphics *source=*owner->graphics;
    if(action==SV_EDITOR_RESOURCE_CANCEL && owner->original_graphics)source=owner->original_graphics;
    if(action==SV_EDITOR_RESOURCE_SAVED && role!=SV_FONT_MAP && owner->original_preferences &&
       owner->original_graphics)source=owner->original_graphics;
    char error[256];
    SvGraphics *candidate=sv_graphics_reprepare(source,
        sv_resource_filter(config->graphics_filter,SV_RESOURCE_LINEAR),config->graphics_force_outline,
        metrics.width,metrics.height,error,sizeof(error));
    if(!candidate) {
        /* The font Save has already succeeded. Do not later restore graphics
         * from the previously saved font when retaining its policy failed. */
        if(action==SV_EDITOR_RESOURCE_SAVED && (role==SV_FONT_MAP || !owner->original_preferences)) {
            sv_graphics_destroy(owner->original_graphics);owner->original_graphics=NULL;
        }
        return SDL_SetError("%s",error);
    }
    if(action==SV_EDITOR_RESOURCE_SAVED) {
        /* A saved map font establishes a new source baseline even if writing
         * its filter draft failed. Cancel restores that font with saved policy.
         * A Text save keeps any still-unsaved Map source baseline. */
        sv_graphics_destroy(owner->original_graphics);
        owner->original_graphics=candidate;
        return true;
    }
    if(action==SV_EDITOR_RESOURCE_CANCEL) {
        sv_graphics_destroy(*owner->graphics);
        sv_graphics_destroy(owner->original_graphics);owner->original_graphics=NULL;
    } else {
        if(!owner->original_graphics)owner->original_graphics=*owner->graphics;
        else if(*owner->graphics!=owner->original_graphics)sv_graphics_destroy(*owner->graphics);
    }
    *owner->graphics=candidate;
    resource_fields(&owner->preview_config,config);
    publish_font_options(owner);
    return true;
}

/* Session failure/reason is presented using the existing endpoint surface.
 * It waits for an explicit user decision; no automatic transport retry. */
static int live_reason_surface(SDL_Renderer *renderer,SvFont *font,SvEndpoint *endpoint,
    SvEndpointInput *input,SvChronicleSnapshot *chronicle,const char *reason,int frames,int fps)
{
    SvEndpointView scene={.chronicle=chronicle};
    char status[384];
    SDL_snprintf(status,sizeof(status),"%s  R: login; Escape: exit.",
        reason&&*reason?reason:"Session ended.");
    scene.contact_status=status;scene.contact_failed=true;scene.retry_available=true;
    sv_pregame_input_boundary();
    unsigned submitted=0;
    for(;;) {
        Uint64 started=SDL_GetTicks();
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            if(event.type==SDL_EVENT_QUIT||event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)return 0;
            if(event.type==SDL_EVENT_RENDER_DEVICE_RESET&&!sv_login_shell_reset(renderer))return -1;
            if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event.button.button==SDL_BUTTON_LEFT) {
                int width,height;SDL_Window *window=SDL_GetRenderWindow(renderer);
                float scale=sv_login_ui_scale(window),density=SDL_GetWindowPixelDensity(window);
                if(scale<=0||density<=0||!SDL_GetCurrentRenderOutputSize(renderer,&width,&height))continue;
                SvLoginLayout layout=sv_login_layout(&input->ui->login_shell,width/scale,height/scale);
                SvLoginFormLayout form=sv_login_form_layout(&input->ui->account_login,layout,height/scale);
                float x=event.button.x*density/scale,y=event.button.y*density/scale;
                SvContactLayout contact=sv_login_contact_layout(&input->ui->login_shell.states,form);
                if(sv_login_contains(contact.retry,x,y))return 1;
                if(sv_login_contains(contact.cancel,x,y))return 0;
            }
            if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat) {
                if(event.key.key==SDLK_R)return 1;
                if(event.key.key==SDLK_ESCAPE||
                   (event.key.key==SDLK_Q&&(event.key.mod&SDL_KMOD_CTRL)))return 0;
            }
        }
        if(!draw_scene(renderer,font,endpoint,input,&scene,NULL)||!SDL_RenderPresent(renderer))return -1;
        if(frames&&++submitted>=(unsigned)frames)return 0;
        limit_frame(started,fps>0?fps:60);
    }
}

int sv_endpoint_run(SvEndpointOptions options)
{
    SvSessionPreparation *automatic_preparation=NULL;
    SvMessageHistory *owned_message_history=NULL;
    bool automatic_live=(options.startup_argc>0||options.live_application)&&!options.preparation;
    if(automatic_live){options.preparation=&automatic_preparation;options.live_map=true;}
    SvLoginFlow *flow = NULL;
    if(options.preparation)*options.preparation=NULL;
    SvEndpoint *endpoint = NULL;
    const char *root = options.root;
    char *owned_root = NULL;
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SvFont *font = NULL;
    SvFontSelection *fonts=NULL;
    SvFontEditor *font_editor=NULL;
    SvMapFont map_font={0};
    SvGraphics *graphics=NULL;
    SvMapEffects *map_effects=NULL;
    SvSettingsAudio *audio = NULL;
    SvLuaReload *lua = NULL;
    SvMetaserver *provider = NULL;
    SvChronicle *chronicle = NULL;
    SvChronicleSnapshot chronicle_view = {.failed_sources = 9, .completed_sources = 9};
    SvSettingsConfig config;
    SvSettingsInvocation invocation = {0};
    SvPreferences *preferences = NULL;
    SvPreferences *graphics_font_base=NULL;
    size_t graphics_tail_record=0;
    SvNativeFontOwner font_owner={.preferences=&preferences,.map=&map_font,
        .graphics=&graphics,.config=&config,.invocation=&invocation,
        .font_base=&graphics_font_base,.graphics_tail_record=&graphics_tail_record};
    sv_settings_config_defaults(&config);
    int result = 1;
    bool first_run = true;
    bool fixture_window = options.windowed != 0;
    if(!options.message_history){owned_message_history=sv_message_history_create();options.message_history=owned_message_history;if(!owned_message_history)goto done;}
    if (!root) {
        root = SDL_getenv("TOMENET_SDL3_USER_PATH");
        if (!root || !*root) {
            owned_root = SDL_GetPrefPath("TomenetGame", "tomenet");
            root = owned_root;
        }
    }
    if (!root || !*root || !sv_settings_startup_load(&config, root)) goto done;
    if (options.startup_argc && !sv_settings_startup_arguments(&config, &invocation,
            options.startup_argc, options.startup_argv)) {
        SDL_SetError("Invalid startup setting argument"); result = 2; goto done;
    }
    if (invocation.redirect_log && !freopen("tomenet.log", "w", stderr)) {
        SDL_SetError("Cannot redirect diagnostics to tomenet.log"); goto done;
    }
    if (invocation.force_cui) {
        SDL_SetError("CUI/terminal frontend is excluded from the SV client"); result = 2; goto done;
    }
    if (invocation.help) { puts("TomeNET SV: use --help for invocation options"); result = 0; goto done; }
    const char *library = options.library ? options.library : SDL_getenv("TOMENET_PATH");
    char adjacent[4096];
    if (*invocation.library_override) library = invocation.library_override;
    if (!library || !*library) {
        const char *base = SDL_GetBasePath();
        if (!base || SDL_snprintf(adjacent,sizeof(adjacent),"%s/lib",base) >= (int)sizeof(adjacent)) goto done;
        library = adjacent;
    }
    SvWidgetSettingsConfig ui_config;
    char ui_config_diagnostic[SV_FILE_PATH + 256];
    SvWidgetUiConfigResult ui_config_result = sv_widget_settings_config_load(
        &ui_config, library, ui_config_diagnostic, sizeof(ui_config_diagnostic));
    if (ui_config_result == SV_WIDGET_UI_CONFIG_ERROR) {
        SDL_SetError("%s", ui_config_diagnostic);
        goto done;
    }
    if (ui_config_result == SV_WIDGET_UI_CONFIG_FALLBACK)
        fprintf(stderr, "SV UI: %s; using built-in interface settings\n", ui_config_diagnostic);
    /* Programmatic callers provide explicit overrides too. For CLI invocations
     * reduction preserves order, including -f following an earlier --port. */
    if (!options.startup_argc) {
        if (options.server) SDL_strlcpy(config.server, options.server, sizeof(config.server));
        if (options.port) config.port = (int)options.port;
        if (options.metaserver) SDL_strlcpy(config.meta, options.metaserver, sizeof(config.meta));
        if (options.real_name) SDL_strlcpy(config.realname, options.real_name, sizeof(config.realname));
        if (options.character) SDL_strlcpy(config.name, options.character, sizeof(config.name));
        if (options.account) SDL_strlcpy(config.nick, options.account, sizeof(config.nick));
    }
    options.root = root;
    options.library = library;
    options.server = *config.server ? config.server : NULL;
    options.port = (unsigned)config.port;
    options.metaserver = *config.meta ? config.meta : NULL;
    options.real_name = config.realname;
    options.character = *config.name ? config.name : NULL;
    options.account = *config.nick ? config.nick : NULL;
    if (strlen(config.nick) >= 80 || strlen(config.name) >= SV_LOGIN_NAME_CAPACITY) {
        SDL_SetError("Configured account/character exceeds the supported byte limit"); result = 2; goto done;
    }
    if (options.startup_argc && !invocation.password_stdin) options.password = NULL;
    if (invocation.password_present) options.password = invocation.password;
    options.invocation = &invocation;
    options.auto_reincarnation = invocation.auto_reincarnation;
    if (options.auto_reincarnation && strlen(config.name) > 15) {
        SDL_SetError("Reincarnation character name exceeds the supported byte limit"); result = 2; goto done;
    }
    options.protocol_override = invocation.protocol_override;
    options.skip_motd = options.skip_motd || invocation.skip_motd;
    if (!options.windowed) {
        options.windowed = !strcmp(config.window_mode, "window");
        options.width = config.window_width;
        options.height = config.window_height;
    }
    if (options.width < 1024) options.width = 1024;
    if (options.height < 768) options.height = 768;
    SDL_SetAppMetadata("TomeNET SV",NULL,"org.tomenet.sv");
    if (!SDL_Init(SDL_INIT_VIDEO) || !TTF_Init()) goto done;
    fonts=sv_font_selection_create(root,library,&config);
    if(!fonts)goto done;
    font_owner.fonts=fonts;
    font_owner.preview_config=config;font_owner.config=&font_owner.preview_config;
    font=sv_font_selection_font(fonts,SV_FONT_TEXT);
    if(!sv_map_font_init(&map_font,root,library,
        sv_font_resource(sv_font_selection_font(fonts,SV_FONT_MAP))))goto done;
    fprintf(stderr,"SV fonts: text requested=%s effective=%s; map requested=%s effective=%s; %s\n",
        config.text_font,sv_font_resource(font),config.map_font,
        sv_font_resource(sv_font_selection_font(fonts,SV_FONT_MAP)),sv_font_selection_error(fonts));
    preferences = sv_preferences_create(root, library, NULL);
    if (!preferences) { SDL_SetError("Cannot allocate application preferences"); goto done; }
    SvPreferenceContext preference_context = sv_preferences_default_context();
    SvFontMetrics map_metrics;
    if(!sv_font_metrics(sv_font_selection_font(fonts,SV_FONT_MAP),&map_metrics))goto done;
    SvGraphicsBootstrap graphics_bootstrap={.map=&map_font,.config=&config,.active=&graphics,
        .width=map_metrics.width,.height=map_metrics.height,
        .font_base=&graphics_font_base,.tail_record=&graphics_tail_record};
    SvPreferenceResult preference_result = sv_preferences_bootstrap(preferences,
        &preference_context, sv_graphics_bootstrap, &graphics_bootstrap);
    if(!graphics)goto done;
    sv_graphics_cache_policy(graphics,invocation.disable_tile_cache,invocation.disable_tileset_cache);
    if(*graphics_bootstrap.error)fprintf(stderr,"SV graphics: %s\n",graphics_bootstrap.error);
    fprintf(stderr,"SV graphics requested=%d/%s effective=%d/%s generation=%llu\n",
        config.graphics,config.graphic_tiles,sv_graphics_mode(graphics),sv_graphics_name(graphics),
        (unsigned long long)sv_graphics_generation(graphics));
    sv_map_font_definitions(&map_font.definitions,preferences);
    for (size_t i = 0; i < sv_preferences_diagnostic_count(preferences); ++i) {
        const SvPreferenceDiagnostic *diagnostic = sv_preferences_diagnostic(preferences, i);
        fprintf(stderr, "SV preferences %s:%u: %s\n", diagnostic->source.path,
            diagnostic->line, diagnostic->message);
    }
    if (preference_result.status == SV_PREF_FATAL) {
        SDL_SetError("Cannot retain application preference data"); goto done;
    }
    if(map_font.status==SV_PREF_UNAVAILABLE) {
        SDL_SetError("Map preference source is unreadable or invalid");goto done;
    }
    size_t preference_messages = 0, preference_actions = 0;
    for (size_t i = 0; i < sv_preferences_effect_count(preferences); ++i) {
        const SvPreferenceEffect *effect = sv_preferences_effect(preferences, i);
        preference_messages += effect->kind == SV_PREF_MESSAGE;
        preference_actions += effect->kind == SV_PREF_ACTION;
    }
    if (preference_messages || preference_actions)
        fprintf(stderr, "SV startup preferences: retained %zu messages and %zu actions; message presentation and macro runtime pending\n",
            preference_messages, preference_actions);
    options.preferences = preferences;
    options.map_font=&map_font;
    options.graphics_mode=sv_graphics_mode(graphics);
    options.graphics_tiles=sv_graphics_name(graphics);
    options.settings = sv_preferences_options(preferences);
    options.client_config=&config;
    options.widget_visibility=&config.widget_visibility;
    options.effective_text_font=sv_font_resource(font);
    options.graphics_owner=graphics;
    options.graphics_font_base=graphics_font_base;options.graphics_tail_record=graphics_tail_record;
    options.settings_wide = !strcmp(config.layout, "wide");
    options.fps = config.fps;
    flow = sv_login_flow_create(options);
    if(flow)flow->application_owned=automatic_live;
    font_owner.flow=flow;
    sv_font_selection_prepare(fonts,apply_map_font,&font_owner);
    sv_settings_invocation_clear_password(&invocation);
    if (!flow) goto done;
    endpoint = &flow->endpoint;
    if (options.server && !sv_endpoint_argument(endpoint, options.server)) {
        SDL_SetError("Invalid server address"); result = 2; goto done;
    }
    if (options.server_list && !load_list(endpoint, options.server_list)) { result = 2; goto done; }
    if (options.windowed && !fixture_window && !config.window_width && !config.window_height) {
        SDL_Rect area;
        if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area)) {
            options.width = SDL_max(1024, area.w);
            options.height = SDL_max(768, area.h);
        }
    }
    first_run = invocation.reset || profile_first_run(root);
    if (!options.server && !options.server_list && !options.source_poll) {
        SvEndpoint meta;
        sv_endpoint_begin(&meta, 8801);
        if (!sv_endpoint_argument(&meta, options.metaserver ? options.metaserver : "meta.tomenet.eu")) {
            SDL_SetError("Invalid metaserver address"); goto done;
        }
        provider = sv_metaserver_start(meta.host, meta.port);
        if (!provider) goto done;
    }
    printf("SV settings schema=%d diagnostics=%u unsupported=%u writable=%d ui_scale=%d layout=%s fps=%d\n",
           config.schema_version, config.diagnostics, config.unsupported_records,
           config.overwrite_allowed, config.ui_scale_percent, config.layout, config.fps);
    printf("SV settings roots user=%s private=%s/sv library=%s\n", root, root, library);
    lua=sv_lua_reload_create(root,library,lua_diagnostic,NULL);
    if (!lua) { SDL_SetError("Cannot allocate application Lua runtime"); goto done; }
    SvLuaResult lua_startup=sv_lua_reload_init(lua);
    SvTransferStartupConfig transfer_config = {.library=library, .lua=lua,
        .no_updates=invocation.no_lua_updates};
    flow->options.transfer_factory = sv_transfer_startup_factory(&transfer_config);
    flow->options.lua=lua;flow->options.lua_early_init=lua_startup;
    fprintf(stderr,"SV Lua early startup: status=%d scripts=%u; session open awaits decoded server features\n",
        (int)lua_startup.status,lua_startup.scripts_loaded);
    /* Keep the local startup failure visible. C011 will decide readiness with
     * actual server features; pregame must not invent flags to run c-init.lua. */
    SvSettingsConfig audio_config = config;
    if (invocation.quiet) audio_config.sound = 0;
    audio = sv_settings_audio_start(&audio_config, root, library);
    if (!audio) goto done;
    const SvSettingsAudioSnapshot *audio_state = sv_settings_audio_snapshot(audio);
    flow->options.audio = audio_state;
    fprintf(stderr, "SV initial audio: %s (rate=%d speakers=%d tracks=%d buffer=%d)\n",
            audio_state->diagnostic, audio_state->effective_rate, audio_state->effective_speakers,
            audio_state->effective_tracks, audio_state->effective_buffer);
    printf("SV audio requested sound=%s subset=%d music=%s subset=%d rate=%d tracks=%d buffer=%d cache=%d\n",
           config.soundpack_folder, config.soundpack_subset, config.musicpack_folder,
           config.musicpack_subset, config.audio_sample_rate, config.audio_channels,
           config.audio_buffer, config.cache_audio);
    printf("SV audio effective counts=%d/%d sound=%s version=%s music=%s version=%s sound_config=%s music_config=%s\n",
           audio_state->sfx, audio_state->music, audio_state->sound_name,
           audio_state->sound_version, audio_state->music_name, audio_state->music_version,
           audio_state->sound_config, audio_state->music_config);
    printf("SV startup text requested=%s effective=%s\n", config.text_font, sv_font_resource(font));
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (!options.windowed) flags |= SDL_WINDOW_FULLSCREEN;
    window = SDL_CreateWindow("TomeNET SV - Server",options.width,options.height,flags);
    if(window && !sv_window_set_icon(window))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"SV window icon unavailable");
    if (!window || !sv_login_ui_set_scale(window, config.ui_scale_percent) ||
        !sv_login_ui_ignore_dpi(window, invocation.ignore_scaling)) goto done;
    float window_scale = sv_login_display_scale(window) / SDL_GetWindowPixelDensity(window);
    if (window_scale <= 0 || !SDL_SetWindowMinimumSize(window,
            (int)SDL_ceilf(1024 * window_scale), (int)SDL_ceilf(768 * window_scale))) goto done;
    if (options.windowed && !SDL_SetWindowSize(window,
            (int)SDL_roundf(options.width * window_scale),
            (int)SDL_roundf(options.height * window_scale))) goto done;
    /* Finalize asynchronous startup sizing before software rendering binds the
     * window surface; otherwise its output can retain the unscaled size. */
    if (!SDL_SyncWindow(window)) goto done;
    options.shell.text_font_path = sv_font_resource(font);
    renderer = SDL_CreateRenderer(window,NULL);
    if (!renderer || !sv_login_shell_open_options(renderer, library, options.shell)) goto done;
    if (ui_config_result == SV_WIDGET_UI_CONFIG_FALLBACK)
        sv_endpoint_note_builtin_ui(renderer);
    sv_cursor_open(renderer);
    font_editor=sv_font_editor_create(fonts,root,library,&config,&map_font,&ui_config.font_editor);
    if(!font_editor)goto done;
    map_effects=sv_map_effects_create(1,66,!strcmp(config.layout,"wide")?44:22,1);
    if(!map_effects)goto done;
    SvMapEffectOptions effect_options={.palette_animation=true,
        .use_colour=preference_flag(preferences,"use_color"),
        .no_flicker=preference_flag(preferences,"no_flicker"),
        .subterm_flicker=preference_flag(preferences,"subterm_flicker"),
        .misc_no_flicker=preference_flag(preferences,"misc_no_flicker"),
        .ascii_weather=preference_flag(preferences,"ascii_weather"),
        .no2mask_weather=preference_flag(preferences,"no2mask_weather"),
        .disable_lightning=preference_flag(preferences,"disable_lightning"),
        .lighter_dark_blue=config.lighter_dark_blue,.no_weather=invocation.no_weather,
        .graphics_mode=sv_graphics_mode(graphics)};
    effect_options.no_weather|=preference_flag(preferences,"no_weather");
    sv_map_effects_options(map_effects,&effect_options);
    for(unsigned i=0;i<16;++i) {
        uint32_t rgb=config.palette[i];
        if(sv_map_effects_palette(map_effects,1,(unsigned char)i,
            (unsigned char)(rgb>>16),(unsigned char)(rgb>>8),(unsigned char)rgb)!=SV_OK)goto done;
    }
    effect_options.palette_animation=preference_flag(preferences,"palette_animation");
    sv_map_effects_options(map_effects,&effect_options);
    sv_font_editor_rendering(font_editor,&graphics,map_effects);
    sv_font_editor_resource_prepare(font_editor,prepare_editor_resources,&font_owner);
    font_owner.effects=map_effects;font_owner.effect_options=effect_options;
    printf("SV startup window fullscreen=%d ui_scale=%d ignore_dpi=%d renderer=%s\n",
           (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0,
           config.ui_scale_percent, invocation.ignore_scaling, SDL_GetRendererName(renderer));
    if (invocation.no_lua_updates)
        fprintf(stderr, "SV startup: server file updates disabled (-u)\n");
    if (invocation.chat_log_mode || invocation.quit_no_prompt)
        fprintf(stderr, "SV invocation retains deferred export/quit requests; their late consumers are not active\n");
    int window_count = 0;
    SDL_Window **windows = SDL_GetWindows(&window_count);
    SDL_free(windows);
    if (window_count != 1) { SDL_SetError("SV requires exactly one system window"); goto done; }
    SvEndpointInput input;
    SvEndpointView scene = {.chronicle = &chronicle_view, .show_exit = endpoint->phase != SV_ENDPOINT_SELECTED};
    sv_endpoint_input_begin(&input, &ui_config);
    chronicle = sv_chronicle_start();
    (void)sv_chronicle_poll(chronicle, &chronicle_view);
    scene.chronicle = &chronicle_view;
    if (!draw_scene(renderer,font,endpoint,&input,&scene,NULL) ||
        !sv_endpoint_render(renderer,font,endpoint,&scene,&(SvEndpointRenderMetrics){0})) goto done;
    SDL_Rect sample = {0,0,1,1};
    SDL_Surface *ready = SDL_RenderReadPixels(renderer,&sample);
    if (!ready) goto done;
    SDL_DestroySurface(ready);
    if (!SDL_RenderPresent(renderer) || !SDL_StartTextInput(window)) goto done;
    sv_endpoint_input_begin(&input, &ui_config);
    scene.chronicle = &chronicle_view;
    int frames = 0;
    unsigned text_generation=sv_font_selection_generation(fonts,SV_FONT_TEXT);
select_endpoint:
    sv_pregame_input_boundary();
    if (!SDL_StartTextInput(window)) goto done;
    bool quit = endpoint->phase == SV_ENDPOINT_SELECTED;
    while (!quit) {
        Uint64 frame_start = SDL_GetTicks();
        (void)sv_chronicle_poll(chronicle, &chronicle_view);
        bool failed = false;
        bool changed = options.source_poll ? options.source_poll(options.source_context, endpoint, &failed) :
                       provider && sv_metaserver_poll(provider, endpoint, &failed);
        if (changed && failed && endpoint->phase == SV_ENDPOINT_LIST) {
            sv_endpoint_manual(endpoint);
            sv_pregame_input_boundary();
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                quit = true; break;
            }
            if (event.type == SDL_EVENT_RENDER_DEVICE_RESET &&
                !sv_login_shell_reset(renderer)) goto done;
            if(event.type==SDL_EVENT_RENDER_DEVICE_RESET) {
                sv_graphics_reset_renderer(graphics);
                sv_graphics_reset_renderer(font_owner.original_graphics);
            }
            bool editing=sv_font_editor_open(font_editor);
            if(sv_font_editor_event(font_editor,&event)) {
                if(event.type==SDL_EVENT_KEY_DOWN && event.key.key==SDLK_S &&
                    sv_font_editor_role(font_editor)==SV_FONT_MAP &&
                    (event.key.mod&SDL_KMOD_CTRL) && !sv_font_selection_dirty(fonts,SV_FONT_MAP) &&
                    !*sv_font_selection_error(fonts) && font_owner.original_preferences) {
                    sv_preferences_destroy(font_owner.original_preferences);
                    font_owner.original_preferences=NULL;font_owner.original_font=NULL;
                    sv_preferences_destroy(font_owner.original_font_base);font_owner.original_font_base=NULL;
                }
                font=sv_font_selection_font(fonts,SV_FONT_TEXT);
                unsigned generation=sv_font_selection_generation(fonts,SV_FONT_TEXT);
                if(generation!=text_generation) {
                    options.shell.text_font_path=sv_font_resource(font);
                    if(!sv_login_shell_open_options(renderer,library,options.shell))goto done;
                    text_generation=generation;
                }
                if(editing && !sv_font_editor_open(font_editor)) {
                    sv_pregame_input_boundary();SDL_StartTextInput(window);
                }
                continue;
            }
            if (!editing && exit_clicked(window,&scene,&event,input.since_ns)) {
                endpoint->phase = SV_ENDPOINT_CANCELLED;
                quit = true;
                break;
            }
            (void)sv_endpoint_event(&input,endpoint,&event,NULL,NULL);
            if (endpoint->phase == SV_ENDPOINT_CANCELLED ||
                endpoint->phase == SV_ENDPOINT_SELECTED) { quit = true; break; }
        }
        if (quit) break;
        float field_scale=sv_login_ui_scale(window);
        if(field_scale<=0)field_scale=1;
        input.text_cell=sv_font_cell_width(font,field_scale)/field_scale;
        if(sv_font_editor_open(font_editor)) {
            if(sv_map_effects_tick(map_effects,1,SDL_GetTicks())!=SV_OK)goto done;
            if(!sv_font_editor_draw(font_editor,renderer))goto done;
        } else if (!draw_scene(renderer,font,endpoint,&input,&scene,NULL)) goto done;
        if (options.frames && ++frames >= options.frames) break;
        limit_frame(frame_start, config.fps);
    }
    if (endpoint->phase == SV_ENDPOINT_SELECTED) {
        scene.show_exit = false;
        printf("SV endpoint selected host=%s port=%u\n",
               endpoint->host,(unsigned)endpoint->port);
        if (!options.selected_endpoint) {
            SvLoginFlowStep step = sv_login_flow_selected(flow);
            while (step != SV_LOGIN_FLOW_FINISHED) {
                if (step == SV_LOGIN_FLOW_CREDENTIALS) {
                    int entered = enter_credentials(renderer, font, endpoint, &input, chronicle,
                        &chronicle_view, options.frames, flow->account, flow->password, config.fps);
                    SvLoginCredentialResult credential_result = entered == SV_CREDENTIAL_SCENE_ACCEPTED ?
                        SV_LOGIN_CREDENTIAL_ACCEPTED : entered == SV_CREDENTIAL_SCENE_BACK ?
                        SV_LOGIN_CREDENTIAL_BACK : entered == SV_CREDENTIAL_SCENE_ERROR ?
                        SV_LOGIN_CREDENTIAL_ERROR : SV_LOGIN_CREDENTIAL_QUIT;
                    step = sv_login_flow_credentials_result(flow, credential_result);
                    result = flow->attempt.result;
                } else if (step == SV_LOGIN_FLOW_CONNECT) {
                    result = run_contact(window, renderer, font, sv_font_selection_font(fonts,SV_FONT_MAP), &ui_config, &input, chronicle,
                        &chronicle_view, flow, root, first_run);
                    if(automatic_live && automatic_preparation && !result) {
                        SvSessionPreparation *session=automatic_preparation;
                        SvLiveControl control=sv_session_preparation_run_live(session,options.frames,
                            SDL_getenv("SV_MAP_CAPTURE"));
                        SvCloseParent close_parent={0};
                        if(control.end!=SV_LIVE_LIMIT) {
                            SvAppView final_view=sv_app_view(session->app);
                            if(sv_close_parent_begin(&close_parent,final_view.generation,flow->account,
                                control.end,&invocation,session->close_messages)!=SV_OK ||
                               sv_close_parent_defer(&close_parent,final_view.generation,&control.end)!=SV_OK)
                                control.end=SV_LIVE_FAILURE;
                            if(close_parent.deferred)
                                fprintf(stderr,"SV exit-log child pending C016/C029; parent continuation retained\n");
                        }
                        /* Close app before releasing borrowed setup/preferences;
                         * the application resources remain in this caller. */
                        (void)sv_app_close(session->app);
                        flow->preparation=NULL;session->owner=NULL;
                        sv_session_preparation_destroy(session);
                        automatic_preparation=NULL;
                        sv_login_flow_end_attempt(flow);
                        sv_pregame_input_boundary();
                        SDL_FlushEvents(SDL_EVENT_MOUSE_MOTION,SDL_EVENT_MOUSE_WHEEL);
                        if(flow->history_failed) {
                            SDL_SetError("Could not save account history");
                            control.end=SV_LIVE_FAILURE;
                        }
                        bool retry=control.end==SV_LIVE_RETRY||control.end==SV_LIVE_PORTAL;
                        bool manual_login=false;
                        if(control.end==SV_LIVE_FAILURE||control.end==SV_LIVE_FINAL_REVIEW||
                           (control.end==SV_LIVE_EXIT&&*control.reason)) {
                            char reason[256];
                            if(flow->history_failed)SDL_strlcpy(reason,"Could not save account history.",sizeof(reason));
                            else if(control.end==SV_LIVE_FINAL_REVIEW)
                                SDL_strlcpy(reason,control.reason,sizeof(reason));
                            else SDL_strlcpy(reason,*control.reason?control.reason:
                                "Session stopped: transport or protocol failure.",sizeof(reason));
                            int decision=live_reason_surface(renderer,font,endpoint,&input,&chronicle_view,
                                reason,options.frames,config.fps);
                            if(decision<0)result=1;
                            manual_login=decision>0;retry=false;
                        }
                        if(retry) {
                            flow->prior_generation=flow->generation;
                            flow->options.character=NULL;flow->options.auto_reincarnation=false;
                            if(control.end==SV_LIVE_PORTAL) {
                                SDL_strlcpy(endpoint->host,control.host,sizeof(endpoint->host));
                                endpoint->port=control.port;
                                SDL_strlcpy(flow->account,control.account,sizeof(flow->account));
                                wipe_password(flow->password,sizeof(flow->password));
                                SDL_strlcpy(flow->password,control.password,sizeof(flow->password));
                                SDL_strlcpy(flow->previous_character,control.character,sizeof(flow->previous_character));
                                /* Target character is private owned storage until
                                 * production login consumes it. */
                                flow->options.character=flow->previous_character;
                            }
                            Uint64 deadline=SDL_GetTicks()+control.delay_ms;
                            /* Existing accepted login surface remains responsive
                             * during portal delay; no new unsanctioned dialog. */
                            while(SDL_GetTicks()<deadline) {
                                SDL_Event event;
                                while(SDL_PollEvent(&event)) {
                                    if(event.type==SDL_EVENT_QUIT||event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED||
                                       (event.type==SDL_EVENT_KEY_DOWN && (event.key.key==SDLK_ESCAPE ||
                                       (event.key.key==SDLK_Q&&(event.key.mod&SDL_KMOD_CTRL)))))retry=false;
                                    if(event.type==SDL_EVENT_RENDER_DEVICE_RESET&&!sv_login_shell_reset(renderer)) {
                                        result=1;retry=false;
                                    }
                                    if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event.button.button==SDL_BUTTON_LEFT) {
                                        int width,height;float scale=sv_login_ui_scale(window),density=SDL_GetWindowPixelDensity(window);
                                        if(scale>0&&density>0&&SDL_GetCurrentRenderOutputSize(renderer,&width,&height)) {
                                            SvLoginLayout layout=sv_login_layout(&ui_config.login_shell,width/scale,height/scale);
                                            SvLoginFormLayout form=sv_login_form_layout(&ui_config.account_login,layout,height/scale);
                                            SvContactLayout contact=sv_login_contact_layout(&ui_config.login_shell.states,form);
                                            if(sv_login_contains(contact.cancel,event.button.x*density/scale,event.button.y*density/scale))retry=false;
                                        }
                                    }
                                }
                                if(!retry)break;
                                if(!draw_scene(renderer,font,endpoint,&input,&scene,NULL)||!SDL_RenderPresent(renderer)) {
                                    result=1;retry=false;break;
                                }
                                SDL_Delay(10);
                            }
                        }
                        result=control.end==SV_LIVE_FAILURE?1:result;
                        sv_live_control_clear(&control);
                        if(retry){step=SV_LOGIN_FLOW_CONNECT;continue;}
                        if(manual_login) {
                            result=0;flow->history_failed=false;
                            flow->options.character=NULL;flow->options.auto_reincarnation=false;
                            wipe_password(flow->password,sizeof(flow->password));
                            step=SV_LOGIN_FLOW_CREDENTIALS;continue;
                        }
                        step=SV_LOGIN_FLOW_FINISHED;
                    } else step = sv_login_flow_next(flow);
                } else if (step == SV_LOGIN_FLOW_SERVERS) {
                    float chronicle_scroll = input.chronicle_scroll;
                    sv_endpoint_input_begin(&input, &ui_config);
                    input.chronicle_scroll = chronicle_scroll;
                    scene = (SvEndpointView){.chronicle = &chronicle_view, .ui = &ui_config, .show_exit = true};
                    goto select_endpoint;
                }
            }
            wipe_password(flow->password, sizeof(flow->password));
            goto done;
        }
    }
    else if (endpoint->phase == SV_ENDPOINT_CANCELLED)
        puts("SV endpoint selection cancelled; no contact attempted");
    else puts("SV endpoint selection incomplete; no contact attempted");
    if (options.selected_endpoint) {
        *options.selected_endpoint = (SvEndpointChoice){.phase = endpoint->phase,
            .port = endpoint->port, .protocol = endpoint->protocol};
        memcpy(options.selected_endpoint->host, endpoint->host, sizeof(endpoint->host));
    }
    result = 0;
done:
    sv_settings_invocation_clear_password(&invocation);
    /* Resource cleanup can replace SDL's error (including on NULL textures).
     * Keep the failure which actually ended startup. */
    char startup_error[512]={0};
    if(result)SDL_strlcpy(startup_error,SDL_GetError(),sizeof(startup_error));
    SvSessionPreparation *retained=options.preparation?*options.preparation:NULL;
    if(retained) {
        retained->owned_message_history=owned_message_history;owned_message_history=NULL;
        retained->owns_lua=true;lua=NULL;
        SvPreparationNative *native=retained->native_owner;
        if(native) {
            native->owns=true;native->fonts=fonts;native->audio=audio;
            native->graphics=graphics;graphics=NULL;
            sv_font_selection_prepare(fonts,NULL,NULL);
            fonts=NULL;audio=NULL;window=NULL;renderer=NULL;
        }
        /* The retained transport no longer invokes the stack-backed factory. */
        flow->options.transfer_factory.context=NULL;
        flow->options.real_name=flow->options.character=NULL;
        flow->options.startup_argv=NULL;flow->options.startup_argc=0;
        flow->font_resource=NULL;flow->options.shell=(SvLoginShellOptions){0};
    }
    /* Attempt attachments borrow Lua; revoke them before application teardown. */
    sv_login_flow_destroy(flow);
    flow = NULL;
    sv_lua_reload_destroy(lua);
    sv_settings_audio_destroy(audio);
    sv_settings_config_dispose(&config);
    sv_chronicle_stop(chronicle);
    sv_metaserver_stop(provider);
    if (result) fprintf(stderr,"SV endpoint startup failed: %s\n",startup_error);
    /* Pending startup intents never enter credential input. Their application
     * owner ends here; attempts own and cancel their separate character intents. */
    if (preferences && sv_preferences_effect_count(preferences))
        fprintf(stderr, "SV startup preferences: cancelling %zu retained effects at application close\n",
            sv_preferences_effect_count(preferences));
    sv_preferences_destroy(preferences);
    sv_preferences_destroy(graphics_font_base);
    sv_preferences_destroy(font_owner.original_font_base);
    sv_preferences_destroy(font_owner.original_preferences);
    sv_font_editor_destroy(font_editor);
    sv_graphics_destroy(graphics);
    sv_graphics_destroy(font_owner.original_graphics);
    sv_map_effects_destroy(map_effects);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    sv_font_selection_destroy(fonts);
    if(!retained){TTF_Quit();SDL_Quit();}
    SDL_free(owned_root);
    if(automatic_preparation){
        sv_session_preparation_destroy(automatic_preparation);
    }
    sv_message_history_destroy(owned_message_history);
    return result;
}
