#ifndef SV_APP_H
#define SV_APP_H
#include "session/alerts.h"
#include "settings/audio.h"
#include "settings/startup-ins.h"
#include "result.h"
#include "input/input.h"
#include "input/keymap.h"
#include "input/item-selector.h"
#include "input/item-action.h"
#include "input/quantity.h"
#include "input/server-request.h"
#include "input/map-interaction.h"
#include "input/document.h"
#include "input/item-paste.h"
#include "input/skills.h"
#include "input/spells.h"
#include "store/store.h"
#include "protocol/protocol.h"
#include "protocol/visuals.h"
#include "ui/flush-policy.h"
#include "messages/history.h"
#include "messages/reactions.h"
#include <time.h>
typedef struct SvApp SvApp;
typedef enum { SV_DIRECTION_SELECT, SV_DIRECTION_TARGET, SV_DIRECTION_CANCEL } SvDirectionAction;
typedef struct { int direction; bool cancelled; } SvDirectionResult;
typedef struct {
    uint64_t sequence;
    SvDirectionalAction command;
    SvCombatAction combat; /* C026 caller; server children remain independent. */
    bool active, targeting, ready, server;
} SvDirectionView;
typedef struct {
    bool active;
    char text[SV_TEXT_CAPACITY + 1];
    size_t length, cursor;
} SvMessageInputView;
typedef struct SvAppView {
    uint64_t generation;
    uint64_t revision; /* Coherent presentation revision, including local outcomes. */
    SvStatus status;
    char notice[160]; /* Local semantic notice; never routed to game-message sinks. */
    SvHud hud;
    SvMessages messages;
    SvMessage message_topline;
    uint64_t message_topline_revision;
    bool message_topline_visible;
    SvMessageInputView message_input;
    bool message_audio_pending, idle_audio_pending;
    uint64_t message_page_sequence, idle_audio_sequence;
    bool insanity_death; /* Receive_message vegetable marker; C032 consumes. */
    SvPingTelemetry ping;
    SvCharacterIdentity identity;
    SvTitle title;
    SvMovementState movement;
    bool menu_search_requested; /* Local cancel affordance; the server does not report command repetition. */
    SvInventoryRevision inventory_revision;
    SvTemporaryData temporary_data;
    /* Changes once per user redraw; renderers rebuild from this coherent view.
     * Expose/resize does not advance it or send gameplay packets. */
    uint64_t redraw_revision;
    SvKeyRequest request;
    SvServerRequestDraft request_draft;
    SvItemSelectorView item_selector;
    bool item_parent_active; /* C025 retained native list owns later children. */
    bool combat_pending; /* Retained C026 output owns input through backpressure. */
    bool item_action_pending; /* Retained item intent suspends its native list parent. */
    uint64_t item_browse_sequence;
    int item_browse_bag;
    SvSkillsView skills;
    const SvSpellView *spells; /* Borrowed until the next owner-thread update. */
    SvTemporarySurfaces temporary;
    const SvStore *store;
    const SvStoreInput *store_input;
    uint64_t store_list_sequence, store_revision;
    unsigned char store_list_key;
    bool store_chat, store_book;
    SvStoreStage store_stage; /* Snapshot for pending native gestures. */
    const SvDocument *document; /* Borrowed until the next owner-thread update. */
    SvDocumentInputView document_input;
    SvMapInteractionView map_interaction;
    SvTargetInteractionView target_interaction;
    SvDirectionView direction;
    SvInputContext context;
    bool roguelike;
    uint32_t server_flags[4];
    uint64_t pause_sequence, flush_sequence;
    uint64_t flush_due_ms;
    int paused;
    int active, executor_failed;
    int quantity_active, quantity_completed;
    SvResult reason;
} SvAppView;
SvResult sv_app_store_edit(SvApp *,uint64_t generation,uint64_t revision,SvEditKey key);
SvResult sv_app_store_key(SvApp *,uint64_t generation,uint64_t revision,int key);
SvResult sv_app_store_choose(SvApp *,uint64_t generation,uint64_t revision,int index);
SvResult sv_app_store_action(SvApp *,uint64_t generation,uint64_t revision,int slot);
SvResult sv_app_store_sell_at(SvApp *,uint64_t generation,uint64_t revision,int item,uint64_t item_revision);
SvResult sv_app_store_sell(SvApp *,uint64_t generation,int bag);
bool sv_app_store_allows_item(const SvApp *,SvItemAction);
/* Required control effects are delivered in packet order, before decoding the
 * next packet. submit must draw and present the supplied coherent view without
 * re-entering app. resume notifies the caller to schedule its deferred incoming
 * work after returning; it must not re-enter app either. Each acknowledged
 * occurrence notifies resume; another queued PAUSE may still own input. */
typedef struct {
    void *context;
    bool (*submit)(void *context, SvAppView view, bool pause);
    void (*resume)(void *context, uint64_t generation, uint64_t pause_sequence);
} SvControlSink;
SvResult sv_app_set_control_sink(SvApp *app, SvControlSink sink);
SvResult sv_app_set_paging(SvApp *, bool allowed);
typedef enum { SV_PRESENT_HP, SV_PRESENT_MESSAGE, SV_PRESENT_REQUEST,
               SV_PRESENT_INPUT, SV_PRESENT_LIFECYCLE, SV_PRESENT_PING,
               SV_PRESENT_CONTROL, SV_PRESENT_IDENTITY, SV_PRESENT_REDRAW, SV_PRESENT_HUD, SV_PRESENT_MAP, SV_PRESENT_MAP_EFFECT } SvPresentationOrigin;
typedef struct {
    SvPresentationOrigin origin;
    uint64_t generation, revision, started_ns, occurrence;
    int interactive;
} SvPresentationEvent;
/* Optional owner-thread observation. Callbacks must not re-enter the app.
 * Clock is monotonic nanoseconds; native measurement uses SDL_GetTicksNS. */
typedef struct {
    void *context;
    uint64_t (*now)(void *context);
    void (*changed)(void *context, SvPresentationEvent event);
} SvPresentationObserver;
SvResult sv_app_observe(SvApp *app, SvPresentationObserver observer);
/* Explicit once-per-applied-message effect delivery, independent of recall/UI.
 * Callbacks run on the owner thread and must not re-enter the app. The sink is
 * borrowed until replaced/destroyed; reset cancels its session-local chain. */
typedef struct {
    void *context;
    int (*deliver)(void *context, uint64_t generation, const SvMessage *message);
    void (*reset)(void *context);
    void (*options)(void *context, bool clone_console, bool clone_file);
    /* Wire bytes precede Receive_message formatting; NULL denotes local print.
     * A sink implementing this replaces deliver, it is never called twice. */
    int (*deliver_source)(void *, uint64_t, const SvMessage *, const SvMessage *wire);
} SvMessageSink;
SvResult sv_app_set_message_sink(SvApp *app, SvMessageSink sink);
/* Borrowed process owner, retained across session replacement. Binding enables
 * the mandatory history consumer: each applied occurrence is acknowledged once.
 * Bind before receiving messages; a legacy undrained queue returns BUSY. */
SvResult sv_app_set_message_history(SvApp *, SvMessageHistory *);
SvMessageHistory *sv_app_message_history(const SvApp *);
SvResult sv_app_message_options(SvApp *, const SvSettingsOptions *, const char *account);
/* Local c_msg_print ingress. No packet-only notes/lamp/name reactions. */
SvResult sv_app_local_message(SvApp *, uint64_t generation, const unsigned char *, size_t);
/* Ordinary input clears the brief caption; C053 may preserve a macro-owned
 * prompt when keep_topline is enabled. Never clears history or panel sources. */
SvResult sv_app_clear_message_topline(SvApp *, uint64_t generation, bool macro_prompt);
SvResult sv_app_set_message_reactions(SvApp *, SvMessageReactions);
SvResult sv_app_message_time(SvApp *, uint64_t generation, time_t wall_time);
SvResult sv_app_notice(SvApp *,uint64_t generation,const char *notice);
SvResult sv_app_message_text(SvApp *,uint64_t generation,const char *text);
SvResult sv_app_message_edit(SvApp *,uint64_t generation,SvEditKey key);
SvResult sv_app_set_reporting_audio(SvApp *app, uint64_t generation,
                                    const SvSettingsAudioSnapshot *audio);
SvResult sv_app_send_font(SvApp *app, uint64_t generation);
typedef struct { size_t processed, pending_bytes; SvResult result; } SvStep;
/* All entry points run on the owner thread. Views are copies. */
SvApp *sv_app_create(SvAlertSink sink);
SvResult sv_app_destroy(SvApp *app);
SvResult sv_app_open(SvApp *app, const int version[6]);
SvResult sv_app_close(SvApp *app);
/* Taking acknowledges exactly one queued body/idle occurrence. */
SvResult sv_app_take_status_effect(SvApp *, uint64_t generation, SvStatusEffect *);
SvResult sv_app_close_reason(SvApp *app, SvResult reason);
SvResult sv_app_set_alerts(SvApp *app, SvAlertOptions options, SvAttention attention);
SvResult sv_app_set_flush_options(SvApp *app, SvFlushOptions options);
SvResult sv_app_frame(SvApp *app, uint64_t generation, uint64_t now_ms);
SvAppView sv_app_view(const SvApp *app);
const SvItems *sv_app_items(const SvApp *);
const SvSkills *sv_app_skills(const SvApp *);
const SvSkillsView *sv_app_skills_view(const SvApp *);
const SvSpellView *sv_app_spells_view(const SvApp *);
const SvSpells *sv_app_spells(const SvApp *);
const SvItem *sv_app_spell_book(const SvApp *,int slot);
/* Borrowed application Lua owner; close clears pending gameplay state only. */
SvResult sv_app_set_lua_gameplay(SvApp *, SvLuaRuntime *);
SvResult sv_app_set_spell_library(SvApp *, const char *library);
/* Definitions may load during preparation; executable load effects wait for
 * the actual live handoff. Generation reset discards every pending effect. */
SvResult sv_app_set_form_macros_ready(SvApp *,uint64_t generation,bool ready);
SvResult sv_app_spells_key(SvApp *,uint64_t,unsigned char);
SvResult sv_app_spells_pick(SvApp *,uint64_t,int row,bool describe);
SvResult sv_app_spells_text(SvApp *,uint64_t,const char *);
SvResult sv_app_spells_edit(SvApp *,uint64_t,SvEditKey);
SvResult sv_app_spells_move(SvApp *,uint64_t,int delta);
SvResult sv_app_spells_scroll(SvApp *,uint64_t,int delta);
SvResult sv_app_spells_browse(SvApp *,uint64_t,int slot);
/* Copied stock identity for the later C027 caller; slot is -(stock+1). */
SvResult sv_app_spells_browse_book(SvApp *,uint64_t,int slot,const SvItem *);
bool sv_app_spells_choosing_book(const SvApp *);
SvResult sv_app_spells_book_pick(SvApp *,uint64_t,int slot);
SvResult sv_app_spells_ghost(SvApp *,uint64_t);
/* Direct learned ability activation without an Abilities parent surface. */
SvResult sv_app_use_ability(SvApp *,uint64_t generation,int32_t mkey);
SvResult sv_app_spells_confirm(SvApp *,uint64_t,bool answer);
SvResult sv_app_skills_open(SvApp *,uint64_t generation,bool abilities);
SvResult sv_app_skills_key(SvApp *,uint64_t generation,unsigned char key);
SvResult sv_app_skills_pick(SvApp *,uint64_t generation,int skill_id);
SvResult sv_app_skills_choose(SvApp *,uint64_t generation,int skill_id);
SvResult sv_app_skills_raise(SvApp *,uint64_t generation);
SvResult sv_app_skills_toggle(SvApp *,uint64_t generation);
SvResult sv_app_skills_toggle_unavailable(SvApp *,uint64_t generation);
SvResult sv_app_skills_search(SvApp *,uint64_t generation);
SvResult sv_app_skills_text(SvApp *,uint64_t generation,const char *utf8);
SvResult sv_app_skills_edit(SvApp *,uint64_t generation,SvEditKey);
SvResult sv_app_skills_page_rows(SvApp *,uint64_t generation,int rows);
SvResult sv_app_skills_scroll(SvApp *,uint64_t generation,int lines);
SvResult sv_app_skills_prompt(SvApp *,uint64_t generation,SvSkillsPrompt);

/* Configure from the actual sent PLAY contract before any map bytes. The app
 * owns model/effects; borrowed pointers expire at close/open/destroy. */
SvResult sv_app_configure_map(SvApp *, uint64_t generation, const SvMapDecodeConfig *);
bool sv_app_supports_packet(const SvApp *, unsigned char type);
bool sv_app_at_packet_boundary(const SvApp *);
const SvMap *sv_app_map(const SvApp *);
const SvOverview *sv_app_overview(const SvApp *);
/* Semantic map actions share the keyboard/mouse production owner. Accepted
 * actions retain one bounded continuation through output pressure/burst drain. */
SvResult sv_app_map_action(SvApp *,uint64_t generation,SvMapAction,int x,int y);
/* Shared gameplay action for the effective keyboard binding and map menu. */
SvResult sv_app_activity_action(SvApp *, uint64_t generation, SvActivityAction);
/* Mouse/menu entry starts a fresh direction; only keyboard Spike uses command_dir. */
SvResult sv_app_combat_action(SvApp *, uint64_t generation, SvCombatAction);
SvResult sv_app_menu_search(SvApp *, uint64_t generation);
SvResult sv_app_item_paste(SvApp *, uint64_t generation, int slot);
SvResult sv_app_set_item_chat_mode(SvApp *, uint64_t generation, SvItemChatMode);
unsigned char sv_app_item_list_binding(const SvApp *, unsigned char key);
/* Accepted target actions retain one bounded output through pressure. Completion
 * is local baseline completion, never a new server acknowledgement. */
SvResult sv_app_target_action(SvApp *,uint64_t generation,SvTargetAction,int direction);
/* Coalesced manual pointer preview; auto ignores motion, a click enters
 * manual and confirms only after the server reaches this cell.
 * x=y=-1 with confirm=false cancels pointer intent without closing the mode. */
SvResult sv_app_target_cell(SvApp *,uint64_t generation,int x,int y,bool confirm);
/* Inspect one map cell through Manual Look and return to gameplay on reply. */
SvResult sv_app_look_cell(SvApp *,uint64_t generation,int x,int y);
SvResult sv_app_walk_to_cell(SvApp *, uint64_t generation, int x, int y);
SvResult sv_app_cancel_route(SvApp *, uint64_t generation);
SvResult sv_app_configure_route(SvApp *, uint64_t generation, const SvVisualDefinitions *);
/* A command supplies zero to ask or a direction it already resolved.
 * The calling command takes its own result once and owns all gameplay output. */
SvResult sv_app_begin_direction(SvApp *, uint64_t generation, int preset, uint64_t *sequence);
SvResult sv_app_take_direction(SvApp *, uint64_t generation, uint64_t sequence, SvDirectionResult *);
SvResult sv_app_direction_action(SvApp *, uint64_t generation, uint64_t sequence,
                                 SvDirectionAction, int direction);
/* Acquire and confirm a clicked map cell for this exact direction request.
 * The existing target owner retains the cell until the server confirms it. */
SvResult sv_app_direction_cell(SvApp *,uint64_t generation,uint64_t sequence,int x,int y);
/* A native-only input owner may defer activation of new server directions. */
SvResult sv_app_set_direction_blocked(SvApp *, uint64_t generation, bool blocked);
bool sv_app_item_eligible(const SvApp *,int slot);
SvResult sv_app_item_select_slot(SvApp *,uint64_t generation,int slot);
SvResult sv_app_item_action(SvApp *,uint64_t generation,SvItemAction,
                            unsigned char command,SvItemSource source,int bag);
bool sv_app_item_action_available(const SvApp *,SvItemAction,int slot,bool alternate);
SvResult sv_app_item_action_at(SvApp *,uint64_t generation,SvItemAction,
                              int slot,uint64_t revision,bool alternate);
SvResult sv_app_item_select_source(SvApp *,uint64_t generation,SvItemSource);
SvResult sv_app_item_selector_move(SvApp *,uint64_t generation,int step);
SvResult sv_app_item_selector_source_move(SvApp *,uint64_t generation,int step);
SvResult sv_app_item_selector_confirm(SvApp *,uint64_t generation,bool yes);
SvResult sv_app_item_selector_text(SvApp *,uint64_t generation,const char *);
SvResult sv_app_item_selector_edit(SvApp *,uint64_t generation,SvEditKey);
SvResult sv_app_item_inscription_toggle(SvApp *,uint64_t generation);
SvResult sv_app_item_command(SvApp *,uint64_t generation,const char *);
/* Set the bag after an activation that is waiting for its second ingredient.
 * The activating caller clears it at completion/cancellation or on bag close. */
SvResult sv_app_item_chemical_bag(SvApp *,uint64_t generation,int bag);
SvResult sv_app_execute_map(SvApp *,uint64_t generation);
/* Live host admits implemented GAME commands and C005 prefix continuations.
 * Unsupported completions consume the prefix without raw dispatch. */
SvResult sv_app_map_entry_physical(SvApp *, uint64_t generation, const unsigned char *, size_t);
/* Resolved map/movement, Skills navigation/raise and Abilities 2/8 may repeat. */
SvResult sv_app_map_repeat_physical(SvApp *, uint64_t generation, const unsigned char *, size_t);
/* The active preparation owns these effective macros until app close. */
SvResult sv_app_set_input_preferences(SvApp *, uint64_t generation, const SvPreferences *);
/* The preparation owner retains the rules for the lifetime of this session. */
SvResult sv_app_expect_startup_ins(SvApp *, uint64_t generation);
SvResult sv_app_set_startup_ins(SvApp *, uint64_t generation, const SvStartupIns *);
SvResult sv_app_cancel_map_entry(SvApp *, uint64_t generation);
/* Current direct display cell, applied before weather/indicators; no TTL. */
bool sv_app_map_direct(const SvApp *, int x, int y, SvMapCell *);
SvMapEffects *sv_app_map_effects(SvApp *);
SvResult sv_app_tick_map(SvApp *, uint64_t generation, uint64_t now_ms);
SvResult sv_app_map_hover(SvApp *, uint64_t generation, int x, int y, bool visible);
SvResult sv_app_take_map_aux(SvApp *, uint64_t generation, SvMapUpdate *);

SvResult sv_app_set_character_setup(SvApp *app, uint64_t generation,
                                    const SvContactSetup *setup);
/* Borrowed for this generation; the session owns the server-supplied data. */
const SvContactSetup *sv_app_character_setup(const SvApp *app, uint64_t generation);
SvResult sv_app_set_identity_name(SvApp *, uint64_t generation, const char *accepted_name);
/* Apply the four feature words in live order (sflags0 through sflags3). */
SvResult sv_app_set_server_flags(SvApp *, uint64_t generation, const uint32_t flags[4]);
/* Retries only the owned Ctrl-R command. Queue backpressure retains it; an
 * accepted request invalidates projections once and cannot be taken again. */
SvResult sv_app_execute_redraw(SvApp *, uint64_t generation);
SvResult sv_app_receive(SvApp *app, uint64_t generation, const void *bytes, size_t size);
/* Completion from an external producer, delivered on the owner thread.
 * BACKPRESSURE/BUSY retain input for retry. All other outcomes consume and zero it.
 * release frees storage only; it must not re-enter the application. */
typedef struct {
    uint64_t generation;
    const void *bytes;
    size_t size;
    void *owner;
    void (*release)(void *owner);
} SvOwnedBytes;
SvResult sv_app_receive_owned(SvApp *app, SvOwnedBytes *input);
SvStep sv_app_step(SvApp *app, size_t budget);
size_t sv_app_receive_capacity(const SvApp *app);
SvOutput sv_app_take_output(SvApp *app, uint64_t generation, void *bytes, size_t capacity);
/* Explicit event consumer, independent of UI lifetime. Copies and acknowledges one occurrence. */
SvResult sv_app_take_message(SvApp *app, uint64_t generation, SvMessage *message);
/* A macro interaction registers as the owner before waiting; stale owners cannot drain it. */
SvResult sv_app_begin_confirmation(SvApp *app, uint64_t generation, uint64_t *owner);
SvResult sv_app_take_confirmation(SvApp *app, uint64_t generation,
                                  uint64_t owner, unsigned char *command);
SvResult sv_app_end_confirmation(SvApp *app, uint64_t generation, uint64_t owner);
SvResult sv_app_key(SvApp *app, uint64_t generation, uint64_t sequence, unsigned char key);
SvResult sv_app_request_text(SvApp *,uint64_t generation,uint64_t sequence,const char *);
SvResult sv_app_request_paste(SvApp *,uint64_t generation,uint64_t sequence,const char *);
SvResult sv_app_request_edit(SvApp *,uint64_t generation,uint64_t sequence,SvEditKey);
SvResult sv_app_document_text(SvApp *,uint64_t generation,uint64_t sequence,const char *,bool paste);
SvResult sv_app_document_edit(SvApp *,uint64_t generation,uint64_t sequence,SvEditKey);
/* User-only close. The sequence identifies the surface observed by the input
 * owner; a server close invalidates it without emitting an echo. */
SvResult sv_app_close_temporary(SvApp *,uint64_t generation,uint64_t sequence,bool document);
/* Profile owner supplies its ordered preference cursor explicitly. Initial
 * loading follows init; manual reload applies occurrences then rebuilds. */
SvResult sv_app_keymap_preferences(SvApp *app, const SvPreferences *preferences,
                                   size_t *cursor, bool rebuild);
SvResult sv_app_set_master_commands(SvApp *app, uint64_t generation, bool enabled);
/* A resolved local command remains owned by this generation until its semantic
 * executor takes it. Raw fallback never substitutes for a missing executor. */
SvResult sv_app_take_command(SvApp *app, uint64_t generation, SvCommand *command);
SvResult sv_app_begin_quantity(SvApp *app, uint64_t generation,
                               int32_t predef, int32_t maximum, bool all_shortcut);
SvResult sv_app_quantity_text(SvApp *app, uint64_t generation, const char *text);
SvResult sv_app_quantity_edit(SvApp *app, uint64_t generation, SvEditKey key);
SvResult sv_app_take_quantity(SvApp *app, uint64_t generation, int32_t *value);
/* Copy for the current interaction's presentation; empty for stale callers. */
SvQuantity sv_app_quantity_view(const SvApp *app, uint64_t generation);
/* Caller invokes this only for an unhandled resolved gameplay command. Reserved
 * no-op keys and the local space action cannot become server packets. LF is
 * allowed here for baseline raw bypass; normal keymap LF resolves to CR. */
SvResult sv_app_raw_key(SvApp *app, uint64_t generation, unsigned char key);
/* Caller supplies monotonic milliseconds and last successful socket send. */
SvResult sv_app_keepalive(SvApp *app, uint64_t generation,
                          uint64_t now_ms, uint64_t last_sent_ms);
SvResult sv_app_set_ping_clock(SvApp *app, SvPingClock clock);
SvResult sv_app_send_ping(SvApp *app, uint64_t generation);
SvResult sv_app_ack_pause(SvApp *app, uint64_t generation, uint64_t sequence);
/* Bindings outlive a session. Accepted input belongs to its generation/request.
 * Matching occurs once at acceptance, dispatch is bounded and independent of UI. */
SvResult sv_app_bind_macro(SvApp *app, unsigned char trigger, unsigned char action, SvMacroKind kind);
SvResult sv_app_bind_physical(SvApp *app, const unsigned char *bytes, size_t size,
                              unsigned char action, SvMacroKind kind);
SvResult sv_app_physical(SvApp *app, uint64_t generation, const unsigned char *bytes, size_t size);
SvResult sv_app_accept_key(SvApp *app, uint64_t generation, uint64_t sequence, unsigned char key);
typedef struct { size_t dispatched, stale, pending; SvResult result; } SvInputStep;
SvInputStep sv_app_dispatch_input(SvApp *app, size_t budget);
/* Synchronous owner-thread operation. Active calls protect app lifetime; failed
 * nested calls fail their parent. At most eight operations may be active.
 * Optional fallback callbacks observe each denied handoff during their scope;
 * they must not re-enter the app. */
int sv_app_run(SvApp *app, int (*run)(SvApp *, void *), void *context,
               void (*fallback)(void *), void *fallback_context);
/* Sole terminal handoff boundary. Records BEFORE any future adapter dispatch.
 * Native-only SV denies every attempt, including stale-generation attempts. */
SvResult sv_app_terminal_fallback(SvApp *app);
#endif
