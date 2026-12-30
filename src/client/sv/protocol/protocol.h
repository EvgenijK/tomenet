#ifndef SV_PROTOCOL_H
#define SV_PROTOCOL_H
#include "result.h"
#include "settings/audio.h"
#include "session/session.h"
#include "protocol/map-update.h"
#include "session/server-request.h"
#include "input/spells.h"
typedef struct SvProtocol SvProtocol;
typedef struct {
    void *context;
    void (*now)(void *context, int32_t *seconds, int32_t *microseconds);
} SvPingClock;
/* Fixed slice limits, observable by callers for backpressure. */
#define SV_PROTOCOL_CAPACITY 1024
SvProtocol *sv_protocol_create(const int version[6]);
SvResult sv_protocol_configure_map(SvProtocol *, const SvMapDecodeConfig *);
bool sv_protocol_supports_configured_packet(const SvProtocol *, unsigned char type);
/* False only while a streamed packet still owns the next incoming bytes. */
bool sv_protocol_at_packet_boundary(const SvProtocol *);
void sv_protocol_version(const SvProtocol *, int version[6]);
void sv_protocol_destroy(SvProtocol *protocol);
/* All-or-nothing append. BACKPRESSURE consumes nothing; caller retains the bytes. */
SvResult sv_protocol_receive(SvProtocol *protocol, const void *bytes, size_t size);
/* One complete input, or WAITING without any model-visible change.
 * RECOVERED consumes the current receive batch, atomically queues unknown +
 * redraw, and publishes the baseline diagnostic as a MESSAGE change. */
SvResult sv_protocol_next(SvProtocol *protocol, SvChange *change);
size_t sv_protocol_pending(const SvProtocol *protocol);
size_t sv_protocol_capacity(const SvProtocol *protocol);
size_t sv_protocol_output_capacity(const SvProtocol *protocol);
SvOutput sv_protocol_output(SvProtocol *protocol, void *bytes, size_t capacity);
SvResult sv_protocol_key_reply(SvProtocol *protocol, int id, unsigned char key);
SvResult sv_protocol_request_reply(SvProtocol *, const SvServerRequestReply *);
SvResult sv_protocol_send_document_page(SvProtocol *, int32_t first, bool regexp, const char *text);
bool sv_protocol_document_search(const SvProtocol *);
bool sv_protocol_document_regexp(const SvProtocol *);
SvResult sv_protocol_raw_key(SvProtocol *protocol, unsigned char key);
SvResult sv_protocol_send_store(SvProtocol *, const SvStoreCommand *);
SvResult sv_protocol_send_message(SvProtocol *, const char *);
SvResult sv_protocol_send_inscription(SvProtocol *, int slot, const char *tag);
SvResult sv_protocol_send_skill_mod(SvProtocol *, int id);
SvResult sv_protocol_send_skill_dev(SvProtocol *, int id, bool dev);
SvResult sv_protocol_send_spell(SvProtocol *, const SvSpellCommand *);
SvResult sv_protocol_inscribe(SvProtocol *, int slot, const char *text);
SvResult sv_protocol_autoinscribe(SvProtocol *, int slot);
typedef enum {
    SV_ITEM_PACKET_DROP, SV_ITEM_PACKET_DROP_GOLD, SV_ITEM_PACKET_DESTROY,
    SV_ITEM_PACKET_WIELD, SV_ITEM_PACKET_WIELD2, SV_ITEM_PACKET_WIELD3,
    SV_ITEM_PACKET_TAKE_OFF, SV_ITEM_PACKET_TAKE_OFF_AMT,
    SV_ITEM_PACKET_QUAFF, SV_ITEM_PACKET_READ, SV_ITEM_PACKET_FILL,
    SV_ITEM_PACKET_EAT, SV_ITEM_PACKET_AIM, SV_ITEM_PACKET_USE,
    SV_ITEM_PACKET_ZAP, SV_ITEM_PACKET_ZAP_DIR, SV_ITEM_PACKET_FORCE_STACK,
    SV_ITEM_PACKET_SPLIT_STACK, SV_ITEM_PACKET_SI_MOVE, SV_ITEM_PACKET_SI_REMOVE,
    SV_ITEM_PACKET_OBSERVE, SV_ITEM_PACKET_ACTIVATE, SV_ITEM_PACKET_ACTIVATE_DIR,
    SV_ITEM_PACKET_SPIKE
} SvItemPacket;
SvResult sv_protocol_send_item_action(SvProtocol *, SvItemPacket, int slot, int32_t amount);
bool sv_protocol_item_paste_metadata(uint32_t server_flags);
SvResult sv_protocol_keepalive(SvProtocol *protocol);
SvResult sv_protocol_set_ping_clock(SvProtocol *protocol, SvPingClock clock);
SvResult sv_protocol_send_ping(SvProtocol *protocol);
/* Bounded preparation ingress may retain an unsupported tail without invoking
 * gameplay unknown-packet recovery. This reports actual decoder coverage. */
bool sv_protocol_supports_packet(unsigned char type);
SvResult sv_protocol_redraw(SvProtocol *protocol);
typedef enum {
    SV_DIRECTIONAL_NONE, SV_DIRECTIONAL_WALK, SV_DIRECTIONAL_RUN,
    SV_DIRECTIONAL_TUNNEL, SV_DIRECTIONAL_OPEN, SV_DIRECTIONAL_CLOSE,
    SV_DIRECTIONAL_BASH, SV_DIRECTIONAL_DISARM
} SvDirectionalAction;
SvResult sv_protocol_send_directional(SvProtocol *, SvDirectionalAction, int direction);
typedef enum {
    SV_COMBAT_NONE, SV_COMBAT_FIRE, SV_COMBAT_THROW, SV_COMBAT_STEAL,
    SV_COMBAT_SPIKE, SV_COMBAT_SIP, SV_COMBAT_TELEKINESIS, SV_COMBAT_CLOAK
} SvCombatAction;
/* THROW keeps the baseline direction-before-signed-item wire order.
 * Immediate actions ignore direction/slot; BACKPRESSURE appends nothing. */
SvResult sv_protocol_send_combat(SvProtocol *, SvCombatAction, int direction, int slot);
typedef enum {
    SV_ACTIVITY_NONE, SV_ACTIVITY_STAND, SV_ACTIVITY_STAND_ONE, SV_ACTIVITY_SEARCH,
    SV_ACTIVITY_SEARCH_MODE, SV_ACTIVITY_REST, SV_ACTIVITY_STOP_SEARCH
} SvActivityAction;
SvResult sv_protocol_send_activity(SvProtocol *, SvActivityAction);
typedef enum {
    SV_COMMAND_CLEAR_NONE, SV_COMMAND_CLEAR_ACTIONS, SV_COMMAND_CLEAR_BUFFER, SV_COMMAND_CLEAR_RUN
} SvCommandClearAction;
bool sv_protocol_supports_clear_actions(const SvProtocol *);
SvResult sv_protocol_send_command_clear(SvProtocol *, SvCommandClearAction);
SvResult sv_protocol_stop_run_and_ping(SvProtocol *, uint32_t *ping_id);
SvResult sv_protocol_send_stair(SvProtocol *, bool ascend, bool clear_buffer);
/* Ordered, once-only two-byte map actions; BACKPRESSURE changes no output. */
SvResult sv_protocol_send_map(SvProtocol *, uint8_t mode);
SvResult sv_protocol_send_locate(SvProtocol *, uint8_t direction);
SvResult sv_protocol_send_target(SvProtocol *, int direction, bool friendly);
/* Admit a bounded manual-cursor path atomically, preserving packet order. */
SvResult sv_protocol_send_target_path(SvProtocol *,const unsigned char *,size_t count);
SvResult sv_protocol_send_look(SvProtocol *, int direction);
/* Queue an entire manual cursor path, optionally followed by a ping request. */
SvResult sv_protocol_send_look_path(SvProtocol *,const unsigned char *directions,size_t count,uint32_t *ping_id);
/* Prepared effective audio snapshot; reporting copy only, not local names. */
SvResult sv_protocol_set_reporting_audio(SvProtocol *protocol, const SvSettingsAudioSnapshot *audio);
/* Resource owner calls only after confirmed effective map change. Currently
 * reports the honest disabled/missing map state; active consumers come later. */
SvResult sv_protocol_send_font(SvProtocol *protocol);
#endif
