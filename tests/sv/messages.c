#include "app.h"
#include "files/message-sinks.h"
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ui/message-text.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const int version[6] = {4,7,0,2,0,2};
static void malformed_field_closes_without_publication(void)
{
    unsigned char bytes[263];
    memset(bytes, 'x', sizeof(bytes));
    bytes[0] = 46;
    bytes[257] = 0;
    memcpy(bytes + 258, (unsigned char[]){24,0,100,0,75}, 5);
    SvApp *app = sv_app_create((SvAlertSink){0});
    assert(sv_app_open(app, version) == SV_OK);
    assert(sv_app_receive(app, sv_app_view(app).generation, bytes, sizeof(bytes)) == SV_OK);
    assert(sv_app_step(app, 16).result == SV_DECODE_ERROR);
    SvAppView view = sv_app_view(app);
    assert(!view.active && !view.messages.count && !view.status.revision);
    assert(sv_app_destroy(app) == SV_OK);
}
static void fragmented_fields_keep_bytes_and_adjacent_hp(void)
{
    const size_t lengths[] = {0, 1, 254, 255};
    for (int layout = 0; layout < 2; ++layout) {
        int selected[6] = {4,7,0,2,0,layout + 1};
        for (size_t c = 0; c < sizeof(lengths) / sizeof(lengths[0]); ++c) {
            size_t length = lengths[c], packet = length + 2;
            unsigned char bytes[263] = {46};
            for (size_t i = 0; i < length; ++i) bytes[i + 1] = (unsigned char)(i % 255 + 1);
            bytes[length + 1] = 0;
            memcpy(bytes + packet, (unsigned char[]){24,0,100,0,75,1}, layout ? 6 : 5);
            for (size_t split = 0; split <= packet; ++split) {
                SvApp *app = sv_app_create((SvAlertSink){0});
                SvMessage event;
                assert(sv_app_open(app, selected) == SV_OK);
                uint64_t gen = sv_app_view(app).generation;
                assert(sv_app_receive(app, gen, bytes, split) == SV_OK);
                assert(sv_app_step(app, 16).processed == (split == packet ? 1 : 0));
                if (split < packet) {
                    assert(sv_app_take_message(app, gen, &event) == SV_WAITING);
                    assert(!sv_app_view(app).messages.count);
                    assert(sv_app_step(app, 16).processed == 0);
                }
                assert(sv_app_receive(app, gen, bytes + split, packet - split + (layout ? 6 : 5)) == SV_OK);
                sv_app_step(app, 16);
                assert(sv_app_take_message(app, gen, &event) == SV_OK);
                assert(event.sequence == 1 && event.length == length);
                assert(!memcmp(event.bytes, bytes + 1, length + 1));
                assert(sv_app_take_message(app, gen, &event) == SV_WAITING);
                SvAppView view = sv_app_view(app);
                assert(view.status.revision == 1 && view.status.current == 75);
                assert(view.status.drain == layout);
                assert(sv_app_destroy(app) == SV_OK);
            }
        }
    }
}
static void bounded_delivery_and_session_release(void)
{
    const unsigned char packet[] = {46,'x',0};
    SvApp *app = sv_app_create((SvAlertSink){0});
    SvMessage message;
    assert(sv_app_open(app, version) == SV_OK);
    uint64_t gen = sv_app_view(app).generation;
    for (size_t i = 0; i < SV_MESSAGE_PENDING; ++i) {
        assert(sv_app_receive(app, gen, packet, sizeof(packet)) == SV_OK);
        assert(sv_app_step(app, 1).result == SV_OK);
    }
    /* Reconstructed read views never consume required events, including those
     * older than the bounded live feed. */
    SvAppView snapshot = sv_app_view(app);
    assert(snapshot.messages.count == SV_MESSAGE_LINES);
    for (size_t i = 0; i < SV_MESSAGE_PENDING; ++i) {
        assert(sv_app_take_message(app, gen, &message) == SV_OK);
        assert(message.sequence == i + 1);
    }
    assert(sv_app_take_message(app, gen, &message) == SV_WAITING);
    assert(snapshot.messages.lines[0].sequence == SV_MESSAGE_PENDING - SV_MESSAGE_LINES + 1);
    for (size_t i = 0; i <= SV_MESSAGE_PENDING; ++i) {
        assert(sv_app_receive(app, gen, packet, sizeof(packet)) == SV_OK);
        SvStep step = sv_app_step(app, 1);
        assert(step.result == (i == SV_MESSAGE_PENDING ? SV_EVENT_OVERFLOW : SV_OK));
    }
    assert(!sv_app_view(app).active && sv_app_view(app).reason == SV_EVENT_OVERFLOW);
    assert(sv_app_take_message(app, gen, &message) == SV_CLOSED);
    assert(sv_app_open(app, version) == SV_OK);
    assert(sv_app_take_message(app, gen, &message) == SV_STALE);
    gen = sv_app_view(app).generation;
    assert(!sv_app_view(app).messages.count);
    assert(sv_app_take_message(app, gen, &message) == SV_WAITING);
    assert(sv_app_receive(app, gen, packet, sizeof(packet)) == SV_OK);
    sv_app_step(app, 1);
    assert(sv_app_close(app) == SV_OK); /* Pending events canceled with their session. */
    assert(sv_app_open(app, version) == SV_OK);
    assert(sv_app_take_message(app, sv_app_view(app).generation, &message) == SV_WAITING);
    assert(sv_app_destroy(app) == SV_OK);
}
static int count_alert(void *context, SvAlert alert)
{
    (void)alert;
    ++*(unsigned *)context;
    return 1;
}
static void messages_do_not_repeat_hp_effects(void)
{
    unsigned alerts = 0;
    const unsigned char bytes[] = {24,0,100,0,10,0,46,'x',0,46,'x',0};
    SvApp *app = sv_app_create((SvAlertSink){&alerts, count_alert});
    assert(sv_app_open(app, version) == SV_OK);
    assert(sv_app_set_alerts(app, (SvAlertOptions){.low_hp = 1}, (SvAttention){0}) == SV_OK);
    assert(sv_app_receive(app, sv_app_view(app).generation, bytes, sizeof(bytes)) == SV_OK);
    assert(sv_app_step(app, 16).processed == 3);
    assert(alerts == 2 && sv_app_view(app).messages.count == 2);
    assert(sv_app_destroy(app) == SV_OK);
}

static size_t read_file(const char *name, char *out, size_t capacity)
{
    FILE *file = fopen(name, "r"); assert(file);
    size_t size = fread(out, 1, capacity - 1, file);
    assert(!ferror(file) && !fclose(file));
    out[size] = 0;
    return size;
}
static void receive_text(SvApp *app, const char *text)
{
    unsigned char packet[SV_MESSAGE_BYTES + 1] = {46};
    size_t size = strlen(text) + 1;
    assert(size <= SV_MESSAGE_BYTES);
    memcpy(packet + 1, text, size);
    assert(sv_app_receive(app, sv_app_view(app).generation, packet, size + 1) == SV_OK);
    assert(sv_app_step(app, 1).result == SV_OK);
}
static void file_notice(void *context, SvMessageFileFailure kind)
{
    unsigned *notices = context;
    ++notices[kind];
}
typedef struct {
    unsigned calls, notices;
    uint64_t sequence;
    bool ambience_only, reject;
    SvApp *app;
} IdleResult;
static bool delivered_idle(void *context,uint64_t generation,uint64_t sequence,int idle,bool *music)
{
    IdleResult *result=context;assert(generation && sequence && idle==1);
    ++result->calls;result->sequence=sequence;*music=!result->ambience_only;return !result->reject;
}

static uint64_t reaction_time(void *context)
{ (void)context;return 0; }
static void observe_reaction_notice(void *context,SvPresentationEvent event)
{
    IdleResult *result=context;
    if(event.origin!=SV_PRESENT_MESSAGE)return;
    SvAppView view=sv_app_view(result->app);
    assert(!view.idle_audio_pending && view.idle_audio_sequence==result->sequence);
    ++result->notices;
}

/* C016 production ingress: history owns delivery acknowledgement, while the
 * file sink receives raw note bytes and post-policy clone text independently. */
static void continuous_history_delivery(void)
{
    char root[]="/tmp/sv-message-consumer-XXXXXX",notes[1024],clone[1024],data[4096];
    assert(mkdtemp(root));
    snprintf(notes,sizeof(notes),"%s/user/notes-Note.txt",root);
    snprintf(clone,sizeof(clone),"%s/user/stdout.txt",root);
    SvMessageHistory *history=sv_message_history_create();assert(history);
    SvApp *app=sv_app_create((SvAlertSink){0});assert(app);
    FILE *console=tmpfile();assert(console);
    SvMessageFiles files;
    assert(sv_message_files_begin(&files,root,"Note",console,NULL,NULL));
    assert(sv_app_open(app,version)==SV_OK);
    uint64_t generation=sv_app_view(app).generation;
    assert(sv_app_set_message_sink(app,sv_message_files_sink(&files))==SV_OK);
    assert(sv_app_set_message_history(app,history)==SV_OK);
    SvSettingsOptions options;sv_settings_options_defaults(&options);
    assert(sv_settings_option_set(&options,"clone_to_file",true));
    assert(sv_app_message_options(app,&options,"Other")==SV_OK);
    assert(sv_app_set_identity_name(app,generation,"Note II")==SV_OK);
    receive_text(app,"\377w[x] Note from body");
    read_file(notes,data,sizeof(data));assert(strstr(data,"] body\n"));
    assert(read_file(clone,data,sizeof(data))==strlen("[x] Note from body\n"));
    assert(!strcmp(data,"[x] Note from body\n"));
    SvHistoryMessage row;
    assert(sv_message_history_read(history,SV_MESSAGES_ALL,0,&row)==SV_OK);
    assert(strstr((char *)row.message.bytes,"\377RNote\377w from body"));
    assert(sv_app_view(app).message_audio_pending); /* C055 paging absent. */
    /* A local print cannot continue or terminate Receive_message's note chain. */
    const unsigned char local[]="\377w  local";
    size_t note_size=read_file(notes,data,sizeof(data));
    assert(sv_app_local_message(app,generation,local,sizeof(local)-1)==SV_OK);
    assert(read_file(notes,data,sizeof(data))==note_size);
    receive_text(app,"\377w  network continuation");
    read_file(notes,data,sizeof(data));assert(strstr(data,"]   network continuation\n"));
    for(unsigned i=0;i<SV_MESSAGE_PENDING*2+3;++i)receive_text(app,"repeat");
    assert(sv_message_history_count(history,SV_MESSAGES_ALL)==SV_MESSAGE_PENDING*2+6);
    SvMessage pending;assert(sv_app_take_message(app,generation,&pending)==SV_WAITING);
    size_t clone_size=read_file(clone,data,sizeof(data));
    uint64_t revision=sv_message_history_revision(history);
    for(unsigned i=0;i<3;++i) {
        SvMessageCache cache={0};sv_messages_prepare(&cache,generation,sv_app_view(app).messages);
        assert(sv_app_step(app,8).processed==0);
        assert(sv_message_history_read(history,SV_MESSAGES_ALL,0,&row)==SV_OK);
    }
    assert(read_file(clone,data,sizeof(data))==clone_size);
    assert(sv_message_history_revision(history)==revision);
    /* Every martyr input, including repeated values, reaches the same ingress. */
    const unsigned char status[]={136,3,136,3,138,1};
    assert(sv_app_receive(app,generation,status,sizeof(status))==SV_OK);
    assert(sv_app_step(app,8).processed==3);
    assert(sv_message_history_read(history,SV_MESSAGES_ALL,0,&row)==SV_OK);
    assert(!strcmp((char *)row.message.bytes,"martyr 3"));
    assert(sv_message_history_count(history,SV_MESSAGES_ALL)==SV_MESSAGE_PENDING*2+8);
    assert(sv_app_view(app).idle_audio_pending);
    assert(sv_app_open(app,version)==SV_OK);
    generation=sv_app_view(app).generation;
    assert(!sv_app_view(app).message_audio_pending && !sv_app_view(app).idle_audio_pending);
    assert(!sv_app_view(app).message_page_sequence && !sv_app_view(app).idle_audio_sequence);
    assert(sv_app_message_options(app,&options,"Note")==SV_OK);
    assert(sv_message_history_read(history,SV_MESSAGES_ALL,2,&row)==SV_OK);
    assert(!strcmp((char *)row.message.bytes,"repeat"));
    assert(read_file(clone,data,sizeof(data))>clone_size); /* Exactly two martyr prints. */
    note_size=read_file(notes,data,sizeof(data));
    receive_text(app,"\377w  new session is not continuation");
    assert(read_file(notes,data,sizeof(data))==note_size);
    /* Successful idle delivery acknowledges its actual FIFO occurrence only. */
    IdleResult idle={.app=app};
    assert(sv_app_observe(app,(SvPresentationObserver){&idle,reaction_time,observe_reaction_notice})==SV_OK);
    assert(sv_app_set_message_reactions(app,(SvMessageReactions){.context=&idle,.idle=delivered_idle})==SV_OK);
    const unsigned char idle_packet[]={138,1};
    assert(sv_app_receive(app,generation,idle_packet,sizeof(idle_packet))==SV_OK);
    assert(sv_app_step(app,1).processed==1);
    SvStatusEffect status_effect;
    assert(idle.calls==1 && idle.sequence==1 && !sv_app_view(app).idle_audio_pending);
    assert(sv_app_take_status_effect(app,generation,&status_effect)==SV_WAITING);
    assert(sv_message_history_read(history,SV_MESSAGES_ALL,0,&row)==SV_OK);
    assert(strstr((char *)row.message.bytes,"Auto-muted music and ambience"));
    assert(idle.notices==1); /* Flags/sequence must be current during local publish. */
    idle.ambience_only=true;
    assert(sv_app_receive(app,generation,idle_packet,sizeof(idle_packet))==SV_OK);
    assert(sv_app_step(app,1).processed==1);
    assert(idle.calls==2 && idle.sequence==2 && idle.notices==2);
    assert(sv_message_history_read(history,SV_MESSAGES_ALL,0,&row)==SV_OK);
    assert(!strcmp((char *)row.message.bytes,
        "Auto-muted ambience due to being idle ('mute_when_idle')."));
    assert(sv_app_take_status_effect(app,generation,&status_effect)==SV_WAITING);
    size_t before_rejected=sv_message_history_count(history,SV_MESSAGES_ALL);
    idle.reject=true;
    assert(sv_app_receive(app,generation,idle_packet,sizeof(idle_packet))==SV_OK);
    assert(sv_app_step(app,1).processed==1);
    assert(idle.calls==3 && idle.sequence==3 && idle.notices==2);
    assert(sv_app_view(app).idle_audio_pending && sv_app_view(app).idle_audio_sequence==3);
    assert(sv_message_history_count(history,SV_MESSAGES_ALL)==before_rejected);
    assert(sv_app_take_status_effect(app,generation,&status_effect)==SV_OK);
    assert(status_effect.kind==SV_STATUS_IDLE_EFFECT && status_effect.sequence==3);
    assert(sv_app_take_status_effect(app,generation,&status_effect)==SV_WAITING);
    assert(sv_app_observe(app,(SvPresentationObserver){0})==SV_OK);
    /* Existing bounded FIFO preserves a preceding body occurrence on idle ack. */
    SvSession *model=sv_session_create();assert(model);
    SvChange body={.kind=SV_CHANGE_HUD,.hud={.field=SV_HUD_DEMOGRAPHICS}};
    strcpy(body.hud.values.demographics.body,"wolf");
    SvSessionChange body_applied=sv_session_apply(model,&body);
    assert(body_applied.result==SV_OK && body_applied.status_occurrence==1);
    SvChange idle_change={.kind=SV_CHANGE_HUD,.hud={.field=SV_HUD_IDLE}};
    idle_change.hud.values.idle=1;
    SvSessionChange idle_applied=sv_session_apply(model,&idle_change);
    assert(idle_applied.result==SV_OK && idle_applied.status_occurrence==2);
    assert(sv_session_ack_status_effect(model,2)==SV_OK);
    assert(sv_session_ack_status_effect(model,2)==SV_STALE);
    assert(sv_session_take_status_effect(model,&status_effect)==SV_OK);
    assert(status_effect.sequence==1 && status_effect.kind==SV_STATUS_BODY_EFFECT);
    assert(!strcmp(status_effect.body,"wolf"));
    assert(sv_session_take_status_effect(model,&status_effect)==SV_WAITING);
    sv_session_destroy(model);
    /* File-load bytes use the real local ingress, leaving other recipients'
     * ordered effects and executable action queue intact. */
    char prf_path[1024];snprintf(prf_path,sizeof(prf_path),"%s/user/messages.prf",root);
    FILE *prf=fopen(prf_path,"w");assert(prf);
    assert(fputs("#:{rLoaded{{literal\n!:\\e\nY:clone_to_file\n#:{+Chat\n",prf)>=0 && !fclose(prf));
    SvPreferences *preferences=sv_preferences_create(root,root,&options);assert(preferences);
    SvPreferenceContext context=sv_preferences_default_context();context.generation=generation;
    assert(sv_preferences_load(preferences,SV_OPTION_SHARED,"messages.prf",SV_PREF_EXPLICIT,&context).status==SV_PREF_CLEAN);
    size_t effects=sv_preferences_effect_count(preferences),queue_size=0;
    assert(effects==4 && sv_preferences_queue(preferences,&queue_size) && queue_size);
    for(size_t i=0;i<effects;++i) {
        const SvPreferenceEffect *effect=sv_preferences_effect(preferences,i);
        if(effect->kind==SV_PREF_MESSAGE)
            assert(sv_app_local_message(app,generation,effect->bytes,effect->size)==SV_OK);
    }
    size_t after_queue=0;
    assert(sv_preferences_effect_count(preferences)==effects);
    assert(sv_preferences_queue(preferences,&after_queue) && after_queue==queue_size);
    assert(sv_message_history_read(history,SV_MESSAGES_CHAT,0,&row)==SV_OK);
    assert(row.message.local && !strcmp((char *)row.message.bytes,"Chat"));
    assert(sv_message_history_read(history,SV_MESSAGES_ALL,1,&row)==SV_OK);
    assert(!strcmp((char *)row.message.bytes,"\377rLoaded{literal"));
    sv_preferences_destroy(preferences);assert(!unlink(prf_path));
    /* Topline choices affect only brief presentation, never retained sources. */
    assert(sv_app_local_message(app,generation,(const unsigned char *)"first",5)==SV_OK);
    assert(sv_app_view(app).message_topline_visible);
    assert(sv_app_local_message(app,generation,(const unsigned char *)"\377\377later",7)==SV_OK);
    assert(!strcmp((char *)sv_app_view(app).message_topline.bytes,"first"));
    assert(sv_settings_option_set(&options,"keep_topline",true));
    assert(sv_app_message_options(app,&options,"Note")==SV_OK);
    assert(sv_app_clear_message_topline(app,generation,true)==SV_OK);
    assert(sv_app_view(app).message_topline_visible);
    assert(sv_app_clear_message_topline(app,generation,false)==SV_OK);
    assert(!sv_app_view(app).message_topline_visible);
    assert(sv_settings_option_set(&options,"topline_no_msg",true));
    assert(sv_settings_option_set(&options,"time_stamp_chat",true));
    assert(sv_app_message_options(app,&options,"Note")==SV_OK);
    size_t history_count=sv_message_history_count(history,SV_MESSAGES_ALL);
    assert(sv_app_local_message(app,generation,(const unsigned char *)"hidden caption",14)==SV_OK);
    assert(!sv_app_view(app).message_topline_visible);
    assert(sv_message_history_count(history,SV_MESSAGES_ALL)==history_count+1);
    struct tm date={.tm_year=126,.tm_mon=10,.tm_mday=30,.tm_hour=10,.tm_isdst=-1};
    assert(sv_app_message_time(app,generation,mktime(&date))==SV_OK);
    history_count=sv_message_history_count(history,SV_MESSAGES_ALL);
    date.tm_min=30;
    assert(sv_app_message_time(app,generation,mktime(&date))==SV_OK);
    assert(sv_message_history_count(history,SV_MESSAGES_ALL)==history_count+1);
    assert(sv_message_history_read(history,SV_MESSAGES_CHAT,0,&row)==SV_OK);
    assert(!strcmp((char *)row.message.bytes,"\377y[2026/11/30 - 10:30h]"));
    assert(sv_app_message_time(app,generation,mktime(&date))==SV_OK);
    assert(sv_message_history_count(history,SV_MESSAGES_ALL)==history_count+1);
    assert(sv_app_destroy(app)==SV_OK);
    sv_message_history_destroy(history);fclose(console);
    assert(!unlink(notes)&&!unlink(clone));
    snprintf(data,sizeof(data),"%s/user",root);assert(!rmdir(data)&&!rmdir(root));
}

typedef struct { unsigned count; } MessageDeliveryCount;
static int count_delivery(void *context,uint64_t generation,const SvMessage *message)
{
    MessageDeliveryCount *count=context;assert(generation && message);
    ++count->count;return 1;
}
static void same_map_parent(SvMapInteractionView before,SvMapInteractionView after)
{
    assert(before.generation==after.generation && before.epoch==after.epoch);
    assert(before.overview==after.overview && before.locate==after.locate);
    assert(before.selecting==after.selecting);
    assert(before.selection_x==after.selection_x && before.selection_y==after.selection_y);
    assert(before.offset_x==after.offset_x && before.offset_y==after.offset_y);
}
static void messages_with_live_map_parent(void)
{
    const int peer[]={4,9,4,0,0,0};
    SvApp *app=sv_app_create((SvAlertSink){0});assert(app);
    assert(sv_app_open(app,peer)==SV_OK);
    uint64_t generation=sv_app_view(app).generation;
    SvMessageHistory *history=sv_message_history_create();assert(history);
    assert(sv_app_set_message_history(app,history)==SV_OK);
    MessageDeliveryCount delivery={0};
    assert(sv_app_set_message_sink(app,(SvMessageSink){.context=&delivery,.deliver=count_delivery})==SV_OK);
    SvMapDecodeConfig map={0,1,44,'.'};
    assert(sv_app_configure_map(app,generation,&map)==SV_OK);
    const unsigned char depth[]={34,0,10,0,32,0,1,0,1,1,'H','o','m','e',0,0,0};
    assert(sv_app_receive(app,generation,depth,sizeof(depth))==SV_OK);
    assert(sv_app_step(app,1).processed==1);
    assert(sv_app_map_action(app,generation,SV_MAP_OPEN_WORLD,0,0)==SV_OK);
    unsigned char output[32];
    SvOutput written=sv_app_take_output(app,generation,output,sizeof(output));
    assert(written.result==SV_OK && written.size==2 && output[0]==99 && output[1]==1);
    const unsigned char marker[]={134,0,40,0,20,255,238,12,0,0,0,'@'};
    assert(sv_app_receive(app,generation,marker,sizeof(marker))==SV_OK);
    assert(sv_app_step(app,1).processed==1);
    const unsigned char message_clear[]={46,'b','u','r','s','t',0,46,255,0};
    for(unsigned y=0;y<46;++y) {
        const unsigned char row[]={55,0,(unsigned char)y,'.',255,1,80};
        assert(sv_app_receive(app,generation,row,sizeof(row))==SV_OK);
        assert(sv_app_step(app,1).processed==1);
        if(!y) { /* Message/clear while the actual overview burst is incomplete. */
            SvMapInteractionView parent=sv_app_view(app).map_interaction;
            assert(sv_app_receive(app,generation,message_clear,sizeof(message_clear))==SV_OK);
            assert(sv_app_step(app,4).processed==2);
            same_map_parent(parent,sv_app_view(app).map_interaction);
        }
    }
    assert(sv_app_map_action(app,generation,SV_MAP_SELECT_TOGGLE,0,0)==SV_OK);
    assert(sv_app_map_action(app,generation,SV_MAP_SELECT_CELL,41,21)==SV_OK);
    SvMapInteractionView parent=sv_app_view(app).map_interaction;
    assert(parent.overview && parent.selecting);
    const unsigned char interleaved[]={184,0,0,0,7,'K','e','y','?',0,
        46,'r','e','q','u','e','s','t',0,58,46,255,0};
    assert(sv_app_receive(app,generation,interleaved,sizeof(interleaved))==SV_OK);
    assert(sv_app_step(app,8).processed==4);
    SvAppView waiting=sv_app_view(app);
    assert(waiting.paused && waiting.request.pending && waiting.context==SV_CONTEXT_KEY_REQUEST);
    same_map_parent(parent,waiting.map_interaction);
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result==SV_WAITING);
    assert(sv_app_ack_pause(app,generation,waiting.pause_sequence)==SV_OK);
    assert(!sv_app_view(app).paused && sv_app_view(app).request.pending);
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result==SV_WAITING);
    same_map_parent(parent,sv_app_view(app).map_interaction);
    /* r is also recenter in the parent: the reply cannot execute both actions. */
    const unsigned char reply='r';
    assert(sv_app_physical(app,generation,&reply,1)==SV_OK);
    written=sv_app_take_output(app,generation,output,sizeof(output));
    const unsigned char expected[]={184,0,0,0,7,'r'};
    assert(written.result==SV_OK && written.size==sizeof(expected) && !memcmp(output,expected,sizeof(expected)));
    assert(!sv_app_view(app).request.pending && sv_app_view(app).context==SV_CONTEXT_OVERVIEW);
    same_map_parent(parent,sv_app_view(app).map_interaction);
    for(unsigned i=0;i<8;++i)receive_text(app,"retained");
    same_map_parent(parent,sv_app_view(app).map_interaction);
    assert(sv_message_history_count(history,SV_MESSAGES_ALL)==10);
    SvMessage pending;
    assert(sv_app_take_message(app,generation,&pending)==SV_WAITING);
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result==SV_WAITING);
    unsigned count=delivery.count;
    SvHistoryMessage historical;
    assert(sv_message_history_read(history,SV_MESSAGES_ALL,9,&historical)==SV_OK);
    assert(!strcmp((char *)historical.message.bytes,"burst"));
    for(unsigned i=0;i<3;++i) {
        SvMessageCache redraw={0};sv_messages_prepare(&redraw,generation,sv_app_view(app).messages);
        assert(sv_app_step(app,4).processed==0);
    }
    assert(delivery.count==count); /* No effects from history, redraw or resume. */
    assert(sv_app_map_action(app,generation,SV_MAP_LOCATE,0,0)==SV_OK);
    written=sv_app_take_output(app,generation,output,sizeof(output));
    assert(written.result==SV_OK && written.size==2 && output[0]==98 && output[1]==5);
    assert(sv_app_map_action(app,generation,SV_MAP_DIRECTION,6,0)==SV_OK);
    written=sv_app_take_output(app,generation,output,sizeof(output));
    assert(written.result==SV_OK && written.size==2 && output[0]==98 && output[1]==6);
    parent=sv_app_view(app).map_interaction;assert(parent.locate);
    assert(sv_app_receive(app,generation,message_clear,sizeof(message_clear))==SV_OK);
    assert(sv_app_step(app,4).processed==2);
    same_map_parent(parent,sv_app_view(app).map_interaction);
    assert(delivery.count==count+2 && sv_message_history_count(history,SV_MESSAGES_ALL)==11);
    assert(sv_app_take_message(app,generation,&pending)==SV_WAITING);
    assert(sv_app_take_output(app,generation,output,sizeof(output)).result==SV_WAITING);
    assert(sv_app_destroy(app)==SV_OK);sv_message_history_destroy(history);
}

static void packet_lamp_trigger(void)
{
    SvApp *app=sv_app_create((SvAlertSink){0});assert(app);
    const int current_version[6]={4,9,3,0,2,0};
    assert(sv_app_open(app,current_version)==SV_OK);
    uint64_t generation=sv_app_view(app).generation;
    SvMapDecodeConfig config={.rows=22,.char_transfer_bytes=1,.solid_glyph=' '};
    assert(sv_app_configure_map(app,generation,&config)==SV_OK);
    SvMapEffects *effects=sv_app_map_effects(app);
    SvMapColour before=sv_map_effects_colour(effects,53,0,0,SV_EFFECT_MAP);
    const unsigned char text[]="\377wYour light is growing faint.";
    assert(sv_app_local_message(app,generation,text,sizeof(text)-1)==SV_OK);
    SvSettingsOptions options;sv_settings_options_defaults(&options);
    assert(sv_settings_option_set(&options,"no_light_fainting",true));
    assert(sv_app_message_options(app,&options,"Lamp")==SV_OK);
    receive_text(app,(const char *)text);
    SvMapColour unchanged=sv_map_effects_colour(effects,53,0,0,SV_EFFECT_MAP);
    assert(!memcmp(&before,&unchanged,sizeof(before)));
    assert(sv_settings_option_set(&options,"no_light_fainting",false));
    assert(sv_app_message_options(app,&options,"Lamp")==SV_OK);
    unsigned char packet[sizeof(text)+1]={46};memcpy(packet+1,text,sizeof(text));
    assert(sv_app_receive(app,generation,packet,sizeof(packet)-1)==SV_OK);
    assert(sv_app_step(app,1).processed==0);
    unchanged=sv_map_effects_colour(effects,53,0,0,SV_EFFECT_MAP);
    assert(!memcmp(&before,&unchanged,sizeof(before)));
    assert(sv_app_receive(app,generation,packet+sizeof(packet)-1,1)==SV_OK);
    assert(sv_app_step(app,1).processed==1);
    SvMapColour faint=sv_map_effects_colour(effects,53,0,0,SV_EFFECT_MAP);
    assert(memcmp(&before,&faint,sizeof(before)));
    /* Reading an old message must not restart the elapsed lamp effect. */
    sv_map_effects_lamp(effects,0);
    (void)sv_app_view(app);assert(sv_app_step(app,1).processed==0);
    unchanged=sv_map_effects_colour(effects,53,0,0,SV_EFFECT_MAP);
    assert(!memcmp(&before,&unchanged,sizeof(before)));
    const unsigned char vegetable[]="\377r\377wYou turn into an unthinking vegetable.";
    assert(sv_app_local_message(app,generation,vegetable,sizeof(vegetable)-1)==SV_OK);
    assert(!sv_app_view(app).insanity_death);
    receive_text(app,(const char *)vegetable);
    assert(sv_app_view(app).insanity_death);
    assert(sv_app_close(app)==SV_OK && !sv_app_view(app).insanity_death);
    assert(sv_app_open(app,current_version)==SV_OK && !sv_app_view(app).insanity_death);
    assert(sv_app_destroy(app)==SV_OK);
}

static void production_message_file_effects(void)
{
    char root[] = "/tmp/sv-message-files-XXXXXX", notes[1024], clone[1024], data[4096];
    assert(mkdtemp(root));
    snprintf(notes, sizeof(notes), "%s/user/notes-Alice.txt", root);
    snprintf(clone, sizeof(clone), "%s/user/stdout.txt", root);
    FILE *console = tmpfile(); assert(console);
    unsigned notices[3] = {0};
    SvMessageFiles files;
    assert(sv_message_files_begin(&files, root, "Alice", console, file_notice, notices));
    assert(!sv_message_files_begin(&files, root, "../escape", console, file_notice, notices));
    SvApp *app = sv_app_create((SvAlertSink){0});
    assert(sv_app_set_message_sink(app, sv_message_files_sink(&files)) == SV_OK);
    assert(sv_app_open(app, version) == SV_OK);
    uint64_t gen = sv_app_view(app).generation;
    /* First note: six routing/colour bytes, then Note from. Input deliberately
     * contains all special markers, coloured payload and a broken final marker. */
    const char note[] = "\375\376\377w\377wNote from Alice: \374hi\375\376\377r!\377";
    unsigned char packet[SV_MESSAGE_BYTES + 1] = {46};
    size_t n = strlen(note);
    memcpy(packet + 1, note, n + 1);
    assert(sv_app_receive(app, gen, packet, 8) == SV_OK);
    assert(sv_app_step(app, 2).processed == 0);
    assert(access(notes, F_OK) && access(clone, F_OK));
    assert(sv_app_receive(app, gen, packet + 8, n + 2 - 8) == SV_OK);
    assert(sv_app_step(app, 1).result == SV_OK);
    size_t before = read_file(notes, data, sizeof(data));
    assert(strstr(data, "] Alice: hi!\n"));
    assert(access(clone, F_OK) && ftell(console) == 0); /* Both defaults off. */
    receive_text(app, "\377w  same\377r!\377");
    receive_text(app, "\377w  same\377r!\377");
    read_file(notes, data, sizeof(data));
    char *first = strstr(data, "]   same!\n"); assert(first);
    assert(strstr(first + 1, "]   same!\n")); /* Identical real events preserved. */
    receive_text(app, "ordinary");
    before = read_file(notes, data, sizeof(data));
    receive_text(app, "\377w  no longer a note");
    assert(read_file(notes, data, sizeof(data)) == before);
    receive_text(app, note);
    receive_text(app, note); /* Header during chain uses baseline offset 2. */
    before = read_file(notes, data, sizeof(data));
    assert(strstr(data, "] Note from Alice: hi!\n"));
    /* Neither read views, observer work nor acknowledging events repeats effects. */
    for (int i = 0; i < 3; ++i) {
        SvMessageCache redraw = {0};
        assert(sv_messages_prepare(&redraw, gen, sv_app_view(app).messages));
        assert(sv_app_step(app, 1).processed == 0);
    }
    SvMessage message;
    while (sv_app_take_message(app, gen, &message) == SV_OK) {}
    assert(read_file(notes, data, sizeof(data)) == before);
    sv_message_files_options(&files, true, true);
    receive_text(app, "\375\376\377rABC\377");
    assert(read_file(clone, data, sizeof(data)) == 4 && !strcmp(data, "ABC\n"));
    rewind(console);
    assert(fread(data, 1, sizeof(data), console) == 4 && !memcmp(data, "ABC\n", 4));
    receive_text(app, "\377"); /* Clear-topline has no clone output. */
    assert(read_file(clone, data, sizeof(data)) == 4);
    /* Session reset discards the note chain but does not truncate shared files. */
    receive_text(app, note);
    before = read_file(notes, data, sizeof(data));
    assert(sv_app_open(app, version) == SV_OK);
    assert(sv_app_receive(app, gen, packet, n + 2) == SV_STALE);
    receive_text(app, "\377w  after relog");
    assert(read_file(notes, data, sizeof(data)) == before);
    assert(sv_message_files_begin(&files, root, "Bob", console, file_notice, notices));
    receive_text(app, "\377w  after account switch");
    char bob[1024]; snprintf(bob, sizeof(bob), "%s/user/notes-Bob.txt", root);
    assert(access(bob, F_OK));
    receive_text(app, note);
    read_file(bob, data, sizeof(data)); assert(strstr(data, "] Alice: hi!\n"));
    /* Real append-open and flush failures remain optional and independently
     * reported. /dev/full supplies a Linux flush failure, not a fake writer. */
    FILE *full = fopen("/dev/full", "w"); assert(full);
    files.console = full;
    sv_message_files_options(&files, true, true);
    assert(!unlink(clone) && !mkdir(clone, 0700));
    assert(!unlink(bob) && !mkdir(bob, 0700));
    receive_text(app, note);
    assert(notices[SV_MESSAGE_FILE_NOTES] == 1);
    assert(notices[SV_MESSAGE_FILE_CONSOLE] == 1);
    assert(notices[SV_MESSAGE_FILE_CLONE] == 1);
    assert(sv_app_view(app).active && sv_app_view(app).executor_failed);
    assert(!rmdir(bob) && !symlink("/dev/full", bob));
    sv_message_files_options(&files, false, false);
    receive_text(app, note); /* Notes append succeeds, fclose flush fails. */
    assert(notices[SV_MESSAGE_FILE_NOTES] == 2);
    assert(!unlink(bob));
    assert(sv_app_destroy(app) == SV_OK);
    fclose(full); fclose(console);
    assert(!rmdir(clone) && !unlink(notes));
    char user[1024]; snprintf(user, sizeof(user), "%s/user", root);
    assert(!rmdir(user) && !rmdir(root));
}

int main(void)
{
    const unsigned char bytes[] = {46,'H','i',0,46,'H','i',0,24,0,100,0,75,0};
    SvApp *app = sv_app_create((SvAlertSink){0});
    SvMessage first, second;
    assert(sv_app_open(app, version) == SV_OK);
    uint64_t generation = sv_app_view(app).generation;
    assert(sv_app_receive(app, generation, bytes, sizeof(bytes)) == SV_OK);
    assert(sv_app_step(app, 16).processed == 3);
    assert(sv_app_view(app).status.current == 75);
    assert(sv_app_take_message(app, generation, &first) == SV_OK);
    assert(sv_app_take_message(app, generation, &second) == SV_OK);
    assert(first.sequence == 1 && second.sequence == 2);
    assert(first.length == 2 && !memcmp(first.bytes, "Hi", 3));
    assert(second.length == 2 && !memcmp(second.bytes, "Hi", 3));
    assert(sv_app_take_message(app, generation, &first) == SV_WAITING);
    assert(sv_app_view(app).messages.count == 2);
    SvMessageCache cache = {0};
    SvAppView before_clear = sv_app_view(app);
    assert(sv_messages_prepare(&cache, generation, before_clear.messages));
    assert(cache.count == 2 && !strcmp(cache.lines[0].text, "Hi"));
    assert(!sv_messages_prepare(&cache, generation, sv_app_view(app).messages));
    const unsigned char clear[] = {46,255,0};
    assert(sv_app_receive(app, generation, clear, sizeof(clear)) == SV_OK);
    assert(sv_app_step(app, 1).result == SV_OK);
    assert(sv_app_view(app).messages.count == 0);
    assert(sv_messages_prepare(&cache, generation, sv_app_view(app).messages));
    assert(cache.count == 0);
    assert(sv_messages_prepare(&cache, generation + 1, before_clear.messages));
    assert(cache.count == 2);
    assert(sv_app_take_message(app, generation, &first) == SV_OK);
    assert(first.sequence == 3 && first.length == 1 && first.bytes[0] == 255);
    assert(sv_app_destroy(app) == SV_OK);
    messages_do_not_repeat_hp_effects();
    fragmented_fields_keep_bytes_and_adjacent_hp();
    bounded_delivery_and_session_release();
    malformed_field_closes_without_publication();
    SvMessage formatted = {.length = 16, .bytes = {255,'r','A',255,'g','B',255,'.','C',255,'-','D',255,255,0x80,255}};
    SvMessageText text = sv_message_text(&formatted);
    assert(!strcmp(text.text, "ABCD{?"));
    assert(text.colors[0] == 4 && text.colors[1] == 5 && text.colors[2] == 4 && text.colors[3] == 4);
    assert(formatted.bytes[14] == 0x80 && formatted.bytes[15] == 255);
    production_message_file_effects();
    continuous_history_delivery();
    packet_lamp_trigger();
    messages_with_live_map_parent();
    puts("PASS: ordered message occurrences and production file sinks");
}
