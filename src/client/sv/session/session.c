#include <sys/time.h>
#ifdef WIN32
#include <winsock.h>
#undef GF_INERTIA
#endif
#define CLIENT
#include "../../../common/angband.h"
#include "../../../common/sockbuf.h"
#include "protocol/hp-update.h"
#include "session/session.h"
struct SvSession {
    SvMap *map;
    SvOverview *overview;
    SvMapEffects *effects;
    SvMapCell direct[SV_MAP_BIG_ROWS][SV_MAP_COLUMNS];
    unsigned char redraw_fields[SV_MAP_BIG_ROWS][SV_MAP_COLUMNS];
    int redraw_last_row;
    uint32_t redraw_solid_glyph;
    bool batch_self;
    uint64_t map_generation, map_sequence;
    SvMapUpdate auxiliary[SV_MAP_AUX_CAPACITY];
    size_t auxiliary_head, auxiliary_count;
    SvHud hud;
    SvStatusEffect status_effects[SV_STATUS_EFFECT_CAPACITY];
    size_t status_effect_head, status_effect_count;
    uint64_t status_effect_sequence;
    SvKeyRequest request;
    uint64_t request_sequence;
    unsigned directions_pending;
    SvServerRequest spell_requests[32];
    size_t spell_request_head, spell_request_count;
    SvServerRequest item_requests[32];
    size_t item_request_head, item_request_count;
    SvMessage pending[SV_MESSAGE_PENDING];
    size_t head, count;
    uint64_t sequence;
    SvMessages messages;
    player_type player; /* Existing HP owner; hud.hp is its coherent read projection. */
    unsigned char drain;
    bool bar, boosted;
    uint64_t revision;
    SvControlState controls;
    SvContactSetup *character_setup;
    SvPingTelemetry ping;
    SvCharacterIdentity identity;
    char identity_name[SV_CONTACT_NAME_CAPACITY];
    SvTitle title;
    SvMovementState movement;
    uint16_t levitation_columns;
    bool timed_levitation;
    SvInventoryRevision inventory_revision;
    SvItems *items;
    SvSkills *skills;
    SvSpells *spells;
    SvTemporaryData temporary_data;
    SvTemporarySurfaces temporary;
    SvStore store;
    SvDocument document;
    SvTargetInfo target;
};
SvSession *sv_session_create(void)
{
    SvSession *session = calloc(1, sizeof(SvSession));
    if (!session) return NULL;
    session->items = sv_items_create();
    session->skills = sv_skills_create();
    session->spells = sv_spells_create();
    if (!session->items || !session->skills || !session->spells) {
        sv_items_destroy(session->items); sv_skills_destroy(session->skills);
        sv_spells_destroy(session->spells);
        free(session); return NULL;
    }
    for (size_t i = 0; i < 60; ++i) session->ping.samples[i] = -1;
    return session;
}
void sv_session_destroy(SvSession *s)
{
    if (!s) return;
    sv_map_destroy(s->map);sv_map_effects_destroy(s->effects);sv_overview_destroy(s->overview);
    free(s->character_setup);
    sv_items_destroy(s->items);
    sv_skills_destroy(s->skills);
    sv_spells_destroy(s->spells);
    free(s);
}
SvResult sv_session_configure_map(SvSession *s,uint64_t generation,int rows,const int version[6])
{
    if(!s || !version || !generation || (rows!=22&&rows!=44))return SV_INVALID;
    if(s->map)return SV_BUSY;
    SvMap *map=sv_map_create(rows,generation);
    SvMapEffects *effects=sv_map_effects_create(generation,66,rows,1);
    SvOverview *overview=sv_overview_create(generation);
    if(!map || !effects || !overview){sv_map_destroy(map);sv_map_effects_destroy(effects);sv_overview_destroy(overview);return SV_NO_MEMORY;}
    sv_map_effects_set_version(effects,version);
    s->map=map;s->effects=effects;s->overview=overview;s->map_generation=generation;return SV_OK;
}
const SvMap *sv_session_map(const SvSession *s){return s?s->map:NULL;}
const SvDocument *sv_session_document(const SvSession *s)
{return s&&s->temporary.document_open?&s->document:NULL;}
void sv_session_document_requested(SvSession *s,int32_t first,bool searching)
{sv_document_requested(&s->document,first,searching);}
SvOverview *sv_session_overview(SvSession *s){return s?s->overview:NULL;}
SvMapEffects *sv_session_map_effects(SvSession *s){return s?s->effects:NULL;}
bool sv_session_map_direct(const SvSession *s,int x,int y,SvMapCell *out)
{
    const SvMapCell *base=s?sv_map_cell(s->map,x,y):NULL;
    if(!base || !out || !s->direct[y][x].foreground.present)return false;
    *out=*base;out->foreground=s->direct[y][x].foreground;
    if(s->direct[y][x].terrain.present)out->terrain=s->direct[y][x].terrain;
    return true;
}

SvResult sv_session_take_map_aux(SvSession *s,SvMapUpdate *out)
{
    if(!s || !out)return SV_INVALID;
    if(!s->auxiliary_count)return SV_WAITING;
    *out=s->auxiliary[s->auxiliary_head];
    s->auxiliary_head=(s->auxiliary_head+1)%SV_MAP_AUX_CAPACITY;--s->auxiliary_count;
    return SV_OK;
}
static bool main_cell(const SvSession *s,int x,int y)
{ return x>=13 && x<13+SV_MAP_COLUMNS && y>=1 && y<1+sv_map_rows(s->map); }
enum { SV_REDRAW_SOLID=8 };
static void reset_map_redraw(SvSession *s)
{
    s->redraw_last_row=0;
    s->batch_self=false;
}
static SvResult apply_map(SvSession *s,const SvMapUpdate *u)
{
    if(!s->map || !u->count || u->count>SV_MAP_WIRE_COLUMNS ||
       (u->row ? u->count!=SV_MAP_WIRE_COLUMNS : u->count!=1))return SV_INVALID;
    if(s->map_sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
    /* This decoded legacy raster cleanup has no native presentation target.
     * Preserve input sequencing without clearing logical status or map cells. */
    if(u->legacy_status_clear){++s->map_sequence;return SV_OK;}
    SvMapUpdate aux=*u;bool retain=false;
    for(unsigned i=0;i<u->count;i++) {
        int x=u->row?(int)i:u->x;
        bool main=main_cell(s,x,u->y);
        /* Preserve meaningful non-map display data for its late owner;
         * zero LINE_INFO columns carry no update, unlike CHAR glyph zero. */
        if(u->cells[i].foreground.present && !main)retain=true;
        if(main)aux.cells[i].foreground.present=false;
    }
    /* Preflight mandatory retention before any cell/indicator mutation. */
    if(retain && s->auxiliary_count==SV_MAP_AUX_CAPACITY)return SV_EVENT_OVERFLOW;
    uint64_t sequence=++s->map_sequence;
    if(retain) {
        aux.generation=s->map_generation;aux.sequence=sequence;
        s->auxiliary[(s->auxiliary_head+s->auxiliary_count)%SV_MAP_AUX_CAPACITY]=aux;
        ++s->auxiliary_count;
    }
    /* A server viewport redraw starts with the first map row. Its candidate
     * cells stay eligible through the typed status packets up to DEPTH or END,
     * including when the same server batch spans several transport reads. */
    if(u->row && main_cell(s,13,u->y)) {
        if(u->y==1) {
            memset(s->redraw_fields,0,sizeof(s->redraw_fields));
            s->redraw_solid_glyph=u->solid_glyph;
        }
        if(u->y==s->redraw_last_row+1 || u->y==1)s->redraw_last_row=u->y;
    }
    for(unsigned i=0;i<u->count;i++) {
        int x=u->row?(int)i:u->x,y=u->y;
        const SvMapUpdateCell *cell=&u->cells[i];
        if(!main_cell(s,x,y) || !cell->foreground.present)continue;
        x-=13;--y;
        if(u->direct) {
            /* A display-space DIRECT input replaces presentation only. It has
             * no invented timer and cannot overwrite authoritative terrain.
             * A zero direct background exposes the current underlying terrain. */
            s->direct[y][x]=(SvMapCell){.foreground=cell->foreground,.terrain=cell->terrain};
            if(cell->self)(void)sv_map_set_indicator(s->map,s->map_generation,SV_MAP_SELF,x,y,true);
            continue;
        }
        /* The server's ordinary replacement/restore ends this cell's direct
         * presentation. LINE_INFO zero foreground is a skip, so never reaches
         * this point and cannot erase either state. */
        s->direct[y][x]=(SvMapCell){0};
        SvMapCell next=*sv_map_cell(s->map,x,y);
        next.foreground=cell->foreground;
        unsigned fields=SV_MAP_FOREGROUND;
        if(u->two_mask) {
            if(cell->terrain.present)next.terrain=cell->terrain;
            else if(!next.terrain.present)next.terrain=(SvMapVisual){.glyph=u->solid_glyph,
                .attribute=0,.present=true};
            fields|=SV_MAP_TERRAIN;
        }
        if(s->redraw_last_row && (!u->row || u->y==s->redraw_last_row)) {
            unsigned char *fresh=&s->redraw_fields[y][x];
            *fresh|=SV_MAP_FOREGROUND;
            if(u->two_mask)*fresh|=cell->terrain.present?SV_MAP_TERRAIN:SV_REDRAW_SOLID;
        }
        /* All coordinates/fields have been prevalidated. A complete row is
         * committed within this one owner-thread input, with no callbacks. */
        (void)sv_map_apply(s->map,s->map_generation,x,y,fields,&next);
        if(cell->self) {
            s->batch_self=true;
            (void)sv_map_set_indicator(s->map,s->map_generation,SV_MAP_SELF,x,y,true);
        }
    }
    return SV_OK;
}
static void replace_world_map(SvSession *s)
{
    if(!s->map)return;
    SvMapIndicator self=sv_map_indicator(s->map,SV_MAP_SELF);
    int rows=sv_map_rows(s->map);
    bool keep_self=s->redraw_last_row && s->batch_self && self.visible &&
        (s->redraw_fields[self.y][self.x]&SV_MAP_FOREGROUND);
    if(!s->redraw_last_row)(void)sv_map_wipe(s->map,s->map_generation,0,0,SV_MAP_COLUMNS,rows);
    else {
        for(int y=0;y<rows;++y)for(int x=0;x<SV_MAP_COLUMNS;++x) {
            unsigned fresh=s->redraw_fields[y][x];
            SvMapCell replacement={0};
            unsigned replace=SV_MAP_BACKGROUND | ((SV_MAP_TERRAIN|SV_MAP_FOREGROUND)&~fresh);
            if((replace&SV_MAP_TERRAIN) && (fresh&SV_REDRAW_SOLID))
                replacement.terrain=(SvMapVisual){.glyph=s->redraw_solid_glyph,.present=true};
            (void)sv_map_apply(s->map,s->map_generation,x,y,replace,&replacement);
        }
        (void)sv_map_set_indicator(s->map,s->map_generation,SV_MAP_TARGET,0,0,false);
        (void)sv_map_set_indicator(s->map,s->map_generation,SV_MAP_HOVER,0,0,false);
        if(!keep_self)(void)sv_map_set_indicator(s->map,s->map_generation,SV_MAP_SELF,0,0,false);
    }
    memset(s->direct,0,sizeof(s->direct));
    sv_overview_close(s->overview,s->map_generation);
}
SvResult sv_session_set_character_setup(SvSession *s, const SvContactSetup *setup)
{
    if (!s || !setup || s->character_setup ||
        setup->motd_size > SV_CONTACT_MOTD_CAPACITY) return SV_INVALID;
    SvContactSetup *copy = malloc(sizeof(*copy));
    if (!copy) return SV_NO_MEMORY;
    memcpy(copy, setup, sizeof(*copy));
    s->character_setup = copy;
    return SV_OK;
}
const SvContactSetup *sv_session_character_setup(const SvSession *s)
{
    return s ? s->character_setup : NULL;
}
SvResult sv_session_set_identity_name(SvSession *s, const char *name)
{
    if (!s || !name || strlen(name) >= sizeof(s->identity_name)) return SV_INVALID;
    memcpy(s->identity_name, name, strlen(name) + 1);
    return SV_OK;
}
SvCharacterIdentity sv_session_identity(const SvSession *s)
{ return s ? s->identity : (SvCharacterIdentity){0}; }
SvTitle sv_session_title(const SvSession *s)
{ return s ? s->title : (SvTitle){0}; }
SvMovementState sv_session_movement(const SvSession *s)
{ return s ? s->movement : (SvMovementState){0}; }
bool sv_session_levitating(const SvSession *s)
{ return s && (s->levitation_columns || s->timed_levitation); }
static SvActivityDisplay movement_display(SvMovementUpdate update)
{
    switch (update.paralyzed) {
    case 0:
        if (update.searching) return SV_ACTIVITY_SEARCHING;
        if (update.resting) return SV_ACTIVITY_RESTING;
        return SV_ACTIVITY_CLEAR;
    case 2: return SV_ACTIVITY_STASIS;
    case 3: return SV_ACTIVITY_SUSPENDED;
    default: return SV_ACTIVITY_PARALYZED;
    }
}
static void apply_stun_activity(SvMovementState *movement, int stun, bool hides_movement)
{
    if (!hides_movement) {
        /* Older servers send both fields and the packets share a display slot. */
        movement->display = stun ? SV_ACTIVITY_STUNNED : SV_ACTIVITY_CLEAR;
        return;
    }
    if (stun) {
        /* An ordinary stun frame would be suppressed during actual paralysis.
         * Suspension is separate and can still be shown through ordinary stun. */
        movement->current = false;
        if (stun > 100 || movement->display != SV_ACTIVITY_SUSPENDED)
            movement->display = SV_ACTIVITY_STUNNED;
    } else if (movement->display == SV_ACTIVITY_STUNNED ||
               movement->display == SV_ACTIVITY_PARALYZED ||
               movement->display == SV_ACTIVITY_STASIS) {
        /* Clearing stun supplies no fresh search or rest values. */
        movement->current = false;
        movement->display = SV_ACTIVITY_UNKNOWN;
    }
}
SvInventoryRevision sv_session_inventory_revision(const SvSession *s)
{ return s ? s->inventory_revision : (SvInventoryRevision){0}; }
SvTemporaryData sv_session_temporary_data(const SvSession *s)
{ return s ? s->temporary_data : (SvTemporaryData){0}; }
SvStatus sv_session_status(const SvSession *s)
{
    SvStatus view = {s->player.mhp, s->player.chp, s->drain,
                    s->bar, s->boosted, s->revision != 0, s->revision};
    return view;
}
SvHud sv_session_hud(const SvSession *s) { return s ? s->hud : (SvHud){0}; }
SvResult sv_session_take_status_effect(SvSession *s, SvStatusEffect *out)
{
    if (!s || !out) return SV_INVALID;
    if (!s->status_effect_count) return SV_WAITING;
    *out = s->status_effects[s->status_effect_head];
    memset(&s->status_effects[s->status_effect_head], 0, sizeof(*out));
    s->status_effect_head = (s->status_effect_head + 1) % SV_STATUS_EFFECT_CAPACITY;
    --s->status_effect_count;
    return SV_OK;
}
SvResult sv_session_ack_status_effect(SvSession *s,uint64_t sequence)
{
    if(!s || !sequence)return SV_INVALID;
    for(size_t i=0;i<s->status_effect_count;++i) {
        size_t at=(s->status_effect_head+i)%SV_STATUS_EFFECT_CAPACITY;
        if(s->status_effects[at].sequence!=sequence)continue;
        for(size_t j=i;j+1<s->status_effect_count;++j)
            s->status_effects[(s->status_effect_head+j)%SV_STATUS_EFFECT_CAPACITY]=
                s->status_effects[(s->status_effect_head+j+1)%SV_STATUS_EFFECT_CAPACITY];
        size_t last=(s->status_effect_head+s->status_effect_count-1)%SV_STATUS_EFFECT_CAPACITY;
        memset(&s->status_effects[last],0,sizeof(s->status_effects[last]));
        --s->status_effect_count;return SV_OK;
    }
    return SV_STALE;
}
static SvResult apply_hud(SvSession *s, const SvHudUpdate *update)
{
    if ((unsigned)update->field >= SV_HUD_FIELD_COUNT || update->field == SV_HUD_HP)
        return SV_INVALID;
    const SvHud *v = &update->values;
    if ((update->field == SV_HUD_DEMOGRAPHICS &&
         !memchr(v->demographics.body, 0, sizeof(v->demographics.body))) ||
        (update->field == SV_HUD_SANITY &&
         !memchr(v->sanity.label, 0, sizeof(v->sanity.label))) ||
        (update->field == SV_HUD_BLOWS &&
         !memchr(v->blows.label, 0, sizeof(v->blows.label))) ||
        (update->field == SV_HUD_EXTRA &&
         !memchr(v->extra, 0, sizeof(v->extra))) ||
        (update->field == SV_HUD_DEPTH &&
         (!memchr(v->depth.location, 0, sizeof(v->depth.location)) ||
          !memchr(v->depth.location_secondary, 0, sizeof(v->depth.location_secondary)) ||
          !memchr(v->depth.preposition, 0, sizeof(v->depth.preposition))))) return SV_INVALID;
    bool body = update->field == SV_HUD_DEMOGRAPHICS &&
        strcmp(s->hud.demographics.body, v->demographics.body) != 0;
    bool idle = update->field == SV_HUD_IDLE;
    if (s->hud.revision == UINT64_MAX ||
        ((body || idle) && (s->status_effect_count == SV_STATUS_EFFECT_CAPACITY ||
         s->status_effect_sequence == UINT64_MAX))) return SV_EVENT_OVERFLOW;
    /* Validate the complete input before appending an occurrence or mutating state. */
    if (update->field == SV_HUD_STATS &&
        (update->stat_index < 0 || update->stat_index >= 6)) return SV_INVALID;
    switch (update->field) {
#define FIELD(id, member) case id: s->hud.member = v->member; break
        FIELD(SV_HUD_MANA, mana);
        FIELD(SV_HUD_STAMINA, stamina);
        FIELD(SV_HUD_SANITY, sanity);
        case SV_HUD_STATS: s->hud.stats[update->stat_index] = v->stats[update->stat_index]; break;
        FIELD(SV_HUD_ARMOUR, armour);
        FIELD(SV_HUD_DEMOGRAPHICS, demographics);
        FIELD(SV_HUD_COMBAT, combat);
        FIELD(SV_HUD_EXPERIENCE, experience);
        FIELD(SV_HUD_CURRENCY, currency);
        FIELD(SV_HUD_CONFUSION, confusion);
        FIELD(SV_HUD_POISON, poison);
        FIELD(SV_HUD_STUDY, study);
        FIELD(SV_HUD_FOOD, food);
        FIELD(SV_HUD_FEAR, fear);
        case SV_HUD_SPEED: s->hud.speed = v->speed; s->hud.speed_boosted = v->speed_boosted; break;
        FIELD(SV_HUD_CUT, cut);
        FIELD(SV_HUD_BLIND, blind);
        FIELD(SV_HUD_STUN, stun);
        FIELD(SV_HUD_BLOWS, blows);
        FIELD(SV_HUD_MONSTER, monster);
        FIELD(SV_HUD_AFK, afk);
        FIELD(SV_HUD_MARTYR, martyr);
        FIELD(SV_HUD_IDLE, idle);
        case SV_HUD_ENCUMBRANCE: memcpy(s->hud.encumbrance, v->encumbrance, sizeof(v->encumbrance)); break;
        case SV_HUD_EXTRA: memcpy(s->hud.extra, v->extra, sizeof(v->extra)); break;
        FIELD(SV_HUD_INDICATORS, indicators);
        FIELD(SV_HUD_DEPTH, depth);
#undef FIELD
        default: return SV_INVALID;
    }
    s->hud.available |= UINT64_C(1) << update->field;
    ++s->hud.revision;
    if (body || idle) {
        SvStatusEffect effect = {.sequence = ++s->status_effect_sequence,
            .kind = body ? SV_STATUS_BODY_EFFECT : SV_STATUS_IDLE_EFFECT};
        if (body) memcpy(effect.body, v->demographics.body, sizeof(effect.body));
        else effect.idle = v->idle;
        s->status_effects[(s->status_effect_head + s->status_effect_count) % SV_STATUS_EFFECT_CAPACITY] = effect;
        ++s->status_effect_count;
    }
    return SV_OK;
}

static SvStatusChange apply_hp(SvSession *s, SvHpUpdate update)
{
    SvStatusChange change;
    SvDecodedHp hp = {update.maximum, update.current, update.bar,
                      update.boosted, update.drain};
    change.before = sv_session_status(s);
    sv_apply_hp(&s->player, &hp);
    s->bar = hp.bar; s->boosted = hp.boosted; s->drain = hp.drain;
    ++s->revision;
    s->hud.hp = (SvHudResource){hp.maximum, hp.current, hp.bar, hp.boosted, hp.drain};
    s->hud.available |= UINT64_C(1) << SV_HUD_HP;
    ++s->hud.revision;
    change.after = sv_session_status(s);
    return change;
}

static SvResult apply_message(SvSession *s, const SvMessage *message)
{
    if (!message || message->length >= SV_MESSAGE_BYTES || message->bytes[message->length] ||
        memchr(message->bytes, 0, message->length)) return SV_INVALID;
    if (s->count == SV_MESSAGE_PENDING || s->sequence == UINT64_MAX) return SV_EVENT_OVERFLOW;
    SvMessage next = *message;
    next.sequence = ++s->sequence;
    s->pending[(s->head + s->count) % SV_MESSAGE_PENDING] = next;
    ++s->count;
    if (next.length == 1 && next.bytes[0] == 255) {
        s->messages = (SvMessages){.revision = next.sequence}; /* Clear-topline sentinel. */
        return SV_OK;
    }
    s->messages.revision = next.sequence;
    /* The current feed is state, independent of pending one-time delivery. */
    if (s->messages.count == SV_MESSAGE_LINES) {
        memmove(s->messages.lines, s->messages.lines + 1,
                (SV_MESSAGE_LINES - 1) * sizeof(SvMessage));
        --s->messages.count;
    }
    s->messages.lines[s->messages.count++] = next;
    return SV_OK;
}
SvResult sv_session_take_message(SvSession *s, SvMessage *message)
{
    if (!message) return SV_INVALID;
    if (!s->count) return SV_WAITING;
    *message = s->pending[s->head];
    memset(&s->pending[s->head], 0, sizeof(SvMessage));
    s->head = (s->head + 1) % SV_MESSAGE_PENDING;
    --s->count;
    return SV_OK;
}
SvResult sv_session_peek_message(const SvSession *s, SvMessage *message)
{
    if (!s || !message) return SV_INVALID;
    if (!s->count) return SV_WAITING;
    *message = s->pending[s->head];
    return SV_OK;
}
SvMessages sv_session_messages(const SvSession *s) { return s->messages; }
SvTargetInfo sv_session_target(const SvSession *s) { return s?s->target:(SvTargetInfo){0}; }
void sv_session_enable_bags(SvSession *s, bool enabled)
{ if (s) sv_items_enable_bags(s->items, enabled); }
const SvItems *sv_session_items(const SvSession *s)
{ return s ? s->items : NULL; }
const SvSkills *sv_session_skills(const SvSession *s)
{ return s ? s->skills : NULL; }
const SvSpells *sv_session_spells(const SvSession *s)
{ return s ? s->spells : NULL; }
SvResult sv_session_set_skill_development(SvSession *s, int id, bool dev)
{ return s ? sv_skills_set_development(s->skills, id, dev) : SV_INVALID; }
SvResult sv_session_assign_newest(SvSession *s, int slot)
{ return s ? sv_items_assign_newest(s->items, slot) : SV_INVALID; }

const SvStore *sv_session_store(const SvSession *s)
{ return s ? &s->store : NULL; }

/* Preserve monotonic identities when dropping a whole visit (including
 * uncommitted rows). A delayed packet must never complete an old choice. */
static void reset_store(SvStore *store)
{
    uint64_t visit=store->sequence, kick=store->kick_sequence;
    uint64_t offer=store->offer_sequence, revision=store->revision;
    memset(store,0,sizeof(*store));
    store->sequence=visit;
    store->kick_sequence=kick;
    store->offer_sequence=offer;
    store->revision=revision;
}

/* Full refreshes repeat every row. Do not cancel an in-progress selection
 * unless the selected data changed, irrespective of struct padding. */
static bool same_store_item(const SvStoreItem *a,const SvStoreItem *b)
{
    return a->present==b->present && a->attr==b->attr && a->tval==b->tval &&
        a->sval==b->sval && a->weight==b->weight && a->number==b->number &&
        a->price==b->price && a->pval==b->pval &&
        !memcmp(a->xtra,b->xtra,sizeof(a->xtra)) &&
        !strcmp(a->name,b->name) && !strcmp(a->powers,b->powers);
}
static bool same_store_action(const SvStoreAction *a,const SvStoreAction *b)
{
    return a->bact==b->bact && a->action==b->action && a->attr==b->attr &&
        a->letter==b->letter && a->cost==b->cost && a->flags==b->flags &&
        !strcmp(a->name,b->name);
}

static SvResult apply_store(SvStore *store,const SvTemporaryUpdate *u)
{
    if(store->revision==UINT64_MAX)return SV_EVENT_OVERFLOW;
    switch(u->kind) {
    case SV_TEMP_STORE_ITEM: {
        if((unsigned)u->value>=SV_STORE_MAX)return SV_OK;
        if(!memchr(u->store_item.name,0,sizeof(u->store_item.name)) ||
           !memchr(u->store_item.powers,0,sizeof(u->store_item.powers)))return SV_INVALID;
        /* Traditional houses send INFO first, then even a placeholder
         * for slot zero when empty. Don't resurrect it on the next grow. */
        if(store->open && (store->store_num==STORE_HOME || store->store_num==STORE_HOME_DUN)
           && u->value>=store->stock_num)return SV_OK;
        SvStoreItem *item=&store->stock[u->value];
        if(same_store_item(item,&u->store_item))return SV_OK;
        *item=u->store_item;
        item->revision=++store->revision;
        break;
    }
    case SV_TEMP_STORE_ACTION: {
        if((unsigned)u->value>=SV_STORE_ACTIONS)return SV_OK;
        SvStoreAction *action=&store->actions[u->value];
        SvStoreAction next=u->store_action.action?u->store_action:(SvStoreAction){0};
        if(!memchr(next.name,0,sizeof(next.name)))return SV_INVALID;
        if(same_store_action(action,&next))return SV_OK;
        *action=next;
        action->revision=++store->revision;
        break;
    }
    case SV_TEMP_STORE_OPEN: {
        if(u->store_info.stock_num>SV_STORE_MAX)return SV_DECODE_ERROR;
        if(!memchr(u->store_info.name,0,sizeof(u->store_info.name)) ||
           !memchr(u->store_info.owner,0,sizeof(u->store_info.owner)))return SV_INVALID;
        bool special=u->store_info.stock_num<0;
        if(!store->open || store->store_num!=u->store_info.store_num || store->special!=special) {
            if(store->sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
            if(store->open)reset_store(store);
            ++store->sequence;
        }
        store->open=true;
        store->special=special;
        store->store_num=u->store_info.store_num;
        store->stock_num=special?0:u->store_info.stock_num;
        store->max_cost=u->store_info.max_cost;
        store->attr=u->store_info.attr;
        store->symbol=u->store_info.symbol;
        store->price_mul=u->store_info.price_mul;
        memcpy(store->name,u->store_info.name,sizeof(store->name));
        memcpy(store->owner,u->store_info.owner,sizeof(store->owner));
        /* Ordinary stores send the new rows before announcing their count. */
        memset(store->stock+store->stock_num,0,
            (SV_STORE_MAX-store->stock_num)*sizeof(store->stock[0]));
        ++store->revision;
        break;
    }
    case SV_TEMP_STORE_CLOSE:
        if(store->open && !store->special)store->kick_sequence=store->sequence;
        reset_store(store);
        ++store->revision;
        break;
    case SV_TEMP_SELL:
        if(!store->open || store->special)return SV_OK;
        if(store->offer_sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
        store->offer=u->value;
        store->sell_pending=true;
        ++store->offer_sequence;
        ++store->revision;
        break;
    default:return SV_INVALID;
    }
    return SV_OK;
}

SvSessionChange sv_session_apply(SvSession *s, const SvChange *change)
{
    SvStatus status = sv_session_status(s);
    SvSessionChange applied = {.result = SV_OK, .status = {status, status}};
    switch (change->kind) {
    case SV_CHANGE_SPELL:
        applied.result = sv_spells_apply(s->spells, &change->spell);
        break;
    case SV_CHANGE_SKILL:
        applied.result = sv_skills_apply(s->skills, &change->skill);
        break;
    case SV_CHANGE_ITEM: {
        const SvItemUpdate *update = &change->item;
        if (update->kind == SV_ITEM_FLOOR_DESCRIPTION && update->floor.name[0]) {
            const SvFloorItem *floor = &update->floor;
            if (sv_items_revision(s->items) == UINT64_MAX) {
                applied.result = SV_EVENT_OVERFLOW; break;
            }
            SvMessage message = {.local = true};
            int length = snprintf((char *)message.bytes, sizeof(message.bytes),
                "%sYou %s %s%s%s.", floor->crossmode ? "\377D" : "",
                floor->cant_see ? "feel" : "see", floor->name,
                floor->on_pile ? " on a pile" : "", floor->cant_see ? " here" : "");
            if (length < 0 || (size_t)length >= sizeof(message.bytes)) {
                applied.result = SV_INVALID; break;
            }
            message.length = (size_t)length;
            applied.result = apply_message(s, &message);
            if (applied.result != SV_OK) break;
            applied.message_occurrence = s->messages.revision;
        }
        applied.result = sv_items_apply(s->items, update);
        break;
    }
    case SV_CHANGE_TARGET: {
        const SvTargetInfo *target=&change->target;
        if(target->length>=sizeof(target->bytes) || target->bytes[target->length] ||
           memchr(target->bytes,0,target->length)) {applied.result=SV_INVALID;break;}
        if(s->target.revision==UINT64_MAX) {applied.result=SV_EVENT_OVERFLOW;break;}
        if(change->target_message && target->length) {
            SvMessage message={.local=true,.length=target->length};
            memcpy(message.bytes,target->bytes,target->length+1);
            applied.result=apply_message(s,&message);
            if(applied.result!=SV_OK)break;
            applied.message_occurrence=s->messages.revision;
        }
        SvTargetInfo next=*target;
        next.revision=s->target.revision+1;next.available=true;
        next.text_revision=target->length?next.revision:s->target.text_revision;
        memcpy(next.text,target->length?target->bytes:s->target.text,sizeof(next.text));
        s->target=next;
        break;
    }
    case SV_CHANGE_TITLE: {
        const char *text = change->title.text;
        if (!memchr(text, 0, sizeof(change->title.text))) {
            applied.result = SV_INVALID; break;
        }
        if (s->title.revision == UINT64_MAX) {
            applied.result = SV_EVENT_OVERFLOW; break;
        }
        SvTitle next = {.revision = s->title.revision + 1, .available = true};
        memcpy(next.text, text, strlen(text) + 1);
        /* Preserve Receive_title's exact colour-coded identity markers. */
        next.ghost = strcmp(text, "Ghost") == 0 || strcmp(text, "\377rGhost (dead)") == 0;
        next.winner = strstr(text, "**") != NULL || strstr(text, "\377v") != NULL;
        s->title = next;
        break;
    }
    case SV_CHANGE_STATE:
        if (s->movement.revision == UINT64_MAX) {
            applied.result = SV_EVENT_OVERFLOW; break;
        }
        s->movement = (SvMovementState){.revision = s->movement.revision + 1,
            .available = true, .current = true, .paralyzed = change->movement.paralyzed,
            .searching = change->movement.searching, .resting = change->movement.resting,
            .display = movement_display(change->movement)};
        break;
    case SV_CHANGE_LEVITATION_BONUS:
        if (change->levitation_bonus.column < 16) {
            uint16_t bit = 1u << change->levitation_bonus.column;
            if (change->levitation_bonus.active) s->levitation_columns |= bit;
            else s->levitation_columns &= ~bit;
        }
        break;
    case SV_CHANGE_INVENTORY_REV:
        /* The protocol owner preflights and queues the mandatory ACK before
         * publishing this complete update. No item selection is enabled here. */
        s->inventory_revision = (SvInventoryRevision){.value = change->inventory_revision,
            .available = true};
        break;
    case SV_CHANGE_IDENTITY: {
        if (!sv_character_identity_validate(&change->identity, s->character_setup)) {
            applied.result = SV_DECODE_ERROR;
            break;
        }
        SvCharacterIdentity identity = change->identity;
        identity.revision = s->identity.revision + 1;
        if (!identity.name_available)
            memcpy(identity.name, s->identity_name, sizeof(identity.name));
        s->identity = identity;
        break;
    }
    case SV_CHANGE_MAP: applied.result=apply_map(s,&change->map);break;
    case SV_CHANGE_OVERVIEW:
        applied.result=s->overview?sv_overview_apply(s->overview,s->map_generation,&change->overview):SV_INVALID;break;
    case SV_CHANGE_RENDERING:
        applied.result=s->effects?sv_map_effects_apply(s->effects,s->map_generation,&change->rendering):SV_INVALID;break;
    case SV_CHANGE_HUD: {
        uint64_t before=s->status_effect_sequence;
        const SvHudDepth *incoming=&change->hud.values.depth, *current=&s->hud.depth;
        bool new_location=change->hud.field==SV_HUD_DEPTH && sv_hud_has(&s->hud,SV_HUD_DEPTH) &&
            (incoming->x!=current->x || incoming->y!=current->y || incoming->z!=current->z);
        applied.result=apply_hud(s,&change->hud);
        if (applied.result == SV_OK && change->hud.field == SV_HUD_STUN)
            apply_stun_activity(&s->movement, s->hud.stun, change->hud.stun_hides_movement);
        if(applied.result==SV_OK && change->hud.field==SV_HUD_DEPTH) {
            if(new_location) {
                replace_world_map(s);
                sv_items_leave_floor(s->items);
                s->target=(SvTargetInfo){.revision=s->target.revision};
                applied.location_changed=true;
            }
            reset_map_redraw(s);
        }
        if(applied.result==SV_OK && s->status_effect_sequence!=before)
            applied.status_occurrence=s->status_effect_sequence;
        break;
    }
    case SV_CHANGE_HP:
        if (s->revision == UINT64_MAX || s->hud.revision == UINT64_MAX)
            applied.result = SV_EVENT_OVERFLOW;
        else applied.status = apply_hp(s, change->hp);
        break;
    case SV_CHANGE_MESSAGE: {
        applied.result = apply_message(s, &change->message);
        applied.message_occurrence = s->messages.count ? s->messages.revision : 0;
        /* Baseline c_message_add: leading 253 routes explicit chat. */
        applied.message_chat = change->message.length && change->message.bytes[0] == 253;
        /* Timed levitation is reported by the effect's system messages.
         * The character sheet columns only report intrinsic and item bonuses. */
        if (applied.result == SV_OK && !change->message.local) {
            const char *text = (const char *)change->message.bytes;
            if (!strncmp(text, "\377w", 2)) text += 2;
            if (!strcmp(text, "You feel light and your feet take off the ground."))
                s->timed_levitation = true;
            else if (!strcmp(text, "You are suddenly a lot heavier."))
                s->timed_levitation = false;
        }
        break;
    }
    case SV_CHANGE_KEY_REQUEST:
        if (change->request.kind == SV_REQUEST_ITEM) {
            size_t capacity = sizeof(s->item_requests) / sizeof(s->item_requests[0]);
            if (s->item_request_count == capacity || s->request_sequence == UINT64_MAX) {
                applied.result = SV_EVENT_OVERFLOW;
                break;
            }
            size_t tail = (s->item_request_head + s->item_request_count) % capacity;
            s->item_requests[tail] = change->request;
            s->item_requests[tail].pending = 1;
            s->item_requests[tail].sequence = ++s->request_sequence;
            ++s->item_request_count;
            break;
        }
        if (change->request.kind == SV_REQUEST_SPELL) {
            size_t capacity = sizeof(s->spell_requests) / sizeof(s->spell_requests[0]);
            if (s->spell_request_count == capacity || s->request_sequence == UINT64_MAX) {
                applied.result = SV_EVENT_OVERFLOW;
                break;
            }
            size_t tail = (s->spell_request_head + s->spell_request_count) % capacity;
            s->spell_requests[tail] = change->request;
            s->spell_requests[tail].pending = 1;
            s->spell_requests[tail].sequence = ++s->request_sequence;
            ++s->spell_request_count;
            break;
        }
        if (change->request.kind == SV_REQUEST_DIRECTION) {
            /* The request has no payload. Counting occurrences preserves
             * their order without occupying the generic request slot. */
            if (s->directions_pending == 32) applied.result = SV_EVENT_OVERFLOW;
            else ++s->directions_pending;
            break;
        }
        if (s->request.pending || s->request_sequence == UINT64_MAX) {
            applied.result = SV_EVENT_OVERFLOW; break;
        }
        s->request = change->request;
        s->request.sequence = ++s->request_sequence;
        s->request.pending = 1; s->request.aborted = 0;
        break;
    case SV_CHANGE_REQUEST_ABORT:
        /* Legacy request_pending belongs only to generic server requests.
         * Selectors share storage here, but have their own cancellation. */
        if (s->request.pending &&
            (s->request.kind == SV_REQUEST_KEY || s->request.kind == SV_REQUEST_AMOUNT ||
             s->request.kind == SV_REQUEST_NUMBER || s->request.kind == SV_REQUEST_STRING ||
             s->request.kind == SV_REQUEST_CONFIRM)) s->request.aborted = 1;
        break;
    case SV_CHANGE_TEMPORARY:
        switch(change->temporary.kind) {
        case SV_TEMP_ACCOUNT:
            s->temporary_data.account_available=true;
            s->temporary_data.account_flags=(int16_t)change->temporary.value;
            break;
        case SV_TEMP_PAGE:
            /* Legacy paging is an audio event. Its live recipient belongs to C050. */
            break;
        case SV_TEMP_TEXT: case SV_TEMP_WARNING:
        case SV_TEMP_MACRO_FAILURE: case SV_TEMP_OVERVIEW:
        case SV_TEMP_EXPORT: case SV_TEMP_GUIDE: {
            if(!memchr(change->temporary.text,0,sizeof(change->temporary.text))) {
                applied.result=SV_INVALID;break;
            }
            const char *text=change->temporary.text;
            if(change->temporary.kind==SV_TEMP_WARNING)text="Server warning received.";
            else if(change->temporary.kind==SV_TEMP_MACRO_FAILURE) {
                if(s->temporary_data.macro_failure_sequence==UINT64_MAX) {
                    applied.result=SV_EVENT_OVERFLOW;break;
                }
                text="The server reported a macro failure.";
            }
            if(text[0]) {
                SvMessage message={.length=strlen(text),.local=true};
                memcpy(message.bytes,text,message.length+1);
                applied.result=apply_message(s,&message);
                if(applied.result!=SV_OK)break;
                applied.message_occurrence=s->messages.revision;
            }
            if(change->temporary.kind==SV_TEMP_MACRO_FAILURE)
                ++s->temporary_data.macro_failure_sequence;
            break;
        }
        case SV_TEMP_STORE_OPEN:case SV_TEMP_STORE_CLOSE:case SV_TEMP_SELL:
        case SV_TEMP_STORE_ITEM:case SV_TEMP_STORE_ACTION:
            applied.result=apply_store(&s->store,&change->temporary);
            break;
        case SV_TEMP_DOCUMENT_OPEN:
            if(s->temporary.document_sequence==UINT64_MAX){applied.result=SV_EVENT_OVERFLOW;break;}
            ++s->temporary.document_sequence;
            s->temporary.document_open=true;
            sv_document_begin(&s->document,sv_map_rows(s->map));
            break;
        case SV_TEMP_DOCUMENT_LINE:
            if(s->temporary.document_open)
                sv_document_line(&s->document,change->temporary.document_total,change->temporary.value,
                    change->temporary.document_attr,change->temporary.text);
            break;
        case SV_TEMP_DOCUMENT_POSITION:
            if(s->temporary.document_open)sv_document_position(&s->document,change->temporary.value);
            break;
        default:break;
        }
        break;
    case SV_CHANGE_NOOP:
        if(change->batch_end) {
            reset_map_redraw(s);
            sv_items_boundary(s->items);
        }
        break;
    case SV_CHANGE_CONFIRM:
    case SV_CHANGE_PAUSE:
    case SV_CHANGE_FLUSH: break;
    case SV_CHANGE_SERVER_FLAGS:
        memcpy(s->controls.server_flags, change->server_flags, sizeof(change->server_flags));
        break;
    case SV_CHANGE_PING:
        if (change->ping.index < 60) {
            int rtt = change->ping.rtt_ms;
            SvPingTelemetry *telemetry = &s->ping;
            telemetry->samples[change->ping.index] = rtt;
            telemetry->latest_ms = rtt;
            if ((int64_t)rtt < (int64_t)telemetry->average_ms * 7 / 10) {
                telemetry->average_ms = rtt;
                telemetry->average_count = 1;
            }
            if ((int64_t)rtt <= (int64_t)telemetry->average_ms * 13 / 10 ||
                telemetry->average_count < 10) {
                if (telemetry->average_count == 600)
                    telemetry->average_ms = (int)(((int64_t)telemetry->average_ms * 599 + rtt) / 600);
                else {
                    telemetry->average_ms =
                        (int)(((int64_t)telemetry->average_ms * telemetry->average_count + rtt) /
                        (telemetry->average_count + 1));
                    ++telemetry->average_count;
                }
            }
        }
        break;
    default: applied.result = SV_INVALID; break;
    }
    return applied;
}

SvKeyRequest sv_session_request(const SvSession *s) { return s->request; }
bool sv_session_take_direction_request(SvSession *s)
{
    if (!s->directions_pending) return false;
    --s->directions_pending;
    return true;
}
SvControlState sv_session_controls(const SvSession *s) { return s->controls; }
void sv_session_ping_sent(SvSession *s)
{
    memmove(s->ping.samples + 1, s->ping.samples, 59 * sizeof(int));
    s->ping.samples[0] = -1;
}
SvPingTelemetry sv_session_ping(const SvSession *s) { return s->ping; }
SvResult sv_session_complete_request(SvSession *s, uint64_t sequence)
{
    if (!s->request.pending || s->request.sequence != sequence) return SV_STALE;
    s->request = (SvKeyRequest){0};
    return SV_OK;
}
SvServerRequest sv_session_item_request(const SvSession *s)
{
    return s && s->item_request_count ? s->item_requests[s->item_request_head] :
        (SvServerRequest){0};
}
SvResult sv_session_complete_item_request(SvSession *s, uint64_t sequence)
{
    if (!s || !s->item_request_count ||
        s->item_requests[s->item_request_head].sequence != sequence) return SV_STALE;
    size_t capacity = sizeof(s->item_requests) / sizeof(s->item_requests[0]);
    s->item_request_head = (s->item_request_head + 1) % capacity;
    --s->item_request_count;
    return SV_OK;
}
SvServerRequest sv_session_spell_request(const SvSession *s)
{
    return s && s->spell_request_count ? s->spell_requests[s->spell_request_head] :
        (SvServerRequest){0};
}
SvResult sv_session_complete_spell_request(SvSession *s, uint64_t sequence)
{
    if (!s || !s->spell_request_count ||
        s->spell_requests[s->spell_request_head].sequence != sequence) return SV_STALE;
    size_t capacity = sizeof(s->spell_requests) / sizeof(s->spell_requests[0]);
    s->spell_request_head = (s->spell_request_head + 1) % capacity;
    --s->spell_request_count;
    return SV_OK;
}
SvResult sv_session_consume_request_abort(SvSession *s, uint64_t sequence)
{
    if (!s->request.pending || s->request.sequence != sequence) return SV_STALE;
    s->request.aborted = 0;
    return SV_OK;
}
SvTemporarySurfaces sv_session_temporary(const SvSession *s)
{
    if(!s)return (SvTemporarySurfaces){0};
    SvTemporarySurfaces surfaces=s->temporary;
    surfaces.store_open=s->store.open;
    surfaces.store_sequence=s->store.sequence;
    surfaces.sell_pending=s->store.sell_pending;
    if(s->store.open)snprintf(surfaces.store_text,sizeof(surfaces.store_text),
        "%s / %s",s->store.name,s->store.owner);
    return surfaces;
}
SvResult sv_session_close_temporary(SvSession *s,uint64_t sequence,bool document)
{
    if(!s)return SV_CLOSED;
    if(document) {
        if(!s->temporary.document_open||s->temporary.document_sequence!=sequence)return SV_STALE;
        s->temporary.document_open=false;
        s->document=(SvDocument){0};
    } else {
        if(!s->store.open||s->store.sequence!=sequence)return SV_STALE;
        if(s->store.revision==UINT64_MAX)return SV_EVENT_OVERFLOW;
        reset_store(&s->store);
        ++s->store.revision;
    }
    return SV_OK;
}
SvResult sv_session_decline_sell(SvSession *s,uint64_t sequence)
{
    if(!s||!s->store.open||!s->store.sell_pending||s->store.sequence!=sequence)return SV_STALE;
    if(s->store.revision==UINT64_MAX)return SV_EVENT_OVERFLOW;
    s->store.sell_pending=false;
    s->store.offer=0;
    ++s->store.revision;
    return SV_OK;
}
