#ifndef SV_SESSION_H
#define SV_SESSION_H
#include <stdint.h>
#include "result.h"
#include "session/character-setup.h"
#include "session/character-identity.h"
#include "session/status-state.h"
#include "session/map-update.h"
#include "session/map-effects.h"
#include "session/overview.h"
#include "session/server-request.h"
#include "session/store.h"
#include "session/temporary.h"
#include "session/document.h"
#include "session/target.h"
#include "session/items.h"
#include "session/skills.h"
#include "session/spells.h"
#define SV_MESSAGE_BYTES 256
#define SV_MESSAGE_PENDING 64
#define SV_MESSAGE_LINES 6
typedef struct {
    uint64_t sequence; /* Session-local occurrence identity, never deduplicated. */
    size_t length;
    unsigned char bytes[SV_MESSAGE_BYTES]; /* Original field, including NUL. */
    bool local; /* c_msg_print ingress; excludes Receive_message-only reactions. */
} SvMessage;
typedef struct {
    uint64_t revision;
    size_t count;
    SvMessage lines[SV_MESSAGE_LINES];
} SvMessages;
typedef struct SvSession SvSession;
typedef struct {
    int maximum, current;
    unsigned char drain;
    int bar, boosted;
} SvHpUpdate;
typedef struct {
    int maximum, current;
    unsigned char drain;
    int bar, boosted, available;
    uint64_t revision;
} SvStatus;
typedef struct { SvStatus before, after; } SvStatusChange;
typedef struct { char text[SV_STATUS_TEXT]; } SvTitleUpdate;
typedef struct { int16_t paralyzed, searching, resting; } SvMovementUpdate;
typedef struct {
    uint64_t revision;
    bool available, ghost, winner;
    char text[SV_STATUS_TEXT];
} SvTitle;
typedef enum {
    SV_ACTIVITY_UNKNOWN, SV_ACTIVITY_CLEAR, SV_ACTIVITY_SEARCHING, SV_ACTIVITY_RESTING,
    SV_ACTIVITY_PARALYZED, SV_ACTIVITY_STASIS, SV_ACTIVITY_SUSPENDED, SV_ACTIVITY_STUNNED
} SvActivityDisplay;
typedef struct {
    /* Revision and values record the last complete movement-state packet.
     * Current is false while these values may be hidden by server policy. */
    uint64_t revision;
    bool available, current;
    int16_t paralyzed, searching, resting;
    SvActivityDisplay display;
} SvMovementState;
typedef struct { int32_t value; bool available; } SvInventoryRevision;
typedef enum { SV_CHANGE_HP, SV_CHANGE_MESSAGE, SV_CHANGE_KEY_REQUEST,
               SV_CHANGE_REQUEST_ABORT, SV_CHANGE_NOOP, SV_CHANGE_SERVER_FLAGS,
               SV_CHANGE_CONFIRM, SV_CHANGE_PAUSE, SV_CHANGE_FLUSH,
               SV_CHANGE_PING, SV_CHANGE_IDENTITY, SV_CHANGE_HUD, SV_CHANGE_MAP, SV_CHANGE_RENDERING,
               SV_CHANGE_TITLE, SV_CHANGE_STATE, SV_CHANGE_INVENTORY_REV,
               SV_CHANGE_TEMPORARY, SV_CHANGE_OVERVIEW, SV_CHANGE_TARGET,
               SV_CHANGE_LEVITATION_BONUS, SV_CHANGE_ITEM, SV_CHANGE_SKILL, SV_CHANGE_SPELL } SvChangeKind;
typedef struct { unsigned char column; bool active; } SvLevitationBonus;
typedef struct { int32_t rtt_ms; unsigned char index; uint32_t id; } SvPingUpdate;
typedef struct {
    int samples[60], latest_ms, average_ms, average_count;
} SvPingTelemetry;
typedef struct {
    SvChangeKind kind;
    bool target_message; /* App supplies baseline target-history routing policy. */
    bool batch_end; /* PKT_END is a silent boundary between server redraws. */
    union { SvHpUpdate hp; SvMessage message; SvKeyRequest request;
            uint32_t server_flags[4]; unsigned char confirmed_command;
            SvPingUpdate ping; SvCharacterIdentity identity; SvHudUpdate hud;
            SvMapUpdate map; SvRenderingEvent rendering; SvTitleUpdate title;
            SvMovementUpdate movement; int32_t inventory_revision;
            SvTemporaryUpdate temporary; SvOverviewUpdate overview; SvTargetInfo target;
            SvLevitationBonus levitation_bonus; SvItemUpdate item; SvSkillUpdate skill;
            SvSpellUpdate spell; };
} SvChange;
typedef struct { uint32_t server_flags[4]; } SvControlState;
typedef struct {
    SvResult result;
    SvStatusChange status;
    uint64_t message_occurrence; /* Zero denotes a cleared feed. */
    int message_chat;
    uint64_t status_occurrence; /* Zero unless this input appended body/idle work. */
    bool location_changed; /* A complete DEPTH replaced known world coordinates. */
} SvSessionChange;
/* Session owns the map/effects; borrowed views expire on reset/close.
 * Configure once before applying map inputs; no protocol/resource dependency. */
SvResult sv_session_configure_map(SvSession *, uint64_t generation, int rows,
    const int version[6]);
const SvMap *sv_session_map(const SvSession *);
const SvStore *sv_session_store(const SvSession *);
const SvDocument *sv_session_document(const SvSession *);
void sv_session_document_requested(SvSession *, int32_t first, bool searching);
SvOverview *sv_session_overview(SvSession *);
/* Read-only direct presentation over the current persistent terrain. */
bool sv_session_map_direct(const SvSession *, int x, int y, SvMapCell *);
SvMapEffects *sv_session_map_effects(SvSession *);
SvResult sv_session_take_map_aux(SvSession *, SvMapUpdate *);
/* Model only. No wire version, transport or SDL dependency in this interface. */
SvSession *sv_session_create(void);
void sv_session_destroy(SvSession *session);
/* Each complete update advances its region revision, including repeated values. */
SvSessionChange sv_session_apply(SvSession *session, const SvChange *change);
SvStatus sv_session_status(const SvSession *session);
SvHud sv_session_hud(const SvSession *session);
SvResult sv_session_take_status_effect(SvSession *, SvStatusEffect *);
/* A named synchronous recipient acknowledges only the occurrence it applied;
 * unrelated body/form work remains ordered in the same bounded queue. */
SvResult sv_session_ack_status_effect(SvSession *, uint64_t sequence);
/* Bounded mandatory delivery and a separate short live feed (not full recall).
 * Taking an event acknowledges its delivery; drawing the feed never takes events. */
SvResult sv_session_take_message(SvSession *session, SvMessage *message);
SvResult sv_session_peek_message(const SvSession *, SvMessage *);
SvMessages sv_session_messages(const SvSession *session);
SvKeyRequest sv_session_request(const SvSession *session);
bool sv_session_take_direction_request(SvSession *);
SvControlState sv_session_controls(const SvSession *session);
SvResult sv_session_set_character_setup(SvSession *session, const SvContactSetup *setup);
const SvContactSetup *sv_session_character_setup(const SvSession *session);
SvResult sv_session_set_identity_name(SvSession *, const char *accepted_name);
SvCharacterIdentity sv_session_identity(const SvSession *);
/* Semantic data only; sheet and movement consumers own presentation/actions.
 * The inventory revision confirms receipt, not availability of inventory slots. */
SvTitle sv_session_title(const SvSession *);
SvMovementState sv_session_movement(const SvSession *);
bool sv_session_levitating(const SvSession *);
SvInventoryRevision sv_session_inventory_revision(const SvSession *);
void sv_session_enable_bags(SvSession *, bool enabled);
const SvItems *sv_session_items(const SvSession *);
const SvSkills *sv_session_skills(const SvSession *);
const SvSpells *sv_session_spells(const SvSession *);
SvResult sv_session_set_skill_development(SvSession *, int id, bool dev);
SvResult sv_session_assign_newest(SvSession *, int slot);
SvTemporaryData sv_session_temporary_data(const SvSession *);
SvTargetInfo sv_session_target(const SvSession *);
void sv_session_ping_sent(SvSession *session);
SvPingTelemetry sv_session_ping(const SvSession *session);
SvResult sv_session_complete_request(SvSession *session, uint64_t sequence);
SvServerRequest sv_session_item_request(const SvSession *);
SvResult sv_session_complete_item_request(SvSession *, uint64_t sequence);
SvServerRequest sv_session_spell_request(const SvSession *);
SvResult sv_session_complete_spell_request(SvSession *, uint64_t sequence);
/* Consume the one-shot ESC interruption without completing a strict CFR. */
SvResult sv_session_consume_request_abort(SvSession *session, uint64_t sequence);
SvTemporarySurfaces sv_session_temporary(const SvSession *);
SvResult sv_session_close_temporary(SvSession *,uint64_t sequence,bool document);
SvResult sv_session_decline_sell(SvSession *,uint64_t store_sequence);
#endif
