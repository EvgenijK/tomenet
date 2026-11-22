#include "app.h"
#include "protocol/protocol.h"
#include "input/key-encoding.h"
#include <stdlib.h>
#include <string.h>
typedef struct SvAppOperation {
    struct SvAppOperation *parent;
    void (*fallback)(void *);
    void *fallback_context;
    int failed;
} SvAppOperation;
struct SvApp {
    bool change_pending;
    SvChange pending_change;
    size_t pending_change_bytes;
    SvSession *session;
    SvProtocol *protocol;
    SvAppView view;
    SvAlertSink sink;
    SvAlertOptions options;
    bool allow_paging;
    SvFlushPolicy flush;
    SvAttention attention;
    int busy;
    SvAppOperation *operation;
    unsigned operation_depth;
    SvInputRouter input;
    SvInputBindings bindings;
    SvKeymap keymap;
    SvMapInteraction map_input;
    SvQuantity quantity;
    SvServerRequestInput server_input;
    SvCommand command;
    bool command_pending, master_commands;
    SvPresentationObserver observer;
    SvMessageSink message_sink;
    SvControlSink control_sink;
    unsigned pending_pauses;
    uint64_t input_started_ns, input_sequence;
};
static SvResult accepts(const SvApp *app, uint64_t generation);
static void map_context(SvApp *app)
{
    app->view.map_interaction=app->map_input.view;
    if(app->view.request.pending||app->view.temporary.store_open||
       app->view.temporary.document_open||app->view.temporary.sell_pending)
        app->keymap.prefix=0;
    if(app->view.request.pending)return;
    SvInputContext context=app->map_input.view.overview?SV_CONTEXT_OVERVIEW:
        (app->map_input.view.locate || (app->map_input.view.pending &&
          app->map_input.pending_action==SV_MAP_LOCATE))?SV_CONTEXT_LOCATE:
        (app->quantity.active||app->quantity.completed)?SV_CONTEXT_QUANTITY:SV_CONTEXT_GAME;
    if(context!=SV_CONTEXT_GAME)app->keymap.prefix=0;
    app->input.context=app->view.context=context;
}
static SvResult pump_map(SvApp *app)
{
    SvOverview *overview=sv_session_overview(app->session);
    if(!overview)return SV_WAITING;
    sv_map_interaction_sync(&app->map_input,overview,sv_session_hud(app->session));
    SvResult result=SV_WAITING;
    if(!app->view.paused&&!app->view.request.pending&&!app->view.temporary.store_open&&
       !app->view.temporary.document_open)
        result=sv_map_interaction_tick(&app->map_input,overview,app->protocol,
            sv_session_hud(app->session),sv_map_rows(sv_session_map(app->session)));
    map_context(app);return result;
}
static uint64_t now(SvApp *app)
{
    return app->observer.now ? app->observer.now(app->observer.context) : 0;
}
static void publish(SvApp *app, SvPresentationOrigin origin, uint64_t started,
                    uint64_t occurrence, int interactive)
{
    ++app->view.revision;
    if (app->observer.changed) {
        int busy = app->busy;
        app->busy = 1;
        app->observer.changed(app->observer.context, (SvPresentationEvent){
            origin, app->view.generation, app->view.revision, started, occurrence, interactive});
        app->busy = busy;
    }
}
SvResult sv_app_observe(SvApp *app, SvPresentationObserver observer)
{
    if (app->busy) return SV_BUSY;
    if (!!observer.now != !!observer.changed) return SV_INVALID;
    app->observer = observer;
    return SV_OK;
}
SvResult sv_app_set_message_sink(SvApp *app, SvMessageSink sink)
{
    if (app->busy) return SV_BUSY;
    if (app->message_sink.reset) app->message_sink.reset(app->message_sink.context);
    app->message_sink = sink;
    return SV_OK;
}
SvResult sv_app_set_control_sink(SvApp *app, SvControlSink sink)
{
    if (app->busy) return SV_BUSY;
    if (!sink.submit && sink.resume) return SV_INVALID;
    app->control_sink = sink;
    return SV_OK;
}
SvResult sv_app_set_paging(SvApp *app,bool allowed)
{
    if(!app)return SV_INVALID;
    if(app->busy)return SV_BUSY;
    app->allow_paging=allowed;return SV_OK;
}
static void release_session(SvApp *app)
{
    if (app->message_sink.reset) app->message_sink.reset(app->message_sink.context);
    sv_protocol_destroy(app->protocol); app->protocol = NULL;
    sv_session_destroy(app->session); app->session = NULL;
    app->input = (SvInputRouter){0};
    sv_map_interaction_reset(&app->map_input,0);
    app->view.map_interaction=(SvMapInteractionView){0};
    app->keymap.prefix = app->keymap.last_direction = 0;
    sv_quantity_reset(&app->quantity);
    memset(&app->server_input,0,sizeof(app->server_input));
    app->command_pending = app->master_commands = false;
    app->command = (SvCommand){0};
    app->input_started_ns = app->input_sequence = 0;
    app->view.request = (SvKeyRequest){0};
    app->view.request_draft=(SvServerRequestDraft){0};
    app->view.temporary=(SvTemporarySurfaces){0};
    app->view.context = SV_CONTEXT_GAME;
    app->view.active = 0;
    app->view.messages = (SvMessages){0};
    app->view.notice[0]=0;
    app->view.ping = (SvPingTelemetry){0};
    app->view.identity = (SvCharacterIdentity){0};
    app->view.title = (SvTitle){0};
    app->view.movement = (SvMovementState){0};
    app->view.inventory_revision = (SvInventoryRevision){0};
    app->view.temporary_data = (SvTemporaryData){0};
    app->view.hud = (SvHud){0};
    app->view.redraw_revision = 0;
    memset(app->view.server_flags, 0, sizeof(app->view.server_flags));
    app->view.paused = 0;
    app->pending_pauses = 0;
    app->change_pending = false;
    app->pending_change_bytes = 0;
    app->view.flush_due_ms = 0;
    app->flush.count = 0;
    app->flush.frame_ms = 0;
}
static void fail_session(SvApp *app, SvResult reason)
{
    uint64_t started = now(app);
    release_session(app); app->view.reason = reason;
    publish(app, SV_PRESENT_LIFECYCLE, started, 0, 0);
}
SvApp *sv_app_create(SvAlertSink sink)
{
    SvApp *app = calloc(1, sizeof(*app));
    if (app) {
        app->sink = sink;
        app->allow_paging = true;
        app->view.reason = SV_CLOSED;
        sv_keymap_init(&app->keymap, false);
    }
    return app;
}
SvResult sv_app_destroy(SvApp *app)
{
    if (!app) return SV_OK;
    if (app->busy || app->operation_depth) return SV_BUSY;
    release_session(app); free(app);
    return SV_OK;
}
SvResult sv_app_close(SvApp *app)
{
    return sv_app_close_reason(app, SV_CLOSED);
}
SvResult sv_app_close_reason(SvApp *app, SvResult reason)
{
    if (app->busy) return SV_BUSY;
    if (reason == SV_OK || reason == SV_WAITING || reason == SV_BACKPRESSURE) return SV_INVALID;
    fail_session(app, reason); return SV_OK;
}
/* All owners run on the main thread. Tokens never repeat across app objects. */
static uint64_t next_session_generation;
SvResult sv_app_open(SvApp *app, const int version[6])
{
    if (app->busy) return SV_BUSY;
    if (!version || version[0] <= 0) return SV_INVALID;
    if (next_session_generation == UINT64_MAX) return SV_INVALID;
    release_session(app);
    app->view.generation=++next_session_generation;
    sv_map_interaction_reset(&app->map_input,app->view.generation);
    app->view.map_interaction=app->map_input.view;
    app->view.status = (SvStatus){0};
    app->view.hud = (SvHud){.generation = app->view.generation};
    app->view.executor_failed = 0;
    app->protocol = sv_protocol_create(version);
    app->session = sv_session_create();
    if (!app->protocol || !app->session) { fail_session(app, SV_NO_MEMORY); return SV_NO_MEMORY; }
    app->view.active = 1; app->view.reason = SV_OK;
    app->view.ping = sv_session_ping(app->session);
    return SV_OK;
}
SvResult sv_app_set_alerts(SvApp *app, SvAlertOptions options, SvAttention attention)
{
    if (app->busy) return SV_BUSY;
    app->options = options; app->attention = attention;
    return SV_OK;
}
SvResult sv_app_set_flush_options(SvApp *app, SvFlushOptions options)
{
    if (app->busy) return SV_BUSY;
    app->flush.options = options;
    return SV_OK;
}
SvResult sv_app_frame(SvApp *app, uint64_t generation, uint64_t now_ms)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    sv_flush_frame(&app->flush, now_ms);
    return SV_OK;
}
SvAppView sv_app_view(const SvApp *app)
{
    SvAppView view = app->view;
    view.quantity_active = app->quantity.active;
    view.quantity_completed = app->quantity.completed;
    view.roguelike=app->keymap.rogue;
    return view;
}
SvResult sv_app_configure_map(SvApp *app,uint64_t generation,const SvMapDecodeConfig *config)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(!sv_map_decode_config_valid(config))return SV_INVALID;
    if(sv_protocol_pending(app->protocol) || sv_session_map(app->session))return SV_BUSY;
    /* Allocate semantic owners first; a failed allocation leaves protocol
     * dispatch unchanged. A valid empty protocol configuration cannot fail. */
    int version[6];sv_protocol_version(app->protocol,version);
    result=sv_session_configure_map(app->session,generation,config->rows,version);
    if(result!=SV_OK)return result;
    return sv_protocol_configure_map(app->protocol,config);
}
bool sv_app_supports_packet(const SvApp *app,unsigned char type)
{ return app && app->view.active && sv_protocol_supports_configured_packet(app->protocol,type); }
bool sv_app_at_packet_boundary(const SvApp *app)
{ return app&&app->protocol&&sv_protocol_at_packet_boundary(app->protocol); }
const SvMap *sv_app_map(const SvApp *app)
{ return app && app->view.active?sv_session_map(app->session):NULL; }
const SvOverview *sv_app_overview(const SvApp *app)
{return app&&app->view.active?sv_session_overview(app->session):NULL;}
SvResult sv_app_map_action(SvApp *app,uint64_t generation,SvMapAction action,int x,int y)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    if(app->view.paused||app->view.request.pending||app->quantity.active||app->quantity.completed||
       app->view.temporary.store_open||app->view.temporary.document_open)return SV_BUSY;
    if(!sv_session_overview(app->session))return SV_UNSUPPORTED;
    uint64_t revision=app->map_input.view.revision;
    bool was_overview=app->map_input.view.overview;
    result=sv_map_interaction_action(&app->map_input,sv_session_overview(app->session),
        app->protocol,sv_session_hud(app->session),sv_map_rows(sv_session_map(app->session)),action,x,y);
    map_context(app);
    if(was_overview&&!app->map_input.view.overview){
        /* Equivalent to the baseline owner returning through Flush_queue:
         * release deferred ingress in order, never clear outgoing bytes. */
        if(app->control_sink.resume){
            app->busy=1;app->control_sink.resume(app->control_sink.context,generation,0);app->busy=0;
        }
    }
    if(revision!=app->map_input.view.revision)publish(app,SV_PRESENT_MAP,now(app),0,1);
    return result;
}
SvResult sv_app_execute_map(SvApp *app,uint64_t generation)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    uint64_t revision=app->map_input.view.revision;
    result=pump_map(app);
    if(revision!=app->map_input.view.revision)publish(app,SV_PRESENT_MAP,now(app),0,0);
    return result==SV_BUSY||result==SV_BACKPRESSURE?SV_WAITING:result;
}
bool sv_app_map_direct(const SvApp *app,int x,int y,SvMapCell *out)
{ return app && app->view.active && sv_session_map_direct(app->session,x,y,out); }
SvMapEffects *sv_app_map_effects(SvApp *app)
{ return app && app->view.active?sv_session_map_effects(app->session):NULL; }
SvResult sv_app_tick_map(SvApp *app,uint64_t generation,uint64_t time_ms)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    SvMapEffects *effects=sv_session_map_effects(app->session);
    if(!effects)return SV_INVALID;
    uint64_t before=sv_map_effects_revision(effects);
    result=sv_map_effects_tick(effects,generation,time_ms);
    if(before!=sv_map_effects_revision(effects))publish(app,SV_PRESENT_MAP_EFFECT,now(app),0,0);
    return result;
}
SvResult sv_app_map_hover(SvApp *app,uint64_t generation,int x,int y,bool visible)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    SvMap *map=(SvMap *)sv_session_map(app->session);
    if(!map)return SV_INVALID;
    SvMapIndicator before=sv_map_indicator(map,SV_MAP_HOVER);
    if(before.visible==visible && (!visible || (before.x==x && before.y==y)))return SV_OK;
    if(!sv_map_set_indicator(map,generation,SV_MAP_HOVER,x,y,visible))return SV_INVALID;
    publish(app,SV_PRESENT_MAP,now(app),0,0);return SV_OK;
}
SvResult sv_app_take_map_aux(SvApp *app,uint64_t generation,SvMapUpdate *out)
{
    SvResult result=accepts(app,generation);
    return result==SV_OK?sv_session_take_map_aux(app->session,out):result;
}
SvResult sv_app_set_character_setup(SvApp *app, uint64_t generation,
                                    const SvContactSetup *setup)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    result = sv_session_set_character_setup(app->session, setup);
    if (result == SV_OK) publish(app, SV_PRESENT_CONTROL, now(app), 0, 0);
    return result;
}
const SvContactSetup *sv_app_character_setup(const SvApp *app, uint64_t generation)
{
    return app && app->view.active && app->view.generation == generation ?
        sv_session_character_setup(app->session) : NULL;
}
SvResult sv_app_set_identity_name(SvApp *app, uint64_t generation, const char *name)
{
    SvResult result = accepts(app, generation);
    return result == SV_OK ? sv_session_set_identity_name(app->session, name) : result;
}
SvResult sv_app_execute_redraw(SvApp *app, uint64_t generation)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (!app->command_pending || app->command.command != 18) return SV_WAITING;
    result = sv_protocol_redraw(app->protocol);
    if (result != SV_OK) return result;
    app->command_pending = false;
    app->command = (SvCommand){0};
    app->view.status = sv_session_status(app->session);
    app->view.messages = sv_session_messages(app->session);
    app->view.identity = sv_session_identity(app->session);
    app->view.title = sv_session_title(app->session);
    app->view.movement = sv_session_movement(app->session);
    app->view.inventory_revision = sv_session_inventory_revision(app->session);
    if (app->view.identity.available) app->view.identity.generation = generation;
    ++app->view.redraw_revision;
    publish(app, SV_PRESENT_REDRAW, now(app), app->view.redraw_revision, 0);
    if (app->control_sink.submit) {
        app->busy = 1;
        bool submitted = app->control_sink.submit(app->control_sink.context, sv_app_view(app), false);
        app->busy = 0;
        if (!submitted) app->view.executor_failed = 1;
    }
    return SV_OK;
}
static SvResult accepts(const SvApp *app, uint64_t generation)
{
    if (app->busy) return SV_BUSY;
    if (generation != app->view.generation) return SV_STALE;
    if (!app->view.active) return SV_CLOSED;
    return SV_OK;
}
SvResult sv_app_keymap_preferences(SvApp *app, const SvPreferences *preferences,
                                   size_t *cursor, bool rebuild)
{
    if (app->busy) return SV_BUSY;
    if (!preferences || !cursor) return SV_INVALID;
    sv_keymap_preferences(&app->keymap, preferences, cursor);
    if (rebuild) sv_keymap_rebuild(&app->keymap);
    return SV_OK;
}
SvResult sv_app_set_master_commands(SvApp *app, uint64_t generation, bool enabled)
{
    SvResult result = accepts(app, generation);
    if (result == SV_OK) app->master_commands = enabled;
    return result;
}
SvResult sv_app_take_command(SvApp *app, uint64_t generation, SvCommand *command)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (!command) return SV_INVALID;
    if (app->command_pending && app->command.command == 18) {
        result = sv_app_execute_redraw(app, generation);
        return result == SV_OK ? SV_WAITING : result;
    }
    if (!app->command_pending) return SV_WAITING;
    *command = app->command;
    app->command_pending = false;
    return SV_OK;
}
SvResult sv_app_begin_quantity(SvApp *app, uint64_t generation,
                               int32_t predef, int32_t maximum, bool all_shortcut)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (app->quantity.active || app->quantity.completed || app->command_pending || app->view.paused ||
        app->view.request.pending || app->view.context != SV_CONTEXT_GAME ||
        app->view.temporary.store_open || app->view.temporary.document_open) return SV_BUSY;
    sv_quantity_begin(&app->quantity, predef, maximum, all_shortcut);
    app->keymap.prefix = 0;
    app->input.context = app->view.context = SV_CONTEXT_QUANTITY;
    return SV_OK;
}
SvQuantity sv_app_quantity_view(const SvApp *app, uint64_t generation)
{
    return app->view.active && app->view.generation == generation ?
        app->quantity : (SvQuantity){0};
}
SvResult sv_app_quantity_text(SvApp *app, uint64_t generation, const char *text)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (!text) return SV_INVALID;
    if (!app->quantity.active || app->view.paused || app->view.request.pending) return SV_BUSY;
    SvTextResult inserted = sv_quantity_text(&app->quantity, text);
    return inserted == SV_TEXT_OK ? SV_OK :
        inserted == SV_TEXT_TRUNCATED ? SV_INPUT_OVERFLOW : SV_INVALID;
}
SvResult sv_app_quantity_edit(SvApp *app, uint64_t generation, SvEditKey key)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (!app->quantity.active || app->view.paused || app->view.request.pending) return SV_BUSY;
    sv_quantity_edit(&app->quantity, key);
    return SV_OK;
}
SvResult sv_app_take_quantity(SvApp *app, uint64_t generation, int32_t *value)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (!value) return SV_INVALID;
    if (app->view.request.pending) return SV_BUSY;
    if (!sv_quantity_take(&app->quantity, value)) return SV_WAITING;
    app->input.context = app->view.context = SV_CONTEXT_GAME;
    return SV_OK;
}
SvResult sv_app_notice(SvApp *app,uint64_t generation,const char *notice)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(!notice||strlen(notice)>=sizeof(app->view.notice))return SV_INVALID;
    memcpy(app->view.notice,notice,strlen(notice)+1);
    publish(app,SV_PRESENT_MESSAGE,now(app),0,0);return SV_OK;
}
SvResult sv_app_set_reporting_audio(SvApp *app, uint64_t generation,
                                    const SvSettingsAudioSnapshot *audio)
{
    SvResult result = accepts(app, generation);
    return result == SV_OK ? sv_protocol_set_reporting_audio(app->protocol, audio) : result;
}
SvResult sv_app_send_font(SvApp *app, uint64_t generation)
{
    SvResult result = accepts(app, generation);
    return result == SV_OK ? sv_protocol_send_font(app->protocol) : result;
}
SvResult sv_app_receive(SvApp *app, uint64_t generation, const void *bytes, size_t size)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    result = sv_protocol_receive(app->protocol, bytes, size);
    if (result == SV_INPUT_OVERFLOW) fail_session(app, result);
    return result;
}
SvResult sv_app_receive_owned(SvApp *app, SvOwnedBytes *input)
{
    if (!input || !input->release) return SV_INVALID;
    SvResult result = sv_app_receive(app, input->generation, input->bytes, input->size);
    if (result != SV_BACKPRESSURE && result != SV_BUSY) {
        app->busy = 1;
        input->release(input->owner);
        *input = (SvOwnedBytes){0};
        app->busy = 0;
    }
    return result;
}
size_t sv_app_receive_capacity(const SvApp *app)
{
    return app->view.active ? sv_protocol_capacity(app->protocol) : 0;
}
static SvResult deliver_reply(SvApp *app, SvKeyReply reply)
{
    SvResult result = sv_protocol_key_reply(app->protocol, reply.id, reply.key);
    if (result != SV_OK) {
        if (result != SV_BACKPRESSURE) fail_session(app, result);
        return result;
    }
    return sv_session_complete_request(app->session, reply.sequence);
}
static SvResult refresh_request(SvApp *app)
{
    SvKeyReply reply;
    app->view.request = sv_session_request(app->session);
    if(app->view.request.pending&&app->view.request.aborted&&app->view.request.kind!=SV_REQUEST_KEY) {
        /* Server abort has already invalidated its request_id. Never turn an
         * aborted number/confirmation into a synthetic gameplay answer. */
        SvResult cleared=sv_session_complete_request(app->session,app->view.request.sequence);
        if(cleared!=SV_OK)return cleared;
        app->view.request=sv_session_request(app->session);
    }
    sv_server_input_sync(&app->server_input,app->view.request);
    app->view.request_draft=sv_server_input_view(&app->server_input);
    SvResult result = sv_input_sync(&app->input, app->view.request, &reply);
    if (result == SV_OK) {
        result = deliver_reply(app, reply);
        if (result != SV_OK) return result;
        app->view.request = sv_session_request(app->session);
        (void)sv_input_sync(&app->input, app->view.request, &reply);
    } else if (result != SV_WAITING) return result;
    app->view.context = app->input.context;
    map_context(app);
    return SV_OK;
}
SvResult sv_app_key(SvApp *app, uint64_t generation, uint64_t sequence, unsigned char key)
{
    uint64_t started = now(app);
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (app->view.paused) return SV_BUSY;
    if(app->view.request.kind!=SV_REQUEST_KEY) {
        if(!app->view.request.pending||sequence!=app->view.request.sequence)return SV_STALE;
        result=sv_server_input_key(&app->server_input,app->view.request,key);
        if(result!=SV_OK)return result;
        if(app->server_input.reply_ready) {
            result=sv_protocol_request_reply(app->protocol,&app->server_input.reply);
            if(result!=SV_OK)return result;
            result=sv_session_complete_request(app->session,sequence);
            if(result!=SV_OK)return result;
        }
        result=refresh_request(app);
        if(result==SV_OK)publish(app,SV_PRESENT_INPUT,started,sequence,1);
        return result;
    }
    SvKeyReply reply;
    result = sv_input_key(&app->input, sv_session_request(app->session), sequence, key, &reply);
    if (result != SV_OK) return result;
    result = deliver_reply(app, reply);
    if (result == SV_OK) result = refresh_request(app);
    if (result == SV_OK) publish(app, SV_PRESENT_INPUT, started, sequence, !reply.cancelled);
    return result;
}
static SvResult request_edit_result(SvApp *app,uint64_t sequence,SvResult result)
{
    if(result!=SV_OK)return result;
    if(app->server_input.reply_ready) {
        result=sv_protocol_request_reply(app->protocol,&app->server_input.reply);
        if(result!=SV_OK)return result;
        result=sv_session_complete_request(app->session,sequence);
        if(result!=SV_OK)return result;
    }
    result=refresh_request(app);
    if(result==SV_OK)publish(app,SV_PRESENT_INPUT,now(app),sequence,1);
    return result;
}
SvResult sv_app_request_text(SvApp *app,uint64_t generation,uint64_t sequence,const char *text)
{
    SvResult r=accepts(app,generation);if(r!=SV_OK)return r;
    if(app->view.paused)return SV_BUSY;
    if(!app->view.request.pending||app->view.request.sequence!=sequence)return SV_STALE;
    return request_edit_result(app,sequence,sv_server_input_text(&app->server_input,app->view.request,text));
}
SvResult sv_app_request_edit(SvApp *app,uint64_t generation,uint64_t sequence,SvEditKey key)
{
    SvResult r=accepts(app,generation);if(r!=SV_OK)return r;
    if(app->view.paused)return SV_BUSY;
    if(!app->view.request.pending||app->view.request.sequence!=sequence)return SV_STALE;
    return request_edit_result(app,sequence,sv_server_input_edit(&app->server_input,app->view.request,key));
}
SvResult sv_app_close_temporary(SvApp *app,uint64_t generation,uint64_t sequence,bool document)
{
    SvResult r=accepts(app,generation);if(r!=SV_OK)return r;
    if(app->view.paused||app->view.request.pending)return SV_BUSY;
    SvTemporarySurfaces surface=sv_session_temporary(app->session);
    if(document?(!surface.document_open||surface.document_sequence!=sequence):
        (!surface.store_open||surface.store_sequence!=sequence))return SV_STALE;
    SvServerRequestReply reply={.kind=document?SV_REQUEST_DOCUMENT_CLOSE:SV_REQUEST_STORE_LEAVE,.send=true};
    r=sv_protocol_request_reply(app->protocol,&reply);if(r!=SV_OK)return r;
    r=sv_session_close_temporary(app->session,sequence,document);
    if(r==SV_OK){app->view.temporary=sv_session_temporary(app->session);publish(app,SV_PRESENT_INPUT,now(app),sequence,1);}
    return r;
}
SvResult sv_app_raw_key(SvApp *app, uint64_t generation, unsigned char key)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (app->view.paused || app->view.context != SV_CONTEXT_GAME || app->view.request.pending ||
        app->view.temporary.store_open || app->view.temporary.document_open ||
        app->quantity.active || app->quantity.completed) return SV_BUSY;
    if (!key || key == 27 || key == '-' || key == ' ' || key == 13) return SV_INVALID;
    result = sv_protocol_raw_key(app->protocol, key);
    if (result == SV_OUTPUT_OVERFLOW) fail_session(app, result);
    return result;
}
SvResult sv_app_keepalive(SvApp *app, uint64_t generation,
                          uint64_t now_ms, uint64_t last_sent_ms)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (now_ms < last_sent_ms || now_ms - last_sent_ms < 2000 ||
        sv_protocol_output_capacity(app->protocol) != SV_PROTOCOL_CAPACITY) return SV_WAITING;
    return sv_protocol_keepalive(app->protocol);
}
SvResult sv_app_set_ping_clock(SvApp *app, SvPingClock clock)
{
    if (app->busy) return SV_BUSY;
    if (!app->view.active) return SV_CLOSED;
    return sv_protocol_set_ping_clock(app->protocol, clock);
}
SvResult sv_app_send_ping(SvApp *app, uint64_t generation)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    result = sv_protocol_send_ping(app->protocol);
    if (result == SV_OK) {
        sv_session_ping_sent(app->session);
        app->view.ping = sv_session_ping(app->session);
    }
    return result;
}
SvResult sv_app_ack_pause(SvApp *app, uint64_t generation, uint64_t sequence)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    result = sv_input_ack_pause(&app->input, sequence);
    if (result != SV_OK) return result;
    if (app->pending_pauses) {
        --app->pending_pauses;
        app->view.pause_sequence = sv_input_pause(&app->input);
    }
    app->view.paused = app->input.paused;
    publish(app, SV_PRESENT_INPUT, now(app), 0, 1);
    if (app->view.paused && app->control_sink.submit) {
        app->busy = 1;
        bool submitted = app->control_sink.submit(app->control_sink.context, sv_app_view(app), true);
        app->busy = 0;
        if (!submitted) { fail_session(app, SV_INVALID); return SV_INVALID; }
    }
    if (app->control_sink.resume) {
        app->busy = 1;
        app->control_sink.resume(app->control_sink.context, generation, sequence);
        app->busy = 0;
    }
    return SV_OK;
}
SvResult sv_app_bind_macro(SvApp *app, unsigned char trigger, unsigned char action, SvMacroKind kind)
{
    if (app->busy) return SV_BUSY;
    return sv_input_bind(&app->bindings, trigger, action, kind);
}
SvResult sv_app_bind_physical(SvApp *app, const unsigned char *bytes, size_t size,
                              unsigned char action, SvMacroKind kind)
{
    if (app->busy) return SV_BUSY;
    return sv_input_bind_physical(&app->bindings, bytes, size, action, kind);
}
/* Baseline c-cmd.c:process_command ownership, not its implementations. Both
 * sound/no-sound builds own Ctrl-C/N/U locally; RETRY_LOGIN changes the quit
 * implementation, not its classification. Later executors take these results. */
static bool local_command(const SvApp *app, unsigned char command)
{
    if (command == ']') return app->master_commands;
    if (command && strchr(" )+;.,gMLsSR<>ocBDied$wtxkK{}HjqrauzFEAfvbGmU*(lIC~|'@#?:P_pWVQ=\"%&h/!", command))
        return true;
    switch (command) {
    case 7: case 15: case 16: case 17: case 18: case 19: case 20:
    case 9: case 21: case 3: case 14:
        return true;
    default: return false;
    }
}
static SvResult physical_key(const SvApp *app,const unsigned char *bytes,size_t size,
    bool prompt,bool map_active,bool field,unsigned char *key)
{
    if(field)return sv_input_physical_field(&app->bindings,bytes,size,key);
    SvPhysicalMatch match=SV_PHYSICAL_UNMATCHED;
    SvResult result=map_active?
        sv_input_physical_match(&app->bindings,bytes,size,prompt,key,&match):
        sv_input_physical(&app->bindings,bytes,size,prompt,key);
    if(map_active&&match==SV_PHYSICAL_BLOCKED)return SV_WAITING;
    if(result==SV_WAITING&&map_active&&match==SV_PHYSICAL_UNMATCHED&&
       size>2&&bytes[0]==31&&bytes[1]=='_') {
        int direction=0;
        switch(sv_physical_symbol(bytes,size)) {
        case 0xff52:case 0xff97:direction=8;break;
        case 0xff54:case 0xff99:direction=2;break;
        case 0xff51:case 0xff96:direction=4;break;
        case 0xff53:case 0xff98:direction=6;break;
        case 0xff95:case 0xff50:direction=7;break;
        case 0xff9c:case 0xff57:direction=1;break;
        case 0xff55:case 0xff9a:direction=9;break;
        case 0xff56:case 0xff9b:direction=3;break;
        case 0xff9d:direction=5;break;
        }
        if(direction){*key=(unsigned char)('0'+direction);result=SV_OK;}
    }
    return result;
}
bool sv_app_map_entry_key(const SvApp *app,const unsigned char *bytes,size_t size)
{
    if(!app||!app->view.active||app->view.request.pending||app->view.paused||
       app->view.context!=SV_CONTEXT_GAME||app->view.temporary.store_open||
       app->view.temporary.document_open||app->view.temporary.sell_pending)return false;
    unsigned char key;
    if(physical_key(app,bytes,size,false,false,false,&key)!=SV_OK)return false;
    if(app->keymap.prefix)return true;
    SvKeymap map=app->keymap;SvCommand command;
    SvResult result=sv_keymap_key(&map,key,&command);
    return (result==SV_WAITING&&map.prefix)||
        (result==SV_OK&&(command.command=='M'||command.command=='L'));
}
SvResult sv_app_cancel_map_entry(SvApp *app,uint64_t generation)
{
    SvResult result=accepts(app,generation);
    if(result==SV_OK)app->keymap.prefix=0;
    return result;
}
static SvResult gameplay_key(SvApp *app, uint64_t generation, unsigned char key, bool map_entry_only)
{
    if (app->quantity.active) {
        sv_quantity_key(&app->quantity, key);
        return SV_OK;
    }
    if (app->quantity.completed || app->command_pending) return SV_BACKPRESSURE;
    SvKeymap before = app->keymap;
    SvCommand command;
    SvResult result = sv_keymap_key(&app->keymap, key, &command);
    if (result != SV_OK) return result;
    if (command.command == 27 || command.command == '-' || command.command == 13)
        return SV_OK;
    bool direct_redraw=key==18&&command.command==18&&!before.prefix;
    if(map_entry_only&&command.command!='M'&&command.command!='L'&&!direct_redraw)return SV_WAITING;
    if (local_command(app, command.command)) {
        if((command.command=='M'||command.command=='L')&&sv_session_overview(app->session)) {
            result=sv_app_map_action(app,generation,command.command=='M'?SV_MAP_OPEN_LOCAL:SV_MAP_LOCATE,0,0);
            if(result==SV_BACKPRESSURE||result==SV_BUSY)app->keymap=before;
            return result;
        }
        if(map_entry_only&&!direct_redraw)return SV_WAITING;
        app->command = command;
        app->command_pending = true;
        if (command.command == 18) {
            result = sv_app_execute_redraw(app, generation);
            /* The physical occurrence is owned even when output is full. */
            return result == SV_BACKPRESSURE ? SV_OK : result;
        }
        return SV_OK;
    }
    result = sv_app_raw_key(app, generation, command.command);
    if (result == SV_BACKPRESSURE) app->keymap = before;
    return result;
}
static SvResult physical_input(SvApp *app, uint64_t generation,
    const unsigned char *bytes, size_t size, bool map_entry_only, bool repeat)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    bool map_active=app->view.context==SV_CONTEXT_OVERVIEW||app->view.context==SV_CONTEXT_LOCATE;
    if(repeat&&(!map_active||app->view.paused||app->view.request.pending||
       app->quantity.active||app->quantity.completed||app->view.temporary.store_open||
       app->view.temporary.document_open||app->view.temporary.sell_pending))return SV_WAITING;
    if (app->view.paused) {
        unsigned char acknowledgement;
        result = sv_input_physical(&app->bindings, bytes, size, false, &acknowledgement);
        return result == SV_OK ? sv_app_ack_pause(app, generation,
            app->view.pause_sequence) : result;
    }
    unsigned char key;
    bool prompt = app->view.request.pending;
    bool field=(prompt&&sv_server_request_editable(app->view.request.kind))||
        (!prompt&&!app->view.temporary.store_open&&!app->view.temporary.document_open&&
         (app->quantity.active||app->quantity.completed));
    result=physical_key(app,bytes,size,prompt||map_active,map_active,field,&key);
    if (result != SV_OK) return result;
    /* inkey normalizes literals after expansion. C053 owns macro WAIT96;
     * the single-byte binding API rejects it as an action. */
    if (key == '`') key = 27;
    if (prompt) {
        /* The request owner receives exactly one resolved byte; a macro's
         * action is not matched again as a fresh trigger. */
        return sv_app_key(app, generation, app->view.request.sequence, key);
    }
    if(app->view.temporary.document_open||app->view.temporary.store_open) {
        if(key!=27&&key!='n'&&key!='N')return SV_WAITING;
        SvTemporarySurfaces surface=sv_session_temporary(app->session);
        if(surface.sell_pending && !surface.document_open) {
            result=sv_session_decline_sell(app->session,surface.store_sequence);
            if(result==SV_OK){app->view.temporary=sv_session_temporary(app->session);publish(app,SV_PRESENT_INPUT,now(app),surface.store_sequence,1);}
            return result;
        }
        return sv_app_close_temporary(app,generation,surface.document_open?
            surface.document_sequence:surface.store_sequence,surface.document_open);
    }
    if(map_active) {
        if(repeat) {
            SvMapAction action;int direction;
            if(!sv_map_interaction_key_action(&app->map_input,&app->keymap,key,&action,&direction)||
               action!=SV_MAP_DIRECTION)return SV_WAITING;
            return sv_app_map_action(app,generation,action,direction,0);
        }
        if(key==':'||key==20)
            return sv_app_notice(app,generation,key==':'?"Chat is not available yet (C028).":"Screenshot capture is not available yet (C061).");
        uint64_t revision=app->map_input.view.revision;
        bool was_overview=app->map_input.view.overview;
        result=sv_map_interaction_key(&app->map_input,sv_session_overview(app->session),
            app->protocol,sv_session_hud(app->session),sv_map_rows(sv_session_map(app->session)),&app->keymap,key);
        map_context(app);
        if(was_overview&&!app->map_input.view.overview&&app->control_sink.resume){
            app->busy=1;app->control_sink.resume(app->control_sink.context,generation,0);app->busy=0;
        }
        if(revision!=app->map_input.view.revision)publish(app,SV_PRESENT_MAP,now(app),0,1);
        return result;
    }
    return gameplay_key(app, generation, key, map_entry_only);
}
SvResult sv_app_physical(SvApp *app,uint64_t generation,const unsigned char *bytes,size_t size)
{ return physical_input(app,generation,bytes,size,false,false); }
SvResult sv_app_map_entry_physical(SvApp *app,uint64_t generation,const unsigned char *bytes,size_t size)
{ return physical_input(app,generation,bytes,size,true,false); }
SvResult sv_app_map_repeat_physical(SvApp *app,uint64_t generation,const unsigned char *bytes,size_t size)
{ return physical_input(app,generation,bytes,size,false,true); }
SvResult sv_app_accept_key(SvApp *app, uint64_t generation, uint64_t sequence, unsigned char key)
{
    uint64_t started = now(app);
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (app->view.paused) return SV_BUSY;
    if(app->view.request.kind!=SV_REQUEST_KEY)
        return sv_app_key(app,generation,sequence,key);
    result = sv_input_accept(&app->input, &app->bindings, sv_session_request(app->session), sequence, key);
    if (result == SV_OK && app->input_sequence != sequence) {
        app->input_sequence = sequence;
        app->input_started_ns = started;
    }
    if (result == SV_KEY_OVERFLOW) fail_session(app, result);
    return result;
}
SvInputStep sv_app_dispatch_input(SvApp *app, size_t budget)
{
    SvInputStep step = {0, 0, app->input.count, accepts(app, app->view.generation)};
    if (step.result != SV_OK) return step;
    app->busy = 1;
    while (step.dispatched + step.stale < budget) {
        if (app->input.count && sv_protocol_output_capacity(app->protocol) < 6) {
            step.result = SV_BACKPRESSURE; break;
        }
        SvKeyReply reply;
        SvResult result = sv_input_next(&app->input, sv_session_request(app->session), &reply);
        if (result == SV_WAITING) break;
        if (result == SV_STALE) { ++step.stale; continue; }
        if (result == SV_OK) result = deliver_reply(app, reply);
        if (result == SV_OK) result = refresh_request(app);
        if (result != SV_OK) { step.result = result; break; }
        publish(app, SV_PRESENT_INPUT, app->input_started_ns, reply.sequence, !reply.cancelled);
        app->input_sequence = app->input_started_ns = 0;
        ++step.dispatched;
    }
    step.pending = app->input.count;
    app->busy = 0;
    return step;
}
SvStep sv_app_step(SvApp *app, size_t budget)
{
    SvStep step = {0, 0, SV_OK};
    if (app->busy) { step.result = SV_BUSY; return step; }
    if (!app->view.active) { step.result = SV_CLOSED; return step; }
    if (app->command_pending && app->command.command == 18) {
        step.result = sv_app_execute_redraw(app, app->view.generation);
        if (step.result != SV_OK) return step;
    }
    app->busy = 1;
    if (app->view.request.aborted) {
        step.result = refresh_request(app);
        if (step.result != SV_OK) {
            step.pending_bytes = sv_protocol_pending(app->protocol);
            app->busy = 0;
            return step;
        }
    }
    while (step.processed < budget) {
        SvChange decoded;
        size_t before_decode=sv_protocol_pending(app->protocol);
        size_t decoded_bytes=app->pending_change_bytes;
        if(app->change_pending) { decoded=app->pending_change;step.result=SV_OK; }
        else {
            step.result = sv_protocol_next(app->protocol, &decoded);
            decoded_bytes=before_decode-sv_protocol_pending(app->protocol);
        }
        if (step.result == SV_WAITING) break;
        if (step.result == SV_BACKPRESSURE) break;
        if (step.result != SV_OK && step.result != SV_RECOVERED) {
            fail_session(app, step.result); break;
        }
        bool recovered = step.result == SV_RECOVERED;
        if(decoded.kind==SV_CHANGE_TEMPORARY && decoded.temporary.kind==SV_TEMP_PAGE &&
           !app->allow_paging)decoded.temporary.kind=SV_TEMP_NONE;
        uint64_t started = now(app); /* Complete decode, before apply/effects/UI. */
        SvSessionChange change = sv_session_apply(app->session, &decoded);
        step.result = change.result;
        if(step.result==SV_BACKPRESSURE) {
            app->pending_change=decoded;app->change_pending=true;
            app->pending_change_bytes=decoded_bytes;break;
        }
        app->change_pending=false;app->pending_change_bytes=0;
        ++step.processed;
        if (step.result != SV_OK) { fail_session(app, step.result); break; }
        if (decoded.kind == SV_CHANGE_MESSAGE && app->message_sink.deliver) {
            SvMessage message = decoded.message;
            message.sequence = change.message_occurrence;
            if (!app->message_sink.deliver(app->message_sink.context,
                                           app->view.generation, &message))
                app->view.executor_failed = 1; /* Optional file effect, keep playing. */
        }
        if (decoded.kind == SV_CHANGE_CONFIRM) {
            step.result = sv_input_confirm(&app->input, decoded.confirmed_command);
            if (step.result == SV_EVENT_OVERFLOW) { fail_session(app, step.result); break; }
            step.result = SV_OK; /* Unowned confirms are discarded, as before macro wait. */
        }
        if (decoded.kind == SV_CHANGE_NOOP ||
            (decoded.kind==SV_CHANGE_TEMPORARY && decoded.temporary.kind==SV_TEMP_NONE)) continue;
        if (decoded.kind == SV_CHANGE_PAUSE) {
            if (app->view.paused) {
                if (app->pending_pauses == 31) {
                    fail_session(app, SV_EVENT_OVERFLOW); step.result = SV_EVENT_OVERFLOW; break;
                }
                ++app->pending_pauses;
            } else app->view.pause_sequence = sv_input_pause(&app->input);
            app->view.paused = app->input.paused;
            /* Pending command/prefix bytes are old keystrokes; keep the active
             * server request and quantity interaction, including its draft. */
            app->command_pending = false;
            app->command = (SvCommand){0};
            app->keymap.prefix = 0;
        } else if (decoded.kind == SV_CHANGE_FLUSH) {
            ++app->view.flush_sequence;
            app->view.flush_due_ms = sv_flush_request(&app->flush);
        }
        step.result = refresh_request(app);
        if (step.result != SV_OK) break;
        app->view.status = change.status.after;
        app->view.hud = sv_session_hud(app->session);
        app->view.hud.generation = app->view.generation;
        app->view.messages = sv_session_messages(app->session);
        app->view.ping = sv_session_ping(app->session);
        app->view.identity = sv_session_identity(app->session);
        app->view.title = sv_session_title(app->session);
        app->view.movement = sv_session_movement(app->session);
        app->view.inventory_revision = sv_session_inventory_revision(app->session);
        app->view.temporary_data = sv_session_temporary_data(app->session);
        app->view.temporary=sv_session_temporary(app->session);
        if(decoded.kind==SV_CHANGE_MESSAGE)
            sv_map_interaction_message(&app->map_input,decoded.message.bytes,decoded.message.length);
        SvResult map_result=pump_map(app);
        if(map_result!=SV_OK&&map_result!=SV_WAITING&&map_result!=SV_BUSY&&map_result!=SV_BACKPRESSURE){
            fail_session(app,map_result);step.result=map_result;break;
        }
        if (app->view.identity.available) app->view.identity.generation = app->view.generation;
        SvControlState controls = sv_session_controls(app->session);
        memcpy(app->view.server_flags, controls.server_flags, sizeof(controls.server_flags));
        SvAlertEffects effects = sv_alerts_evaluate(change.status, app->options, app->attention);
        if (!sv_alerts_deliver(app->sink, effects)) app->view.executor_failed = 1;
        SvPresentationOrigin origin = decoded.kind == SV_CHANGE_MAP || decoded.kind==SV_CHANGE_OVERVIEW ? SV_PRESENT_MAP :
            decoded.kind == SV_CHANGE_RENDERING ? SV_PRESENT_MAP_EFFECT :
            decoded.kind == SV_CHANGE_HUD ? SV_PRESENT_HUD :
            decoded.kind == SV_CHANGE_HP ? SV_PRESENT_HP :
            decoded.kind == SV_CHANGE_IDENTITY ? SV_PRESENT_IDENTITY :
            decoded.kind == SV_CHANGE_MESSAGE || change.message_occurrence ? SV_PRESENT_MESSAGE :
            decoded.kind == SV_CHANGE_PING ? SV_PRESENT_PING :
            decoded.kind == SV_CHANGE_KEY_REQUEST || decoded.kind == SV_CHANGE_REQUEST_ABORT ?
                SV_PRESENT_REQUEST : SV_PRESENT_CONTROL;
        publish(app, origin, started,
            change.message_occurrence, change.message_chat);
        if ((decoded.kind == SV_CHANGE_PAUSE || decoded.kind == SV_CHANGE_FLUSH) &&
            app->control_sink.submit && !app->control_sink.submit(
                app->control_sink.context, sv_app_view(app), decoded.kind == SV_CHANGE_PAUSE)) {
            fail_session(app, SV_INVALID); step.result = SV_INVALID; break;
        }
        if (recovered) { step.result = SV_RECOVERED; break; }
    }
    step.pending_bytes = app->protocol ? sv_protocol_pending(app->protocol)+app->pending_change_bytes : 0;
    app->busy = 0;
    return step;
}
SvOutput sv_app_take_output(SvApp *app, uint64_t generation, void *bytes, size_t capacity)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return (SvOutput){result, 0};
    return sv_protocol_output(app->protocol, bytes, capacity);
}

SvResult sv_app_take_message(SvApp *app, uint64_t generation, SvMessage *message)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    return sv_session_take_message(app->session, message);
}
SvResult sv_app_begin_confirmation(SvApp *app, uint64_t generation, uint64_t *owner)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    return sv_input_begin_confirmation(&app->input, owner);
}
SvResult sv_app_take_confirmation(SvApp *app, uint64_t generation,
                                  uint64_t owner, unsigned char *command)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    return sv_input_take_confirmation(&app->input, owner, command);
}
SvResult sv_app_end_confirmation(SvApp *app, uint64_t generation, uint64_t owner)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    return sv_input_end_confirmation(&app->input, owner);
}

int sv_app_run(SvApp *app, int (*run)(SvApp *, void *), void *context,
               void (*fallback)(void *), void *fallback_context)
{
    if (app->busy || !run || app->operation_depth == 8) {
        if (app->operation) app->operation->failed = 1;
        return 0;
    }
    SvAppOperation operation = {app->operation, fallback, fallback_context, 0};
    app->operation = &operation;
    ++app->operation_depth;
    int success = run(app, context) && !operation.failed;
    --app->operation_depth;
    app->operation = operation.parent;
    if (!success && app->operation) app->operation->failed = 1;
    return success;
}
SvResult sv_app_terminal_fallback(SvApp *app)
{
    int busy = app->busy;
    app->busy = 1;
    for (SvAppOperation *operation = app->operation; operation;
         operation = operation->parent) {
        if (operation->fallback) operation->fallback(operation->fallback_context);
    }
    app->busy = busy;
    return SV_INVALID; /* No terminal adapter is linked or permitted. */
}

SvResult sv_app_take_status_effect(SvApp *app, uint64_t generation, SvStatusEffect *effect)
{
    if (!app || !effect) return SV_INVALID;
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    result = sv_session_take_status_effect(app->session, effect);
    if (result == SV_OK) effect->generation = generation;
    return result;
}
