#include "messages/history.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    size_t offset;
    uint64_t id, text_identity, generation, sequence;
    bool local;
} HistorySlot;
typedef struct {
    HistorySlot slots[SV_HISTORY_SLOTS];
    unsigned char bytes[SV_MESSAGE_HISTORY_BYTES];
    size_t first, next, head, tail;
} HistoryRing;
struct SvMessageHistory {
    HistoryRing rings[SV_MESSAGES_KIND_COUNT];
    uint64_t revision;
};
SvMessageHistory *sv_message_history_create(void) { return calloc(1,sizeof(SvMessageHistory)); }
void sv_message_history_destroy(SvMessageHistory *history) { free(history); }
static size_t count(const HistoryRing *ring)
{
    return (ring->next+SV_HISTORY_SLOTS-ring->first)%SV_HISTORY_SLOTS;
}
size_t sv_message_history_count(const SvMessageHistory *history,SvMessageKind kind)
{
    return history && (unsigned)kind<SV_MESSAGES_KIND_COUNT?count(&history->rings[kind]):0;
}
uint64_t sv_message_history_revision(const SvMessageHistory *history)
{
    return history?history->revision:0;
}
/* SV-local baseline c_message_add storage algorithm. Pointer reuse saves text
 * bytes but still appends an independent occurrence slot. Rings never pin data
 * for readers; those copy a bounded row or retain an occurrence identity. */
static void append(HistoryRing *ring,const unsigned char *bytes,size_t length,
                   uint64_t id,uint64_t generation,uint64_t sequence,bool local)
{
    size_t offset=0;uint64_t text_identity=id;bool reused=false;
    size_t inspect=count(ring)/4;
    if(inspect>SV_HISTORY_SLOTS/32)inspect=SV_HISTORY_SLOTS/32;
    size_t at=ring->next;
    while(inspect--) {
        at=(at+SV_HISTORY_SLOTS-1)%SV_HISTORY_SLOTS;
        if(at==ring->first)break;
        const HistorySlot *slot=&ring->slots[at];
        size_t distance=(ring->head+SV_MESSAGE_HISTORY_BYTES-slot->offset)%SV_MESSAGE_HISTORY_BYTES;
        if(distance>SV_MESSAGE_HISTORY_BYTES/2)continue;
        if(!strcmp((const char *)ring->bytes+slot->offset,(const char *)bytes)) {
            offset=slot->offset;text_identity=slot->text_identity;reused=true;break;
        }
    }
    if(!reused) {
        if(ring->head+length+1>=SV_MESSAGE_HISTORY_BYTES) {
            for(size_t i=ring->first;i!=ring->next;i=(i+1)%SV_HISTORY_SLOTS)
                if(ring->slots[i].offset>=ring->head)ring->first=(i+1)%SV_HISTORY_SLOTS;
            if(ring->tail>=ring->head)ring->tail=0;
            ring->head=0;
        }
        if(ring->head+length+1>ring->tail) {
            ring->tail=ring->head+length+1;
            while(ring->tail<SV_MESSAGE_HISTORY_BYTES && ring->bytes[ring->tail-1])++ring->tail;
            for(size_t i=ring->first;i!=ring->next;i=(i+1)%SV_HISTORY_SLOTS)
                if(ring->slots[i].offset>=ring->head&&ring->slots[i].offset<ring->tail)
                    ring->first=(i+1)%SV_HISTORY_SLOTS;
        }
        offset=ring->head;
        memcpy(ring->bytes+offset,bytes,length+1);
        ring->head+=length+1;
    }
    size_t index=ring->next;
    ring->next=(ring->next+1)%SV_HISTORY_SLOTS;
    if(ring->next==ring->first)ring->first=(ring->first+1)%SV_HISTORY_SLOTS;
    ring->slots[index]=(HistorySlot){offset,id,text_identity,generation,sequence,local};
}
SvResult sv_message_history_append(SvMessageHistory *history,uint64_t generation,const SvMessage *message)
{
    if(!history||!message||message->length>=SV_MESSAGE_BYTES||
       message->bytes[message->length]||memchr(message->bytes,0,message->length))return SV_INVALID;
    if(message->length==1&&message->bytes[0]==255)return SV_OK;
    if(history->revision==UINT64_MAX)return SV_EVENT_OVERFLOW;
    uint64_t id=++history->revision;
    const unsigned char *text=message->bytes;size_t length=message->length;
    if(length>=2&&text[0]==255&&text[1]==255){text+=2;length-=2;}
    bool chat=length&&text[0]==253,both=length&&text[0]==252;
    if(both){++text;--length;}
    if(length&&text[0]==253){++text;--length;}
    append(&history->rings[SV_MESSAGES_ALL],text,length,id,generation,message->sequence,message->local);
    bool important=length&&text[0]==254;
    if(important){++text;--length;}
    if(chat||both)append(&history->rings[SV_MESSAGES_CHAT],text,length,id,generation,message->sequence,message->local);
    if(!chat)append(&history->rings[SV_MESSAGES_NO_CHAT],text,length,id,generation,message->sequence,message->local);
    if(chat||both||important)append(&history->rings[SV_MESSAGES_IMPORTANT],text,length,id,generation,message->sequence,message->local);
    return SV_OK;
}
SvResult sv_message_history_read(const SvMessageHistory *history,SvMessageKind kind,size_t age,SvHistoryMessage *out)
{
    if(!history||!out||(unsigned)kind>=SV_MESSAGES_KIND_COUNT)return SV_INVALID;
    const HistoryRing *ring=&history->rings[kind];
    if(age>=count(ring))return SV_WAITING;
    const HistorySlot *slot=&ring->slots[(ring->next+SV_HISTORY_SLOTS-age-1)%SV_HISTORY_SLOTS];
    *out=(SvHistoryMessage){.id=slot->id,.text_identity=slot->text_identity,.generation=slot->generation};
    out->message.sequence=slot->sequence;
    out->message.local=slot->local;
    out->message.length=strlen((const char *)ring->bytes+slot->offset);
    memcpy(out->message.bytes,ring->bytes+slot->offset,out->message.length+1);
    return SV_OK;
}
