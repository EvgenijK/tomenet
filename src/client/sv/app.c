#include "app.h"
#include "protocol/protocol.h"
#include "protocol/items.h"
#include "settings/item-inscription.h"
#include "input/item-inscription.h"
#include "input/item-use.h"
#include "input/key-encoding.h"
#include "input/map-route.h"
#include "session/message-policy.h"
#include "lua/gameplay.h"
#include "files/files.h"
#include "settings/form-macros.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdio.h>
typedef struct SvAppOperation {
    struct SvAppOperation *parent;
    void (*fallback)(void *);
    void *fallback_context;
    int failed;
} SvAppOperation;
typedef struct {
    SvMapRouteCell goal, from, expected;
    uint64_t deadline;
    uint32_t stop_ping;
    unsigned progress;
    bool active, awaiting, running, open_run, walk_only;
} SvMapRoute;
typedef struct { uint64_t revision; int slot; } SvStartupInsRequest;
typedef struct {
    SvItemAction action;
    SvItemActionStep step;
    SvItemSelectPolicy policy;
    uint64_t sequence, item_revision, bag_generation, direction_sequence;
    bool text_first, inscription_append;
    const char *edit_notice;
    SvTextField text;
} SvOwnedItemAction;
enum { SV_STARTUP_INS_REQUESTS = SV_ITEM_TOTAL + SV_ITEM_SLOT_COUNT * SV_ITEM_SLOT_COUNT };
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
    const SvPreferences *input_preferences;
    SvPreferences *form_preferences;
    struct SvFormMacroAction *form_actions;
    char form_body[SV_STATUS_TEXT];
    size_t form_effect_at, form_keymap_at, form_deferred_actions;
    bool form_macros_ready;
    const SvStartupIns *startup_ins;
    bool startup_ins_waiting;
    SvStartupInsRequest startup_ins_requests[SV_STARTUP_INS_REQUESTS];
    size_t startup_ins_at, startup_ins_count;
    SvItemInscriptionBatch item_inscription_batch;
    unsigned char input_macro[SV_TEXT_CAPACITY + 16];
    bool skills_macro, store_macro;
    SvStoreInput store_input;
    uint64_t store_selector_sequence, store_kick;
    int store_bag;
    bool store_item_action;
    bool item_macro_waiting_child;
    SvServerRequestKind item_macro_child_kind;
    uint64_t item_macro_child_sequence;
    SvSkillsInput skills_input;
    SvSpellsInput spells_input;
    SvLuaRuntime *spell_lua;
    char spell_library[SV_FILE_PATH];
    uint64_t spell_item_sequence, spell_direction_sequence;
    bool spell_from_abilities, spell_from_item;
    uint64_t server_spell_sequence;
    size_t input_macro_at, input_macro_size;
    uint64_t input_macro_request;
    SvKeymap keymap;
    SvMapInteraction map_input;
    SvMapRouteTiles route_tiles;
    SvMapRoute route;
    SvTargetAction target_pending_action;
    int target_pending_direction;
    uint64_t target_start_revision;
    bool target_pointer_active,target_pointer_confirm,target_pointer_wait,target_pointer_progress,target_manual_ready;
    bool target_pointer_burst;
    bool target_step_wait;
    uint64_t target_step_revision,target_step_deadline;
    int target_pointer_x,target_pointer_y,target_pointer_from_x,target_pointer_from_y;
    uint64_t target_pointer_revision,target_pointer_deadline,target_manual_revision;
    size_t look_steps_pending;
    uint32_t look_edge_ping;
    bool target_message_mode, suppress_message_topline, target_cancel_pending;
    uint64_t target_topline_revision;
    uint64_t direction_sequence, direction_target_completion;
    SvDirectionResult direction_result;
    bool direction_blocked;
    SvDirectionalAction pending_directional;
    int pending_directional_value;
    SvCombatAction pending_combat;
    int pending_combat_direction;
    SvCommandClearAction pending_command_clear;
    char pending_message[SV_MESSAGE_BYTES];
    SvItemChatMode item_chat_mode;
    SvTextField message_editor;
    SvQuantity quantity;
    SvServerRequestInput server_input;
    SvItemSelector item_selector;
    SvOwnedItemAction item_action;
    uint64_t item_action_sequence;
    int item_chemical_bag;
    uint64_t item_chemical_bag_generation;
    bool item_c025_parent;
    SvDocumentInput document_input;
    SvCommand command;
    bool command_pending, master_commands;
    SvPresentationObserver observer;
    SvMessageSink message_sink;
    SvMessageHistory *message_history;
    SvSettingsOptions message_options;
    char message_account[80];
    char message_character[SV_CONTACT_NAME_CAPACITY];
    SvMessageReactions message_reactions;
    SvMessageReactionState message_reaction_state;
    int stamp_hour, stamp_minute;
    SvControlSink control_sink;
    unsigned pending_pauses;
    uint64_t input_started_ns, input_sequence;
};
static void clear_item_macro(SvApp *app)
{
    app->input_macro_at=app->input_macro_size=0;
    app->skills_macro=app->store_macro=false;
    app->item_macro_waiting_child=false;
    app->item_macro_child_sequence=0;
}
/* Only accepted new semantic owners replace an unconsumed item remainder.
 * Child input and automatic network/frame work never call this boundary. */
static void replace_waiting_item_macro(SvApp *app)
{
    if(app->item_macro_waiting_child)clear_item_macro(app);
}
static SvResult accepts(const SvApp *app, uint64_t generation);
static void fail_session(SvApp *, SvResult);
static SvResult pump_input_macro(SvApp *app);
static SvResult pump_skills(SvApp *app);
static SvResult pump_store(SvApp *);
static SvResult store_selected(SvApp *);
static SvResult skills_key(SvApp *,uint64_t,unsigned char,bool);
static SvResult pump_spells(SvApp *,bool);
static SvResult pump_server_spell(SvApp *,bool);
static SvResult start_item_spell(SvApp *,int,int,bool,bool);
static int item_matching_skill(const SvApp *,const SvItem *);
static SvResult spells_complete(SvApp *,SvResult);
static SvSpellContext spell_context(SvApp *);
static SvResult receive_form_macros(SvApp *,const char *);
static SvResult pump_form_macros(SvApp *);
static void clear_form_macro_actions(SvApp *);
static bool skills_macro(const SvApp *,const SvPreferenceMacro *);
static bool directional_macro(const SvPreferenceMacro *);
static bool stair_macro(const SvPreferenceMacro *);
static SvResult open_message_editor(SvApp *);
static SvResult pump_document(SvApp *app);
static SvResult pump_item_selector(SvApp *app,bool allow_reply);
static SvResult begin_combat(SvApp *,uint64_t,SvCombatAction,int);
static SvResult refresh_item_selector(SvApp *app,bool allow_reply);
static bool message_option(const SvApp *app,const char *name)
{
    int slot=sv_settings_option_slot(name);
    return slot>=0 && app->message_options.values[slot];
}
static bool input_option(const SvApp *app, const char *name)
{
    int slot = sv_settings_option_slot(name);
    const SvSettingsOptions *options = sv_preferences_options(app->input_preferences);
    return slot >= 0 && (options ? options : &app->message_options)->values[slot];
}
static void message_topline(SvApp *app,const SvMessage *message)
{
    if(app->suppress_message_topline)return;
    size_t offset=message->length>=2 && message->bytes[0]==255 && message->bytes[1]==255?2:0;
    if((offset && message_option(app,"topline_first")) || message_option(app,"topline_no_msg") ||
       app->view.request.pending || app->view.direction.active || app->quantity.active ||
       app->view.item_selector.phase != SV_ITEM_SELECT_CLOSED ||
       app->view.paused)return;
    app->view.message_topline_visible=false;
    app->view.message_topline=(SvMessage){0};
    if(message->length==1 && message->bytes[0]==255)return;
    if(offset<message->length && message->bytes[offset]==252)++offset;
    if(offset<message->length && message->bytes[offset]==253)++offset;
    if(offset<message->length && message->bytes[offset]==254)++offset;
    app->view.message_topline=*message;
    ++app->view.message_topline_revision;
    app->view.message_topline.length=message->length-offset;
    memmove(app->view.message_topline.bytes,message->bytes+offset,message->length-offset+1);
    app->view.message_topline_visible=message->length>offset;
}
static void local_topline(SvApp *app,const void *text,size_t length)
{
    app->view.message_topline=(SvMessage){.local=true,.length=length};
    memcpy(app->view.message_topline.bytes,text,length+1);
    app->view.message_topline_visible=true;
    ++app->view.message_topline_revision;
}
/* Look results use the message bar independently of message history routing. */
static void target_topline(SvApp *app,const void *text,size_t length)
{
    local_topline(app,text,length);
    app->target_topline_revision=app->view.message_topline_revision;
}
static void message_sink(SvApp *app,const SvMessage *message,const SvMessage *wire)
{
    int ok=1;
    if(app->message_sink.deliver_source)ok=app->message_sink.deliver_source(
        app->message_sink.context,app->view.generation,message,wire);
    else if(app->message_sink.deliver)ok=app->message_sink.deliver(
        app->message_sink.context,app->view.generation,message);
    if(!ok)app->view.executor_failed=1;
}
static SvResult consume_messages(SvApp *app,const SvMessage *wire)
{
    if(!app->message_history)return SV_OK;
    SvMessage message;
    SvResult result;
    while((result=sv_session_peek_message(app->session,&message))==SV_OK) {
        result=sv_message_history_append(app->message_history,app->view.generation,&message);
        if(result!=SV_OK)return result;
        message_topline(app,&message);
        message_sink(app,&message,wire);
        result=sv_session_take_message(app->session,&message);
        if(result!=SV_OK)return result;
    }
    return result==SV_WAITING?SV_OK:result;
}
/* Match Receive_message's ASCII-only, first-occurrence name lookup and word
 * boundaries. Protocol text is bytes; locale case folding must not recode it. */
static unsigned char ascii_lower(unsigned char c)
{ return c>='A'&&c<='Z'?(unsigned char)(c+'a'-'A'):c; }
static unsigned char *name_match(unsigned char *text,const char *name,size_t start)
{
    size_t length=strlen(name),size=strlen((char *)text);
    if(!length || start>size || length>size-start)return NULL;
    for(size_t i=start;i+length<=size;++i) {
        size_t j=0;
        while(j<length && ascii_lower(text[i+j])==ascii_lower((unsigned char)name[j]))++j;
        if(j!=length)continue;
        unsigned char before=i?text[i-1]:0,after=text[i+length];
        return ((before>='a'&&before<='z')||(after>='a'&&after<='z'))?NULL:text+i;
    }
    return NULL;
}
static bool message_name_policy(SvApp *app,SvMessage *message)
{
    if(message->local || message->length<=2 ||
       (!message_option(app,"highlight_chat")&&!message_option(app,"highbeep_chat")))return false;
    unsigned char *text=message->bytes,*sender=(unsigned char *)strchr((char *)text,'[');
    unsigned char *irc=(unsigned char *)strstr((char *)text,"(IRC)");
    if(!sender || sender>text+7+(irc && irc<=text+7?9:0) ||
       (sender>text && sender[-1]=='g') ||
       (ascii_lower(text[2])!=text[2] || (text[2]>='a'&&text[2]<='z')))return false;
    SvCharacterIdentity identity=sv_session_identity(app->session);
    if(!identity.name[0])strcpy(identity.name,app->message_character);
    char name[SV_CONTACT_NAME_CAPACITY];
    strcpy(name,identity.name);
    char *suffix=sv_message_roman_suffix(name,NULL);
    if(suffix && suffix>name)suffix[-1]=0;
    const char *character=name;
    /* identity.name is not present until the server identity has arrived. */
    size_t start=0;
    unsigned char *end=(unsigned char *)strchr((char *)sender,']');
    if(end && (size_t)(end-sender)<=80) {
        char exact[81];size_t n=(size_t)(end-sender-1);
        memcpy(exact,sender+1,n);exact[n]=0;
        if(strcmp(exact,identity.name))start=(size_t)(end-text);
    }
    unsigned char *by_character=name_match(text,character,start);
    unsigned char *by_account=name_match(text,app->message_account,0);
    unsigned char *match=by_character;
    size_t length=by_character?strlen(character):0;
    if(by_account && (!match || by_account<match)){match=by_account;length=strlen(app->message_account);}
    unsigned char *group=(unsigned char *)strchr((char *)sender+1,'(');
    if(!match || match<=sender+2 || (group && group<=sender+3 && match<=group+6))return false;
    if(message_option(app,"highlight_chat") && message->length<SV_MESSAGE_BYTES-4) {
        unsigned char colour='w';
        for(unsigned char *p=text;p<match;++p)if(*p==255 && p+1<match)colour=*++p;
        size_t offset=(size_t)(match-text);
        memmove(match+length+4,match+length,message->length-offset-length+1);
        memmove(match+2,match,length);
        match[0]=255;match[1]='R';match[length+2]=255;match[length+3]=colour;
        message->length+=4;
    }
    return message_option(app,"highbeep_chat");
}
/* Exclude fully received, visually empty perimeter strips from native
 * selection, including the invisible town boundary. Unknown cells and empty
 * interior cells remain selectable; this is not a game-validity inference. */
static bool target_cell_selectable(const SvMap *map,int x,int y)
{
    int rows=sv_map_rows(map);
    if(x<0||x>=SV_MAP_COLUMNS||y<0||y>=rows)return false;
    for(int axis=0;axis<2;++axis){
        if(axis==0?y!=0&&y!=rows-1:x!=0&&x!=SV_MAP_COLUMNS-1)continue;
        bool empty=true;
        int count=axis==0?SV_MAP_COLUMNS:rows;
        for(int i=0;i<count;++i){
            const SvMapCell *cell=sv_map_cell(map,axis==0?i:x,axis==0?y:i);
            if(!cell||!cell->foreground.present||cell->background_rgb||
               (cell->terrain.present&&(cell->terrain.solid||cell->terrain.glyph!=' '))||
               cell->foreground.solid||cell->foreground.glyph!=' '){empty=false;break;}
        }
        if(empty)return false;
    }
    return true;
}
static bool target_cursor_hint(const SvTargetInfo *info)
{return info->length>=6&&!memcmp(info->bytes,"[<dir>",6);}
static bool direction_input_busy(const SvApp *app)
{
    const SvTemporarySurfaces *temporary=&app->view.temporary;
    return app->view.paused || app->view.request.pending || app->quantity.active ||
        app->view.message_input.active || app->skills_input.view.surface != SV_SKILLS_CLOSED ||
        app->item_selector.view.phase != SV_ITEM_SELECT_CLOSED ||
        app->quantity.completed || temporary->store_open || temporary->document_open ||
        temporary->sell_pending || app->map_input.view.overview || app->map_input.view.locate ||
        app->map_input.view.pending || app->view.target_interaction.active ||
        app->view.target_interaction.pending;
}
static bool map_movement_available(const SvApp *app,bool new_intent)
{
    return app->view.context == SV_CONTEXT_GAME && !app->view.direction.sequence &&
        !app->direction_blocked && !app->command_pending && !app->pending_combat &&
        (!app->input_macro_size||(new_intent&&app->item_macro_waiting_child)) &&
        !direction_input_busy(app);
}
static void map_context(SvApp *app)
{
    app->view.combat_pending=app->pending_combat!=SV_COMBAT_NONE;
    app->view.item_action_pending=app->item_action.action!=SV_ITEM_ACTION_NONE;
    app->view.item_parent_active=app->item_c025_parent;
    app->view.map_interaction=app->map_input.view;
    if(app->session)app->view.target_interaction.info=sv_session_target(app->session);
    app->view.target_interaction.cursor_visible=app->view.target_interaction.active &&
        app->view.target_interaction.info.revision>app->target_start_revision;
    app->view.target_interaction.description_visible=app->view.target_interaction.active &&
        app->view.target_interaction.info.text_revision>app->target_start_revision;
    app->view.target_interaction.cell_x=(int)app->view.target_interaction.info.x-13;
    app->view.target_interaction.cell_y=(int)app->view.target_interaction.info.y-1;
    app->view.target_interaction.cell_valid=app->view.target_interaction.info.available &&
        app->view.target_interaction.cell_x>=0&&app->view.target_interaction.cell_x<SV_MAP_COLUMNS&&
        app->view.target_interaction.cell_y>=0&&
        app->view.target_interaction.cell_y<sv_map_rows(sv_session_map(app->session));
    SvTargetInteractionView *target=&app->view.target_interaction;
    if(!target->active||target->info.revision>app->target_step_revision)app->target_step_wait=false;
    if(target->manual&&!app->target_manual_ready&&target->info.revision>app->target_manual_revision&&
       target_cursor_hint(&target->info))app->target_manual_ready=true;
    target->pointer_visible=target->active&&target->manual&&app->target_pointer_active&&
        !app->view.request.pending&&!app->view.paused&&!app->quantity.active&&
        !app->quantity.completed&&!app->view.temporary.store_open&&
        !app->view.temporary.document_open&&!app->view.temporary.sell_pending;
    target->pointer_x=app->target_pointer_x;target->pointer_y=app->target_pointer_y;
    if(target->pointer_visible&&(!target->cell_valid||target->pointer_x!=target->cell_x||target->pointer_y!=target->cell_y))
        target->description_visible=false;
    SvDirectionView *direction=&app->view.direction;
    direction->active=direction->sequence&&!direction->targeting&&!direction->ready&&
        !direction_input_busy(app);
    if(app->view.request.pending||app->view.temporary.store_open||
       app->view.temporary.document_open||app->view.temporary.sell_pending)
        app->keymap.prefix=0;
    if(app->view.request.pending)return;
    SvInputContext context=app->view.item_selector.phase != SV_ITEM_SELECT_CLOSED?
        SV_CONTEXT_ITEM_SELECTION:
        app->view.store_book?SV_CONTEXT_SPELLS:
        app->view.temporary.store_open?SV_CONTEXT_STORE:
        app->skills_input.view.surface!=SV_SKILLS_CLOSED?SV_CONTEXT_SKILLS:
        app->view.target_interaction.active?
        (app->view.target_interaction.look?SV_CONTEXT_LOOK:SV_CONTEXT_TARGET):
        app->map_input.view.overview?SV_CONTEXT_OVERVIEW:
        (app->map_input.view.locate || (app->map_input.view.pending &&
          app->map_input.pending_action==SV_MAP_LOCATE))?SV_CONTEXT_LOCATE:
        (app->quantity.active||app->quantity.completed)?SV_CONTEXT_QUANTITY:
        direction->sequence?SV_CONTEXT_DIRECTION:
        app->spells_input.view.stage!=SV_SPELL_CLOSED?SV_CONTEXT_SPELLS:SV_CONTEXT_GAME;
    if(context!=SV_CONTEXT_GAME)app->keymap.prefix=0;
    app->input.context=app->view.context=context;
}
static void complete_direction(SvApp *app,int direction)
{
    app->view.direction.ready=true;
    app->direction_result=(SvDirectionResult){.direction=direction,.cancelled=!direction};
}
static void complete_direction_target(SvApp *app)
{
    const SvTargetInteractionView *target=&app->view.target_interaction;
    if(!app->view.direction.targeting||
       target->completion_sequence==app->direction_target_completion)return;
    app->view.direction.targeting=false;
    complete_direction(app,target->cancelled?0:5);
}
static SvResult pump_directional_packet(SvApp *app)
{
    if(app->pending_directional==SV_DIRECTIONAL_NONE)return SV_OK;
    SvResult result=sv_protocol_send_directional(app->protocol,app->pending_directional,
        app->pending_directional_value);
    if(result==SV_OK)app->pending_directional=SV_DIRECTIONAL_NONE;
    return result;
}
static SvResult pump_combat_packet(SvApp *app)
{
    if(!app->pending_combat)return SV_OK;
    if(app->view.paused||app->view.request.pending||app->view.temporary.store_open||
       app->view.temporary.document_open||app->view.temporary.sell_pending)return SV_OK;
    SvResult result=sv_protocol_send_combat(app->protocol,app->pending_combat,
        app->pending_combat_direction,0);
    if(result==SV_BACKPRESSURE)return SV_OK;
    if(result==SV_OK) {
        app->pending_combat=SV_COMBAT_NONE;
        app->view.combat_pending=false;
        if(app->skills_macro) {app->item_macro_waiting_child=true;app->item_macro_child_sequence=0;}
    }
    return result;
}
static SvResult pump_command_clear(SvApp *app)
{
    if (app->pending_command_clear == SV_COMMAND_CLEAR_NONE) return SV_OK;
    SvResult result = sv_protocol_send_command_clear(app->protocol, app->pending_command_clear);
    if (result == SV_OK) app->pending_command_clear = SV_COMMAND_CLEAR_NONE;
    return result;
}
static SvResult pump_gameplay_packets(SvApp *app)
{
    if (app->pending_message[0]) {
        SvResult sent = sv_protocol_send_message(app->protocol, app->pending_message);
        if (sent != SV_OK) return sent;
        app->pending_message[0] = 0;
    }
    if (app->pending_command_clear == SV_COMMAND_CLEAR_RUN) {
        SvResult stop = pump_command_clear(app);
        if (stop != SV_OK) return stop;
    }
    SvResult result = pump_directional_packet(app);
    if(result==SV_OK)result=pump_combat_packet(app);
    if(result==SV_OK)result=pump_command_clear(app);
    if(result!=SV_OK)return result;
    result=pump_skills(app);
    /* A retained Skills intent must not prevent incoming authoritative updates. */
    return result==SV_BACKPRESSURE?SV_OK:result;
}
static void finish_route_run(SvApp *app)
{
    if (!app->route.running) return;
    app->pending_command_clear = SV_COMMAND_CLEAR_RUN;
    app->route.running = app->route.open_run = app->route.awaiting = false;
}
static void cancel_route(SvApp *app)
{
    finish_route_run(app);
    app->route.active = false;
    app->route.stop_ping = 0;
}
static SvResult pump_direction(SvApp *app,bool buffered_partial,bool start)
{
    SvDirectionView *direction=&app->view.direction;
    if(direction->combat&&direction->combat!=SV_COMBAT_THROW&&direction->ready) {
        if(direction_input_busy(app))return SV_WAITING;
        if(!app->direction_result.cancelled) {
            app->pending_combat=direction->combat;
            app->pending_combat_direction=app->direction_result.direction;
        } else if(app->skills_macro)clear_item_macro(app);
        *direction=(SvDirectionView){0};
        map_context(app);
        return pump_combat_packet(app);
    }
    if(direction->command!=SV_DIRECTIONAL_NONE&&direction->ready) {
        if(direction_input_busy(app))return SV_WAITING;
        if(!app->direction_result.cancelled) {
            app->pending_directional=direction->command;
            app->pending_directional_value=app->direction_result.direction;
        }
        *direction=(SvDirectionView){0};
        map_context(app);
        /* The choice is consumed; only its packet waits for output space. */
        SvResult result=pump_directional_packet(app);
        return result==SV_BACKPRESSURE?SV_OK:result;
    }
    if(direction->server&&direction->ready) {
        if(!app->direction_result.cancelled) {
            if(direction_input_busy(app)||app->change_pending||
               (!buffered_partial&&sv_protocol_pending(app->protocol)))return SV_WAITING;
            SvServerRequestReply reply={.kind=SV_REQUEST_DIRECTION,
                .value=app->direction_result.direction,.send=true};
            SvResult result=sv_protocol_request_reply(app->protocol,&reply);
            if(result!=SV_OK)return result;
        }
        *direction=(SvDirectionView){0};
        map_context(app);
        return SV_OK;
    }
    if(!start||direction->sequence||(app->direction_blocked&&!app->item_c025_parent)||app->command_pending||
       app->pending_directional!=SV_DIRECTIONAL_NONE||app->pending_combat||
       direction_input_busy(app)||app->change_pending||
       (!buffered_partial&&sv_protocol_pending(app->protocol))||
       !sv_session_take_direction_request(app->session))return SV_WAITING;
    if(app->direction_sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
    *direction=(SvDirectionView){.sequence=++app->direction_sequence,.server=true};
    app->view.message_topline_visible=false;
    map_context(app);
    return SV_OK;
}
static void target_marker(SvApp *app)
{
    SvMap *map=(SvMap *)sv_session_map(app->session);
    if(!map)return;
    const SvTargetInteractionView *target=&app->view.target_interaction;
    int x=target->pointer_visible?target->pointer_x:target->cell_x;
    int y=target->pointer_visible?target->pointer_y:target->cell_y;
    bool visible=!target->look&&(target->pointer_visible||(target->cursor_visible&&target->cell_valid));
    SvMapIndicator before=sv_map_indicator(map,SV_MAP_TARGET);
    if(before.visible!=visible || (visible&&(before.x!=x||before.y!=y)))
        (void)sv_map_set_indicator(map,app->view.generation,SV_MAP_TARGET,x,y,visible);
}
static void finish_target(SvApp *app,bool cancelled)
{
    SvTargetInteractionView *target=&app->view.target_interaction;
    target->active=target->cursor_visible=target->cell_inspection=false;
    target->cancelled=cancelled;
    app->target_pointer_burst=false;
    ++target->epoch;++target->completion_sequence;
    app->target_message_mode=false;
    app->look_steps_pending=0;app->look_edge_ping=0;
    complete_direction_target(app);
}
static SvResult pump_target(SvApp *app,bool buffered_partial)
{
    SvTargetInteractionView *target=&app->view.target_interaction;
    map_context(app);target_marker(app);
    if(!target->pending)return SV_WAITING;
    if(app->view.paused||app->view.request.pending||app->view.temporary.store_open||
       app->view.temporary.document_open||app->view.temporary.sell_pending||app->change_pending||
       (!buffered_partial&&sv_protocol_pending(app->protocol)))return SV_WAITING;
    SvResult result=target->look?
        sv_protocol_send_look(app->protocol,app->target_pending_direction):
        sv_protocol_send_target(app->protocol,app->target_pending_direction,
            app->target_pending_action==SV_TARGET_FRIENDLY);
    if(result!=SV_OK)return result;
    target->pending=false;++target->revision;
    if(app->target_pending_action==SV_TARGET_TOGGLE){
        target->manual=!target->manual;++target->epoch;
        app->target_manual_revision=target->info.revision;app->target_manual_ready=false;
        app->target_step_wait=false;
    }
    if(app->target_pending_action==SV_TARGET_DIRECTION&&target->manual){
        app->target_step_wait=true;app->target_step_revision=target->info.revision;
        app->target_step_deadline=0;
    }
    if(app->target_cancel_pending || app->target_pending_action==SV_TARGET_FRIENDLY ||
       (app->target_pending_action==SV_TARGET_CONFIRM&&!target->look)) {
        if(app->target_cancel_pending) {
            app->view.notice[0]=0;app->view.message_topline_visible=false;
        } else if(app->target_pending_action==SV_TARGET_CONFIRM && !message_option(app,"taciturn_messages")) {
            static const char selected[]="Target selected.";
            local_topline(app,selected,sizeof(selected)-1);
        }
        finish_target(app,app->target_cancel_pending);
        app->target_cancel_pending=false;
    }
    map_context(app);target_marker(app);return SV_OK;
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
static void retire_location_context(SvApp *app)
{
    finish_route_run(app);
    app->route = (SvMapRoute){0};
    sv_map_interaction_location_changed(&app->map_input);
    SvTargetInteractionView *target=&app->view.target_interaction;
    bool cancelled=target->active||target->pending;
    *target=(SvTargetInteractionView){.generation=target->generation,
        .revision=target->revision+1,.epoch=target->epoch+1,
        .completion_sequence=target->completion_sequence+cancelled,
        .input_discard_sequence=target->input_discard_sequence,.cancelled=cancelled};
    app->target_cancel_pending=app->target_message_mode=app->target_step_wait=false;
    app->target_pointer_active=app->target_pointer_confirm=app->target_pointer_wait=app->target_pointer_burst=false;
    app->target_manual_ready=false;
    app->look_steps_pending=0;app->look_edge_ping=0;
    app->view.notice[0]=0;
    if(app->target_topline_revision && app->target_topline_revision==app->view.message_topline_revision) {
        app->view.message_topline_visible=false;
        app->view.message_topline=(SvMessage){0};
    }
    app->target_topline_revision=0;
    if(app->skills_macro&&(app->pending_combat||app->view.direction.combat||
       app->item_action.action==SV_ITEM_ACTION_THROW))clear_item_macro(app);
    /* A local choice refers to the previous map. A live server direction
     * request can still own its own input unless its target was cancelled. */
    if(!app->view.direction.server || app->view.direction.targeting) {
        app->view.direction=(SvDirectionView){0};
        app->direction_result=(SvDirectionResult){0};
    }
    app->pending_directional=SV_DIRECTIONAL_NONE;
    app->pending_combat=SV_COMBAT_NONE;app->view.combat_pending=false;
    if(app->item_action.action==SV_ITEM_ACTION_THROW) {
        app->item_action=(SvOwnedItemAction){0};
        if(app->item_selector.local) {
            sv_item_selector_reset(&app->item_selector);
            app->view.item_selector=app->item_selector.view;
        }
    }
    app->keymap.prefix=0;
    map_context(app);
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
SvResult sv_app_clear_message_topline(SvApp *app,uint64_t generation,bool macro_prompt)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(!macro_prompt || !message_option(app,"keep_topline")) {
        app->view.message_topline_visible=false;
        app->view.message_topline=(SvMessage){0};
    }
    return SV_OK;
}
SvResult sv_app_set_message_sink(SvApp *app, SvMessageSink sink)
{
    if (app->busy) return SV_BUSY;
    if (app->message_sink.reset) app->message_sink.reset(app->message_sink.context);
    app->message_sink = sink;
    return SV_OK;
}
SvResult sv_app_set_message_history(SvApp *app,SvMessageHistory *history)
{
    if(!app)return SV_INVALID;
    if(app->busy)return SV_BUSY;
    SvMessage pending;
    if(app->session && sv_session_peek_message(app->session,&pending)==SV_OK)return SV_BUSY;
    app->message_history=history;
    return SV_OK;
}
SvMessageHistory *sv_app_message_history(const SvApp *app)
{ return app?app->message_history:NULL; }
SvResult sv_app_message_options(SvApp *app,const SvSettingsOptions *options,const char *account)
{
    if(!app || !options || (account && strlen(account)>=sizeof(app->message_account)))return SV_INVALID;
    if(app->busy)return SV_BUSY;
    app->message_options=*options;
    if(account)strcpy(app->message_account,account);
    if(app->message_sink.options)app->message_sink.options(app->message_sink.context,
        message_option(app,"clone_to_stdout"),message_option(app,"clone_to_file"));
    return SV_OK;
}
SvResult sv_app_set_message_reactions(SvApp *app,SvMessageReactions reactions)
{
    if(!app)return SV_INVALID;
    if(app->busy)return SV_BUSY;
    app->message_reactions=reactions;return SV_OK;
}
static SvResult local_message(SvApp *app,const unsigned char *bytes,size_t length)
{
    if(!bytes || length>=SV_MESSAGE_BYTES || memchr(bytes,0,length))return SV_INVALID;
    SvChange decoded={.kind=SV_CHANGE_MESSAGE,.message={.length=length,.local=true}};
    memcpy(decoded.message.bytes,bytes,length);
    SvSessionChange change=sv_session_apply(app->session,&decoded);
    if(change.result!=SV_OK)return change.result;
    decoded.message.sequence=sv_session_messages(app->session).revision;
    if(!app->message_history){message_topline(app,&decoded.message);message_sink(app,&decoded.message,NULL);}
    SvResult result=consume_messages(app,NULL);
    if(result!=SV_OK)return result;
    app->view.messages=sv_session_messages(app->session);
    app->view.hud=sv_session_hud(app->session);
    app->view.hud.generation=app->view.generation;
    publish(app,SV_PRESENT_MESSAGE,now(app),decoded.message.sequence,
        length && bytes[0]==253);
    return SV_OK;
}
static SvResult reaction_local_message(void *context,const unsigned char *bytes,size_t length)
{ return local_message(context,bytes,length); }
SvResult sv_app_local_message(SvApp *app,uint64_t generation,const unsigned char *bytes,size_t length)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    app->busy=1;result=local_message(app,bytes,length);app->busy=0;
    if(result!=SV_OK)fail_session(app,result);
    return result;
}
SvResult sv_app_message_time(SvApp *app,uint64_t generation,time_t wall_time)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(!app->message_history || !message_option(app,"time_stamp_chat"))return SV_OK;
    struct tm *date=localtime(&wall_time);
    if(!date)return SV_INVALID;
    int hour=date->tm_hour,minute=date->tm_min;
    if(hour!=app->stamp_hour || (minute==30 && app->stamp_minute!=30)) {
        if(app->stamp_hour!=-1) {
            unsigned char text[80];
            int length=snprintf((char *)text,sizeof(text),"\374\376\377y[%04d/%02d/%02d - %02d:%02dh]",
                date->tm_year+1900,date->tm_mon+1,date->tm_mday,date->tm_hour,date->tm_min);
            if(length<0 || (size_t)length>=sizeof(text))return SV_INVALID;
            result=sv_app_local_message(app,generation,text,(size_t)length);
            if(result!=SV_OK)return result;
        }
        app->stamp_hour=hour;app->stamp_minute=minute;
    }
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
    app->route = (SvMapRoute){0};
    app->view.map_interaction=(SvMapInteractionView){0};
    app->view.target_interaction=(SvTargetInteractionView){0};
    app->view.direction=(SvDirectionView){0};
    app->direction_result=(SvDirectionResult){0};
    app->direction_sequence=app->direction_target_completion=0;
    app->direction_blocked=false;
    app->pending_directional=SV_DIRECTIONAL_NONE;
    app->pending_combat=SV_COMBAT_NONE;app->view.combat_pending=false;
    app->pending_command_clear = SV_COMMAND_CLEAR_NONE;
    app->pending_message[0] = 0;
    app->view.message_input = (SvMessageInputView){0};
    app->item_chat_mode = SV_ITEM_CHAT_GLOBAL;
    app->input_preferences=NULL;
    clear_form_macro_actions(app);
    sv_preferences_destroy(app->form_preferences);app->form_preferences=NULL;
    strcpy(app->form_body,"Player");app->form_effect_at=app->form_keymap_at=app->form_deferred_actions=0;
    app->form_macros_ready=false;
    app->startup_ins=NULL;
    app->startup_ins_waiting=false;
    app->startup_ins_at=app->startup_ins_count=0;
    app->item_inscription_batch=(SvItemInscriptionBatch){0};
    clear_item_macro(app);
    app->store_input=(SvStoreInput){0};
    app->store_selector_sequence=app->store_kick=0;
    app->store_bag=-1;
    app->store_item_action=app->view.store_book=app->view.store_chat=false;
    app->view.store_list_sequence=0;
    sv_skills_input_reset(&app->skills_input);
    sv_spells_input_reset(&app->spells_input);
    app->spell_item_sequence=app->spell_direction_sequence=0;
    app->spell_from_abilities=app->spell_from_item=false;
    app->server_spell_sequence=0;
    app->target_pointer_active=app->target_pointer_confirm=app->target_pointer_wait=app->target_pointer_burst=false;
    app->target_message_mode=app->suppress_message_topline=false;
    app->target_cancel_pending=false;
    app->look_steps_pending=0;app->look_edge_ping=0;
    app->target_start_revision=0;
    app->target_topline_revision=0;
    app->keymap.prefix = app->keymap.last_direction = 0;
    sv_quantity_reset(&app->quantity);
    memset(&app->server_input,0,sizeof(app->server_input));
    sv_item_selector_reset(&app->item_selector);
    app->view.item_selector=app->item_selector.view;
    app->item_action=(SvOwnedItemAction){0};
    app->item_action_sequence=0;
    app->item_chemical_bag=-1;
    app->item_chemical_bag_generation=0;
    app->item_c025_parent=false;
    app->view.item_action_pending=app->view.item_parent_active=false;
    app->view.item_browse_sequence=0;
    app->view.item_browse_bag=-1;
    app->document_input=(SvDocumentInput){0};
    app->command_pending = app->master_commands = false;
    app->command = (SvCommand){0};
    app->input_started_ns = app->input_sequence = 0;
    app->view.request = (SvKeyRequest){0};
    app->view.request_draft=(SvServerRequestDraft){0};
    app->view.temporary=(SvTemporarySurfaces){0};
    app->view.context = SV_CONTEXT_GAME;
    app->view.active = 0;
    app->view.messages = (SvMessages){0};
    app->view.message_topline=(SvMessage){0};app->view.message_topline_visible=false;
    app->view.message_topline_revision=0;
    app->message_reaction_state=(SvMessageReactionState){0};
    app->message_character[0]=0;
    app->view.notice[0]=0;
    app->view.ping = (SvPingTelemetry){0};
    app->view.identity = (SvCharacterIdentity){0};
    app->view.title = (SvTitle){0};
    app->view.movement = (SvMovementState){0};
    app->view.menu_search_requested = false;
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
        sv_settings_options_defaults(&app->message_options);
        app->stamp_hour=app->stamp_minute=-1;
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
    app->view.target_interaction.generation=app->view.generation;
    sv_map_interaction_reset(&app->map_input,app->view.generation);
    app->view.map_interaction=app->map_input.view;
    app->view.status = (SvStatus){0};
    app->view.hud = (SvHud){.generation = app->view.generation};
    app->view.executor_failed = 0;
    app->protocol = sv_protocol_create(version);
    app->session = sv_session_create();
    if (!app->protocol || !app->session) { fail_session(app, SV_NO_MEMORY); return SV_NO_MEMORY; }
    sv_session_enable_bags(app->session, sv_item_bags_supported(version));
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
    result=pump_form_macros(app);if(result!=SV_OK)return result;
    sv_flush_frame(&app->flush, now_ms);
    return sv_app_message_time(app,generation,time(NULL));
}
const SvItems *sv_app_items(const SvApp *app)
{ return app ? sv_session_items(app->session) : NULL; }

const SvSkills *sv_app_skills(const SvApp *app)
{ return app ? sv_session_skills(app->session) : NULL; }
const SvSkillsView *sv_app_skills_view(const SvApp *app)
{ return app ? &app->skills_input.view : NULL; }
static SvResult pump_skills(SvApp *app)
{
    SvSkillsInput *input=&app->skills_input;
    if(!app->session)return SV_OK;
    /* Local folding is committed once when the intent is accepted; output
     * retries only enqueue remaining wire commands. dev=-1 then preserves it. */
    for(int id=1;id<SV_SKILL_COUNT;++id)if(input->dirty[id]) {
        SvResult r=sv_session_set_skill_development(app->session,id,input->development[id]);
        if(r!=SV_OK)return r;
        input->dirty[id]=false;
    }
    while(input->command_at<input->command_count) {
        SvSkillCommand *command=&input->commands[input->command_at];
        SvResult r=command->raise?sv_protocol_send_skill_mod(app->protocol,command->id):
            sv_protocol_send_skill_dev(app->protocol,command->id,command->dev);
        if(r!=SV_OK)return r;
        ++input->command_at;
    }
    input->command_at=input->command_count=0;
    sv_skills_input_sync(input,sv_app_skills(app),input_option(app,"hide_unusable_skills"));
    return SV_OK;
}
/* A normal owner Escape may precede the next Skills command in a scoped PRF.
 * Retain only that bounded transition; arbitrary gameplay tails stay in C053. */
static bool skills_macro_owner_tail(const SvApp *app)
{
    if(!app->skills_macro||app->input_macro_at>=app->input_macro_size)return false;
    size_t at=app->input_macro_at+1;
    for(unsigned escapes=0;at<app->input_macro_size&&escapes<2&&app->input_macro[at]==27;++escapes)++at;
    return at<app->input_macro_size&&(app->input_macro[at]=='G'||app->input_macro[at]=='m');
}
static SvResult skills_complete(SvApp *app,SvResult result)
{
    if(result!=SV_OK&&result!=SV_WAITING)return result;
    SvSkillsInput *input=&app->skills_input;
    bool executing=false;
    if(input->chosen&&input->view.choice.kind==SV_SKILL_CHOICE_LOCAL) {
        int id=input->view.choice.id;
        if(id!=SV_ABILITY_OPEN_MIND&&id!=SV_ABILITY_CLOAK)return SV_INVALID;
        input->chosen=false;input->view.surface=SV_SKILLS_CLOSED;
        input->view.hint[0]=0;app->view.notice[0]=0;
        /* A completed local command consumes this menu owner and its macro tail.
         * The combat path retains an admitted packet under output pressure. */
        clear_item_macro(app);map_context(app);
        return sv_app_combat_action(app,input->view.generation,
            id==SV_ABILITY_OPEN_MIND?SV_COMBAT_TELEKINESIS:SV_COMBAT_CLOAK);
    }
    if(input->chosen&&input->view.choice.kind==SV_SKILL_CHOICE_SELECTED) {
        SvSpellContext context=spell_context(app);
        SvResult opened=sv_spells_input_open(&app->spells_input,&context,&input->view.choice,app->skills_macro);
        if(opened!=SV_OK&&opened!=SV_WAITING&&opened!=SV_UNSUPPORTED)return opened;
        input->view.hint[0]=0;
        snprintf(app->view.notice,sizeof(app->view.notice),"%.159s",app->spells_input.view.notice);
        executing=app->spells_input.view.stage!=SV_SPELL_CLOSED;
        if(executing){app->spell_from_abilities=true;input->view.surface=SV_SKILLS_CLOSED;
            input->view.hint[0]=0;app->view.notice[0]=0;}
        else snprintf(input->view.hint,sizeof(input->view.hint),"%.159s",app->spells_input.view.notice);
    }
    if(input->flush_macro||(input->chosen&&!executing)||
       (!executing&&input->view.surface==SV_SKILLS_CLOSED&&!skills_macro_owner_tail(app))) {
        app->input_macro_at=app->input_macro_size=0;
        input->flush_macro=false;
    }
    if(input->view.hint[0])snprintf(app->view.notice,sizeof(app->view.notice),"%s",input->view.hint);
    input->chosen=false;
    SvResult sent=pump_skills(app);
    if(sent==SV_OK&&executing)sent=pump_spells(app,true);
    map_context(app);publish(app,SV_PRESENT_INPUT,now(app),0,1);
    /* A pending command belongs to this interaction and is retried by tick. */
    return sent==SV_BACKPRESSURE?SV_OK:sent;
}
static SvResult skills_available(SvApp *app,uint64_t generation)
{
    SvResult r=accepts(app,generation);
    if(r!=SV_OK)return r;
    if(app->view.paused||app->view.request.pending||app->view.temporary.document_open||
       app->view.temporary.store_open||app->view.temporary.sell_pending)return SV_BUSY;
    if(app->skills_input.view.surface==SV_SKILLS_CLOSED)return SV_STALE;
    sv_skills_input_sync(&app->skills_input,sv_app_skills(app),input_option(app,"hide_unusable_skills"));
    app->skills_input.safe_macros=input_option(app,"safe_macros");
    return SV_OK;
}
SvResult sv_app_skills_open(SvApp *app,uint64_t generation,bool abilities)
{
    SvResult r=accepts(app,generation);
    if(r!=SV_OK)return r;
    if(app->view.context!=SV_CONTEXT_GAME||app->view.message_input.active||
       direction_input_busy(app)||app->direction_blocked||app->command_pending||app->pending_combat)return SV_BUSY;
    replace_waiting_item_macro(app);
    cancel_route(app);
    sv_skills_input_open(&app->skills_input,sv_app_skills(app),generation,abilities,
        input_option(app,"always_show_lists"),input_option(app,"hide_unusable_skills"));
    /* No active abilities is a safe-macro failure, unlike an owner Escape. */
    if(app->skills_macro&&app->skills_input.view.surface==SV_SKILLS_CLOSED&&input_option(app,"safe_macros"))
        app->skills_input.flush_macro=true;
    return skills_complete(app,SV_OK);
}
static SvResult skills_key(SvApp *app,uint64_t generation,unsigned char key,bool macro)
{
    SvResult r=skills_available(app,generation);
    if(r!=SV_OK)return r;
    if(app->skills_input.view.surface==SV_SKILLS_TREE&&
       app->skills_input.view.prompt==SV_SKILLS_PROMPT_NONE&&key==':') {
        /* The shared message editor retains the Skills context as its parent. */
        return open_message_editor(app);
    }
    if(key==20||(key=='?'&&app->skills_input.view.surface==SV_SKILLS_TREE&&
       app->skills_input.view.prompt==SV_SKILLS_PROMPT_NONE)) {
        snprintf(app->skills_input.view.hint,sizeof(app->skills_input.view.hint),
            "%s",key==20?"Capture is not available here yet.":"Guide is not available here yet.");
        return skills_complete(app,SV_OK);
    }
    r=sv_skills_input_key(&app->skills_input,sv_app_skills(app),key,macro);
    return skills_complete(app,r);
}
SvResult sv_app_skills_key(SvApp *app,uint64_t generation,unsigned char key)
{return skills_key(app,generation,key,false);}
SvResult sv_app_skills_pick(SvApp *app,uint64_t generation,int id)
{
    SvResult r=skills_available(app,generation);
    return r==SV_OK?skills_complete(app,sv_skills_input_pick(&app->skills_input,sv_app_skills(app),id,false)):r;
}
SvResult sv_app_skills_choose(SvApp *app,uint64_t generation,int id)
{
    SvResult r=skills_available(app,generation);
    return r==SV_OK?skills_complete(app,sv_skills_input_pick(&app->skills_input,sv_app_skills(app),id,true)):r;
}
SvResult sv_app_skills_raise(SvApp *app,uint64_t generation)
{return skills_key(app,generation,'6',false);}
SvResult sv_app_skills_toggle(SvApp *app,uint64_t generation)
{return skills_key(app,generation,13,false);}
SvResult sv_app_skills_toggle_unavailable(SvApp *app,uint64_t generation)
{
    SvResult r=skills_available(app,generation);
    if(r!=SV_OK)return r;
    if(app->skills_input.view.surface!=SV_SKILLS_TREE||
       app->skills_input.view.prompt!=SV_SKILLS_PROMPT_NONE)return SV_BUSY;
    if(app->skills_input.command_count)return SV_BACKPRESSURE;
    sv_skills_input_toggle_unavailable(&app->skills_input,sv_app_skills(app));
    return skills_complete(app,SV_OK);
}
SvResult sv_app_skills_prompt(SvApp *app,uint64_t generation,SvSkillsPrompt prompt)
{
    SvResult r=skills_available(app,generation);
    if(r!=SV_OK)return r;
    if(prompt<SV_SKILLS_PROMPT_SEARCH||prompt>SV_SKILLS_PROMPT_ABILITY)return SV_INVALID;
    if((prompt==SV_SKILLS_PROMPT_ABILITY)!=(app->skills_input.view.surface==SV_SKILLS_ABILITIES))return SV_INVALID;
    sv_skills_input_prompt(&app->skills_input,prompt,false);
    return skills_complete(app,SV_OK);
}
SvResult sv_app_skills_search(SvApp *app,uint64_t generation)
{return sv_app_skills_prompt(app,generation,SV_SKILLS_PROMPT_SEARCH);}
SvResult sv_app_skills_text(SvApp *app,uint64_t generation,const char *utf8)
{
    SvResult r=skills_available(app,generation);
    return r==SV_OK?skills_complete(app,sv_skills_input_text(&app->skills_input,utf8)):r;
}
SvResult sv_app_skills_edit(SvApp *app,uint64_t generation,SvEditKey key)
{
    SvResult r=skills_available(app,generation);
    return r==SV_OK?skills_complete(app,sv_skills_input_edit(&app->skills_input,sv_app_skills(app),key)):r;
}
SvResult sv_app_skills_page_rows(SvApp *app,uint64_t generation,int count)
{
    SvResult r=accepts(app,generation);
    if(r!=SV_OK)return r;
    sv_skills_input_page_rows(&app->skills_input,count);return SV_OK;
}
SvResult sv_app_skills_scroll(SvApp *app,uint64_t generation,int lines)
{
    SvResult r=skills_available(app,generation);if(r!=SV_OK)return r;
    SvSkillsView *view=&app->skills_input.view;
    int limit=view->row_count-view->visible_rows;
    if(limit<0)limit=0;
    if(lines>SV_SKILL_COUNT)lines=SV_SKILL_COUNT;
    if(lines< -SV_SKILL_COUNT)lines= -SV_SKILL_COUNT;
    app->skills_input.manual_scroll=true;
    view->top+=lines;if(view->top<0)view->top=0;if(view->top>limit)view->top=limit;
    ++view->revision;publish(app,SV_PRESENT_INPUT,now(app),0,1);return SV_OK;
}

SvAppView sv_app_view(const SvApp *app)
{
    SvAppView view = app->view;
    view.message_audio_pending=app->message_reaction_state.message_audio_pending;
    view.idle_audio_pending=app->message_reaction_state.idle_audio_pending;
    view.message_page_sequence=app->message_reaction_state.message_page_sequence;
    view.idle_audio_sequence=app->message_reaction_state.idle_audio_sequence;
    view.insanity_death=app->message_reaction_state.insanity_death;
    view.quantity_active = app->quantity.active;
    view.quantity_completed = app->quantity.completed;
    view.roguelike=app->keymap.rogue;
    view.skills=app->skills_input.view;
    view.spells=&app->spells_input.view;
    view.store=sv_session_store(app->session);
    view.store_revision=view.store?view.store->revision:0;
    view.store_input=&app->store_input;
    view.store_stage=app->store_input.stage;
    view.document=sv_session_document(app->session);
    view.document_input=sv_document_input_view(&app->document_input);
    if(view.document) {
        view.document_input.search_available=sv_protocol_document_search(app->protocol);
        view.document_input.regexp_available=sv_protocol_document_regexp(app->protocol);
    }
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
    sv_map_route_tiles(&app->route_tiles, NULL);
    return sv_protocol_configure_map(app->protocol,config);
}
SvResult sv_app_configure_route(SvApp *app, uint64_t generation, const SvVisualDefinitions *visuals)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    sv_map_route_tiles(&app->route_tiles, visuals);
    finish_route_run(app);
    app->route = (SvMapRoute){0};
    return SV_OK;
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
    if(app->view.target_interaction.active||app->view.target_interaction.pending||
       app->view.paused||app->view.request.pending||app->quantity.active||app->quantity.completed||
       app->view.temporary.store_open||app->view.temporary.document_open||
       app->view.direction.sequence)return SV_BUSY;
    if(!sv_session_overview(app->session))return SV_UNSUPPORTED;
    uint64_t revision=app->map_input.view.revision;
    bool was_overview=app->map_input.view.overview;
    result=sv_map_interaction_action(&app->map_input,sv_session_overview(app->session),
        app->protocol,sv_session_hud(app->session),sv_map_rows(sv_session_map(app->session)),action,x,y);
    if(result==SV_OK||app->map_input.view.revision!=revision)replace_waiting_item_macro(app);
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
SvResult sv_app_activity_action(SvApp *app, uint64_t generation, SvActivityAction action)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (app->view.context != SV_CONTEXT_GAME || app->view.direction.sequence ||
        app->direction_blocked || app->command_pending || app->pending_combat ||
        (app->input_macro_size&&!app->item_macro_waiting_child) ||
        direction_input_busy(app)) return SV_BUSY;
    if (app->pending_directional != SV_DIRECTIONAL_NONE) return SV_BACKPRESSURE;
    result = pump_command_clear(app);
    if (result != SV_OK) return result;
    result=sv_protocol_send_activity(app->protocol, action);
    if(result==SV_OK)replace_waiting_item_macro(app);
    return result;
}
SvResult sv_app_menu_search(SvApp *app, uint64_t generation)
{
    if (!app) return SV_INVALID;
    bool stop = app->view.menu_search_requested;
    SvResult result = sv_app_activity_action(app, generation,
        stop ? SV_ACTIVITY_STOP_SEARCH : SV_ACTIVITY_SEARCH);
    if (result != SV_OK) return result;

    app->view.menu_search_requested = !stop && input_option(app, "always_repeat");
    if (stop || app->view.menu_search_requested)
        publish(app, SV_PRESENT_INPUT, now(app), 0, 1);
    return SV_OK;
}
static SvResult target_action(SvApp *app,uint64_t generation,SvTargetAction action,int direction,bool pointer)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    SvTargetInteractionView *target=&app->view.target_interaction;
    if(app->view.paused||app->view.request.pending||app->quantity.active||app->quantity.completed||
       app->view.temporary.store_open||app->view.temporary.document_open||
       app->view.temporary.sell_pending||
       (app->view.direction.sequence&&!app->view.direction.targeting))return SV_BUSY;
    if(target->cell_inspection&&!pointer&&action!=SV_TARGET_CANCEL)return SV_WAITING;
    bool start=action==SV_TARGET_START||action==SV_TARGET_LOOK||action==SV_TARGET_FRIENDLY;
    if(target->active&&target->manual&&action==SV_TARGET_DIRECTION){
        if(direction<1||direction>9)return SV_INVALID;
        /* The server bounds manual movement by the level, not our viewport.
         * Wait for each step's coordinates so key repeat cannot cross an edge
         * using the same stale position several times. */
        if(!app->target_manual_ready||!target->cursor_visible||!target->cell_valid||app->target_step_wait||
           (app->target_pointer_burst&&app->target_pointer_wait))return SV_WAITING;
        static const int dx[10]={0,-1,0,1,-1,0,1,-1,0,1};
        static const int dy[10]={0,1,1,1,0,0,0,-1,-1,-1};
        int x=target->cell_x+dx[direction],y=target->cell_y+dy[direction];
        if(!target_cell_selectable(sv_session_map(app->session),x,y))return SV_WAITING;
    }
    if(!pointer) {
        if(action==SV_TARGET_CONFIRM&&app->target_pointer_active) {
            app->target_pointer_confirm=true;return SV_OK;
        }
        app->target_pointer_active=app->target_pointer_confirm=app->target_pointer_wait=app->target_pointer_burst=false;
    }
    if(start) {
        if(target->active||target->pending||app->map_input.view.overview||
           app->map_input.view.locate||app->map_input.view.pending)return SV_BUSY;
        /* A target opened by the existing server direction remains its child. */
        if(!app->view.direction.sequence)replace_waiting_item_macro(app);
        target->active=action!=SV_TARGET_FRIENDLY;target->look=action==SV_TARGET_LOOK;
        target->manual=false;target->cancelled=false;target->cursor_visible=false;
        ++target->epoch;app->target_start_revision=sv_session_target(app->session).revision;
        app->target_step_wait=false;
        app->target_message_mode=false;app->view.notice[0]=0;
        app->target_cancel_pending=false;
        app->view.message_topline_visible=false;direction=0;
        SvMap *map=(SvMap *)sv_session_map(app->session);
        if(map)(void)sv_map_set_indicator(map,generation,SV_MAP_HOVER,0,0,false);
    } else {
        if(!target->active)return SV_STALE;
        if(action==SV_TARGET_CANCEL) {
            /* Hostile confirmation already owns the completion result once
             * admitted, even while its exact packet waits for output space.
             * A later close cannot report cancellation after confirming wire5. */
            if(target->pending&&!target->look&&app->target_pending_action==SV_TARGET_CONFIRM)
                return SV_STALE;
            /* An admitted init/navigation still belongs to the ordered wire
             * stream. Retain the cancellation behind it rather than silently
             * dropping the mandatory action while output is full. */
            if(target->pending) {
                if(!app->target_cancel_pending){app->target_cancel_pending=true;++target->epoch;++target->revision;}
                publish(app,SV_PRESENT_INPUT,now(app),0,0);return SV_OK;
            }
            finish_target(app,true);
            ++target->revision;app->view.notice[0]=0;
            app->view.message_topline_visible=false;
            map_context(app);target_marker(app);
            (void)pump_direction(app,false,false);
            publish(app,SV_PRESENT_INPUT,now(app),target->completion_sequence,0);
            return SV_OK;
        }
        if(target->pending)return SV_BUSY;
        if(action==SV_TARGET_DIRECTION) {
            if(direction<1||direction>9)return SV_INVALID;
            if(target->manual)direction+=128;
        } else if(action==SV_TARGET_TOGGLE)direction=128;
        else if(action==SV_TARGET_CONFIRM) {
            if(target->look&&!target->manual)return SV_WAITING;
            direction=target->manual?133:5;
        } else return SV_INVALID;
        app->view.notice[0]=0;
    }
    app->target_pending_action=action;app->target_pending_direction=direction;
    target->pending=true;++target->revision;
    result=pump_target(app,false);
    if(result==SV_OK) {
        SvResult direction=pump_direction(app,false,false);
        if(direction!=SV_OK&&direction!=SV_WAITING&&direction!=SV_BACKPRESSURE)return direction;
    }
    publish(app,SV_PRESENT_INPUT,now(app),target->completion_sequence,1);
    return result==SV_OK||result==SV_WAITING||result==SV_BACKPRESSURE?SV_OK:result;
}
SvResult sv_app_target_action(SvApp *app,uint64_t generation,SvTargetAction action,int direction)
{return target_action(app,generation,action,direction,false);}
static SvResult start_direction(SvApp *app,int preset,
                                SvDirectionalAction command,uint64_t *sequence)
{
    if(!sequence||preset<0||preset>11)return SV_INVALID;
    if(app->view.direction.sequence||app->command_pending||app->pending_combat||direction_input_busy(app))return SV_BUSY;
    if(app->direction_sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
    *sequence=++app->direction_sequence;
    app->view.direction=(SvDirectionView){.sequence=*sequence,.command=command};
    if(preset)complete_direction(app,preset);
    else app->view.message_topline_visible=false;
    map_context(app);
    publish(app,SV_PRESENT_INPUT,now(app),*sequence,!preset);
    return SV_OK;
}
static SvResult begin_direction(SvApp *app,uint64_t generation,int preset,
                                SvDirectionalAction command,uint64_t *sequence)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    result=start_direction(app,preset,command,sequence);
    if(result==SV_OK)replace_waiting_item_macro(app);
    return result;
}
SvResult sv_app_begin_direction(SvApp *app,uint64_t generation,int preset,uint64_t *sequence)
{
    return begin_direction(app,generation,preset,SV_DIRECTIONAL_NONE,sequence);
}
SvResult sv_app_take_direction(SvApp *app,uint64_t generation,uint64_t sequence,
                               SvDirectionResult *selected)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(!selected)return SV_INVALID;
    SvDirectionView *direction=&app->view.direction;
    if(!sequence||direction->sequence!=sequence||direction->server||
       direction->command!=SV_DIRECTIONAL_NONE||direction->combat)return SV_STALE;
    if(!direction->ready)return SV_WAITING;
    if(direction_input_busy(app))return SV_BUSY;
    *selected=app->direction_result;
    *direction=(SvDirectionView){0};
    map_context(app);
    publish(app,SV_PRESENT_INPUT,now(app),sequence,0);
    return SV_OK;
}
static SvResult begin_combat(SvApp *app,uint64_t generation,SvCombatAction action,int preset)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(action<=SV_COMBAT_NONE||action>SV_COMBAT_CLOAK)return SV_INVALID;
    if(action==SV_COMBAT_THROW)return sv_app_item_action(app,generation,SV_ITEM_ACTION_THROW,'v',0,-1);
    if(app->view.context!=SV_CONTEXT_GAME||app->direction_blocked||app->command_pending||
       app->pending_combat||app->item_action.action||direction_input_busy(app))return SV_BUSY;
    replace_waiting_item_macro(app);
    if(action==SV_COMBAT_FIRE||action==SV_COMBAT_STEAL||action==SV_COMBAT_SPIKE) {
        uint64_t sequence;
        result=start_direction(app,preset,SV_DIRECTIONAL_NONE,&sequence);
        if(result!=SV_OK)return result;
        app->view.direction.combat=action;
        map_context(app);
        result=pump_direction(app,false,false);
        if(result!=SV_OK&&result!=SV_WAITING)return result;
    } else {
        app->pending_combat=action;app->pending_combat_direction=0;
        map_context(app);
        result=pump_combat_packet(app);
        if(result!=SV_OK)return result;
    }
    publish(app,SV_PRESENT_INPUT,now(app),app->view.direction.sequence,1);
    return SV_OK;
}
SvResult sv_app_combat_action(SvApp *app,uint64_t generation,SvCombatAction action)
{return begin_combat(app,generation,action,0);}
SvResult sv_app_direction_action(SvApp *app,uint64_t generation,uint64_t sequence,
                                 SvDirectionAction action,int selected)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    SvDirectionView *direction=&app->view.direction;
    if(!sequence||direction->sequence!=sequence||direction->ready)return SV_STALE;
    if(!direction->active)return SV_BUSY;
    if(action==SV_DIRECTION_TARGET) {
        direction->targeting=true;
        app->direction_target_completion=app->view.target_interaction.completion_sequence;
        result=sv_app_target_action(app,generation,SV_TARGET_START,0);
        if(result!=SV_OK) {
            direction->targeting=false;
            map_context(app);
        }
        return result;
    }
    if(action==SV_DIRECTION_CANCEL)selected=0;
    else if(action!=SV_DIRECTION_SELECT||selected<1||selected>11)return SV_INVALID;
    complete_direction(app,selected);
    map_context(app);
    result=pump_direction(app,false,false);
    if(app->spell_direction_sequence==sequence&&
       (result==SV_OK||result==SV_WAITING||result==SV_BACKPRESSURE))
        return spells_complete(app,SV_OK);
    publish(app,SV_PRESENT_INPUT,now(app),sequence,0);
    if (app->item_action.direction_sequence==sequence &&
        (result==SV_OK || result==SV_WAITING || result==SV_BACKPRESSURE))
        return refresh_item_selector(app,!app->change_pending && !sv_protocol_pending(app->protocol));
    return result==SV_WAITING||result==SV_BACKPRESSURE?SV_OK:result;
}
SvResult sv_app_direction_cell(SvApp *app,uint64_t generation,uint64_t sequence,int x,int y)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    const SvDirectionView *direction=&app->view.direction;
    if(!sequence||direction->sequence!=sequence||direction->ready)return SV_STALE;
    if(!direction->active||direction->targeting)return SV_BUSY;
    const SvMap *map=sv_session_map(app->session);
    if(x<0||x>=SV_MAP_COLUMNS||y<0||y>=sv_map_rows(map))return SV_INVALID;
    if(!target_cell_selectable(map,x,y))return SV_WAITING;
    result=sv_app_direction_action(app,generation,sequence,SV_DIRECTION_TARGET,0);
    if(result!=SV_OK)return result;
    return sv_app_target_cell(app,generation,x,y,true);
}
SvResult sv_app_set_direction_blocked(SvApp *app,uint64_t generation,bool blocked)
{
    SvResult result=accepts(app,generation);
    if(result==SV_OK) {
        bool closed_parent=app->direction_blocked&&!blocked&&app->item_c025_parent&&
            !app->item_action.action&&app->spells_input.view.stage==SV_SPELL_CLOSED&&
            app->item_selector.view.phase==SV_ITEM_SELECT_CLOSED&&!app->view.request.pending&&
            !app->view.direction.sequence&&!sv_session_item_request(app->session).pending&&
            !sv_session_spell_request(app->session).pending;
        app->direction_blocked=blocked;
        if(closed_parent) {
            app->item_c025_parent=false;
            app->item_chemical_bag=-1;app->item_chemical_bag_generation=0;
            if(app->item_macro_waiting_child)clear_item_macro(app);
        }
    }
    return result;
}
SvResult sv_app_target_cell(SvApp *app,uint64_t generation,int x,int y,bool confirm)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    if(!app->view.target_interaction.active)return SV_STALE;
    if(app->view.target_interaction.cell_inspection)return SV_WAITING;
    if(x==-1&&y==-1&&!confirm){
        app->target_pointer_active=app->target_pointer_confirm=false;
        map_context(app);target_marker(app);publish(app,SV_PRESENT_INPUT,now(app),0,0);return SV_OK;
    }
    if(app->target_pointer_burst)return SV_WAITING;
    if(app->view.paused||app->view.request.pending||app->quantity.active||app->quantity.completed||
       app->view.temporary.store_open||app->view.temporary.document_open||app->view.temporary.sell_pending)return SV_BUSY;
    if(x<0||x>=SV_MAP_COLUMNS||y<0||y>=sv_map_rows(sv_session_map(app->session)))return SV_INVALID;
    if(!target_cell_selectable(sv_session_map(app->session),x,y))return SV_WAITING;
    bool manual_requested=app->view.target_interaction.pending&&app->target_pending_action==SV_TARGET_TOGGLE?
        !app->view.target_interaction.manual:app->view.target_interaction.manual;
    if(!manual_requested&&!confirm)return SV_WAITING;
    /* A click freezes its cell until it is acknowledged or cancelled. Motion
     * is otherwise coalesced, never queued once for every pixel crossed. */
    if(app->target_pointer_confirm)return SV_WAITING;
    if(app->target_pointer_active&&!confirm&&app->target_pointer_x==x&&app->target_pointer_y==y)return SV_OK;
    if(!app->target_pointer_active){
        app->target_pointer_deadline=0;
        app->target_pointer_progress=false;
        app->target_pointer_burst=false;
    }
    app->target_pointer_active=true;app->target_pointer_confirm=confirm;
    app->target_pointer_x=x;app->target_pointer_y=y;
    /* Auto ignores motion. A click explicitly enters manual, keeping the
     * same frozen cell/confirmation intent through retained output. */
    if(!manual_requested&&!app->view.target_interaction.pending){
        result=target_action(app,generation,SV_TARGET_TOGGLE,0,true);
        if(result!=SV_OK)return result;
    }
    ++app->view.target_interaction.revision;map_context(app);target_marker(app);
    publish(app,SV_PRESENT_INPUT,now(app),0,0);return SV_OK;
}
SvResult sv_app_look_cell(SvApp *app,uint64_t generation,int x,int y)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    if(direction_input_busy(app)||app->view.direction.sequence)return SV_BUSY;
    if(!target_cell_selectable(sv_session_map(app->session),x,y))return SV_WAITING;
    result=sv_app_target_action(app,generation,SV_TARGET_LOOK,0);
    if(result!=SV_OK)return result;
    result=sv_app_target_cell(app,generation,x,y,true);
    if(result==SV_OK){
        app->view.target_interaction.cell_inspection=true;
        ++app->view.target_interaction.revision;
        publish(app,SV_PRESENT_INPUT,now(app),0,0);
    }
    return result;
}
static bool cell_look_awaiting_reply(const SvApp *app)
{
    const SvTargetInteractionView *target=&app->view.target_interaction;
    return target->cell_inspection&&!target->pending&&app->target_pending_action==SV_TARGET_CONFIRM;
}
static SvResult target_pointer_failed(SvApp *app,const char *notice)
{
    app->target_pointer_active=app->target_pointer_confirm=app->target_pointer_wait=app->target_pointer_burst=false;
    if(app->view.target_interaction.cell_inspection){
        finish_target(app,true);
        ++app->view.target_interaction.revision;
        target_topline(app,notice,strlen(notice));
        map_context(app);target_marker(app);
    }else
        snprintf(app->view.notice,sizeof(app->view.notice),"%s",notice);
    publish(app,SV_PRESENT_INPUT,now(app),0,0);
    return SV_WAITING;
}
static const int grid_directions[3][3]={{7,8,9},{4,5,6},{1,2,3}};

SvResult sv_app_cancel_route(SvApp *app, uint64_t generation)
{
    SvResult result = accepts(app, generation);
    if (result == SV_OK) {
        cancel_route(app);
        if (app->pending_command_clear == SV_COMMAND_CLEAR_RUN) {
            result = pump_command_clear(app);
            if (result == SV_BACKPRESSURE) result = SV_OK;
        }
    }
    return result;
}

SvResult sv_app_walk_to_cell(SvApp *app, uint64_t generation, int x, int y)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (!map_movement_available(app,true)) return SV_BUSY;
    const SvMap *map = sv_session_map(app->session);
    SvMapIndicator self = sv_map_indicator(map, SV_MAP_SELF);
    if (!self.visible || !sv_map_cell(map, x, y)) return SV_WAITING;
    replace_waiting_item_macro(app);

    SvMapRoute *route = &app->route;
    if (x == self.x && y == self.y) {
        cancel_route(app);
        return SV_OK;
    }
    if (route->active && route->goal.x == x && route->goal.y == y) return SV_OK;
    route->walk_only = route->running || route->stop_ping ||
        app->pending_command_clear == SV_COMMAND_CLEAR_RUN;
    if (!route->open_run) finish_route_run(app);
    /* A new destination can replace the goal while the last step is in flight. */
    route->goal = (SvMapRouteCell){x, y};
    route->active = true;
    app->keymap.prefix = 0;
    return SV_OK;
}

static bool same_route_cell(SvMapRouteCell a, SvMapRouteCell b)
{
    return a.x == b.x && a.y == b.y;
}

static SvResult stop_route(SvApp *app, const char *reason)
{
    cancel_route(app);
    if (reason) {
        local_topline(app, reason, strlen(reason));
        publish(app, SV_PRESENT_INPUT, now(app), 0, 0);
    }
    return SV_OK;
}

static SvResult brake_open_run(SvApp *app, uint64_t time_ms)
{
    SvMapRoute *route = &app->route;
    SvResult result = sv_protocol_stop_run_and_ping(app->protocol, &route->stop_ping);
    if (result != SV_OK) return result;
    sv_session_ping_sent(app->session);
    app->view.ping = sv_session_ping(app->session);
    route->running = route->awaiting = route->open_run = false;
    route->walk_only = true;
    route->deadline = time_ms + 3000;
    return SV_OK;
}

static SvResult tick_route(SvApp *app, uint64_t time_ms)
{
    enum { RUN_QUIET_MS = 750, WALK_TIMEOUT_MS = 3000 };
    SvMapRoute *route = &app->route;
    if (!route->active && !route->awaiting) return SV_OK;
    if (!map_movement_available(app,false)) return stop_route(app, NULL);
    if (app->change_pending || sv_protocol_pending(app->protocol) ||
        app->pending_directional != SV_DIRECTIONAL_NONE ||
        app->pending_command_clear != SV_COMMAND_CLEAR_NONE) return SV_WAITING;
    if (route->stop_ping) return time_ms < route->deadline ? SV_WAITING :
        stop_route(app, "Movement stopped.");

    const SvMap *map = sv_session_map(app->session);
    SvMapIndicator self = sv_map_indicator(map, SV_MAP_SELF);
    if (!self.visible) {
        finish_route_run(app);
        *route = (SvMapRoute){0};
        return SV_OK;
    }
    SvMapRouteCell here = {self.x, self.y};
    /* A wraith or probability traveller can go through the planned barriers. */
    bool can_run = !app->view.title.ghost && app->view.hud.blows.value < 254 &&
        sv_protocol_supports_clear_actions(app->protocol);
    if (route->running) {
        if (!can_run) return stop_route(app, "Movement stopped.");
        if (route->open_run && route->walk_only) return brake_open_run(app, time_ms);
        int dx = route->expected.x - route->from.x, dy = route->expected.y - route->from.y;
        int x = here.x - route->from.x, y = here.y - route->from.y;
        int step_x = (dx > 0) - (dx < 0), step_y = (dy > 0) - (dy < 0);
        int progress = dx ? x*step_x : y*step_y;
        int length = dx ? abs(dx) : abs(dy);
        if (progress < (int)route->progress || x != progress*step_x || y != progress*step_y ||
            (!route->open_run && progress > length)) return stop_route(app, "Movement stopped.");
        if (route->open_run && progress >= length) return brake_open_run(app, time_ms);
        if (progress == length) {
            finish_route_run(app);
            return pump_command_clear(app);
        }
        /* A visible monster, darkness or exhausted energy can interrupt RUN.
         * Some servers downgrade it to one WALK. Continue from the confirmed cell. */
        if ((unsigned)progress > route->progress) {
            route->progress = (unsigned)progress;
            route->deadline = time_ms + RUN_QUIET_MS;
        }
        if (time_ms < route->deadline) return SV_WAITING;
        if (route->open_run) return brake_open_run(app, time_ms);
        route->walk_only = true;
        finish_route_run(app);
        return pump_command_clear(app);
    } else if (route->awaiting) {
        if (same_route_cell(here, route->from) && time_ms < route->deadline)
            return SV_WAITING;
        route->awaiting = false;
        if (route->active && !same_route_cell(here, route->expected))
            return stop_route(app, "Movement stopped.");
    }
    if (!route->active || same_route_cell(here, route->goal)) return stop_route(app, NULL);

    /* On a fast connection, brake one cell early. Add space for delayed map
     * updates and stop commands as RTT rises. At high RTT, only use runs
     * with a natural stopping point. */
    int rtt = app->view.ping.latest_ms;
    if (rtt < app->view.ping.average_ms) rtt = app->view.ping.average_ms;
    if (rtt < 0) rtt = 0;
    unsigned brake_cells = rtt < 200 ? 1 + rtt/40 : 0;
    SvMapRouteStep step;
    if (!sv_map_route_next(map, &app->route_tiles, sv_session_levitating(app->session),
                           here, route->goal, can_run && !route->walk_only, brake_cells, &step))
        return stop_route(app, "No known path to that cell.");
    int direction = grid_directions[step.next.y - here.y + 1][step.next.x - here.x + 1];
    bool running = step.mode != SV_MAP_ROUTE_WALK;
    SvResult result = sv_protocol_send_directional(app->protocol,
        running ? SV_DIRECTIONAL_RUN : SV_DIRECTIONAL_WALK, direction);
    if (result != SV_OK) return result;
    route->from = here;
    route->expected = step.end;
    route->awaiting = true;
    route->running = running;
    route->open_run = step.mode == SV_MAP_ROUTE_RUN_OPEN;
    route->progress = 0;
    route->deadline = time_ms + (running ? RUN_QUIET_MS : WALK_TIMEOUT_MS);
    return SV_OK;
}
static SvResult move_cell_look(SvApp *app,const SvTargetInteractionView *target)
{
    if(app->change_pending||sv_protocol_pending(app->protocol))return SV_WAITING;
    int x=target->cell_x,y=target->cell_y;
    int goal_x=app->target_pointer_x,goal_y=app->target_pointer_y;
    unsigned char directions[SV_MAP_COLUMNS-1];
    size_t count=0;
    /* Each axis moves only toward the goal. The server may reject movement,
     * so send Inspect only after it reports the selected coordinates. */
    while(x!=goal_x||y!=goal_y){
        int dx=(goal_x>x)-(goal_x<x),dy=(goal_y>y)-(goal_y<y);
        directions[count++]=128+grid_directions[dy+1][dx+1];
        x+=dx;y+=dy;
    }
    /* The server can silently drop a move onto an outer wall. An ordered
     * pong distinguishes those missing replies from a slow connection. */
    bool edge=goal_x==0||goal_x==SV_MAP_COLUMNS-1||goal_y==0||
        goal_y==sv_map_rows(sv_session_map(app->session))-1;
    SvResult result=sv_protocol_send_look_path(app->protocol,directions,count,edge?&app->look_edge_ping:NULL);
    if(result!=SV_OK)return result;
    if(edge){
        sv_session_ping_sent(app->session);
        app->view.ping=sv_session_ping(app->session);
    }
    app->look_steps_pending=count;
    app->target_pointer_wait=app->target_pointer_progress=true;
    app->target_pointer_from_x=target->cell_x;app->target_pointer_from_y=target->cell_y;
    app->target_pointer_deadline=0;
    return SV_OK;
}
static SvResult move_cell_target(SvApp *app,const SvTargetInteractionView *target)
{
    if(app->change_pending||sv_protocol_pending(app->protocol))return SV_WAITING;
    unsigned char directions[SV_MAP_COLUMNS-1];size_t count=0;
    int x=target->cell_x,y=target->cell_y;
    /* A frozen mouse goal bounds the complete path within this viewport.
     * Send its ordered steps together; confirm only the server-reported goal. */
    while(x!=app->target_pointer_x||y!=app->target_pointer_y) {
        int dx=(app->target_pointer_x>x)-(app->target_pointer_x<x);
        int dy=(app->target_pointer_y>y)-(app->target_pointer_y<y);
        directions[count++]=128+grid_directions[dy+1][dx+1];x+=dx;y+=dy;
    }
    SvResult result=sv_protocol_send_target_path(app->protocol,directions,count);
    if(result!=SV_OK)return result;
    app->target_pointer_wait=app->target_pointer_progress=true;
    app->target_pointer_revision=target->info.revision;
    app->target_pointer_burst=true;
    app->target_pointer_from_x=target->cell_x;app->target_pointer_from_y=target->cell_y;
    app->target_pointer_deadline=0;
    return SV_OK;
}
static SvResult target_pointer_tick(SvApp *app,uint64_t time_ms)
{
    SvTargetInteractionView *t=&app->view.target_interaction;
    if(!t->active||app->view.request.pending||app->view.paused||app->quantity.active||app->quantity.completed||
       app->view.temporary.store_open||app->view.temporary.document_open||app->view.temporary.sell_pending){
        if(t->cell_inspection)app->target_pointer_deadline=0;
        else app->target_pointer_active=app->target_pointer_confirm=app->target_pointer_wait=app->target_pointer_burst=false;
        return SV_WAITING;
    }
    if(t->pending)return SV_WAITING;
    if(cell_look_awaiting_reply(app)){
        if(!app->target_pointer_deadline)app->target_pointer_deadline=time_ms+2000;
        if(time_ms>=app->target_pointer_deadline)return target_pointer_failed(app,"Look response timed out.");
        return SV_WAITING;
    }
    if(!app->target_pointer_active&&!app->target_pointer_burst)return SV_WAITING;
    if(!target_cell_selectable(sv_session_map(app->session),app->target_pointer_x,app->target_pointer_y)){
        if(t->cell_inspection)return target_pointer_failed(app,"Cannot select that cell.");
        app->target_pointer_active=app->target_pointer_confirm=app->target_pointer_wait=app->target_pointer_burst=false;
        return SV_WAITING;
    }
    if(!t->manual){
        if(app->target_pointer_confirm)return target_action(app,app->view.generation,SV_TARGET_TOGGLE,0,true);
        app->target_pointer_active=false;return SV_WAITING;
    }
    if(app->target_pointer_wait||!app->target_manual_ready){
        /* pending means retained output, not a command sent to the server.
         * Start the reply timer only after pump_target has admitted it. */
        if(!app->target_pointer_deadline)app->target_pointer_deadline=time_ms+2000;
        /* Wait for the explicit manual reset before navigating from server
         * coordinates. An earlier automatic description is not that reply. */
        bool moving=t->cell_inspection?app->look_steps_pending!=0:
            t->info.revision<=app->target_pointer_revision||
            (app->target_pointer_burst&&(t->cell_x!=app->target_pointer_x||t->cell_y!=app->target_pointer_y));
        if(!app->target_manual_ready||(app->target_pointer_wait&&moving)){
            if(time_ms<app->target_pointer_deadline)return SV_WAITING;
            return target_pointer_failed(app,"Target response timed out.");
        }
        app->target_pointer_wait=app->target_pointer_burst=false;
        if(!t->cell_valid||(app->target_pointer_progress&&t->cell_x==app->target_pointer_from_x&&t->cell_y==app->target_pointer_from_y)){
            return target_pointer_failed(app,"Cannot select that cell.");
        }
    }
    /* A focus/geometry boundary can cancel confirmation while an admitted
     * path finishes. Consume its final coordinates before enabling new input. */
    if(!app->target_pointer_active)return SV_WAITING;
    if(!t->cursor_visible||!t->cell_valid)return SV_WAITING;
    int dx=(app->target_pointer_x>t->cell_x)-(app->target_pointer_x<t->cell_x);
    int dy=(app->target_pointer_y>t->cell_y)-(app->target_pointer_y<t->cell_y);
    if(!dx&&!dy){
        bool confirm=app->target_pointer_confirm;
        app->target_pointer_active=app->target_pointer_confirm=false;
        app->target_pointer_deadline=0;
        return confirm?target_action(app,app->view.generation,SV_TARGET_CONFIRM,0,true):SV_WAITING;
    }
    if(t->cell_inspection)return move_cell_look(app,t);
    if(!t->look&&app->target_pointer_confirm)return move_cell_target(app,t);
    int direction=grid_directions[dy+1][dx+1];
    uint64_t revision=t->info.revision;
    int from_x=t->cell_x,from_y=t->cell_y;
    SvResult result=target_action(app,app->view.generation,SV_TARGET_DIRECTION,direction,true);
    if(result==SV_OK){
        app->target_pointer_wait=true;app->target_pointer_progress=true;
        app->target_pointer_revision=revision;app->target_pointer_from_x=from_x;app->target_pointer_from_y=from_y;
        app->target_pointer_deadline=0;
    }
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
    result=pump_gameplay_packets(app);
    if(result!=SV_OK&&result!=SV_BACKPRESSURE)return result;
    if(result==SV_OK&&!app->change_pending&&!sv_protocol_pending(app->protocol)) {
        result=pump_store(app);
        if(result!=SV_OK&&result!=SV_BACKPRESSURE)return result;
    }
    if(result==SV_OK){result=pump_form_macros(app);if(result!=SV_OK)return result;}
    /* A first page deferred by output backpressure needs no further ingress. */
    SvResult document=pump_document(app);
    if(document!=SV_OK&&document!=SV_WAITING&&document!=SV_BACKPRESSURE)return document;
    if(result==SV_OK&&app->input_macro_size) {
        result=pump_input_macro(app);
        if(result!=SV_OK&&result!=SV_BACKPRESSURE&&result!=SV_BUSY)return result;
    }
    if(app->target_step_wait){
        if(!app->target_step_deadline)app->target_step_deadline=time_ms+2000;
        if(time_ms>=app->target_step_deadline){
            app->target_step_wait=false;app->target_manual_ready=false;
            app->target_manual_revision=app->target_step_revision;
            snprintf(app->view.notice,sizeof(app->view.notice),"Target response timed out. Toggle manual mode to reset.");
            publish(app,SV_PRESENT_INPUT,now(app),0,0);
        }
    }
    SvResult pointer=target_pointer_tick(app,time_ms);
    map_context(app);target_marker(app);
    if(pointer!=SV_OK&&pointer!=SV_WAITING&&pointer!=SV_BUSY&&pointer!=SV_BACKPRESSURE)return pointer;
    /* Production frames can drain output without receiving another packet. */
    if((app->view.direction.targeting||app->input_macro_size||app->view.target_interaction.cell_inspection)&&
       app->view.target_interaction.pending) {
        SvResult target=pump_target(app,false);
        if(target==SV_OK)publish(app,SV_PRESENT_INPUT,now(app),0,0);
        else if(target!=SV_WAITING&&target!=SV_BACKPRESSURE)return target;
    }
    if(!app->change_pending && !sv_protocol_pending(app->protocol)) {
        result=refresh_item_selector(app,true);
        if(result!=SV_OK)return result;
    }
    SvResult direction=pump_direction(app,false,true);
    if(direction==SV_OK)publish(app,SV_PRESENT_REQUEST,now(app),app->view.direction.sequence,0);
    else if(direction!=SV_WAITING&&direction!=SV_BACKPRESSURE)return direction;
    SvResult route = tick_route(app, time_ms);
    if (route != SV_OK && route != SV_WAITING && route != SV_BACKPRESSURE) return route;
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
    if(visible) {
        const SvMapCell *cell=sv_map_cell(map,x,y);
        if(!cell)return SV_INVALID;
        /* Invisible town boundaries arrive as ordinary space cells. Retain
         * their coordinates, but do not highlight empty map presentation. */
        visible=cell->background_rgb ||
            (cell->terrain.present&&(cell->terrain.solid||cell->terrain.glyph!=' ')) ||
            (cell->foreground.present&&(cell->foreground.solid||cell->foreground.glyph!=' '));
    }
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
    if(result!=SV_OK)return result;
    result=sv_session_set_identity_name(app->session,name);
    if(result==SV_OK)strcpy(app->message_character,name);
    return result;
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
SvResult sv_app_expect_startup_ins(SvApp *app, uint64_t generation)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    app->startup_ins_waiting = true;
    return SV_OK;
}

SvResult sv_app_set_startup_ins(SvApp *app, uint64_t generation, const SvStartupIns *ins)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    app->startup_ins = ins;
    app->startup_ins_waiting = false;
    return SV_OK;
}

SvResult sv_app_set_input_preferences(SvApp *app,uint64_t generation,const SvPreferences *preferences)
{
    SvResult result=accepts(app,generation);
    if(result==SV_OK){
        if(preferences!=app->form_preferences){clear_form_macro_actions(app);sv_preferences_destroy(app->form_preferences);app->form_preferences=NULL;
            app->form_effect_at=app->form_keymap_at=app->form_deferred_actions=0;}
        app->input_preferences=preferences;
    }
    return result;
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
    map_context(app);
    return SV_OK;
}
SvResult sv_app_notice(SvApp *app,uint64_t generation,const char *notice)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(!notice||strlen(notice)>=sizeof(app->view.notice))return SV_INVALID;
    memcpy(app->view.notice,notice,strlen(notice)+1);
    local_topline(app,notice,strlen(notice));
    publish(app,SV_PRESENT_MESSAGE,now(app),0,0);return SV_OK;
}
static bool item_request_busy(const SvApp *app,bool chemical)
{
    const SvTemporarySurfaces *temporary=&app->view.temporary;
    return app->view.paused || app->view.request.pending || app->quantity.active || app->pending_combat ||
        app->view.message_input.active || app->skills_input.view.surface!=SV_SKILLS_CLOSED ||
        app->quantity.completed || app->view.direction.sequence || app->input.confirmation_waiting ||
        (temporary->store_open && !chemical) || temporary->document_open || (temporary->sell_pending && !app->store_item_action) ||
        app->map_input.view.overview || app->map_input.view.locate || app->map_input.view.pending ||
        app->view.target_interaction.active || app->view.target_interaction.pending ||
        (app->direction_blocked && !chemical && !app->item_c025_parent);
}
static SvItemSelectPolicy item_policy(const SvApp *app,unsigned hint,int bag)
{
    return (SvItemSelectPolicy){
        .sources=SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_EQUIPMENT | SV_ITEM_SOURCE_BAG,
        .hint=hint,.bag=bag,.unprefer_bag=true,.name_search=true,
        .prefer_bag=input_option(app,"prefer_subinven"),
        .autoswitch=input_option(app,"autoswitch_inven"),
        .show_list=input_option(app,"always_show_lists"),
        .show_weights=input_option(app,"show_weights"),
        .short_names=input_option(app,"short_item_names"),
        .id_selection=input_option(app,"id_selection"),
        .safe_macros=input_option(app,"safe_macros")
    };
}
static void item_notice(SvApp *app,const char *notice)
{
    snprintf(app->view.notice,sizeof(app->view.notice),"%s",notice);
    local_topline(app,app->view.notice,strlen(app->view.notice));
}
static void assign_newest(SvApp *app,int slot)
{
    const SvItem *item=sv_items_find(sv_app_items(app),slot);
    if(slot<0||slot>=SV_ITEM_TOTAL) {item_notice(app,"Choose an inventory or equipment slot.");return;}
    if(!item) {item_notice(app,"There is no item in that slot.");return;}
    if(sv_session_assign_newest(app->session,slot)==SV_OK) {
        char notice[sizeof(app->view.notice)];
        snprintf(notice,sizeof(notice),"Newest item now: %.142s",item->name);
        item_notice(app,notice);
    }
}
static void sync_item_selector(SvApp *app)
{
    app->view.item_selector=app->item_selector.view;
    const SvOwnedItemAction *action=&app->item_action;
    SvItemSelectorView *view=&app->view.item_selector;
    if (action->action && view->phase==SV_ITEM_SELECT_CLOSED) {
        view->sequence=action->sequence;
        const SvTextField *field=NULL;
        switch (action->step.kind) {
        case SV_ITEM_STEP_AMOUNT: {
            view->phase=SV_ITEM_SELECT_NAME;
            field=&app->quantity.field;
            const SvItem *item=sv_items_find(sv_app_items(app),action->step.slot);
            if(item)view->quantity_stack=item->count;
            switch (action->action) {
            case SV_ITEM_ACTION_DROP: view->quantity_title="DROP ITEM"; view->quantity_accept="Drop"; break;
            case SV_ITEM_ACTION_DROP_GOLD: view->quantity_title="DROP GOLD"; view->quantity_accept="Drop"; break;
            case SV_ITEM_ACTION_DESTROY: view->quantity_title="DESTROY ITEMS"; view->quantity_accept="Continue"; break;
            case SV_ITEM_ACTION_TAKE_OFF: view->quantity_title="TAKE OFF"; view->quantity_accept="Take off"; break;
            case SV_ITEM_ACTION_STACK: view->quantity_title="SPLIT STACK"; view->quantity_accept="Split"; break;
            case SV_ITEM_ACTION_STOW: view->quantity_title="STOW ITEMS"; view->quantity_accept="Stow"; break;
            case SV_ITEM_ACTION_UNSTOW: view->quantity_title="UNSTOW ITEMS"; view->quantity_accept="Unstow"; break;
            default: break;
            }
            snprintf(view->prompt,sizeof(view->prompt),"%s",
                action->step.notice ? action->step.notice : "How many items?");
            break;
        }
        case SV_ITEM_STEP_TEXT:
            view->phase=SV_ITEM_SELECT_NAME;
            view->inscription=true;
            view->inscription_append=action->inscription_append;
            view->inscription_slot=action->step.slot;
            field=&action->text;
            snprintf(view->prompt,sizeof(view->prompt),"Inscription");
            break;
        case SV_ITEM_STEP_CONFIRM: {
            const SvItem *item=sv_items_find(sv_app_items(app),action->step.slot);
            view->phase=SV_ITEM_SELECT_VERIFY;
            view->destroy_confirm=true;
            if (item && item->count != action->step.amount)
                snprintf(view->prompt,sizeof(view->prompt),"Really destroy %d of your %.122s?",
                    (int)action->step.amount,item->name);
            else snprintf(view->prompt,sizeof(view->prompt),"Really destroy %.143s?",item?item->name:"this item");
            snprintf(view->hint,sizeof(view->hint),"Default: No");
            break;
        }
        case SV_ITEM_STEP_SEND:
            view->phase=SV_ITEM_SELECT_PICK;
            view->answer_waiting=true;
            snprintf(view->prompt,sizeof(view->prompt),"Sending item action...");
            break;
        default: break;
        }
        if (field) {
            if (action->edit_notice) snprintf(view->hint,sizeof(view->hint),"%s",action->edit_notice);
            view->length=field->length;
            view->cursor=field->cursor;
            view->anchor=field->anchor;
            memcpy(view->text,field->bytes,field->length+1);
        }
    }
    map_context(app);
}
static void reset_item_action(SvApp *app)
{
    if (app->item_action.step.kind==SV_ITEM_STEP_AMOUNT) sv_quantity_reset(&app->quantity);
    if (app->item_action.direction_sequence &&
        app->item_action.direction_sequence==app->view.direction.sequence)
        app->view.direction=(SvDirectionView){0};
    app->store_item_action=false;
    app->item_action=(SvOwnedItemAction){0};
}
static void advance_item_action(SvApp *app,SvItemActionStep step,bool confirmed)
{
    SvOwnedItemAction *action=&app->item_action;
    if (step.kind==SV_ITEM_STEP_FINISH) {
        if (step.notice) item_notice(app,step.notice);
        if(app->skills_macro&&(action->action==SV_ITEM_ACTION_ACTIVATE||
           action->action==SV_ITEM_ACTION_USE_SELECTED||action->action==SV_ITEM_ACTION_THROW))clear_item_macro(app);
        reset_item_action(app);
        return;
    }
    if (step.kind==SV_ITEM_STEP_SEND && action->action==SV_ITEM_ACTION_DESTROY && !confirmed &&
        !input_option(app,"no_verify_destroy"))
        step.kind=SV_ITEM_STEP_CONFIRM;
    action->step=step;
    action->edit_notice=NULL;
    if (step.kind==SV_ITEM_STEP_AMOUNT)
        sv_quantity_begin(&app->quantity,step.amount,step.maximum,true);
    if (step.kind==SV_ITEM_STEP_TEXT)
        sv_text_begin(&action->text,"",59,false);
}
static SvResult send_owned_item_action(SvApp *app,const SvItem *item)
{
    SvOwnedItemAction *action=&app->item_action;
    switch (action->action) {
    case SV_ITEM_ACTION_THROW:
        return sv_protocol_send_combat(app->protocol,SV_COMBAT_THROW,action->step.amount,action->step.slot);
    case SV_ITEM_ACTION_INSCRIBE: case SV_ITEM_ACTION_UNINSCRIBE: case SV_ITEM_ACTION_AUTOINSCRIBE: {
        char append[SV_TEXT_CAPACITY+2];
        const char *text=action->text.bytes;
        if (action->inscription_append) {
            /* The server's existing single-backslash command appends atomically. */
            append[0]='\\';
            memcpy(append+1,text,action->text.length+1);
            text=append;
        }
        return sv_item_inscription_send(app->protocol,app->startup_ins,item,action->step.slot,
            text,action->action==SV_ITEM_ACTION_INSCRIBE ? SV_INSCRIBE_MANUAL :
            action->action==SV_ITEM_ACTION_UNINSCRIBE ? SV_INSCRIBE_REMOVE : SV_INSCRIBE_AUTO,
            !input_option(app,"auto_inscr_off"),input_option(app,"auto_inscr_server"),
            input_option(app,"auto_inscr_server_ch"));
    }
    default:
        return sv_protocol_send_item_action(app->protocol,action->step.packet,action->step.slot,
                                           action->step.amount);
    }
}
static SvResult pump_item_action(SvApp *app,bool allow_reply)
{
    SvOwnedItemAction *action=&app->item_action;
    if (!action->action || action->step.kind==SV_ITEM_STEP_SELECT ||
        app->view.paused || app->view.request.pending || app->view.temporary.document_open)
        return SV_OK;
    const SvItems *items=sv_app_items(app);
    const SvItem *item=sv_items_find(items,action->step.slot);
    if (action->item_revision && (!item || action->item_revision!=item->revision ||
        (action->bag_generation && action->bag_generation!=sv_items_bag_generation(items,
            action->step.slot / SV_ITEM_BAG_MULTIPLIER - 1)) ||
        (action->policy.filter && !action->policy.filter(items,item,action->step.slot)))) {
        if (action->direction_sequence && app->view.direction.targeting) return SV_OK;
        item_notice(app,"The item changed. Choose it again.");
        if(action->action==SV_ITEM_ACTION_THROW&&app->skills_macro)clear_item_macro(app);
        reset_item_action(app);
        return SV_OK;
    }
    if (action->step.kind==SV_ITEM_STEP_SKILL || action->step.kind==SV_ITEM_STEP_TRAP) {
        SvOwnedItemAction retained=*action;
        bool trap=action->step.kind==SV_ITEM_STEP_TRAP;
        int slot=action->step.slot,skill=item_matching_skill(app,item);
        reset_item_action(app);map_context(app);
        SvResult started=start_item_spell(app,skill,slot,trap,app->skills_macro);
        if(started==SV_BUSY||started==SV_BACKPRESSURE) {
            app->item_action=retained;return SV_OK;
        }
        return started;
    }
    if (action->step.kind==SV_ITEM_STEP_BROWSE) {
        if(app->view.item_browse_sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
        app->view.item_browse_bag=action->step.slot;
        ++app->view.item_browse_sequence;
        if(app->skills_macro)app->input_macro_at=app->input_macro_size=0;
        reset_item_action(app);return SV_OK;
    }
    if (action->step.kind==SV_ITEM_STEP_AMOUNT) {
        int32_t amount;
        if (!sv_quantity_take(&app->quantity,&amount)) return SV_OK;
        sv_quantity_reset(&app->quantity);
        int version[6];
        sv_protocol_version(app->protocol,version);
        advance_item_action(app,sv_item_action_amount(action->action,action->step.slot,amount,version),false);
    } else if (action->step.kind==SV_ITEM_STEP_DIRECTION) {
        if (!action->direction_sequence) {
            SvResult started=start_direction(app,0,SV_DIRECTIONAL_NONE,&action->direction_sequence);
            if(started==SV_OK&&action->action==SV_ITEM_ACTION_THROW)app->view.direction.combat=SV_COMBAT_THROW;
            return started==SV_BUSY ? SV_OK : started;
        }
        if (!app->view.direction.ready || direction_input_busy(app)) return SV_OK;
        if (app->direction_result.cancelled) {
            if(app->skills_macro)app->input_macro_at=app->input_macro_size=0;
            reset_item_action(app);
            return SV_OK;
        }
        action->step.amount=app->direction_result.direction;
        app->view.direction=(SvDirectionView){0};
        action->step.kind=SV_ITEM_STEP_SEND;
    }
    if (action->action && action->step.kind==SV_ITEM_STEP_SEND && allow_reply) {
        SvResult result=send_owned_item_action(app,item);
        if (result==SV_BACKPRESSURE) return SV_OK;
        if (result==SV_UNSUPPORTED) {
            item_notice(app,"The server does not support this item action.");
            result=SV_OK;
        }
        if(result==SV_OK && action->action==SV_ITEM_ACTION_ACTIVATE &&
           action->step.packet==SV_ITEM_PACKET_ACTIVATE && action->step.slot>=SV_ITEM_BAG_MULTIPLIER) {
            app->item_chemical_bag=action->step.slot/SV_ITEM_BAG_MULTIPLIER-1;
            app->item_chemical_bag_generation=sv_items_bag_generation(items,app->item_chemical_bag);
        }
        if(app->skills_macro&&(action->action==SV_ITEM_ACTION_ACTIVATE||
           action->action==SV_ITEM_ACTION_USE_SELECTED||action->action==SV_ITEM_ACTION_THROW)) {
            if(result==SV_OK) {
                app->item_macro_waiting_child=true;
                app->item_macro_child_sequence=0;
            } else clear_item_macro(app);
        }
        reset_item_action(app);
        return result;
    }
    return SV_OK;
}
static int item_matching_skill(const SvApp *app,const SvItem *item)
{
    for(int id=1;id<SV_SKILL_COUNT;++id) {
        const SvSkill *skill=sv_skills_get(sv_app_skills(app),id);
        if(skill&&skill->metadata_available&&skill->state_available&&skill->tval==item->tval&&
           skill->mkey&&skill->value)return id;
    }
    return 0;
}
static void choose_item_action(SvApp *app,const SvItems *items,const SvItem *item,
                               int slot,bool alternate,bool verified)
{
    SvOwnedItemAction *action=&app->item_action;
    action->item_revision=item->revision;
    if (slot>=SV_ITEM_BAG_MULTIPLIER)
        action->bag_generation=sv_items_bag_generation(items,slot / SV_ITEM_BAG_MULTIPLIER - 1);
    if (action->action==SV_ITEM_ACTION_INSCRIBE) {
        advance_item_action(app,(SvItemActionStep){.slot=slot,
            .kind=action->text_first?SV_ITEM_STEP_SEND:SV_ITEM_STEP_TEXT},false);
    } else if (action->action==SV_ITEM_ACTION_UNINSCRIBE || action->action==SV_ITEM_ACTION_AUTOINSCRIBE) {
        advance_item_action(app,(SvItemActionStep){.kind=SV_ITEM_STEP_SEND,.slot=slot},false);
    } else {
        int version[6];
        sv_protocol_version(app->protocol,version);
        SvItemActionStep step=action->action==SV_ITEM_ACTION_USE_SELECTED?
            sv_item_use_dispatch(items,item,slot,version,item_matching_skill(app,item)!=0):
            sv_item_action_selected(action->action,items,item,slot,alternate,verified,
                input_option(app,"whole_ammo_stack"),version);
        advance_item_action(app,step,false);
    }
}
static void item_action_selection(SvApp *app,const SvItemSelector *selector,const SvItems *items)
{
    SvOwnedItemAction *action=&app->item_action;
    if (selector->outcome==SV_ITEM_SELECT_SPECIAL) {
        action->text_first=true;
        advance_item_action(app,(SvItemActionStep){.kind=SV_ITEM_STEP_TEXT,.slot=-1},false);
    } else if (selector->outcome==SV_ITEM_SELECT_CHOSEN) {
        int slot=selector->selected_slot;
        choose_item_action(app,items,sv_items_find(items,slot),slot,selector->alternate,selector->verified);
    } else {
        if(app->skills_macro)app->input_macro_at=app->input_macro_size=0;
        reset_item_action(app);
    }
}
static SvResult pump_item_selector(SvApp *app,bool allow_reply)
{
    SvItemSelector *selector=&app->item_selector;
    const SvItems *items=sv_app_items(app);
    for(;;) {
        SvServerRequest request=sv_session_item_request(app->session);
        SvServerRequest spell_request=sv_session_spell_request(app->session);
        if(app->item_chemical_bag>=0&&app->item_chemical_bag_generation!=
            sv_items_bag_generation(items,app->item_chemical_bag)) {
            app->item_chemical_bag=-1;app->item_chemical_bag_generation=0;
        }
        bool chemical=app->item_chemical_bag>=0 &&
            sv_items_bag_capacity(items,app->item_chemical_bag)!=0;
        if(selector->view.phase==SV_ITEM_SELECT_CLOSED) {
            SvResult action=pump_item_action(app,allow_reply);
            if (action!=SV_OK) return action;
            if (app->item_action.action) break;
            if(!request.pending||item_request_busy(app,chemical)||
               (spell_request.pending&&spell_request.sequence<request.sequence)) break;
            sv_item_selector_begin(selector,items,
                item_policy(app,request.hint,chemical?app->item_chemical_bag:-1),request.sequence,false);
            app->view.notice[0]=0;
            app->view.message_topline_visible=false;
        }
        sv_item_selector_check(selector,items);
        if(selector->outcome==SV_ITEM_SELECT_PENDING) break;
        if(selector->local&&app->store_selector_sequence&&
           app->store_selector_sequence==selector->view.sequence) {
            if(!allow_reply||app->view.request.pending||app->view.paused||app->view.temporary.document_open)break;
            SvResult selected=store_selected(app);
            if(selected!=SV_OK)return selected;
            continue;
        }
        if(selector->local&&app->spell_item_sequence&&app->spell_item_sequence==selector->view.sequence) {
            if(!allow_reply||app->view.request.pending||app->view.paused)break;
            int slot=selector->selected_slot;
            bool cancelled=selector->outcome!=SV_ITEM_SELECT_CHOSEN;
            if(selector->outcome==SV_ITEM_SELECT_UNAVAILABLE)item_notice(app,selector->view.hint);
            sv_item_selector_reset(selector);app->spell_item_sequence=0;sync_item_selector(app);
            SvSpellContext context=spell_context(app);
            SvResult result=sv_spells_input_item(&app->spells_input,&context,slot,cancelled);
            if(result!=SV_OK&&result!=SV_WAITING)return result;
            result=pump_spells(app,allow_reply);
            if(result!=SV_OK&&result!=SV_BACKPRESSURE)return result;
            continue;
        }
        if(selector->outcome==SV_ITEM_SELECT_CHOSEN) {
            if(!allow_reply || item_request_busy(app,chemical||selector->local)) break;
            if(selector->local && app->item_action.action) item_action_selection(app,selector,items);
            else if(selector->local) assign_newest(app,selector->selected_slot);
            else {
                SvServerRequestReply reply={.kind=SV_REQUEST_ITEM,.send=true,
                    .value=selector->selected_slot};
                SvResult result=sv_protocol_request_reply(app->protocol,&reply);
                if(result==SV_BACKPRESSURE) break;
                if(result!=SV_OK) return result;
            }
        } else if(selector->outcome==SV_ITEM_SELECT_UNAVAILABLE) {
            if(selector->policy.safe_macros)app->input_macro_at=app->input_macro_size=0;
            item_notice(app,selector->view.hint);
        }
        if (selector->local && app->item_action.action &&
            selector->outcome != SV_ITEM_SELECT_CHOSEN)
            item_action_selection(app,selector,items);
        if(!selector->local) {
            SvResult result=sv_session_complete_item_request(app->session,selector->view.sequence);
            if(result!=SV_OK) return result;
            if(chemical){app->item_chemical_bag=-1;app->item_chemical_bag_generation=0;}
        }
        sv_item_selector_reset(selector);
    }
    sync_item_selector(app);
    return SV_OK;
}
static SvResult refresh_item_selector(SvApp *app,bool allow_reply)
{
    if(app->item_selector.view.phase==SV_ITEM_SELECT_CLOSED &&
       !app->item_action.action && !sv_session_item_request(app->session).pending) return SV_OK;
    SvItemSelectorView before=app->view.item_selector;
    uint64_t message_revision=app->view.message_topline_revision;
    SvResult result=pump_item_selector(app,allow_reply);
    if(result==SV_OK && (memcmp(&before,&app->view.item_selector,sizeof(before)) ||
       message_revision!=app->view.message_topline_revision))
        publish(app,SV_PRESENT_REQUEST,now(app),app->item_selector.view.sequence,0);
    return result;
}
static SvResult item_selector_access(SvApp *app,uint64_t generation)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK) return result;
    if(app->view.paused || app->view.request.pending || app->view.temporary.document_open) return SV_BUSY;
    return app->item_selector.view.phase!=SV_ITEM_SELECT_CLOSED ? SV_OK : SV_STALE;
}
#include "input/spell-application.inc"
#include "input/form-macro-application.inc"

static SvResult item_input_complete(SvApp *app)
{
    bool ingress_clear=!app->change_pending && !sv_protocol_pending(app->protocol);
    SvResult result=pump_item_selector(app,ingress_clear);
    if(result==SV_OK)result=pump_spells(app,ingress_clear);
    if(result==SV_OK) {
        sync_item_selector(app);
        publish(app,SV_PRESENT_INPUT,now(app),app->view.item_selector.sequence,1);
    }
    return result;
}
static SvResult begin_item_action(SvApp *app,uint64_t generation,SvItemAction action,bool from_list)
{
    SvResult result=accepts(app,generation);
    if (result!=SV_OK) return result;
    if (!action) return SV_INVALID;
    bool store=app->view.temporary.store_open;
    if (app->item_action.action || app->view.context!=(store?SV_CONTEXT_STORE:SV_CONTEXT_GAME) ||
        app->item_selector.view.phase!=SV_ITEM_SELECT_CLOSED || item_request_busy(app,from_list||store) ||
        (store&&!sv_app_store_allows_item(app,action)) || app->command_pending || app->pending_combat)
        return SV_BUSY;
    if (app->item_action_sequence==UINT64_MAX) return SV_EVENT_OVERFLOW;
    /* A new semantic menu action also replaces a stranded C025 tail. The
     * bounded server-child continuation never starts a fresh item action. */
    if(app->item_macro_waiting_child)clear_item_macro(app);
    SvOwnedItemAction *state=&app->item_action;
    app->store_item_action=store;
    state->action=action;
    if(action==SV_ITEM_ACTION_ACTIVATE||action==SV_ITEM_ACTION_USE_SELECTED) {
        app->item_c025_parent=from_list;
        app->item_chemical_bag=-1;app->item_chemical_bag_generation=0;
    }
    state->sequence=++app->item_action_sequence;
    app->view.notice[0]=0;
    app->view.message_topline_visible=false;
    return SV_OK;
}
SvResult sv_app_item_action(SvApp *app,uint64_t generation,SvItemAction action,
                            unsigned char command,SvItemSource source,int bag)
{
    if (source==SV_ITEM_SOURCE_BAG && !sv_items_bag_capacity(sv_app_items(app),bag))
        return SV_INVALID;
    SvResult result=begin_item_action(app,generation,action,source!=0);
    if (result!=SV_OK) return result;
    SvOwnedItemAction *state=&app->item_action;
    if (action==SV_ITEM_ACTION_DROP_GOLD) {
        advance_item_action(app,(SvItemActionStep){.kind=SV_ITEM_STEP_AMOUNT,.slot=-1,
            .amount=1,.maximum=-1,.notice="How much gold?"},false);
    } else {
        SvItemSelectPolicy policy=item_policy(app,0,source==SV_ITEM_SOURCE_BAG ? bag : -1);
        policy.command=action==SV_ITEM_ACTION_USE_SELECTED ? '/' :
            action==SV_ITEM_ACTION_ACTIVATE ? 'A' : source==SV_ITEM_SOURCE_INVENTORY ? 'i' :
            source==SV_ITEM_SOURCE_EQUIPMENT ? 'e' : source==SV_ITEM_SOURCE_BAG ? 'b' : command;
        sv_item_action_policy(action,sv_app_items(app),&policy);
        if (source==SV_ITEM_SOURCE_BAG) policy.sources &= SV_ITEM_SOURCE_BAG;
        else if (source==SV_ITEM_SOURCE_EQUIPMENT) policy.sources &= SV_ITEM_SOURCE_EQUIPMENT;
        else if (source==SV_ITEM_SOURCE_INVENTORY && action!=SV_ITEM_ACTION_STACK)
            policy.sources &= SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_BAG;
        state->policy=policy;
        state->step.kind=SV_ITEM_STEP_SELECT;
        sv_item_selector_begin(&app->item_selector,sv_app_items(app),policy,state->sequence,true);
    }
    return item_input_complete(app);
}
static const SvItem *item_action_candidate(const SvApp *app,SvItemAction action,int slot,
                                           bool alternate,SvItemSelectPolicy *policy)
{
    if (slot<0 || (slot>=SV_ITEM_TOTAL && slot<SV_ITEM_BAG_MULTIPLIER) || action<=SV_ITEM_ACTION_NONE ||
        action>SV_ITEM_ACTION_LAST || action==SV_ITEM_ACTION_DROP_GOLD) return NULL;
    const SvItems *items=sv_app_items(app);
    int bag=slot>=SV_ITEM_BAG_MULTIPLIER ? slot / SV_ITEM_BAG_MULTIPLIER - 1 : -1;
    *policy=item_policy(app,0,bag);
    if(action==SV_ITEM_ACTION_USE_SELECTED)policy->command='/';
    else if(action==SV_ITEM_ACTION_ACTIVATE)policy->command='A';
    sv_item_action_policy(action,items,policy);
    if (bag>=0) policy->sources &= SV_ITEM_SOURCE_BAG;
    const SvItem *item=sv_item_policy_candidate(policy,items,slot,policy->sources);
    return item && sv_item_action_menu_allowed(action,item,slot,alternate) ? item : NULL;
}
bool sv_app_item_action_available(const SvApp *app,SvItemAction action,int slot,bool alternate)
{
    SvItemSelectPolicy policy;
    return item_action_candidate(app,action,slot,alternate,&policy)!=NULL;
}
SvResult sv_app_item_action_at(SvApp *app,uint64_t generation,SvItemAction action,
                              int slot,uint64_t revision,bool alternate)
{
    SvResult result=accepts(app,generation);
    if (result!=SV_OK) return result;
    const SvItem *current=sv_items_find(sv_app_items(app),slot);
    if (!current || current->revision!=revision) return SV_STALE;
    SvItemSelectPolicy policy;
    const SvItem *item=item_action_candidate(app,action,slot,alternate,&policy);
    if (!item) return SV_INVALID;
    result=begin_item_action(app,generation,action,true);
    if (result!=SV_OK) return result;
    app->item_action.policy=policy;
    choose_item_action(app,sv_app_items(app),item,slot,alternate,false);
    return item_input_complete(app);
}
static bool exact_item_command(const char *text, const char *command)
{
    while (*command)
        if (ascii_lower((unsigned char)*text++) != (unsigned char)*command++) return false;
    return !*text;
}
static SvResult pump_item_inscriptions(SvApp *app)
{
    if (!app->item_inscription_batch.active || app->startup_ins_waiting) return SV_OK;
    SvResult result = sv_item_inscription_batch(&app->item_inscription_batch, app->protocol,
        sv_app_items(app), app->startup_ins, !input_option(app, "auto_inscr_off"),
        input_option(app, "auto_inscr_server"), input_option(app, "auto_inscr_server_ch"));
    return result == SV_BACKPRESSURE ? SV_OK : result;
}
SvResult sv_app_item_command(SvApp *app,uint64_t generation,const char *text)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK) return result;
    if(!text) return SV_INVALID;
    SvItemSelector *selector=&app->item_selector;
    if(app->view.request.pending || app->view.paused || app->item_action.action ||
       selector->view.phase!=SV_ITEM_SELECT_CLOSED)
        return SV_BUSY;
    if (exact_item_command(text, "/aai") || exact_item_command(text, "/apply_auto_inscriptions")) {
        if (app->item_inscription_batch.active) return SV_BUSY;
        app->item_inscription_batch = (SvItemInscriptionBatch){
            .revision = sv_items_revision(sv_app_items(app)), .child = -1, .active = true
        };
        if (app->change_pending || sv_protocol_pending(app->protocol)) return SV_OK;
        return pump_item_inscriptions(app);
    }
    bool exact=exact_item_command(text, "/new");
    if(!exact && strncmp(text,"/new ",5)) return SV_UNSUPPORTED;
    const SvItems *items=sv_app_items(app);
    int previous=sv_items_newest(items);
    const SvItem *current=sv_items_find(items,previous);
    if(current) {
        char notice[sizeof(app->view.notice)];
        snprintf(notice,sizeof(notice),"Newest item was %.142s.",current->name);
        item_notice(app,notice);
    } else item_notice(app,"There was no newest item yet.");
    if(exact || !text[5]) {
        SvItemSelectPolicy policy=item_policy(app,0,-1);
        policy.command=':';
        sv_item_selector_begin(selector,items,policy,0,true);
        app->view.message_topline_visible=false;
    } else {
        unsigned char key=(unsigned char)text[5];
        if(key=='?' || strstr(text,"help")) item_notice(app,"Usage: /new [<inventory slot>]");
        else {
            int slot=-1;
            if(key>='a'&&key<'a'+SV_ITEM_PACK)slot=key-'a';
            else if(key>='A'&&key<'A'+SV_ITEM_TOTAL-SV_ITEM_EQUIPMENT)
                slot=SV_ITEM_EQUIPMENT+key-'A';
            assign_newest(app,slot);
        }
        sv_item_selector_reset(selector);
    }
    return item_input_complete(app);
}
static void publish_message_editor(SvApp *app)
{
    const SvTextField *editor = &app->message_editor;
    SvMessageInputView *input = &app->view.message_input;
    if (input->active) {
        memcpy(input->text, editor->bytes, editor->length + 1);
        input->length = editor->length;
        input->cursor = editor->cursor;
    } else *input = (SvMessageInputView){0};
    publish(app, SV_PRESENT_INPUT, now(app), 0, 1);
}
static SvResult open_message_editor(SvApp *app)
{
    const char *name = app->view.identity.name[0] ? app->view.identity.name : app->message_character;
    /* The baseline reserves space for the sender, server prefix and NUL. */
    sv_text_begin(&app->message_editor, "", SV_MESSAGE_BYTES - strlen(name) - 17, false);
    app->keymap.prefix = 0;
    app->view.notice[0] = 0;
    app->view.message_input.active = true;
    publish_message_editor(app);
    return SV_OK;
}
static SvResult message_editor_access(SvApp *app, uint64_t generation)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (!app->view.message_input.active) return SV_STALE;
    return app->view.paused || app->view.request.pending || app->view.temporary.document_open ||
        (app->view.temporary.store_open&&!app->view.store_chat) ? SV_BUSY : SV_OK;
}
SvResult sv_app_message_text(SvApp *app, uint64_t generation, const char *text)
{
    SvResult result = message_editor_access(app, generation);
    if (result != SV_OK) return result;
    SvTextResult inserted = sv_text_insert_utf8(&app->message_editor, text);
    if (inserted != SV_TEXT_OK && inserted != SV_TEXT_TRUNCATED) return SV_INVALID;
    publish_message_editor(app);
    return SV_OK;
}
static SvResult submit_message(SvApp *app, uint64_t generation)
{
    const SvTextField *editor = &app->message_editor;
    if (!editor->length) return SV_OK;
    SvResult item = sv_app_item_command(app, generation, editor->bytes);
    if (item != SV_UNSUPPORTED) return item;

    char message[SV_MESSAGE_BYTES];
    for (size_t i = 0; i <= editor->length; ++i)
        message[i] = editor->bytes[i] == '{' ? (char)255 : editor->bytes[i];
    bool local_chat = !strncmp(message, "%%:", 3) && message[3] != ':';
    bool local_only = !strncmp(message, "%:", 2) && message[2] != ':';
    if (local_chat || local_only) {
        unsigned char local[SV_MESSAGE_BYTES];
        int length = snprintf((char *)local, sizeof(local), "%s\377o<%%>\377w %s",
            local_chat ? "\374" : "", message + (local_chat ? 3 : 2));
        return sv_app_local_message(app, generation, local, (size_t)length);
    }
    if (app->pending_message[0]) return SV_BACKPRESSURE;
    SvResult sent = sv_protocol_send_message(app->protocol, message);
    if (sent == SV_BACKPRESSURE) {
        memcpy(app->pending_message, message, editor->length + 1);
        return SV_OK;
    }
    return sent;
}
SvResult sv_app_message_edit(SvApp *app, uint64_t generation, SvEditKey key)
{
    SvResult result = message_editor_access(app, generation);
    if (result != SV_OK) return result;
    if (key == SV_EDIT_ACCEPT || key == SV_EDIT_CANCEL) {
        if (key == SV_EDIT_ACCEPT) {
            result = submit_message(app, generation);
            if (result != SV_OK) return result;
        }
        app->view.message_input.active = false;
        app->view.store_chat=false;
        result = refresh_item_selector(app, !app->change_pending && !sv_protocol_pending(app->protocol));
    } else sv_text_key(&app->message_editor, key);
    publish_message_editor(app);
    return result;
}
bool sv_app_item_eligible(const SvApp *app,int slot)
{
    return app && !app->view.request.pending &&
        sv_item_selector_eligible(&app->item_selector,sv_app_items(app),slot);
}
SvResult sv_app_item_select_slot(SvApp *app,uint64_t generation,int slot)
{
    SvResult result=item_selector_access(app,generation);
    if(result!=SV_OK) return result;
    sv_item_selector_pick(&app->item_selector,sv_app_items(app),slot,false);
    return item_input_complete(app);
}
SvResult sv_app_item_select_source(SvApp *app,uint64_t generation,SvItemSource source)
{
    SvResult result=item_selector_access(app,generation);
    if(result!=SV_OK) return result;
    if(source!=SV_ITEM_SOURCE_INVENTORY&&source!=SV_ITEM_SOURCE_EQUIPMENT&&source!=SV_ITEM_SOURCE_BAG)
        return SV_INVALID;
    sv_item_selector_source(&app->item_selector,source);
    return item_input_complete(app);
}
SvResult sv_app_item_selector_source_move(SvApp *app,uint64_t generation,int step)
{
    SvResult result=item_selector_access(app,generation);
    if(result!=SV_OK)return result;
    if(step!=-1&&step!=1)return SV_INVALID;
    SvItemSelectorView v=app->item_selector.view;
    if(v.phase!=SV_ITEM_SELECT_PICK&&v.phase!=SV_ITEM_SELECT_BAGS)return SV_WAITING;
    SvItemSource sources[]={SV_ITEM_SOURCE_INVENTORY,SV_ITEM_SOURCE_EQUIPMENT,SV_ITEM_SOURCE_BAG};
    int at=0;while(at<3&&sources[at]!=v.source)++at;
    for(int next=at+step;next>=0&&next<3;next+=step)
        if(v.sources&sources[next])return sv_app_item_select_source(app,generation,sources[next]);
    return SV_OK;
}
SvResult sv_app_item_selector_move(SvApp *app,uint64_t generation,int step)
{
    SvResult result=item_selector_access(app,generation);
    if(result!=SV_OK) return result;
    if(step!=-1&&step!=1) return SV_INVALID;
    sv_item_selector_move(&app->item_selector,sv_app_items(app),step);
    return item_input_complete(app);
}
SvResult sv_app_item_selector_confirm(SvApp *app,uint64_t generation,bool yes)
{
    if (app->item_action.step.kind==SV_ITEM_STEP_CONFIRM) {
        SvResult access=accepts(app,generation);
        if (access!=SV_OK) return access;
        if (app->view.request.pending || app->view.paused || app->view.temporary.document_open) return SV_BUSY;
        SvItemActionStep step=app->item_action.step;
        step.kind=yes ? SV_ITEM_STEP_SEND : SV_ITEM_STEP_FINISH;
        advance_item_action(app,step,true);
        return item_input_complete(app);
    }
    SvResult result=item_selector_access(app,generation);
    if(result!=SV_OK) return result;
    sv_item_selector_confirm(&app->item_selector,sv_app_items(app),yes);
    return item_input_complete(app);
}
SvResult sv_app_item_selector_text(SvApp *app,uint64_t generation,const char *text)
{
    SvItemActionStepKind step=app->item_action.step.kind;
    if (step==SV_ITEM_STEP_TEXT || step==SV_ITEM_STEP_AMOUNT) {
        SvResult access=accepts(app,generation);
        if (access!=SV_OK) return access;
        if (app->view.request.pending || app->view.paused || app->view.temporary.document_open) return SV_BUSY;
        if (!text) return SV_INVALID;
        if (text[0]=='`' && !text[1]) return sv_app_item_selector_edit(app,generation,SV_EDIT_CANCEL);
        SvTextResult inserted=step==SV_ITEM_STEP_AMOUNT ? sv_quantity_text(&app->quantity,text) :
            sv_text_insert_utf8(&app->item_action.text,text);
        app->item_action.edit_notice=inserted==SV_TEXT_OK ? NULL :
            inserted==SV_TEXT_TRUNCATED ?
            (step==SV_ITEM_STEP_AMOUNT ? "Enter up to 10 bytes." : "Enter up to 59 bytes.") :
            "This text cannot be entered here.";
        return item_input_complete(app);
    }
    SvResult result=item_selector_access(app,generation);
    if(result!=SV_OK) return result;
    if(!text) return SV_INVALID;
    if(!sv_item_selector_editable(&app->item_selector)) return SV_WAITING;
    sv_item_selector_text(&app->item_selector,text);
    return item_input_complete(app);
}
SvResult sv_app_item_selector_edit(SvApp *app,uint64_t generation,SvEditKey key)
{
    SvOwnedItemAction *action=&app->item_action;
    if (action->step.kind==SV_ITEM_STEP_AMOUNT || action->step.kind==SV_ITEM_STEP_TEXT) {
        SvResult access=accepts(app,generation);
        if (access!=SV_OK) return access;
        if (app->view.request.pending || app->view.paused || app->view.temporary.document_open) return SV_BUSY;
        action->edit_notice=NULL;
        if (action->step.kind==SV_ITEM_STEP_AMOUNT) sv_quantity_edit(&app->quantity,key);
        else if (key==SV_EDIT_CANCEL) reset_item_action(app);
        else if (key!=SV_EDIT_ACCEPT) sv_text_key(&action->text,key);
        else if (action->inscription_append && !action->text.length)
            action->edit_notice="Enter text to append.";
        else if (action->inscription_append && action->text.bytes[0]=='\\')
            action->edit_notice="Turn off Add to enter a backslash command.";
        else if (action->text_first) {
            action->step.kind=SV_ITEM_STEP_SELECT;
            action->policy.sources=SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_EQUIPMENT;
            action->policy.bag=-1;
            action->policy.special=false;
            sv_item_selector_begin(&app->item_selector,sv_app_items(app),action->policy,action->sequence,true);
        } else action->step.kind=SV_ITEM_STEP_SEND;
        return item_input_complete(app);
    }
    SvResult result=item_selector_access(app,generation);
    if(result!=SV_OK) return result;
    if(!sv_item_selector_editable(&app->item_selector)) return SV_WAITING;
    sv_item_selector_edit(&app->item_selector,sv_app_items(app),key);
    return item_input_complete(app);
}
SvResult sv_app_item_inscription_toggle(SvApp *app,uint64_t generation)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK) return result;
    if(app->view.request.pending || app->view.paused || app->view.temporary.document_open) return SV_BUSY;
    if(app->item_action.step.kind!=SV_ITEM_STEP_TEXT) return SV_STALE;
    app->item_action.inscription_append=!app->item_action.inscription_append;
    app->item_action.edit_notice=NULL;
    return item_input_complete(app);
}
SvResult sv_app_item_chemical_bag(SvApp *app,uint64_t generation,int bag)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK) return result;
    if(bag!=-1&&!sv_items_bag_capacity(sv_app_items(app),bag)) return SV_INVALID;
    app->item_chemical_bag=bag;
    app->item_chemical_bag_generation=bag<0?0:sv_items_bag_generation(sv_app_items(app),bag);
    return SV_OK;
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
static SvResult deliver_server_reply(SvApp *app)
{
    SvServerRequest request=sv_session_request(app->session);
    if(!app->server_input.reply_ready)return SV_OK;
    if(!request.pending || request.kind==SV_REQUEST_KEY ||
       request.sequence!=app->server_input.sequence || request.kind!=app->server_input.kind)
        return SV_STALE;
    SvResult result=sv_protocol_request_reply(app->protocol,&app->server_input.reply);
    if(result!=SV_OK) {
        if(result!=SV_BACKPRESSURE)fail_session(app,result);
        return result;
    }
    return sv_session_complete_request(app->session,request.sequence);
}
static SvResult refresh_request(SvApp *app,bool allow_reply)
{
    SvKeyReply reply;
    app->view.request = sv_session_request(app->session);
    if(app->view.request.pending&&app->view.request.kind!=SV_REQUEST_KEY) {
        SvServerRequest current=app->view.request;
        bool interrupted=current.aborted!=0;
        current.aborted=0;
        sv_server_input_sync(&app->server_input,current);
        if(app->view.request.aborted) {
            SvResult interrupted=sv_server_input_abort(&app->server_input,app->view.request);
            if(interrupted!=SV_OK)return interrupted;
            interrupted=sv_session_consume_request_abort(app->session,current.sequence);
            if(interrupted!=SV_OK)return interrupted;
        }
        /* Retain an accepted result until atomic enqueue. Output pressure must
         * not stop incoming updates or hide a later server ABORT. */
        SvResult delivered=allow_reply||interrupted?deliver_server_reply(app):SV_OK;
        if(delivered!=SV_OK&&delivered!=SV_BACKPRESSURE)return delivered;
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
static SvResult request_edit_result(SvApp *,uint64_t,SvResult);
SvResult sv_app_key(SvApp *app, uint64_t generation, uint64_t sequence, unsigned char key)
{
    uint64_t started = now(app);
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (app->view.paused) return SV_BUSY;
    if(app->view.request.kind!=SV_REQUEST_KEY) {
        if(!app->view.request.pending||sequence!=app->view.request.sequence)return SV_STALE;
        return request_edit_result(app,sequence,
            sv_server_input_key(&app->server_input,app->view.request,key));
    }
    SvKeyReply reply;
    result = sv_input_key(&app->input, sv_session_request(app->session), sequence, key, &reply);
    if (result != SV_OK) return result;
    result = deliver_reply(app, reply);
    if (result == SV_OK) result = refresh_request(app,true);
    if (result == SV_OK) publish(app, SV_PRESENT_INPUT, started, sequence, !reply.cancelled);
    return result;
}
static SvResult request_edit_result(SvApp *app,uint64_t sequence,SvResult result)
{
    if(result!=SV_OK)return result;
    if(app->server_input.reply_ready) {
        app->view.request_draft=sv_server_input_view(&app->server_input);
        /* Retained SDL events can retry before the host's next app step.
         * They must not overtake an ABORT already waiting in ingress. */
        if(app->change_pending||sv_protocol_pending(app->protocol))return SV_BACKPRESSURE;
        result=deliver_server_reply(app);
        if(result!=SV_OK)return result;
    }
    result=refresh_request(app,true);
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
SvResult sv_app_request_paste(SvApp *app,uint64_t generation,uint64_t sequence,const char *text)
{
    SvResult r=accepts(app,generation);if(r!=SV_OK)return r;
    if(app->view.paused)return SV_BUSY;
    if(!app->view.request.pending||app->view.request.sequence!=sequence)return SV_STALE;
    return request_edit_result(app,sequence,sv_server_input_paste(&app->server_input,app->view.request,text));
}
static SvResult document_page(SvApp *app,SvDocumentCommand command)
{
    SvResult result=sv_protocol_send_document_page(app->protocol,command.first,
        command.regexp,command.text);
    if(result==SV_OK)sv_session_document_requested(app->session,command.first,command.searching);
    return result;
}
static SvResult document_commit(SvApp *app,SvDocumentInput next,SvDocumentCommand command)
{
    SvResult result=command.requested?document_page(app,command):SV_OK;
    if(result==SV_OK) {
        app->document_input=next;
        publish(app,SV_PRESENT_INPUT,now(app),app->view.temporary.document_sequence,1);
    }
    return result;
}
static SvResult accepts_document(const SvApp *app,uint64_t generation,uint64_t sequence)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(app->view.paused||app->view.request.pending)return SV_BUSY;
    if(!app->view.temporary.document_open||app->view.temporary.document_sequence!=sequence)
        return SV_STALE;
    return SV_OK;
}
SvResult sv_app_document_text(SvApp *app,uint64_t generation,uint64_t sequence,
    const char *text,bool paste)
{
    if(!paste&&text&&text[0]=='`'&&!text[1])
        return sv_app_document_edit(app,generation,sequence,SV_EDIT_CANCEL);
    SvResult result=accepts_document(app,generation,sequence);
    if(result!=SV_OK)return result;
    result=sv_document_input_text(&app->document_input,text,paste);
    if(result==SV_OK)publish(app,SV_PRESENT_INPUT,now(app),sequence,1);
    return result;
}
SvResult sv_app_document_edit(SvApp *app,uint64_t generation,uint64_t sequence,SvEditKey key)
{
    SvResult result=accepts_document(app,generation,sequence);
    if(result!=SV_OK)return result;
    SvDocumentInput next=app->document_input;
    SvDocumentCommand command={0};
    result=sv_document_input_edit(&next,sv_session_document(app->session),
        sv_protocol_document_regexp(app->protocol),key,&command);
    return result==SV_OK?document_commit(app,next,command):result;
}
static SvResult document_key(SvApp *app,uint64_t generation,unsigned char key)
{
    SvDocumentInput next=app->document_input;
    SvDocumentCommand command={0};
    SvResult result=sv_document_input_key(&next,sv_session_document(app->session),
        sv_protocol_document_search(app->protocol),sv_protocol_document_regexp(app->protocol),key,&command);
    if(result!=SV_OK)return result;
    if(command.close)
        return sv_app_close_temporary(app,generation,app->view.temporary.document_sequence,true);
    return document_commit(app,next,command);
}
static SvResult pump_document(SvApp *app)
{
    const SvDocument *document=sv_session_document(app->session);
    if(!document||document->requested||app->view.paused||app->view.request.pending)return SV_WAITING;
    return document_page(app,(SvDocumentCommand){0});
}
#include "store/application.inc"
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
    if(r==SV_OK){
        if(document)sv_document_input_reset(&app->document_input);
        app->view.temporary=sv_session_temporary(app->session);
        if(!document)store_detach(app);
        map_context(app);
        publish(app,SV_PRESENT_INPUT,now(app),sequence,1);
    }
    return r;
}
SvResult sv_app_raw_key(SvApp *app, uint64_t generation, unsigned char key)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (app->view.paused || app->view.context != SV_CONTEXT_GAME || app->view.request.pending ||
        app->view.target_interaction.pending ||
        app->view.temporary.store_open || app->view.temporary.document_open ||
        app->quantity.active || app->quantity.completed) return SV_BUSY;
    if (!key || key == 27 || key == '-' || key == ' ' || key == 13) return SV_INVALID;
    result = sv_protocol_raw_key(app->protocol, key);
    if (result == SV_OUTPUT_OVERFLOW) fail_session(app, result);
    return result;
}
SvResult sv_app_item_paste(SvApp *app, uint64_t generation, int slot)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (app->view.paused || app->view.request.pending || app->view.temporary.document_open ||
        app->pending_message[0]) return SV_BUSY;
    const SvItem *item = sv_items_find(sv_app_items(app), slot);
    if (!item) return SV_WAITING;

    bool metadata = sv_protocol_item_paste_metadata(app->view.server_flags[1]);
    char *message = app->pending_message;
    if (!sv_item_paste_text(message, (const char *)item->name, item->tval, item->sval,
                           metadata, app->item_chat_mode)) return SV_WAITING;
    result = sv_protocol_send_message(app->protocol, message);
    if (result == SV_BACKPRESSURE) return SV_OK;
    message[0] = 0;
    return result;
}
SvResult sv_app_set_item_chat_mode(SvApp *app, uint64_t generation, SvItemChatMode mode)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (mode < SV_ITEM_CHAT_GLOBAL || mode > SV_ITEM_CHAT_GUILD) return SV_INVALID;
    app->item_chat_mode = mode;
    return SV_OK;
}
unsigned char sv_app_item_list_binding(const SvApp *app, unsigned char key)
{
    SvKeymap keymap = app->keymap;
    SvCommand command;
    if (sv_keymap_key(&keymap, key, &command) != SV_OK) return 0;
    return command.command == 'i' || command.command == 'e' || command.command == 'b' ? command.command : 0;
}
SvResult sv_app_set_server_flags(SvApp *app, uint64_t generation, const uint32_t flags[4])
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return result;
    if (!flags) return SV_INVALID;
    SvChange change = {.kind = SV_CHANGE_SERVER_FLAGS};
    memcpy(change.server_flags, flags, sizeof(change.server_flags));
    result = sv_session_apply(app->session, &change).result;
    if (result == SV_OK) memcpy(app->view.server_flags, flags, sizeof(app->view.server_flags));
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
    map_context(app);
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
    if (command && strchr("+;.,gMLsSR<>ocBDied$wtxkK{}HjqrauzFEAfvbGmU*(lIC~|'@#?:P_pWVQ=\"%&h/!", command))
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
    if(!app->input_preferences&&result==SV_WAITING&&map_active&&match==SV_PHYSICAL_UNMATCHED&&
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
        case 0xff9d:case 0xffb5:direction=5;break;
        }
        if(direction){*key=(unsigned char)('0'+direction);result=SV_OK;}
    }
    return result;
}
SvResult sv_app_cancel_map_entry(SvApp *app,uint64_t generation)
{
    SvResult result=accepts(app,generation);
    if(result==SV_OK)app->keymap.prefix=0;
    return result;
}
static SvDirectionalAction directional_action(unsigned char command)
{
    switch(command) {
    case ';':return SV_DIRECTIONAL_WALK;
    case '.':return SV_DIRECTIONAL_RUN;
    case '+':return SV_DIRECTIONAL_TUNNEL;
    case 'o':return SV_DIRECTIONAL_OPEN;
    case 'c':return SV_DIRECTIONAL_CLOSE;
    case 'B':return SV_DIRECTIONAL_BASH;
    case 'D':return SV_DIRECTIONAL_DISARM;
    default:return SV_DIRECTIONAL_NONE;
    }
}
static SvActivityAction activity_action(unsigned char command)
{
    switch (command) {
    case ',': case 'g': return SV_ACTIVITY_STAND;
    case 7: return SV_ACTIVITY_STAND_ONE;
    case 's': return SV_ACTIVITY_SEARCH;
    case 'S': return SV_ACTIVITY_SEARCH_MODE;
    case 'R': return SV_ACTIVITY_REST;
    default: return SV_ACTIVITY_NONE;
    }
}
static bool stair_key(unsigned char command)
{
    return command == '<' || command == '>';
}
static SvResult gameplay_key(SvApp *app, uint64_t generation, unsigned char key,
                            bool scoped, bool repeat, bool clear_stair_buffer)
{
    if (app->quantity.active) {
        sv_quantity_key(&app->quantity, key);
        return SV_OK;
    }
    if (app->quantity.completed || app->command_pending || app->pending_combat) return SV_BACKPRESSURE;
    SvKeymap before = app->keymap;
    SvCommand command;
    SvResult result = sv_keymap_key(&app->keymap, key, &command);
    SvDirectionalAction action=result==SV_OK?directional_action(command.command):SV_DIRECTIONAL_NONE;
    if(repeat&&(action==SV_DIRECTIONAL_NONE||!command.direction||before.prefix)) {
        app->keymap=before;
        return SV_WAITING;
    }
    if (result != SV_OK) return result;
    if (stair_key(command.command)) {
        result = app->direction_blocked || direction_input_busy(app) ? SV_BUSY :
            sv_protocol_send_stair(app->protocol, command.command == '<', clear_stair_buffer);
        if (result == SV_BUSY || result == SV_BACKPRESSURE) app->keymap = before;
        return result;
    }
    if (clear_stair_buffer) return SV_WAITING;
    if (command.command == ' ' || command.command == ')') {
        if (app->direction_blocked || direction_input_busy(app)) {
            app->keymap = before;
            return SV_BUSY;
        }
        app->pending_command_clear = command.command == ' ' ?
            SV_COMMAND_CLEAR_ACTIONS : SV_COMMAND_CLEAR_BUFFER;
        /* The resolved gesture is owned. Retry its packet, not the input. */
        result = pump_command_clear(app);
        return result == SV_BACKPRESSURE ? SV_OK : result;
    }
    if(command.command=='G'||command.command=='m')
        return sv_app_skills_open(app,generation,command.command=='m');
    if(command.command=='b')return sv_app_spells_browse(app,generation,-1);
    if(command.command=='U')return sv_app_spells_ghost(app,generation);
    if (command.command == 27 || command.command == '-' || command.command == 13)
        return SV_OK;
    SvCombatAction combat=command.command=='f'?SV_COMBAT_FIRE:
        command.command=='j'?SV_COMBAT_STEAL:command.command==19?SV_COMBAT_SPIKE:
        command.command=='_'?SV_COMBAT_SIP:command.command=='p'?SV_COMBAT_TELEKINESIS:
        command.command=='V'?SV_COMBAT_CLOAK:SV_COMBAT_NONE;
    if(combat) {
        result=begin_combat(app,generation,combat,combat==SV_COMBAT_SPIKE?command.direction:0);
        if(result==SV_BUSY||result==SV_BACKPRESSURE)app->keymap=before;
        return result;
    }
    SvItemAction item_action=sv_item_action_binding(command.command,0);
    if (item_action) {
        result=sv_app_item_action(app,generation,item_action,command.command,0,-1);
        if (result==SV_BUSY) app->keymap=before;
        return result;
    }
    if(action!=SV_DIRECTIONAL_NONE) {
        if(command.direction)
            result=sv_protocol_send_directional(app->protocol,action,command.direction);
        else {
            uint64_t sequence;
            result=begin_direction(app,generation,0,action,&sequence);
        }
        if(result==SV_BUSY||result==SV_BACKPRESSURE)app->keymap=before;
        return result;
    }
    SvActivityAction activity = activity_action(command.command);
    if (activity != SV_ACTIVITY_NONE) {
        result = sv_app_activity_action(app, generation, activity);
        if (result == SV_BUSY || result == SV_BACKPRESSURE) app->keymap = before;
        return result;
    }
    bool direct_redraw=key==18&&command.command==18&&!before.prefix;
    if(scoped&&command.command!='M'&&command.command!='L'&&
       command.command!='*'&&command.command!='('&&command.command!='l'&&!direct_redraw)return SV_WAITING;
    if (local_command(app, command.command)) {
        if(command.command=='*'||command.command=='('||command.command=='l') {
            result=sv_app_target_action(app,generation,command.command=='*'?SV_TARGET_START:
                command.command=='('?SV_TARGET_FRIENDLY:SV_TARGET_LOOK,0);
            if(result==SV_BUSY||result==SV_BACKPRESSURE)app->keymap=before;
            return result;
        }
        if((command.command=='M'||command.command=='L')&&sv_session_overview(app->session)) {
            result=sv_app_map_action(app,generation,command.command=='M'?SV_MAP_OPEN_LOCAL:SV_MAP_LOCATE,0,0);
            if(result==SV_BACKPRESSURE||result==SV_BUSY)app->keymap=before;
            return result;
        }
        if(scoped&&!direct_redraw)return SV_WAITING;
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
static SvResult dispatch_physical_key(SvApp *app,uint64_t generation,unsigned char key,
                                      bool scoped,bool repeat,bool macro)
{
    bool target_active=app->view.target_interaction.active;
    bool map_active=app->view.context==SV_CONTEXT_OVERVIEW||app->view.context==SV_CONTEXT_LOCATE||
        target_active;
    if(app->view.paused)return sv_app_ack_pause(app,generation,app->view.pause_sequence);
    if(app->view.target_interaction.pending&&!target_active&&!app->view.request.pending&&
       !app->view.temporary.document_open)return SV_BUSY;
    SvResult result;
    /* inkey normalizes literals after expansion. C053 owns macro WAIT96;
     * the single-byte binding API rejects it as an action. */
    if (key == '`') key = 27;
    if (app->view.request.pending) {
        /* The request owner receives exactly one resolved byte; a macro's
         * action is not matched again as a fresh trigger. */
        return sv_app_key(app, generation, app->view.request.sequence, key);
    }
    if(app->view.temporary.document_open)return document_key(app,generation,key);
    if(sv_app_spells_choosing_book(app)&&app->spell_item_sequence&&
       app->item_selector.view.phase==SV_ITEM_SELECT_PICK&&(key=='@'||key=='#'))
        return sv_app_spells_key(app,generation,key);
    if((!app->view.temporary.store_open||app->view.store_book)&&
       app->spells_input.view.stage!=SV_SPELL_CLOSED&&
       app->spells_input.view.stage!=SV_SPELL_ITEM&&
       app->spells_input.view.stage!=SV_SPELL_DIRECTION&&!app->view.message_input.active) {
        if(repeat&&(app->spells_input.view.stage!=SV_SPELL_LIST||
           (key!='2'&&key!='8'&&key!='4'&&key!='6')))return SV_WAITING;
        return sv_app_spells_key(app,generation,key);
    }
    if(app->skills_input.view.surface!=SV_SKILLS_CLOSED && !app->view.message_input.active &&
       !app->view.temporary.store_open && !app->view.temporary.sell_pending) {
        /* Repeat only navigation in Abilities; letters and Enter choose once.
         * Tree navigation/raise retain their aliases after binding resolution. */
        if(repeat&&(app->skills_input.view.prompt!=SV_SKILLS_PROMPT_NONE||
           (key!='2'&&key!='8'&&(app->skills_input.view.surface!=SV_SKILLS_TREE||
            (key!='j'&&key!='k'&&key!='6'&&key!='l')))))return SV_WAITING;
        return skills_key(app,generation,key,macro);
    }
    if(app->item_selector.view.phase!=SV_ITEM_SELECT_CLOSED) {
        if(repeat)return SV_WAITING;
        SvItemSelector *selector=&app->item_selector;
        sv_item_selector_key(selector,sv_app_items(app),key);
        if(macro && selector->policy.safe_macros && selector->view.hint[0] &&
           selector->outcome==SV_ITEM_SELECT_PENDING) {
            item_notice(app,selector->view.hint);
            selector->outcome=SV_ITEM_SELECT_CANCELLED;
            app->input_macro_at=app->input_macro_size=0;
        }
        return item_input_complete(app);
    }
    if(app->item_action.action && app->item_action.step.kind!=SV_ITEM_STEP_DIRECTION) {
        if (repeat) return SV_WAITING;
        switch (app->item_action.step.kind) {
        case SV_ITEM_STEP_CONFIRM:
            return sv_app_item_selector_confirm(app,generation,key=='y' || key=='Y');
        case SV_ITEM_STEP_AMOUNT:
            sv_quantity_key(&app->quantity,key);
            return item_input_complete(app);
        case SV_ITEM_STEP_TEXT:
            if (key==27) return sv_app_item_selector_edit(app,generation,SV_EDIT_CANCEL);
            if (key=='\r' || key=='\n') return sv_app_item_selector_edit(app,generation,SV_EDIT_ACCEPT);
            if (key==8 || key==127) return sv_app_item_selector_edit(app,generation,SV_EDIT_BACKSPACE);
            if (key>=32 && key<127) return sv_app_item_selector_text(app,generation,(char[]){(char)key,0});
            return SV_WAITING;
        default: return SV_WAITING;
        }
    }
    if(app->view.temporary.store_open&&!app->view.store_chat) {
        if(repeat)return SV_WAITING;
        return sv_app_store_key(app,generation,sv_session_store(app->session)->revision,key);
    }
    if (app->view.message_input.active) {
        if (key == 27) return sv_app_message_edit(app,generation,SV_EDIT_CANCEL);
        if (key == 13) return sv_app_message_edit(app,generation,SV_EDIT_ACCEPT);
        if (key >= 32 && key < 127) {
            const char text[] = {(char)key, 0};
            return sv_app_message_text(app,generation,text);
        }
        return SV_WAITING;
    }
    if(app->view.context==SV_CONTEXT_DIRECTION) {
        if(!app->view.direction.active||repeat)return SV_WAITING;
        uint64_t sequence=app->view.direction.sequence;
        if(key=='*')return sv_app_direction_action(app,generation,sequence,SV_DIRECTION_TARGET,0);
        int selected=key=='-'?10:key=='+'?11:key==27?0:app->keymap.directions[key&0x7f];
        return sv_app_direction_action(app,generation,sequence,
            selected?SV_DIRECTION_SELECT:SV_DIRECTION_CANCEL,selected);
    }
    if(target_active) {
        SvTargetInteractionView *target=&app->view.target_interaction;
        SvTargetAction action;int direction=0;
        if(!key)return SV_WAITING;
        if(key==27||key=='q')action=SV_TARGET_CANCEL;
        else if(target->cell_inspection)return SV_WAITING;
        else if(key=='p')action=SV_TARGET_TOGGLE;
        else if(!target->look&&(key=='t'||key=='5'))action=SV_TARGET_CONFIRM;
        else if(target->look&&key==(app->keymap.rogue?'x':'l'))action=SV_TARGET_CONFIRM;
        else if(target->look&&(key==':'||key==20)) {
            if(repeat)return SV_WAITING;
            if(key==':')app->target_message_mode=true;
            return sv_app_notice(app,generation,key==':'?"Chat is not available yet (C028).":
                "Screenshot capture is not available yet (C061).");
        } else {
            direction=app->keymap.directions[key&0x7f];
            if(direction)action=SV_TARGET_DIRECTION;
            else if(target->look) {
                if(repeat)return SV_WAITING;
                ++target->input_discard_sequence;++target->revision;
                return sv_app_notice(app,generation,"Choose a direction, inspect a grid, or close Look.");
            } else action=SV_TARGET_CANCEL;
        }
        if(repeat&&action!=SV_TARGET_DIRECTION)return SV_WAITING;
        return sv_app_target_action(app,generation,action,direction);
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
    if(key==':' && !repeat && app->view.context==SV_CONTEXT_GAME && !app->direction_blocked)
        return open_message_editor(app);
    return gameplay_key(app,generation,key,scoped,repeat,false);
}
/* A C025 terminal item command may cause one asynchronous server child.
 * Retain its bounded PRF remainder without running it as new gameplay. */
static bool item_macro_child_ready(SvApp *app)
{
    if(!app->item_macro_waiting_child)return true;
    if(!app->input_macro_size){clear_item_macro(app);return false;}
    if(app->view.paused||app->view.request.pending)return false;
    if(!app->item_macro_child_sequence) {
        if(app->server_spell_sequence&&app->spells_input.view.stage!=SV_SPELL_CLOSED) {
            app->item_macro_child_kind=SV_REQUEST_SPELL;
            app->item_macro_child_sequence=app->server_spell_sequence;
        } else if(!app->item_selector.local&&app->item_selector.view.phase!=SV_ITEM_SELECT_CLOSED) {
            app->item_macro_child_kind=SV_REQUEST_ITEM;
            app->item_macro_child_sequence=app->item_selector.view.sequence;
        } else if(app->view.direction.sequence&&app->view.direction.server) {
            app->item_macro_child_kind=SV_REQUEST_DIRECTION;
            app->item_macro_child_sequence=app->view.direction.sequence;
        } else return false;
    }
    bool current=app->item_macro_child_kind==SV_REQUEST_SPELL?
        app->server_spell_sequence==app->item_macro_child_sequence&&
            app->spells_input.view.stage!=SV_SPELL_CLOSED:
        app->item_macro_child_kind==SV_REQUEST_ITEM?
        !app->item_selector.local&&app->item_selector.view.sequence==app->item_macro_child_sequence&&
            app->item_selector.view.phase!=SV_ITEM_SELECT_CLOSED:
        app->view.direction.server&&app->view.direction.sequence==app->item_macro_child_sequence;
    if(!current)clear_item_macro(app);
    return current;
}
static SvResult pump_input_macro(SvApp *app)
{
    /* A store shortcut may answer its own stock/item/quantity questions.
     * Stop on exit, interruption or rejection. Never resume as gameplay. */
    if(app->store_macro) {
        while(app->input_macro_at<app->input_macro_size&&app->view.temporary.store_open&&
              !app->view.temporary.document_open&&!app->view.request.pending&&!app->view.paused) {
            if(app->store_input.pending)return SV_BUSY;
            uint64_t list=app->view.store_list_sequence;
            SvResult r=dispatch_physical_key(app,app->view.generation,
                app->input_macro[app->input_macro_at],true,false,true);
            if(r==SV_BUSY||r==SV_BACKPRESSURE)return r;
            if(r!=SV_OK||!app->store_macro||list!=app->view.store_list_sequence||
               (input_option(app,"safe_macros")&&app->store_input.notice[0]))break;
            ++app->input_macro_at;
        }
        clear_item_macro(app);
        return SV_OK;
    }
    if(app->skills_macro) {
        if(app->item_macro_waiting_child&&!item_macro_child_ready(app))
            return app->input_macro_size?SV_BUSY:SV_OK;
        if((app->spells_input.view.stage!=SV_SPELL_CLOSED||app->item_action.action||
            sv_session_item_request(app->session).pending)&&app->view.request.pending)
            return SV_BUSY; /* A server child suspends the parent's scoped tail. */
        if(app->view.paused||(app->view.request.pending&&
           app->view.request.sequence!=app->input_macro_request))
            app->input_macro_at=app->input_macro_size=0;
        while(app->input_macro_at<app->input_macro_size) {
            if(app->pending_combat)return SV_BUSY;
            if(app->item_macro_waiting_child&&!item_macro_child_ready(app))
                return app->input_macro_size?SV_BUSY:SV_OK;
            if((app->item_action.action==SV_ITEM_ACTION_ACTIVATE||
                app->item_action.action==SV_ITEM_ACTION_USE_SELECTED||app->item_action.action==SV_ITEM_ACTION_THROW)&&
               (app->item_action.step.kind==SV_ITEM_STEP_SEND||
                (app->item_action.step.kind==SV_ITEM_STEP_DIRECTION&&!app->view.direction.active)))
                return SV_BUSY;
            SvResult r=dispatch_physical_key(app,app->view.generation,
                app->input_macro[app->input_macro_at],true,false,true);
            if(r==SV_BUSY||r==SV_BACKPRESSURE)return r;
            if(r!=SV_OK&&r!=SV_WAITING){app->input_macro_at=app->input_macro_size=0;break;}
            if(!app->input_macro_size)break;
            ++app->input_macro_at;
        }
        clear_item_macro(app);return SV_OK;
    }
    if(app->view.paused||(app->view.request.pending&&
       app->view.request.sequence!=app->input_macro_request))
        app->input_macro_at=app->input_macro_size=0;
    while(app->input_macro_at<app->input_macro_size) {
        if(app->target_cancel_pending)return SV_BUSY;
        /* Only the leading Escapes can reach pre-existing owners. */
        if(app->input_macro_at==2) {
            if(app->view.context!=SV_CONTEXT_GAME||app->direction_blocked||
               direction_input_busy(app))break;
            app->keymap.last_direction=0;
            if (app->input_macro[2] == ')') {
                /* CLEAR_BUFFER and the stair packet are admitted together. */
                SvResult result = gameplay_key(app, app->view.generation,
                    app->input_macro[3], true, false, true);
                if (result == SV_BUSY || result == SV_BACKPRESSURE) return result;
                app->input_macro_at = app->input_macro_size = 0;
                return result == SV_WAITING ? SV_OK : result;
            }
        }
        /* A direction byte belongs to the action started by this shortcut. */
        if(app->input_macro_at==4&&(!app->view.direction.active||
           app->view.direction.command!=directional_action(app->input_macro[3])))break;
        SvResult result=dispatch_physical_key(app,app->view.generation,
            app->input_macro[app->input_macro_at],true,false,true);
        if(result==SV_BUSY||result==SV_BACKPRESSURE)return result;
        if(result==SV_STALE&&app->input_macro_at<2&&app->view.target_interaction.pending&&
           app->target_pending_action==SV_TARGET_CONFIRM)return SV_BUSY;
        if(result!=SV_OK&&result!=SV_WAITING) {
            app->input_macro_at=app->input_macro_size=0;
            return result;
        }
        ++app->input_macro_at;
    }
    app->input_macro_at=app->input_macro_size=0;
    return SV_OK;
}
static const SvPreferenceMacro *input_preference(const SvApp *app,
    const unsigned char *bytes,size_t size,bool game,bool field)
{
    const SvPreferenceMacro *macro;
    for(size_t i=0;(macro=sv_preferences_macro(app->input_preferences,i));++i) {
        if(size!=macro->trigger_size||memcmp(bytes,macro->trigger,size))continue;
        if(macro->kind==SV_PREF_MACRO_NORMAL)return macro;
        if(field||(app->view.temporary.store_open&&!input_option(app,"macros_in_stores")))return NULL;
        if(macro->kind==SV_PREF_MACRO_COMMAND&&(!game||app->keymap.prefix))return NULL;
        return macro;
    }
    return NULL;
}
static bool directional_macro(const SvPreferenceMacro *macro)
{
    const unsigned char *action=macro->action;
    return macro->action_size==5&&action[0]==27&&action[1]==27&&action[2]=='\\'&&
        (action[3]=='.'||action[3]=='+')&&action[4]>='0'&&action[4]<='9';
}
static bool stair_macro(const SvPreferenceMacro *macro)
{
    if (!macro || macro->action_size != 4) return false;
    const unsigned char *action = macro->action;
    return action[0] == 27 && action[1] == 27 && action[2] == ')' && stair_key(action[3]);
}
/* Scoped production playback for the Skills consumers. It accepts actual PRF
 * bytes only while this owner is active, or for a chain opening G/m. WAIT,
 * XWAIT and arbitrary gameplay chains remain with C053. */
static bool skills_macro(const SvApp *app,const SvPreferenceMacro *macro)
{
    if(!macro||!macro->action_size||macro->action_size>sizeof(app->input_macro))return false;
    for(size_t i=0;i<macro->action_size;++i)
        if(!macro->action[i]||macro->action[i]==96||macro->action[i]==30)return false;
    if(app->skills_input.view.surface!=SV_SKILLS_CLOSED||app->spells_input.view.stage!=SV_SPELL_CLOSED||
       app->item_action.action==SV_ITEM_ACTION_ACTIVATE||app->item_action.action==SV_ITEM_ACTION_USE_SELECTED||
       app->item_action.action==SV_ITEM_ACTION_THROW||app->view.direction.combat)return true;
    size_t i=0;while(i<macro->action_size&&i<2&&macro->action[i]==27)++i;
    if(i<macro->action_size&&macro->action[i]==')')++i;
    if(i+1<macro->action_size&&macro->action[i]=='*'&&macro->action[i+1]=='t')i+=2;
    SvKeymap keymap=app->keymap;
    SvCommand command={0};
    if(i<macro->action_size&&macro->action[i]=='\\') {
        if(sv_keymap_key(&keymap,macro->action[i++],&command)!=SV_WAITING)return false;
    }
    if(i>=macro->action_size||sv_keymap_key(&keymap,macro->action[i],&command)!=SV_OK)return false;
    return command.command=='G'||command.command=='m'||command.command=='A'||command.command=='/'||
        command.command=='f'||command.command=='v'||command.command=='j'||command.command==19||
        command.command=='_'||command.command=='p'||command.command=='V';
}
static SvResult physical_input(SvApp *app,uint64_t generation,const unsigned char *bytes,
                               size_t size,bool scoped,bool repeat)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    if(!bytes||!size||size>SV_PHYSICAL_BYTES)return SV_INVALID;
    cancel_route(app);
    result=pump_gameplay_packets(app);
    if(result!=SV_OK)return result;
    /* A real new gesture replaces a stranded C025 remainder, while the
     * gesture itself continues through the normal owner below. */
    if(app->item_macro_waiting_child&&!repeat)clear_item_macro(app);
    if(app->input_macro_size) {
        result=pump_input_macro(app);
        if(result!=SV_OK)return result;
    }
    unsigned char key;
    if(app->view.paused) {
        if(repeat)return SV_WAITING;
        result=sv_input_physical(&app->bindings,bytes,size,false,&key);
        return result==SV_OK?sv_app_ack_pause(app,generation,app->view.pause_sequence):result;
    }
    bool prompt=app->view.request.pending;
    bool item=app->view.item_selector.phase!=SV_ITEM_SELECT_CLOSED;
    bool store=app->view.temporary.store_open||app->view.temporary.document_open||
        app->view.temporary.sell_pending;
    bool quantity=app->quantity.active||app->quantity.completed;
    bool target=app->view.target_interaction.active;
    bool map=app->view.context==SV_CONTEXT_OVERVIEW||app->view.context==SV_CONTEXT_LOCATE||target;
    bool direction=app->view.direction.sequence!=0;
    bool shopping=app->view.temporary.store_open&&!app->view.temporary.document_open&&!prompt;
    bool message=app->view.message_input.active&&!prompt&&(!store||app->view.store_chat);
    bool skills=app->skills_input.view.surface!=SV_SKILLS_CLOSED;
    bool spells=app->spells_input.view.stage!=SV_SPELL_CLOSED;
    bool skills_repeat=skills&&
        app->skills_input.view.prompt==SV_SKILLS_PROMPT_NONE&&
        !prompt&&!store&&!quantity&&!item&&!message;
    bool spells_repeat=spells&&app->spells_input.view.stage==SV_SPELL_LIST&&!prompt&&(!store||app->view.store_book)&&!item;
    bool game=app->view.context==SV_CONTEXT_GAME&&!prompt&&!store&&!quantity&&!item&&!message&&!skills&&!spells;
    if(repeat&&!game&&!skills_repeat&&!spells_repeat&&(!map||prompt||store||quantity||item))return SV_WAITING;
    bool field=(prompt&&sv_server_request_editable(app->view.request.kind))||
        (!prompt&&!store&&quantity)||(target&&app->target_message_mode)||
        message||(!prompt&&item&&app->view.item_selector.phase==SV_ITEM_SELECT_NAME)||
        (!prompt&&app->view.temporary.document_open&&app->document_input.edit!=SV_DOCUMENT_EDIT_NONE)||
        (skills&&app->skills_input.view.prompt!=SV_SKILLS_PROMPT_NONE)||
        (spells&&app->spells_input.view.stage==SV_SPELL_TEXT);
    if(shopping && app->store_input.stage==SV_STORE_QUANTITY)field=true;
    const SvPreferenceMacro *macro=input_preference(app,bytes,size,game,field);
    if(macro) {
        if(macro->action_size==1&&macro->action[0]&&macro->action[0]!='`')
            return dispatch_physical_key(app,generation,macro->action[0],scoped,repeat,true);
        if(shopping) {
            if(repeat||!macro->action_size||macro->action_size>sizeof(app->input_macro))return SV_WAITING;
            for(size_t i=0;i<macro->action_size;++i)
                if(!macro->action[i]||macro->action[i]==96||macro->action[i]==30)return SV_WAITING;
            memcpy(app->input_macro,macro->action,macro->action_size);
            app->input_macro_at=0;app->input_macro_size=macro->action_size;
            app->store_macro=true;
            result=pump_input_macro(app);
            return result==SV_BUSY||result==SV_BACKPRESSURE?SV_OK:result;
        }
        if(skills_macro(app,macro)&&!prompt&&!store&&!quantity&&!message&&!repeat) {
            memcpy(app->input_macro,macro->action,macro->action_size);
            app->input_macro_at=0;app->input_macro_size=macro->action_size;
            app->input_macro_request=0;app->skills_macro=true;
            result=pump_input_macro(app);
            return result==SV_BUSY||result==SV_BACKPRESSURE?SV_OK:result;
        }
        bool stairs = stair_macro(macro);
        if ((!stairs && !directional_macro(macro)) || field ||
            (repeat && (stairs || !game))) return SV_WAITING;
        /* Shipped directional and stair shortcuts start with two owner Escapes. */
        memcpy(app->input_macro,macro->action,macro->action_size);
        app->input_macro_at=0;
        app->input_macro_size=macro->action_size;
        app->input_macro_request=prompt?app->view.request.sequence:0;
        result=pump_input_macro(app);
        return result==SV_BUSY||result==SV_BACKPRESSURE?SV_OK:result;
    }
    /* inkey in a shop has no command flag. Non-message hybrid macros
     * depend on macros_in_stores. Ordinary triggers remain active. */
    result=physical_key(app,bytes,size,shopping||prompt||map||direction||item||message||skills||spells,
        map||direction||game,field||(shopping&&!input_option(app,"macros_in_stores")),&key);
    if(result==SV_WAITING&&spells&&!field) {
        switch(sv_physical_symbol(bytes,size)) {
        case 0xff52:case 0xff97:key='8';break;
        case 0xff54:case 0xff99:key='2';break;
        case 0xff51:case 0xff96:key='4';break;
        case 0xff53:case 0xff98:key='6';break;
        default:return result;
        }
        result=SV_OK;
    }
    if(result==SV_WAITING&&skills&&!field) {
        /* A blocked command binding must not turn into a held default raise
         * when the Skills arrow fallback resolves the physical keysym. */
        if(repeat){
            SvPhysicalMatch match;unsigned char ignored;
            (void)sv_input_physical_match(&app->bindings,bytes,size,true,&ignored,&match);
            if(match==SV_PHYSICAL_BLOCKED)return SV_WAITING;
        }
        switch(sv_physical_symbol(bytes,size)) {
        case 0xff52:case 0xff97:key='8';break;
        case 0xff54:case 0xff99:key='2';break;
        case 0xff53:case 0xff98:key='6';break;
        case 0xff50:case 0xff95:key='g';break;
        case 0xff57:case 0xff9c:key='G';break;
        case 0xff55:case 0xff9a:key='9';break;
        case 0xff56:case 0xff9b:key='3';break;
        default:return result;
        }
        result=SV_OK;
    }
    return result==SV_OK?dispatch_physical_key(app,generation,key,scoped,repeat,false):result;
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
    if (app->view.request.pending && app->view.request.sequence == sequence &&
        !sv_server_request_editable(app->view.request.kind)) {
        const SvPreferenceMacro *macro = input_preference(app, &key, 1, false, false);
        if (stair_macro(macro) || (stair_key(key) && macro)) {
            if (app->input.count) return SV_BUSY;
            return physical_input(app, generation, &key, 1, false, false);
        }
    }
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
        if (result == SV_OK) result = refresh_request(app,true);
        if (result != SV_OK) { step.result = result; break; }
        publish(app, SV_PRESENT_INPUT, app->input_started_ns, reply.sequence, !reply.cancelled);
        app->input_sequence = app->input_started_ns = 0;
        ++step.dispatched;
    }
    step.pending = app->input.count;
    app->busy = 0;
    return step;
}
static SvResult apply_item_inscription(SvApp *app, int slot, const SvItem *item)
{
    if (!app->startup_ins || input_option(app, "auto_inscr_off")) return SV_OK;
    const char *tag = sv_item_inscription(app->startup_ins, item, slot >= SV_ITEM_BAG_MULTIPLIER);
    return tag ? sv_protocol_send_inscription(app->protocol, slot, tag) : SV_OK;
}

static SvResult receive_item_inscription(SvApp *app, int slot)
{
    const SvItem *item = sv_items_find(sv_app_items(app), slot);
    if (!item) return SV_OK;
    if (!app->startup_ins_waiting) return apply_item_inscription(app, slot, item);
    if (app->startup_ins_count == SV_STARTUP_INS_REQUESTS) return SV_EVENT_OVERFLOW;
    app->startup_ins_requests[app->startup_ins_count++] = (SvStartupInsRequest){item->revision, slot};
    return SV_OK;
}

static SvResult pump_startup_inscriptions(SvApp *app)
{
    if (app->startup_ins_waiting) return SV_OK;
    while (app->startup_ins_at < app->startup_ins_count) {
        SvStartupInsRequest request = app->startup_ins_requests[app->startup_ins_at];
        const SvItem *item = sv_items_find(sv_app_items(app), request.slot);
        /* Rules are selected only after CHAR_INFO. An earlier slot occurrence
         * cannot attach its response to a replacement received before then. */
        if (item && item->revision == request.revision) {
            SvResult result = apply_item_inscription(app, request.slot, item);
            if (result != SV_OK) return result;
        }
        ++app->startup_ins_at;
    }
    app->startup_ins_at = app->startup_ins_count = 0;
    return SV_OK;
}

SvStep sv_app_step(SvApp *app, size_t budget)
{
    SvStep step = {0, 0, SV_OK};
    if (app->busy) { step.result = SV_BUSY; return step; }
    if (!app->view.active) { step.result = SV_CLOSED; return step; }
    step.result = pump_startup_inscriptions(app);
    if (step.result != SV_OK) return step;
    step.result=pump_gameplay_packets(app);
    if(step.result!=SV_OK)return step;
    if (app->command_pending && app->command.command == 18) {
        step.result = sv_app_execute_redraw(app, app->view.generation);
        if (step.result != SV_OK) return step;
    }
    app->busy = 1;
    if (app->view.request.aborted) {
        uint64_t completed_sequence=app->view.request.sequence;
        step.result = refresh_request(app,false);
        if (step.result != SV_OK) {
            step.pending_bytes = sv_protocol_pending(app->protocol);
            app->busy = 0;
            return step;
        }
        if(completed_sequence&&!app->view.request.pending)
            publish(app,SV_PRESENT_INPUT,now(app),completed_sequence,0);
    }
    while (step.processed < budget) {
        SvChange decoded={0};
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
        if(decoded.kind==SV_CHANGE_TARGET)
            decoded.target_message=decoded.target.length &&
                (message_option(app,"target_history")||message_option(app,"targetinfo_msg"));
        SvMessage original={0};bool page=false;
        if(decoded.kind==SV_CHANGE_MESSAGE)original=decoded.message;
        if(decoded.kind==SV_CHANGE_MESSAGE)page=message_name_policy(app,&decoded.message);
        uint64_t started = now(app); /* Complete decode, before apply/effects/UI. */
        SvSessionChange change = {0};
        if (decoded.kind == SV_CHANGE_ITEM && decoded.item.kind == SV_ITEM_AUTOINSCRIBE)
            step.result = receive_item_inscription(app, decoded.item.slot);
        if (step.result == SV_OK || step.result == SV_RECOVERED) {
            change = sv_session_apply(app->session, &decoded);
            step.result = change.result;
        }
        if(step.result==SV_BACKPRESSURE) {
            app->pending_change=decoded;app->change_pending=true;
            app->pending_change_bytes=decoded_bytes;break;
        }
        app->change_pending=false;app->pending_change_bytes=0;
        ++step.processed;
        if (step.result != SV_OK) { fail_session(app, step.result); break; }
        if(decoded.kind==SV_CHANGE_HUD&&decoded.hud.field==SV_HUD_DEMOGRAPHICS) {
            step.result=receive_form_macros(app,decoded.hud.values.demographics.body);
            if(step.result!=SV_OK){fail_session(app,step.result);break;}
        }
        if (change.location_changed) retire_location_context(app);
        /* A full viewport redraw may have shifted the grid under the goal. */
        if (decoded.kind == SV_CHANGE_MAP && decoded.map.row && decoded.map.y == 1) {
            finish_route_run(app);
            app->route = (SvMapRoute){0};
        }
        if (decoded.kind == SV_CHANGE_MESSAGE && !app->message_history) {
            SvMessage message = decoded.message;
            message.sequence = change.message_occurrence;
            message_topline(app,&message);
            message_sink(app,&message,message.local?NULL:&original);
        }
        if (decoded.kind == SV_CHANGE_ITEM && change.message_occurrence && !app->message_history) {
            SvMessages messages = sv_session_messages(app->session);
            const SvMessage *message = &messages.lines[messages.count - 1];
            message_topline(app, message);
            message_sink(app, message, NULL);
        }
        app->suppress_message_topline=decoded.kind==SV_CHANGE_TARGET&&!message_option(app,"target_history");
        if(decoded.kind==SV_CHANGE_TARGET&&decoded.target_message&&!app->message_history) {
            SvMessage message={.sequence=change.message_occurrence,.local=true,.length=decoded.target.length};
            memcpy(message.bytes,decoded.target.bytes,decoded.target.length+1);
            message_topline(app,&message);message_sink(app,&message,NULL);
        }
        step.result=consume_messages(app,decoded.kind==SV_CHANGE_MESSAGE&&!decoded.message.local?&original:NULL);
        app->suppress_message_topline=false;
        if(step.result!=SV_OK){fail_session(app,step.result);break;}
        bool cursor_hint=decoded.kind==SV_CHANGE_TARGET&&target_cursor_hint(&decoded.target);
        if(cursor_hint&&app->look_steps_pending)--app->look_steps_pending;
        if(decoded.kind==SV_CHANGE_PING&&app->look_edge_ping&&decoded.ping.id==app->look_edge_ping){
            app->look_edge_ping=0;
            if(app->look_steps_pending)(void)target_pointer_failed(app,"Cannot inspect that cell.");
        }
        if (decoded.kind == SV_CHANGE_PING && decoded.ping.id == app->route.stop_ping)
            app->route.stop_ping = 0;
        bool looked_at_cell=decoded.kind==SV_CHANGE_TARGET&&decoded.target.length&&!cursor_hint&&
            cell_look_awaiting_reply(app)&&decoded.target.x==app->target_pointer_x+13&&
            decoded.target.y==app->target_pointer_y+1;
        if(decoded.kind==SV_CHANGE_TARGET&&decoded.target.length&&
           (looked_at_cell||!message_option(app,"target_history"))) {
            /* put_str is an immediate presentation even without c_message_add.
             * It has no history occurrence and does not trigger message sinks. */
            target_topline(app,decoded.target.bytes,decoded.target.length);
        }
        if(looked_at_cell){
            char *hint=strstr((char *)app->view.message_topline.bytes," [<dir>");
            if(hint){
                app->view.message_topline.length=hint-(char *)app->view.message_topline.bytes;
                *hint=0;
            }
            finish_target(app,false);
            ++app->view.target_interaction.revision;
        }
        SvMessageReactionContext reactions={
            .session=app->session,.generation=app->view.generation,.options=&app->message_options,
            .history_enabled=app->message_history!=NULL,.recipients=app->message_reactions,
            .state=&app->message_reaction_state,.emit_local=reaction_local_message,.emit_context=app};
        step.result=sv_message_reactions_apply(&reactions,&decoded,
            decoded.kind==SV_CHANGE_MESSAGE&&!decoded.message.local?&original:NULL,change,page);
        if(step.result!=SV_OK){fail_session(app,step.result);break;}
        if (decoded.kind == SV_CHANGE_CONFIRM || (decoded.kind==SV_CHANGE_SPELL&&
            decoded.spell.kind!=SV_SPELL_METADATA_TECHNIQUES)) {
            step.result = sv_input_confirm(&app->input, decoded.kind==SV_CHANGE_CONFIRM?decoded.confirmed_command:155);
            if (step.result == SV_EVENT_OVERFLOW) { fail_session(app, step.result); break; }
            step.result = SV_OK; /* Unowned confirms are discarded, as before macro wait. */
        }
        if (decoded.kind == SV_CHANGE_NOOP || decoded.kind == SV_CHANGE_LEVITATION_BONUS ||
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
        if(decoded.kind==SV_CHANGE_TEMPORARY&&decoded.temporary.kind==SV_TEMP_DOCUMENT_OPEN) {
            sv_document_input_reset(&app->document_input);
            app->view.temporary=sv_session_temporary(app->session);
        }
        step.result = refresh_request(app,false);
        if (step.result != SV_OK) break;
        SvResult document_result=pump_document(app);
        if(document_result!=SV_OK&&document_result!=SV_WAITING&&document_result!=SV_BACKPRESSURE) {
            fail_session(app,document_result);step.result=document_result;break;
        }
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
        if(decoded.kind==SV_CHANGE_TEMPORARY&&decoded.temporary.kind==SV_TEMP_STORE_CLOSE) {
            SvResult kick=pump_store(app);
            if(kick!=SV_OK&&kick!=SV_BACKPRESSURE){step.result=kick;break;}
        }
        if(decoded.kind==SV_CHANGE_REQUEST_ABORT&&app->item_macro_waiting_child)
            clear_item_macro(app);
        if(decoded.kind==SV_CHANGE_TEMPORARY&&decoded.temporary.kind==SV_TEMP_MACRO_FAILURE&&
           input_option(app,"safe_macros")&&(app->skills_macro||app->store_macro)) {
            clear_item_macro(app);
        }
        sv_skills_input_sync(&app->skills_input,sv_session_skills(app->session),input_option(app,"hide_unusable_skills"));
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
            decoded.kind == SV_CHANGE_HUD || decoded.kind == SV_CHANGE_STATE ? SV_PRESENT_HUD :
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
    /* Decode buffered events before retrying an uncommitted typed answer:
     * a received ABORT must get its chance to replace that answer. A partial
     * packet cannot hold the answer indefinitely; a budgeted complete tail
     * is serviced on the next pass before retry. */
    if((step.result==SV_OK||step.result==SV_WAITING)&&app->server_input.reply_ready&&
       (step.processed<budget||!sv_protocol_pending(app->protocol))) {
        uint64_t completed_sequence=app->view.request.sequence;
        SvResult refreshed=refresh_request(app,true);
        if(refreshed!=SV_OK)step.result=refreshed;
        else if(completed_sequence&&!app->view.request.pending)
            publish(app,SV_PRESENT_INPUT,now(app),completed_sequence,0);
    }
    if((step.result==SV_OK||step.result==SV_WAITING)&&app->view.active) {
        bool ingress_current=step.processed<budget||!sv_protocol_pending(app->protocol);
        if (ingress_current) {
            SvResult shop=pump_store(app);
            if(shop!=SV_OK&&shop!=SV_BACKPRESSURE){step.result=shop;return step;}
            SvResult inscription_result = pump_item_inscriptions(app);
            if (inscription_result != SV_OK) {
                fail_session(app, inscription_result);
                step.result = inscription_result;
                return step;
            }
        }
        SvResult item_result=refresh_item_selector(app,ingress_current);
        if(item_result!=SV_OK) {
            fail_session(app,item_result);step.result=item_result;
        }
    }
    if((step.result==SV_OK||step.result==SV_WAITING)&&app->view.active) {
        SvResult document_result=pump_document(app);
        if(document_result!=SV_OK&&document_result!=SV_WAITING&&document_result!=SV_BACKPRESSURE) {
            fail_session(app,document_result);step.result=document_result;
        }
    }
    if((step.result==SV_OK||step.result==SV_WAITING)&&app->view.active) {
        uint64_t revision=app->view.target_interaction.revision;
        SvResult target=pump_target(app,step.processed<budget);
        if(target!=SV_OK&&target!=SV_WAITING&&target!=SV_BACKPRESSURE) {
            fail_session(app,target);step.result=target;
        } else if(revision!=app->view.target_interaction.revision)
            publish(app,SV_PRESENT_INPUT,now(app),0,0);
    }
    if((step.result==SV_OK||step.result==SV_WAITING)&&app->view.active) {
        SvResult direction=pump_direction(app,step.processed<budget,true);
        if(direction==SV_OK)publish(app,SV_PRESENT_REQUEST,now(app),app->view.direction.sequence,0);
        else if(direction!=SV_WAITING&&direction!=SV_BACKPRESSURE) {
            fail_session(app,direction);step.result=direction;
        }
    }
    if((step.result==SV_OK||step.result==SV_WAITING)&&app->view.active) {
        bool allow_spell=step.processed<budget||!sv_protocol_pending(app->protocol);
        SvResult spells=pump_server_spell(app,allow_spell);
        if(spells==SV_OK)spells=pump_spells(app,allow_spell);
        if(spells!=SV_OK&&spells!=SV_WAITING&&spells!=SV_BACKPRESSURE) {
            fail_session(app,spells);step.result=spells;
        }
    }
    step.pending_bytes = app->protocol ? sv_protocol_pending(app->protocol)+app->pending_change_bytes : 0;
    app->busy = 0;
    return step;
}
SvOutput sv_app_take_output(SvApp *app, uint64_t generation, void *bytes, size_t capacity)
{
    SvResult result = accepts(app, generation);
    if (result != SV_OK) return (SvOutput){result, 0};
    SvOutput output = sv_protocol_output(app->protocol, bytes, capacity);
    if (output.result == SV_OK && app->pending_message[0] &&
        sv_protocol_send_message(app->protocol, app->pending_message) == SV_OK)
        app->pending_message[0] = 0;
    return output;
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
