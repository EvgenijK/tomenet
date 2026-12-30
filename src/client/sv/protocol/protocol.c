#include <sys/time.h>
#include <limits.h>
#ifdef WIN32
#include <winsock.h>
#include <windows.h>
#undef GF_INERTIA
#endif
#define CLIENT
#define CLIENT_SIDE
#include "../../../common/angband.h"
#include "../../../common/sockbuf.h"
#include "../../../common/pack.h"
#include "protocol/hp-update.h"
#include "protocol/message-update.h"
#include "protocol/key-request.h"
#include "protocol/protocol.h"
#include "protocol/resource-report.h"
#include "protocol/character-identity.h"
#include "protocol/status-update.h"
#include "protocol/rendering.h"
#include "protocol/startup-prefix.h"
#include "protocol/temporary-passive.h"
#include "protocol/temporary-collections.h"
#include "protocol/server-request.h"
#include "protocol/overview.h"
#include "protocol/items.h"
#include "protocol/skills-update.h"
#include "protocol/spells-update.h"
#include "input/spells.h"
static int identity_compare(const int version[6], const int threshold[6])
{
    for (unsigned i = 0; i < 6; ++i)
        if (version[i] != threshold[i]) return version[i] > threshold[i] ? 1 : -1;
    return 0;
}
static uint16_t identity_get16(const unsigned char *p)
{ return (uint16_t)((uint16_t)p[0] << 8 | p[1]); }
SvResult sv_character_identity_decode(const int version[6], const void *bytes,
    size_t available, SvCharacterIdentity *out, size_t *consumed)
{
    if (!consumed) return SV_INVALID;
    *consumed = 0;
    if (!version || !out || (available && !bytes)) return SV_INVALID;
    if (!available) return SV_WAITING;
    const unsigned char *p = bytes;
    if (p[0] != PKT_CHAR_INFO) return SV_DECODE_ERROR;
    const int modern_since[6] = {4,9,2,1,0,1}, lives_since[6] = {4,7,3,0,0,0};
    const int name_after[6] = {4,5,2,0,0,0}, trait_after[6] = {4,4,5,10,0,0};
    bool modern = identity_compare(version, modern_since) >= 0;
    SvCharacterIdentity next = {.available = true, .lives = -1,
        .trait_available = identity_compare(version, trait_after) > 0,
        .lives_available = identity_compare(version, lives_since) >= 0,
        .name_available = identity_compare(version, name_after) > 0};
    size_t fixed = 1 + 2 * (next.trait_available ? 5u : 4u) +
        (modern ? 2u : 0u) + (next.lives_available ? 2u : 0u);
    if (available < fixed) return SV_WAITING;
    size_t at = 1;
    next.race = (int16_t)identity_get16(p + at); at += 2;
    next.class_id = (int16_t)identity_get16(p + at); at += 2;
    if (next.trait_available) { next.trait = (int16_t)identity_get16(p + at); at += 2; }
    next.sex = (int16_t)identity_get16(p + at); at += 2;
    next.wire_mode = identity_get16(p + at); at += 2;
    if (modern) { next.wire_mode = next.wire_mode << 16 | identity_get16(p + at); at += 2; }
    if (next.lives_available) { next.lives = (int16_t)identity_get16(p + at); at += 2; }
    if (next.name_available) {
        size_t count = available - at;
        if (count > sizeof(next.name)) count = sizeof(next.name);
        const unsigned char *end = memchr(p + at, 0, count);
        if (!end) return count == sizeof(next.name) ? SV_DECODE_ERROR : SV_WAITING;
        size_t length = (size_t)(end - (p + at));
        memcpy(next.name, p + at, length);
        at += length + 1;
    }
    uint32_t mode = next.wire_mode;
    next.mode = modern ? mode : mode & 0xff;
    next.admin_wiz = (mode & (modern ? MODE_ADMIN_WIZ : 0x0400)) != 0;
    next.admin_dm = (mode & (modern ? MODE_ADMIN_DM : 0x0800)) != 0;
    next.privileged = (mode & (modern ? MODE_VPRIVILEGED : 0x2000)) ? 2 :
        (mode & (modern ? MODE_PRIVILEGED : 0x1000)) ? 1 : 0;
    next.restricted = (mode & (modern ? MODE_VRESTRICTED : 0x8000)) ? 2 :
        (mode & (modern ? MODE_RESTRICTED : 0x4000)) ? 1 : 0;
    next.fruit_bat = (mode & MODE_FRUIT_BAT) != 0;
    if (!sv_character_identity_validate(&next, NULL)) return SV_DECODE_ERROR;
    *out = next;
    *consumed = at;
    return SV_OK;
}

static void queue_bytes(SvProtocol *protocol, const unsigned char *bytes, size_t size);
static SvResult inventory_revision_ack(SvProtocol *,int32_t revision);
struct SvProtocol {
    SvMapDecodeConfig map_config;
    bool map_configured;
    SvTemporaryCollections collections;
    version_type version;
    sockbuf_t input, output;
    int previous_type;
    uint32_t ping_id;
    SvPingClock clock;
    SvResourceReport report;
    int report_version[6], ping_samples[60];
};
static void ping_now(SvProtocol *protocol, int32_t *seconds, int32_t *microseconds)
{
    if (protocol->clock.now) {
        protocol->clock.now(protocol->clock.context, seconds, microseconds);
        return;
    }
#ifdef WIN32
    DWORD ticks = GetTickCount();
    *seconds = (int32_t)(ticks / 1000);
    *microseconds = (int32_t)((ticks % 1000) * 1000);
#else
    struct timeval time;
    gettimeofday(&time, NULL);
    *seconds = (int32_t)time.tv_sec;
    *microseconds = (int32_t)time.tv_usec;
#endif
}
SvResult sv_protocol_set_ping_clock(SvProtocol *protocol, SvPingClock clock)
{
    if (!clock.now) return SV_INVALID;
    protocol->clock = clock;
    return SV_OK;
}
enum { PING_PACKET_BYTES=15 };
SvResult sv_protocol_send_ping(SvProtocol *protocol)
{
    if (sv_protocol_output_capacity(protocol) < PING_PACKET_BYTES) return SV_BACKPRESSURE;
    int32_t seconds, microseconds;
    ping_now(protocol, &seconds, &microseconds);
    uint32_t id = protocol->ping_id + 1;
    unsigned char bytes[PING_PACKET_BYTES] = {PKT_PING, 0};
    const uint32_t values[3] = {id, (uint32_t)seconds, (uint32_t)microseconds};
    for (int i = 0; i < 3; ++i) {
        bytes[2 + 4*i] = (unsigned char)(values[i] >> 24);
        bytes[3 + 4*i] = (unsigned char)(values[i] >> 16);
        bytes[4 + 4*i] = (unsigned char)(values[i] >> 8);
        bytes[5 + 4*i] = (unsigned char)values[i];
    }
    queue_bytes(protocol, bytes, sizeof(bytes));
    protocol->ping_id = id;
    memmove(protocol->ping_samples + 1, protocol->ping_samples, 59 * sizeof(int));
    protocol->ping_samples[0] = -1;
    return SV_OK;
}
SvProtocol *sv_protocol_create(const int version[6])
{
    SvProtocol *p;
    if (!version || version[0] <= 0) return NULL;
    p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    sv_report_init(&p->report);
    memcpy(p->report_version, version, sizeof(p->report_version));
    for (unsigned i = 0; i < 60; ++i) p->ping_samples[i] = -1;
    p->version.major = version[0]; p->version.minor = version[1];
    p->version.patch = version[2]; p->version.extra = version[3];
    p->version.branch = version[4]; p->version.build = version[5];
    if (Sockbuf_init(&p->input, -1, SV_PROTOCOL_CAPACITY, SOCKBUF_READ | SOCKBUF_LOCK) < 0 ||
        Sockbuf_init(&p->output, -1, SV_PROTOCOL_CAPACITY, SOCKBUF_WRITE | SOCKBUF_LOCK) < 0) {
        sv_protocol_destroy(p); return NULL;
    }
    return p;
}
void sv_protocol_destroy(SvProtocol *p)
{
    if (!p) return;
    Sockbuf_cleanup(&p->input); Sockbuf_cleanup(&p->output); free(p);
}
SvResult sv_protocol_configure_map(SvProtocol *p,const SvMapDecodeConfig *config)
{
    if(!p || !sv_map_decode_config_valid(config))return SV_INVALID;
    if(p->map_configured || p->input.len)return SV_BUSY;
    p->map_config=*config;p->map_configured=true;return SV_OK;
}
static bool rendering_packet(unsigned char type)
{ return type==SV_RENDER_PALETTE || type==SV_RENDER_WEATHER ||
    type==SV_RENDER_WEATHER_COLOURING || type==SV_RENDER_SCREENFLASH; }
void sv_protocol_version(const SvProtocol *p,int version[6])
{ if(p&&version)memcpy(version,p->report_version,sizeof(p->report_version)); }
size_t sv_protocol_pending(const SvProtocol *p) { return (size_t)p->input.len; }
size_t sv_protocol_capacity(const SvProtocol *p) { return (size_t)(p->input.size - p->input.len); }
size_t sv_protocol_output_capacity(const SvProtocol *p) { return (size_t)(p->output.size - p->output.len); }
static void queue_bytes(SvProtocol *p, const unsigned char *bytes, size_t size)
{
    memcpy(p->output.buf + p->output.len, bytes, size);
    p->output.len += (int)size;
}
SvResult sv_protocol_send_skill_mod(SvProtocol *p, int id)
{
    if (!p || id < 0 || id >= SV_SKILL_COUNT) return SV_INVALID;
    if (sv_protocol_output_capacity(p) < 5) return SV_BACKPRESSURE;
    uint32_t value = (uint32_t)id;
    const unsigned char bytes[5] = {PKT_SKILL_MOD, value >> 24, value >> 16, value >> 8, value};
    queue_bytes(p, bytes, sizeof(bytes));
    return SV_OK;
}
SvResult sv_protocol_send_skill_dev(SvProtocol *p, int id, bool dev)
{
    if (!p || id < -1 || id >= SV_SKILL_COUNT) return SV_INVALID;
    const int minimum[6] = {4,4,8,2,0,0};
    if (identity_compare(p->report_version, minimum) <= 0) return SV_OK;
    if (sv_protocol_output_capacity(p) < 6) return SV_BACKPRESSURE;
    uint32_t value = (uint32_t)id;
    const unsigned char bytes[6] = {PKT_SKILL_DEV, value >> 24, value >> 16,
        value >> 8, value, dev ? 1 : 0};
    queue_bytes(p, bytes, sizeof(bytes));
    return SV_OK;
}
SvResult sv_protocol_request_reply(SvProtocol *p,const SvServerRequestReply *reply)
{
    if(!p || !reply)return SV_INVALID;
    unsigned char bytes[128];size_t size=0;
    SvResult result=sv_server_request_encode_reply(p->report_version,reply,
        bytes,sizeof(bytes),&size);
    if(result!=SV_OK)return result;
    if(size>sv_protocol_output_capacity(p))return SV_BACKPRESSURE;
    if(size)queue_bytes(p,bytes,size);
    return SV_OK;
}
SvResult sv_protocol_send_document_page(SvProtocol *p,int32_t first,bool regexp,const char *text)
{
    if(!p||first<0||!text||
       (regexp&&first>INT32_MAX-1000000000))return SV_INVALID;
    unsigned char bytes[86];size_t size;
    SvResult result=sv_special_line_encode(p->report_version,SPECIAL_FILE_OTHER,
        first+(regexp?1000000000:0),text,bytes,sizeof(bytes),&size);
    if(result!=SV_OK)return result;
    if(size>sv_protocol_output_capacity(p))return SV_BACKPRESSURE;
    queue_bytes(p,bytes,size);
    return SV_OK;
}
SvResult sv_protocol_send_spell(SvProtocol *p,const SvSpellCommand *command)
{
    if (!p || !command) return SV_INVALID;
    unsigned char bytes[11];
    SvOutput encoded = sv_spell_command_encode(command,bytes,sizeof(bytes));
    if (encoded.result != SV_OK) return encoded.result;
    if (encoded.size > sv_protocol_output_capacity(p)) return SV_BACKPRESSURE;
    queue_bytes(p,bytes,encoded.size);
    return SV_OK;
}
bool sv_protocol_document_search(const SvProtocol *p)
{
    const int minimum[6]={4,7,4,5,0,0};
    return p&&identity_compare(p->report_version,minimum)>0;
}
bool sv_protocol_document_regexp(const SvProtocol *p)
{
#ifdef REGEX_SEARCH
    const int minimum[6]={4,9,0,0,0,0};
    return p&&identity_compare(p->report_version,minimum)>=0;
#else
    (void)p;
    return false;
#endif
}
SvResult sv_protocol_receive(SvProtocol *p, const void *bytes, size_t size)
{
    if (size && !bytes) return SV_INVALID;
    if (size > SV_PROTOCOL_CAPACITY) return SV_INPUT_OVERFLOW;
    if (size > sv_protocol_capacity(p)) return SV_BACKPRESSURE;
    if (size) memcpy(p->input.buf + p->input.len, bytes, size);
    p->input.len += size;
    return SV_OK;
}
/* User-approved diagnostic receive-only slices, 2026-11-20. These exact
 * frames are consumed without skills/items/auto-actions/audio/social effects;
 * the owning C021/C023/C024/C030/C043/C055 stages replace these stubs. */
static bool temporary_receive_stub(unsigned char type)
{
    switch(type) {
    case PKT_PARTY: case PKT_GUILD: case PKT_GUILD_CFG:
    case PKT_UNIQUE_MONSTER: case PKT_HISTORY:
    case PKT_SFX_VOLUME: case PKT_SFX_AMBIENT: case PKT_MUSIC:
        return true;
    default:return false;
    }
}
bool sv_protocol_supports_packet(unsigned char type)
{
    if (sv_status_packet_supported(type) || sv_item_packet_supported(type) ||
        sv_skill_packet_supported(type) || sv_spell_packet_supported(type) || temporary_receive_stub(type) ||
        sv_temporary_passive_supports(type) || sv_temporary_collections_supports(type) ||
        sv_server_request_supports(type)) return true;
    switch (type) {
    case PKT_VERSION: case PKT_HP: case PKT_MESSAGE: case PKT_REQUEST_KEY:
    case PKT_REQUEST_ABORT: case PKT_KEEPALIVE: case PKT_END: case PKT_KEYPRESS:
    case PKT_PAUSE: case PKT_FLUSH: case PKT_CONFIRM: case PKT_SFLAGS:
    case PKT_PING: case PKT_CHAR_INFO: case PKT_TITLE: case PKT_STATE:
    case PKT_INVENTORY_REV: case PKT_TARGET_INFO: case PKT_BONI_COL:
    case PKT_PICKUP_CHECK: return true;
    default: return false;
    }
}
bool sv_protocol_supports_configured_packet(const SvProtocol *p,unsigned char type)
{
    return sv_protocol_supports_packet(type) ||
        (p && p->map_configured && (sv_map_packet_supported(type)||rendering_packet(type)||
            sv_overview_packet_supported(type)));
}
bool sv_protocol_at_packet_boundary(const SvProtocol *p)
{ return !p || sv_temporary_collections_at_boundary(&p->collections); }
SvResult sv_protocol_redraw(SvProtocol *p)
{
    if (!p) return SV_INVALID;
    if (sv_protocol_output_capacity(p) < 2) return SV_BACKPRESSURE;
    const unsigned char bytes[2] = {PKT_REDRAW, 0};
    queue_bytes(p, bytes, sizeof(bytes));
    return SV_OK;
}
SvResult sv_protocol_send_directional(SvProtocol *p,SvDirectionalAction action,int direction)
{
    if(!p||direction<1||direction>11)return SV_INVALID;
    unsigned char packet;
    switch(action) {
    case SV_DIRECTIONAL_WALK: packet=PKT_WALK;break;
    case SV_DIRECTIONAL_RUN: packet=PKT_RUN;break;
    case SV_DIRECTIONAL_TUNNEL: packet=PKT_TUNNEL;break;
    case SV_DIRECTIONAL_OPEN: packet=PKT_OPEN;break;
    case SV_DIRECTIONAL_CLOSE: packet=PKT_CLOSE;break;
    case SV_DIRECTIONAL_BASH: packet=PKT_BASH;break;
    case SV_DIRECTIONAL_DISARM: packet=PKT_DISARM;break;
    default:return SV_INVALID;
    }
    if(sv_protocol_output_capacity(p)<2)return SV_BACKPRESSURE;
    const unsigned char bytes[2]={packet,(unsigned char)direction};
    queue_bytes(p,bytes,sizeof(bytes));
    return SV_OK;
}
static SvResult send_commands(SvProtocol *p, bool clear_buffer,
                              const unsigned char *packets, size_t count)
{
    if (sv_protocol_output_capacity(p) < count + clear_buffer) return SV_BACKPRESSURE;
    if (clear_buffer) {
        const unsigned char clear = PKT_CLEAR_BUFFER;
        queue_bytes(p, &clear, 1);
    }
    if (count) queue_bytes(p, packets, count);
    return SV_OK;
}
bool sv_protocol_supports_clear_actions(const SvProtocol *p)
{
    const int clear_actions_after[6] = {4,4,5,10,0,0};
    return p && identity_compare(p->report_version, clear_actions_after) > 0;
}
SvResult sv_protocol_send_command_clear(SvProtocol *p, SvCommandClearAction action)
{
    if (!p) return SV_INVALID;
    switch (action) {
    case SV_COMMAND_CLEAR_ACTIONS: {
        const unsigned char packet = PKT_CLEAR_ACTIONS;
        if (!sv_protocol_supports_clear_actions(p)) return SV_OK;
        return send_commands(p, false, &packet, 1);
    }
    case SV_COMMAND_CLEAR_RUN: {
        const unsigned char packet = PKT_CLEAR_ACTIONS;
        if (!sv_protocol_supports_clear_actions(p)) return SV_INVALID;
        /* RUN may still be queued for lack of energy, or already be active. */
        return send_commands(p, true, &packet, 1);
    }
    case SV_COMMAND_CLEAR_BUFFER:
        return send_commands(p, true, NULL, 0);
    default:
        return SV_INVALID;
    }
}
SvResult sv_protocol_stop_run_and_ping(SvProtocol *p, uint32_t *ping_id)
{
    if (!ping_id || !sv_protocol_supports_clear_actions(p)) return SV_INVALID;
    if (sv_protocol_output_capacity(p) < 2 + PING_PACKET_BYTES) return SV_BACKPRESSURE;
    (void)sv_protocol_send_command_clear(p, SV_COMMAND_CLEAR_RUN);
    (void)sv_protocol_send_ping(p);
    *ping_id = p->ping_id;
    return SV_OK;
}
SvResult sv_protocol_send_stair(SvProtocol *p, bool ascend, bool clear_buffer)
{
    if (!p) return SV_INVALID;
    const unsigned char packet = ascend ? PKT_GO_UP : PKT_GO_DOWN;
    return send_commands(p, clear_buffer, &packet, 1);
}
SvResult sv_protocol_send_activity(SvProtocol *p, SvActivityAction action)
{
    if (!p) return SV_INVALID;
    unsigned char packet;
    switch (action) {
    case SV_ACTIVITY_STAND: packet = PKT_STAND; break;
    case SV_ACTIVITY_STAND_ONE: packet = PKT_STAND_ONE; break;
    case SV_ACTIVITY_SEARCH: packet = PKT_SEARCH; break;
    case SV_ACTIVITY_SEARCH_MODE: packet = PKT_SEARCH_MODE; break;
    case SV_ACTIVITY_REST: packet = PKT_REST; break;
    case SV_ACTIVITY_STOP_SEARCH:
        /* Discard the queued search before it can re-arm the active repeat. */
        packet = PKT_CLEAR_ACTIONS;
        return send_commands(p, true, &packet, sv_protocol_supports_clear_actions(p) ? 1 : 0);
    default: return SV_INVALID;
    }
    return send_commands(p, false, &packet, 1);
}
SvResult sv_protocol_send_map(SvProtocol *p,uint8_t mode)
{
    if(!p || !p->map_configured || (mode&~0x1fu))return SV_INVALID;
    if(sv_protocol_output_capacity(p)<2)return SV_BACKPRESSURE;
    const unsigned char bytes[2]={PKT_MAP,mode};
    queue_bytes(p,bytes,sizeof(bytes));return SV_OK;
}
SvResult sv_protocol_send_locate(SvProtocol *p,uint8_t direction)
{
    if(!p || !p->map_configured || direction>9)return SV_INVALID;
    if(sv_protocol_output_capacity(p)<2)return SV_BACKPRESSURE;
    const unsigned char bytes[2]={PKT_LOCATE,direction};
    queue_bytes(p,bytes,sizeof(bytes));return SV_OK;
}
static SvResult send_target_direction(SvProtocol *p,unsigned char type,int direction,bool wide)
{
    if(!p || direction<0 || (direction>9 && (direction<128 || direction>137)))return SV_INVALID;
    size_t size=wide?3u:2u;
    if(sv_protocol_output_capacity(p)<size)return SV_BACKPRESSURE;
    unsigned char bytes[3]={type,wide?(unsigned char)(direction>>8):(unsigned char)direction,
        (unsigned char)direction};
    queue_bytes(p,bytes,size);return SV_OK;
}
SvResult sv_protocol_send_target(SvProtocol *p,int direction,bool friendly)
{ return send_target_direction(p,friendly?PKT_TARGET_FRIENDLY:PKT_TARGET,direction,true); }
SvResult sv_protocol_send_target_path(SvProtocol *p,const unsigned char *directions,size_t count)
{
    if(!p||!directions||!count||count>=SV_MAP_COLUMNS)return SV_INVALID;
    for(size_t i=0;i<count;++i)
        if(directions[i]<129||directions[i]>137||directions[i]==133)return SV_INVALID;
    if(sv_protocol_output_capacity(p)<count*3u)return SV_BACKPRESSURE;
    for(size_t i=0;i<count;++i)(void)send_target_direction(p,PKT_TARGET,directions[i],true);
    return SV_OK;
}
static bool look_wide(const SvProtocol *p)
{
    const int boundary[6]={4,4,9,3,0,0};
    return identity_compare(p->report_version,boundary)>0;
}
SvResult sv_protocol_send_look(SvProtocol *p,int direction)
{
    return p?send_target_direction(p,PKT_LOOK,direction,look_wide(p)):SV_INVALID;
}
SvResult sv_protocol_send_look_path(SvProtocol *p,const unsigned char *directions,size_t count,uint32_t *ping_id)
{
    if(!p||!directions||!count||count>=SV_MAP_COLUMNS)return SV_INVALID;
    bool wide=look_wide(p);
    size_t bytes=count*(wide?3u:2u)+(ping_id?PING_PACKET_BYTES:0);
    if(sv_protocol_output_capacity(p)<bytes)return SV_BACKPRESSURE;
    for(size_t i=0;i<count;++i)
        if(directions[i]<129||directions[i]>137||directions[i]==133)return SV_INVALID;
    for(size_t i=0;i<count;++i)
        (void)send_target_direction(p,PKT_LOOK,directions[i],wide);
    if(ping_id){
        (void)sv_protocol_send_ping(p);
        *ping_id=p->ping_id;
    }
    return SV_OK;
}
static bool known_baseline_packet(unsigned char type)
{
    switch(type) {
    case PKT_QUIT:
    case PKT_RELOGIN:
    case PKT_END:
    case PKT_FILE:
    case PKT_STAT:
    case PKT_HP:
    case PKT_AC:
    case PKT_INVEN:
    case PKT_EQUIP:
    case PKT_CHAR_INFO:
    case PKT_VARIOUS:
    case PKT_PLUSSES:
    case PKT_EXPERIENCE:
    case PKT_GOLD:
    case PKT_MP:
    case PKT_HISTORY:
    case PKT_CHAR:
    case PKT_MESSAGE:
    case PKT_STATE:
    case PKT_TITLE:
    case PKT_DEPTH:
    case PKT_CONFUSED:
    case PKT_POISON:
    case PKT_STUDY:
    case PKT_BPR:
    case PKT_FOOD:
    case PKT_FEAR:
    case PKT_SPEED:
    case PKT_CUT:
    case PKT_BLIND:
    case PKT_STUN:
    case PKT_ITEM:
    case PKT_SPELL:
    case PKT_SPELL_INFO:
    case PKT_DIRECTION:
    case PKT_FLUSH:
    case PKT_LINE_INFO:
    case PKT_SPECIAL_OTHER:
    case PKT_STORE:
    case PKT_STORE_INFO:
    case PKT_SELL:
    case PKT_TARGET_INFO:
    case PKT_SOUND:
    case PKT_MINI_MAP:
    case PKT_SPECIAL_LINE:
    case PKT_FLOOR:
    case PKT_PICKUP_CHECK:
    case PKT_PARTY:
    case PKT_GUILD:
    case PKT_GUILD_CFG:
    case PKT_PARTY_STATS:
    case PKT_SKILLS:
    case PKT_PAUSE:
    case PKT_MONSTER_HEALTH:
    case PKT_SANITY:
    case PKT_SKILL_INIT:
    case PKT_SKILL_MOD:
    case PKT_SKILL_PTS:
    case PKT_STORE_LEAVE:
    case PKT_CHARDUMP:
    case PKT_BACT:
    case PKT_BEEP:
    case PKT_WARNING_BEEP:
    case PKT_AFK:
    case PKT_ENCUMBERMENT:
    case PKT_KEEPALIVE:
    case PKT_PING:
    case PKT_STAMINA:
    case PKT_TECHNIQUE_INFO:
    case PKT_EXTRA_STATUS:
    case PKT_INVEN_WIDE:
    case PKT_UNIQUE_MONSTER:
    case PKT_WEATHER:
    case PKT_INVENTORY_REV:
    case PKT_ACCOUNT_INFO:
    case PKT_STORE_WIDE:
    case PKT_MUSIC:
    case PKT_BONI_COL:
    case PKT_AUTOINSCRIBE:
    case PKT_ITEM_NEWEST:
    case PKT_ITEM_NEWEST_2ND:
    case PKT_CONFIRM:
    case PKT_KEYPRESS:
    case PKT_SFX_VOLUME:
    case PKT_SFX_AMBIENT:
    case PKT_MINI_MAP_POS:
    case PKT_REQUEST_KEY:
    case PKT_REQUEST_AMT:
    case PKT_REQUEST_NUM:
    case PKT_REQUEST_STR:
    case PKT_REQUEST_CFR:
    case PKT_REQUEST_ABORT:
    case PKT_STORE_SPECIAL_STR:
    case PKT_STORE_SPECIAL_CHAR:
    case PKT_STORE_SPECIAL_CLR:
    case PKT_STORE_SPECIAL_ANIM:
    case PKT_MARTYR:
    case PKT_PALETTE:
    case PKT_IDLE:
    case PKT_POWERS_INFO:
    case PKT_GUIDE:
    case PKT_INDICATORS:
    case PKT_PLAYERLIST:
    case PKT_WEATHERCOL:
    case PKT_MUSIC_VOL:
    case PKT_WHATS_UNDER_YOUR_FEET:
    case PKT_SCREENFLASH:
    case PKT_SI_MOVE:
    case PKT_SPECIAL_LINE_POS:
    case PKT_VERSION:
    case PKT_EQUIP_WIDE:
    case PKT_SFLAGS:
    case PKT_CHAR_DIRECT:
    case PKT_MACRO_FAILURE:
        return true;
    default:return false;
    }
}
SvResult sv_protocol_next(SvProtocol *p, SvChange *change)
{
    sockbuf_t *in = &p->input;
    if (!in->len) return SV_WAITING;
    unsigned char type = (unsigned char)*in->ptr;
    size_t available=(size_t)(in->len-(in->ptr-in->buf));
    bool collection_active=!sv_protocol_at_packet_boundary(p);
    if(collection_active || sv_temporary_collections_supports(type)) {
        SvStartupPrefixConfig config={0};
        memcpy(config.version,p->report_version,sizeof(config.version));
        config.graphics=p->map_config.graphics;
        config.char_transfer_bytes=p->map_config.char_transfer_bytes;
        SvTemporaryUpdate update={0};size_t consumed=0;
        SvResult result=sv_temporary_collections_decode(&p->collections,&config,
            in->ptr,available,&update,&consumed);
        if(result==SV_WAITING && available==SV_PROTOCOL_CAPACITY)return SV_INPUT_OVERFLOW;
        if(result!=SV_OK)return result;
        if(!consumed || consumed>available)return SV_DECODE_ERROR;
        change->kind=SV_CHANGE_TEMPORARY;change->temporary=update;
        p->previous_type=collection_active?PKT_PLAYERLIST:type;
        Sockbuf_advance(in,(int)consumed);
        return SV_OK;
    }
    if(p->map_configured && sv_overview_packet_supported(type)) {
        size_t consumed=0;
        SvResult result=sv_overview_decode(p->report_version,&p->map_config,
            in->ptr,available,&change->overview,&consumed);
        if(result==SV_WAITING && available==SV_PROTOCOL_CAPACITY)return SV_INPUT_OVERFLOW;
        if(result!=SV_OK)return result;
        if(!consumed || consumed>available)return SV_DECODE_ERROR;
        change->kind=SV_CHANGE_OVERVIEW;p->previous_type=type;
        Sockbuf_advance(in,(int)consumed);return SV_OK;
    }
    if(type==PKT_TARGET_INFO) {
        if(available<4)return SV_WAITING;
        const int boundary[6]={4,9,0,1,0,0};
        size_t maximum=identity_compare(p->report_version,boundary)>=0?MSG_LEN:MAX_CHARS;
        size_t count=available-3;if(count>maximum)count=maximum;
        const unsigned char *source=(const unsigned char *)in->ptr;
        const unsigned char *end=memchr(source+3,0,count);
        if(!end)return count==maximum?SV_DECODE_ERROR:SV_WAITING;
        size_t length=(size_t)(end-source-3);
        change->kind=SV_CHANGE_TARGET;
        change->target_message=false;
        change->target=(SvTargetInfo){.available=true,.x=source[1],.y=source[2],.length=length};
        memcpy(change->target.bytes,source+3,length+1);
        p->previous_type=type;Sockbuf_advance(in,(int)(length+4));return SV_OK;
    }
    if (sv_spell_packet_supported(type)) {
        size_t consumed = 0;
        SvResult result = sv_spell_packet_decode(in->ptr, available, &change->spell, &consumed);
        if (result == SV_WAITING && available == SV_PROTOCOL_CAPACITY) return SV_INPUT_OVERFLOW;
        if (result != SV_OK) return result;
        change->kind = SV_CHANGE_SPELL;
        p->previous_type = type;
        Sockbuf_advance(in, (int)consumed);
        return SV_OK;
    }
    if (sv_skill_packet_supported(type)) {
        size_t consumed = 0;
        SvResult result = sv_skill_packet_decode(p->report_version, in->ptr, available,
            &change->skill, &consumed);
        if (result == SV_WAITING && available == SV_PROTOCOL_CAPACITY) return SV_INPUT_OVERFLOW;
        if (result != SV_OK) return result;
        change->kind = SV_CHANGE_SKILL;
        p->previous_type = type;
        Sockbuf_advance(in, (int)consumed);
        return SV_OK;
    }
    if (sv_item_packet_supported(type)) {
        size_t consumed = 0;
        SvResult result = sv_item_packet_decode(p->report_version, in->ptr, available,
            &change->item, &consumed);
        if (result != SV_OK) return result;
        change->kind = SV_CHANGE_ITEM;
        p->previous_type = type;
        Sockbuf_advance(in, (int)consumed);
        return SV_OK;
    }
    if(sv_temporary_passive_supports(type)) {
        SvTemporaryUpdate update={0};size_t consumed=0;
        SvResult result=sv_temporary_passive_decode(p->report_version,
            in->ptr,available,&update,&consumed);
        if(result==SV_WAITING && available==SV_PROTOCOL_CAPACITY)return SV_INPUT_OVERFLOW;
        if(result!=SV_OK)return result;
        if(!consumed || consumed>available)return SV_DECODE_ERROR;
        change->kind=SV_CHANGE_TEMPORARY;change->temporary=update;
        p->previous_type=type;Sockbuf_advance(in,(int)consumed);return SV_OK;
    }
    if(sv_server_request_supports(type)) {
        SvServerRequest request={0};size_t consumed=0;
        SvResult result=sv_server_request_decode(p->report_version,
            in->ptr,available,&request,&consumed);
        if(result==SV_WAITING && available==SV_PROTOCOL_CAPACITY)return SV_INPUT_OVERFLOW;
        if(result!=SV_OK)return result;
        if(!consumed || consumed>available)return SV_DECODE_ERROR;
        change->kind=SV_CHANGE_KEY_REQUEST;change->request=request;
        p->previous_type=type;Sockbuf_advance(in,(int)consumed);return SV_OK;
    }
    if(p->map_configured && (sv_map_packet_supported(type)||rendering_packet(type))) {
        size_t consumed=0;
        SvResult result;
        if(sv_map_packet_supported(type)) {
            result=sv_map_decode(p->report_version,&p->map_config,in->ptr,(size_t)in->len,
                &change->map,&consumed);
            if(result==SV_OK)change->kind=SV_CHANGE_MAP;
        } else {
            result=sv_rendering_decode(in->ptr,(size_t)in->len,p->report_version,
                &change->rendering,&consumed);
            if(result==SV_OK)change->kind=SV_CHANGE_RENDERING;
        }
        if(result==SV_WAITING && (size_t)in->len==SV_PROTOCOL_CAPACITY)return SV_INPUT_OVERFLOW;
        if(result!=SV_OK)return result;
        p->previous_type=type;Sockbuf_advance(in,(int)consumed);return SV_OK;
    }
    if (sv_status_packet_supported(type)) {
        SvHudUpdate update;
        size_t consumed = 0;
        SvResult result = sv_status_decode(p->report_version, in->ptr,
            (size_t)(in->len - (in->ptr - in->buf)), &update, &consumed);
        if (result != SV_OK) return result;
        change->kind = SV_CHANGE_HUD;
        change->hud = update;
        p->previous_type = type;
        Sockbuf_advance(in, (int)consumed);
        return SV_OK;
    }
    if(type==PKT_BONI_COL || type==PKT_PICKUP_CHECK || temporary_receive_stub(type)) {
        SvStartupPrefixConfig config={0};
        memcpy(config.version,p->report_version,sizeof(config.version));
        size_t consumed=0;
        SvResult result=sv_startup_prefix_decode(&config,in->ptr,
            (size_t)(in->len-(in->ptr-in->buf)),&consumed);
        if(result==SV_WAITING && (size_t)in->len==SV_PROTOCOL_CAPACITY)return SV_INPUT_OVERFLOW;
        if(result!=SV_OK)return result;
        change->kind=SV_CHANGE_NOOP;
        change->batch_end=false;
        if(type==PKT_BONI_COL) {
            const unsigned char *bytes=(const unsigned char *)in->ptr;
            /* The 36-byte form omits antimagic and sigil before the flag bytes. */
            size_t flags=1+(consumed==36?20:22);
            change->kind=SV_CHANGE_LEVITATION_BONUS;
            change->levitation_bonus=(SvLevitationBonus){bytes[1],(bytes[flags+5]&CB6_RLVTN)!=0};
        }
        p->previous_type=type;
        Sockbuf_advance(in,(int)consumed);
        return SV_OK;
    }
    switch (type) {
    case PKT_TITLE: {
        const unsigned char *bytes=(const unsigned char *)in->ptr;
        size_t available=(size_t)(in->len-(in->ptr-in->buf));
        size_t count=available-1;
        if(count>MAX_CHARS)count=MAX_CHARS;
        const unsigned char *end=memchr(bytes+1,0,count);
        if(!end)return count==MAX_CHARS?SV_DECODE_ERROR:SV_WAITING;
        SvTitleUpdate title={0};
        memcpy(title.text,bytes+1,(size_t)(end-bytes-1));
        change->kind=SV_CHANGE_TITLE;change->title=title;
        p->previous_type=type;Sockbuf_advance(in,(int)(end-bytes+1));return SV_OK;
    }
    case PKT_STATE: {
        size_t available=(size_t)(in->len-(in->ptr-in->buf));
        if(available<7)return SV_WAITING;
        const unsigned char *bytes=(const unsigned char *)in->ptr;
        change->kind=SV_CHANGE_STATE;
        change->movement=(SvMovementUpdate){(int16_t)identity_get16(bytes+1),
            (int16_t)identity_get16(bytes+3),(int16_t)identity_get16(bytes+5)};
        p->previous_type=type;Sockbuf_advance(in,7);return SV_OK;
    }
    case PKT_INVENTORY_REV: {
        size_t available=(size_t)(in->len-(in->ptr-in->buf));
        if(available<5)return SV_WAITING;
        const unsigned char *bytes=(const unsigned char *)in->ptr;
        int32_t revision=(int32_t)((uint32_t)bytes[1]<<24 | (uint32_t)bytes[2]<<16 |
                                  (uint32_t)bytes[3]<<8 | bytes[4]);
        /* ACK space is reserved before input consumption or model publication. */
        SvResult ack=inventory_revision_ack(p,revision);
        if(ack!=SV_OK)return ack;
        change->kind=SV_CHANGE_INVENTORY_REV;change->inventory_revision=revision;
        p->previous_type=type;Sockbuf_advance(in,5);return SV_OK;
    }
    case PKT_CHAR_INFO: {
        size_t consumed = 0;
        SvCharacterIdentity identity;
        SvResult result = sv_character_identity_decode(p->report_version, in->ptr,
            (size_t)(in->len - (in->ptr - in->buf)), &identity, &consumed);
        if (result != SV_OK) return result;
        change->kind = SV_CHANGE_IDENTITY;
        change->identity = identity;
        p->previous_type = type;
        Sockbuf_advance(in, (int)consumed);
        return SV_OK;
    }
    case PKT_VERSION: {
        unsigned char packet[1024];
        size_t size = sv_report_version(&p->report, p->report_version, p->ping_samples, packet);
        if (sv_protocol_output_capacity(p) < size) return SV_BACKPRESSURE;
        if (size) queue_bytes(p, packet, size);
        change->kind = SV_CHANGE_NOOP;
        change->batch_end = false;
        p->previous_type = type;
        Sockbuf_advance(in, 1);
        return SV_OK;
    }
    case PKT_HP: {
        SvDecodedHp hp;
        int decoded = sv_decode_hp(in, &p->version, &hp);
        if (decoded < 0) return SV_DECODE_ERROR;
        if (!decoded) return SV_WAITING;
        change->kind = SV_CHANGE_HP;
        change->hp = (SvHpUpdate){hp.maximum, hp.current, hp.drain, hp.bar, hp.boosted};
        p->previous_type = type;
        Sockbuf_advance(in, (int)(in->ptr - in->buf));
        return SV_OK;
    }
    case PKT_MESSAGE: {
        char raw[MSG_LEN];
        int decoded = sv_decode_message(in, raw);
        if (decoded < 0) return SV_DECODE_ERROR;
        if (!decoded) return SV_WAITING;
        change->kind = SV_CHANGE_MESSAGE;
        change->message = (SvMessage){0};
        change->message.length = strlen(raw);
        memcpy(change->message.bytes, raw, MSG_LEN);
        p->previous_type = type;
        Sockbuf_advance(in, (int)(in->ptr - in->buf));
        return SV_OK;
    }
    case PKT_REQUEST_KEY: {
        SvKeyRequest request = {0};
        int decoded = sv_decode_key_request(in, &request.id, (char *)request.prompt);
        if (decoded < 0) return SV_DECODE_ERROR;
        if (!decoded) return SV_WAITING;
        change->kind = SV_CHANGE_KEY_REQUEST;
        change->request = request;
        p->previous_type = type;
        Sockbuf_advance(in, (int)(in->ptr - in->buf));
        return SV_OK;
    }
    case PKT_REQUEST_ABORT:
        change->kind = SV_CHANGE_REQUEST_ABORT;
        p->previous_type = type;
        Sockbuf_advance(in, 1);
        return SV_OK;
    case PKT_KEEPALIVE:
    case PKT_END:
    case PKT_KEYPRESS:
        change->kind = SV_CHANGE_NOOP;
        change->batch_end = type == PKT_END;
        p->previous_type = type;
        Sockbuf_advance(in, 1);
        return SV_OK;
    case PKT_PAUSE:
    case PKT_FLUSH:
        change->kind = type == PKT_PAUSE ? SV_CHANGE_PAUSE : SV_CHANGE_FLUSH;
        p->previous_type = type;
        Sockbuf_advance(in, 1);
        return SV_OK;
    case PKT_CONFIRM:
        if (in->len < 2) return SV_WAITING;
        change->kind = SV_CHANGE_CONFIRM;
        change->confirmed_command = (unsigned char)in->ptr[1];
        p->previous_type = type;
        Sockbuf_advance(in, 2);
        return SV_OK;
    case PKT_SFLAGS: {
        if (in->len < 17) return SV_WAITING;
        uint32_t words[4];
        for (int i = 0; i < 4; ++i) {
            const unsigned char *field = (const unsigned char *)in->ptr + 1 + 4 * i;
            words[i] = ((uint32_t)field[0] << 24) | ((uint32_t)field[1] << 16) |
                       ((uint32_t)field[2] << 8) | field[3];
        }
        change->kind = SV_CHANGE_SERVER_FLAGS;
        memcpy(change->server_flags, words, sizeof(words));
        p->previous_type = type;
        Sockbuf_advance(in, 17);
        return SV_OK;
    }
    case PKT_PING: {
        size_t available = (size_t)(in->len - (in->ptr - in->buf));
        if (available < 15) return SV_WAITING;
        size_t body = available - 14;
        if (body > MSG_LEN) body = MSG_LEN;
        const char *end = memchr(in->ptr + 14, 0, body);
        if (!end) return body == MSG_LEN ? SV_DECODE_ERROR : SV_WAITING;
        size_t size = (size_t)(end - in->ptr) + 1;
        if (!in->ptr[1]) {
            if (sv_protocol_output_capacity(p) < size) return SV_BACKPRESSURE;
            char *reply = p->output.buf + p->output.len;
            memcpy(reply, in->ptr, size);
            reply[1] = 1;
            p->output.len += (int)size;
            change->kind = SV_CHANGE_NOOP;
            change->batch_end = false;
        } else {
            const unsigned char *fields = (const unsigned char *)in->ptr + 2;
            uint32_t id = ((uint32_t)fields[0] << 24) | ((uint32_t)fields[1] << 16) |
                          ((uint32_t)fields[2] << 8) | fields[3];
            uint32_t index = p->ping_id - id;
            int32_t seconds, microseconds;
            ping_now(p, &seconds, &microseconds);
            int32_t sent_seconds = (int32_t)(((uint32_t)fields[4] << 24) |
                ((uint32_t)fields[5] << 16) | ((uint32_t)fields[6] << 8) | fields[7]);
            int32_t sent_microseconds = (int32_t)(((uint32_t)fields[8] << 24) |
                ((uint32_t)fields[9] << 16) | ((uint32_t)fields[10] << 8) | fields[11]);
            int64_t elapsed = ((int64_t)seconds - sent_seconds) * 1000 +
                              ((int64_t)microseconds - sent_microseconds) / 1000;
            if (!elapsed) elapsed = 1;
            if (elapsed > INT_MAX) elapsed = INT_MAX;
            if (elapsed < INT_MIN) elapsed = INT_MIN;
            if (id && id <= p->ping_id && index < 60) p->ping_samples[index] = (int)elapsed;
            change->kind = SV_CHANGE_PING;
            change->ping = (SvPingUpdate){.rtt_ms=(int32_t)elapsed,
                .index=id && id <= p->ping_id && index < 60 ? (unsigned char)index : 255,
                .id=id};
        }
        p->previous_type = type;
        Sockbuf_advance(in, (int)size);
        return SV_OK;
    }
    default:
        if(p->map_configured && known_baseline_packet(type))return SV_UNSUPPORTED;
        /* Unknown + redraw is one recovery. Never partially enqueue it. */
        if (sv_protocol_output_capacity(p) < 11) return SV_BACKPRESSURE;
        const unsigned char reply[11] = {PKT_UNKNOWNPACKET,
            0, 0, 0, type,
            0, 0, 0, (unsigned char)p->previous_type,
            PKT_REDRAW, 0};
        /* Baseline recovery also reports the dropped type to the player.
         * Publish it with the successful recovery, never on a capacity retry. */
        change->kind = SV_CHANGE_MESSAGE;
        change->message = (SvMessage){.local=true};
        change->message.length = (size_t)snprintf((char *)change->message.bytes,
            sizeof(change->message.bytes),
            "\377RReceived unknown packet type (%d, %d), dropping",
            type, p->previous_type);
        queue_bytes(p, reply, sizeof(reply));
        Sockbuf_clear(in); /* Baseline recovery discards this input batch. */
        return SV_RECOVERED;
    }
}
SvOutput sv_protocol_output(SvProtocol *p, void *bytes, size_t capacity)
{
    size_t count = (size_t)p->output.len;
    if (!count) return (SvOutput){SV_WAITING, 0};
    if (capacity < count) return (SvOutput){SV_OUTPUT_TOO_SMALL, count};
    if (!bytes) return (SvOutput){SV_INVALID, count};
    memcpy(bytes, p->output.buf, count);
    Sockbuf_clear(&p->output);
    return (SvOutput){SV_OK, count};
}

SvResult sv_protocol_key_reply(SvProtocol *p, int id, unsigned char key)
{
    if (sv_protocol_output_capacity(p) < 6) return SV_BACKPRESSURE;
    uint32_t number = (uint32_t)id;
    const unsigned char packet[6] = {PKT_REQUEST_KEY, (unsigned char)(number >> 24),
        (unsigned char)(number >> 16), (unsigned char)(number >> 8), (unsigned char)number, key};
    queue_bytes(p, packet, sizeof(packet));
    return SV_OK;
}

static SvResult inventory_revision_ack(SvProtocol *p,int32_t revision)
{
    if(!p)return SV_INVALID;
    if(sv_protocol_output_capacity(p)<5)return SV_BACKPRESSURE;
    uint32_t value=(uint32_t)revision;
    const unsigned char packet[5]={PKT_INVENTORY_REV,(unsigned char)(value>>24),
        (unsigned char)(value>>16),(unsigned char)(value>>8),(unsigned char)value};
    queue_bytes(p,packet,sizeof(packet));return SV_OK;
}

SvResult sv_protocol_raw_key(SvProtocol *p, unsigned char key)
{
    if (sv_protocol_output_capacity(p) < 2) return SV_BACKPRESSURE;
    const unsigned char packet[2] = {PKT_RAW_KEY, key};
    queue_bytes(p, packet, sizeof(packet));
    return SV_OK;
}
static void store_put16(unsigned char *out,uint16_t value)
{
    out[0]=(unsigned char)(value>>8);
    out[1]=(unsigned char)value;
}
static void store_put32(unsigned char *out,uint32_t value)
{
    store_put16(out,(uint16_t)(value>>16));
    store_put16(out+2,(uint16_t)value);
}
SvResult sv_protocol_send_store(SvProtocol *p,const SvStoreCommand *cmd)
{
    if(!p || !cmd)return SV_INVALID;
    unsigned char packet[13];
    size_t size=1;
    switch(cmd->kind) {
    case SV_STORE_PURCHASE:
    case SV_STORE_SELL:
        if(cmd->item<0 || (cmd->kind==SV_STORE_PURCHASE && cmd->item>=SV_STORE_MAX)
           || cmd->amount<0)return SV_INVALID;
        packet[0]=cmd->kind==SV_STORE_PURCHASE?PKT_PURCHASE:PKT_SELL;
        store_put16(packet+1,cmd->item);
        if(identity_compare(p->report_version,(int[]){4,9,3,0,0,3})>=0) {
            store_put32(packet+3,cmd->amount);
            size=7;
        } else {
            if(cmd->amount>INT16_MAX)return SV_INVALID;
            store_put16(packet+3,(uint16_t)cmd->amount);
            size=5;
        }
        break;
    case SV_STORE_EXAMINE:
        if(cmd->item<0 || cmd->item>=SV_STORE_MAX)return SV_INVALID;
        packet[0]=PKT_STORE_EXAMINE;
        store_put16(packet+1,cmd->item);
        size=3;
        break;
    case SV_STORE_CONFIRM:packet[0]=PKT_STORE_CONFIRM;break;
    case SV_STORE_LEAVE:packet[0]=PKT_STORE_LEAVE;break;
    case SV_STORE_CMD:
        if(!cmd->action || cmd->amount<INT16_MIN || cmd->amount>INT16_MAX)return SV_INVALID;
        packet[0]=PKT_STORE_CMD;
        store_put16(packet+1,cmd->action);
        store_put16(packet+3,cmd->item);
        store_put16(packet+5,cmd->item2);
        store_put16(packet+7,(uint16_t)cmd->amount);
        store_put32(packet+9,cmd->gold);
        size=13;
        break;
    default:return SV_INVALID;
    }
    if(sv_protocol_output_capacity(p)<size)return SV_BACKPRESSURE;
    queue_bytes(p,packet,size);
    return SV_OK;
}
SvResult sv_protocol_send_combat(SvProtocol *p, SvCombatAction action, int direction, int slot)
{
    static const unsigned char types[] = {
        [SV_COMBAT_FIRE]=PKT_FIRE, [SV_COMBAT_THROW]=PKT_THROW,
        [SV_COMBAT_STEAL]=PKT_STEAL, [SV_COMBAT_SPIKE]=PKT_SPIKE,
        [SV_COMBAT_SIP]=PKT_SIP, [SV_COMBAT_TELEKINESIS]=PKT_TELEKINESIS,
        [SV_COMBAT_CLOAK]=PKT_CLOAK
    };
    if (!p || action==SV_COMBAT_NONE || (unsigned)action>=sizeof(types)) return SV_INVALID;
    unsigned char packet[4]={types[action]};
    size_t size=1;
    if (action>=SV_COMBAT_FIRE && action<=SV_COMBAT_SPIKE) {
        if (direction<1 || direction>11) return SV_INVALID;
        packet[size++]=(unsigned char)direction;
    }
    if (action==SV_COMBAT_THROW) {
        if (slot<INT16_MIN || slot>INT16_MAX) return SV_INVALID;
        uint16_t item=(uint16_t)slot;
        packet[size++]=(unsigned char)(item>>8);
        packet[size++]=(unsigned char)item;
    }
    if (sv_protocol_output_capacity(p)<size) return SV_BACKPRESSURE;
    queue_bytes(p,packet,size);
    return SV_OK;
}
SvResult sv_protocol_send_item_action(SvProtocol *p, SvItemPacket action, int slot,
                                      int32_t amount)
{
    static const unsigned char types[] = {
        [SV_ITEM_PACKET_DROP]=PKT_DROP, [SV_ITEM_PACKET_DROP_GOLD]=PKT_DROP_GOLD,
        [SV_ITEM_PACKET_DESTROY]=PKT_DESTROY, [SV_ITEM_PACKET_WIELD]=PKT_WIELD,
        [SV_ITEM_PACKET_WIELD2]=PKT_WIELD2, [SV_ITEM_PACKET_WIELD3]=PKT_WIELD3,
        [SV_ITEM_PACKET_TAKE_OFF]=PKT_TAKE_OFF, [SV_ITEM_PACKET_TAKE_OFF_AMT]=PKT_TAKE_OFF_AMT,
        [SV_ITEM_PACKET_QUAFF]=PKT_QUAFF, [SV_ITEM_PACKET_READ]=PKT_READ,
        [SV_ITEM_PACKET_FILL]=PKT_FILL, [SV_ITEM_PACKET_EAT]=PKT_EAT,
        [SV_ITEM_PACKET_AIM]=PKT_AIM_WAND, [SV_ITEM_PACKET_USE]=PKT_USE,
        [SV_ITEM_PACKET_ZAP]=PKT_ZAP, [SV_ITEM_PACKET_ZAP_DIR]=PKT_ZAP_DIR,
        [SV_ITEM_PACKET_FORCE_STACK]=PKT_FORCE_STACK, [SV_ITEM_PACKET_SPLIT_STACK]=PKT_SPLIT_STACK,
        [SV_ITEM_PACKET_SI_MOVE]=PKT_SI_MOVE, [SV_ITEM_PACKET_SI_REMOVE]=PKT_SI_REMOVE,
        [SV_ITEM_PACKET_OBSERVE]=PKT_OBSERVE,
        [SV_ITEM_PACKET_ACTIVATE]=PKT_ACTIVATE, [SV_ITEM_PACKET_ACTIVATE_DIR]=PKT_ACTIVATE_DIR,
        [SV_ITEM_PACKET_SPIKE]=PKT_SPIKE
    };
    if (!p || (unsigned)action >= sizeof(types)) return SV_INVALID;
    unsigned char packet[7] = {types[action]};
    size_t size = 1;
    if (action == SV_ITEM_PACKET_DROP_GOLD) {
        if (amount <= 0) return SV_INVALID;
        uint32_t gold = (uint32_t)amount;
        packet[size++] = (unsigned char)(gold >> 24);
        packet[size++] = (unsigned char)(gold >> 16);
        packet[size++] = (unsigned char)(gold >> 8);
        packet[size++] = (unsigned char)gold;
    } else if (action == SV_ITEM_PACKET_SPIKE) {
        if (amount < 1 || amount > 11) return SV_INVALID;
        packet[size++] = (unsigned char)amount;
    } else if (action != SV_ITEM_PACKET_WIELD3) {
        if (slot < 0 || slot > INT16_MAX) return SV_INVALID;
        bool transfer = action == SV_ITEM_PACKET_SI_MOVE || action == SV_ITEM_PACKET_SI_REMOVE;
        if (transfer && identity_compare(p->report_version, (int[6]){4,7,4,4,0,0}) <= 0)
            return SV_UNSUPPORTED;
        if (action == SV_ITEM_PACKET_SI_REMOVE) {
            if (slot < SV_ITEM_BAG_MULTIPLIER) return SV_INVALID;
            int bag = slot / SV_ITEM_BAG_MULTIPLIER - 1;
            packet[size++] = (unsigned char)(bag >> 8);
            packet[size++] = (unsigned char)bag;
            slot %= SV_ITEM_BAG_MULTIPLIER;
        }
        packet[size++] = (unsigned char)(slot >> 8);
        packet[size++] = (unsigned char)slot;
        if (action == SV_ITEM_PACKET_AIM || action == SV_ITEM_PACKET_ZAP_DIR ||
            action == SV_ITEM_PACKET_ACTIVATE_DIR) {
            if (amount < 1 || amount > 11) return SV_INVALID;
            packet[size++] = (unsigned char)amount;
        } else if (action == SV_ITEM_PACKET_DROP || action == SV_ITEM_PACKET_DESTROY ||
                   action == SV_ITEM_PACKET_TAKE_OFF_AMT || action == SV_ITEM_PACKET_SPLIT_STACK ||
                   (transfer && identity_compare(p->report_version, (int[6]){4,9,2,0,0,0}) >= 0)) {
            if (amount < 0 || amount > INT16_MAX) return SV_INVALID;
            packet[size++] = (unsigned char)(amount >> 8);
            packet[size++] = (unsigned char)amount;
        }
    }
    if (sv_protocol_output_capacity(p) < size) return SV_BACKPRESSURE;
    queue_bytes(p, packet, size);
    return SV_OK;
}

static SvResult send_item_inscription(SvProtocol *p, int slot, unsigned char type,
    const char *text)
{
    if (!p || slot < 0 || slot > INT16_MAX) return SV_INVALID;
    size_t body = text ? strlen(text) + 1 : 0;
    if (body > INSCR_LEN) return SV_INVALID;
    const unsigned char header[] = {
        type, (unsigned char)((unsigned)slot >> 8), (unsigned char)slot
    };
    if (sv_protocol_output_capacity(p) < sizeof(header) + body) return SV_BACKPRESSURE;
    queue_bytes(p, header, sizeof(header));
    if (body) queue_bytes(p, (const unsigned char *)text, body);
    return SV_OK;
}

SvResult sv_protocol_send_inscription(SvProtocol *p, int slot, const char *tag)
{
    if (!tag) return SV_INVALID;
    return *tag ? sv_protocol_inscribe(p, slot, tag) :
        send_item_inscription(p, slot, PKT_UNINSCRIBE, NULL);
}

SvResult sv_protocol_inscribe(SvProtocol *p, int slot, const char *text)
{
    if (!text) return SV_INVALID;
    return send_item_inscription(p, slot, PKT_INSCRIBE, text);
}

SvResult sv_protocol_autoinscribe(SvProtocol *p, int slot)
{
    if (!p) return SV_INVALID;
    if (identity_compare(p->report_version, (const int[6]){4,5,5,0,0,0}) <= 0) return SV_OK;
    return send_item_inscription(p, slot, PKT_AUTOINSCRIBE, NULL);
}

SvResult sv_protocol_send_message(SvProtocol *p, const char *text)
{
    if (!p || !text || strlen(text) >= MSG_LEN) return SV_INVALID;
    size_t size = strlen(text) + 1;
    if (sv_protocol_output_capacity(p) < size + 1) return SV_BACKPRESSURE;
    const unsigned char type = PKT_MESSAGE;
    queue_bytes(p, &type, 1);
    queue_bytes(p, (const unsigned char *)text, size);
    return SV_OK;
}
bool sv_protocol_item_paste_metadata(uint32_t flags)
{
#if defined(SERVER_ITEM_PASTE_DIZ)
    return (flags & SFLG1_SIPD) != 0;
#else
    (void)flags;
    return false;
#endif
}
SvResult sv_protocol_keepalive(SvProtocol *p)
{
    if (sv_protocol_output_capacity(p) < 1) return SV_BACKPRESSURE;
    const unsigned char packet = PKT_KEEPALIVE;
    queue_bytes(p, &packet, 1);
    return SV_OK;
}

SvResult sv_protocol_set_reporting_audio(SvProtocol *p, const SvSettingsAudioSnapshot *audio)
{
    return p && sv_report_audio(&p->report, audio) ? SV_OK : SV_INVALID;
}
SvResult sv_protocol_send_font(SvProtocol *p)
{
    if (!p) return SV_INVALID;
    unsigned char packet[1024];
    size_t size = sv_report_font(&p->report, p->report_version, packet);
    if (sv_protocol_output_capacity(p) < size) return SV_BACKPRESSURE;
    if (size) queue_bytes(p, packet, size);
    return SV_OK;
}
