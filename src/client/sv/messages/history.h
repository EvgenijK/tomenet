#ifndef SV_MESSAGE_HISTORY_H
#define SV_MESSAGE_HISTORY_H
#include "session/session.h"
#include <stdbool.h>
/* The four independently bounded baseline rings. Ages are newest-first. */
#define SV_HISTORY_SLOTS 8192
#define SV_MESSAGE_HISTORY_BYTES 262143
#define SV_HISTORY_QUERY 79
#define SV_HISTORY_PAGE_MAX 128
typedef enum { SV_MESSAGES_ALL, SV_MESSAGES_CHAT, SV_MESSAGES_NO_CHAT,
               SV_MESSAGES_IMPORTANT, SV_MESSAGES_KIND_COUNT } SvMessageKind;
typedef struct SvMessageHistory SvMessageHistory;
typedef struct {
    uint64_t id, text_identity, generation;
    SvMessage message;
} SvHistoryMessage;
SvMessageHistory *sv_message_history_create(void);
void sv_message_history_destroy(SvMessageHistory *);
/* One already-accepted occurrence. No effects, deduplication of occurrences,
 * session reset, wire-specific policy or file writes happen in this module.
 * c_msg_print routing prefixes are classified here; lone255 is not recalled. */
SvResult sv_message_history_append(SvMessageHistory *,uint64_t generation,const SvMessage *);
uint64_t sv_message_history_revision(const SvMessageHistory *);
size_t sv_message_history_count(const SvMessageHistory *,SvMessageKind);
SvResult sv_message_history_read(const SvMessageHistory *,SvMessageKind,size_t age,SvHistoryMessage *);

typedef enum { SV_RECALL_QUERY_NONE, SV_RECALL_FIND, SV_RECALL_MARK,
               SV_RECALL_REGEX } SvRecallQuery;
typedef enum { SV_RECALL_OLDER_LINE, SV_RECALL_NEWER_LINE, SV_RECALL_OLDER_TEN,
               SV_RECALL_NEWER_TEN, SV_RECALL_OLDER_PAGE, SV_RECALL_NEWER_PAGE,
               SV_RECALL_OLDEST, SV_RECALL_NEWEST, SV_RECALL_LEFT, SV_RECALL_RIGHT } SvRecallNavigation;
typedef enum { SV_RECALL_CHILD_NONE, SV_RECALL_CHILD_CHAT, SV_RECALL_CHILD_EXPORT,
               SV_RECALL_CHILD_COPY, SV_RECALL_CHILD_CAPTURE, SV_RECALL_CHILD_GOTO } SvRecallChild;
typedef struct {
    bool open, regex, bell, evicted, following;
    SvMessageKind kind;
    uint64_t generation, epoch, revision, anchor;
    size_t position, count, row_count, page_lines, horizontal;
    SvRecallQuery query;
    SvRecallChild child;
    char finder[SV_HISTORY_QUERY+1], mark[SV_HISTORY_QUERY+1], error[128];
    /* Derived indices rebuilt on history changes. Each row starts at an
     * occurrence offset below SV_HISTORY_SLOTS. */
    size_t ages[SV_HISTORY_SLOTS];
    uint16_t row_starts[SV_HISTORY_SLOTS];
} SvRecall;
typedef struct {
    SvHistoryMessage occurrence;
    size_t repetitions;
    bool highlighted;
    unsigned char initial_color; /* Colour active before horizontal offset. */
    /* Owner-filtered, horizontally offset raw display bytes. If highlighted,
     * baseline colour pairs are stripped and the renderer uses selector ink. */
    char text[SV_MESSAGE_BYTES];
} SvRecallRow;
SvResult sv_recall_open(SvRecall *,const SvMessageHistory *,SvMessageKind,
                        uint64_t generation,size_t page_lines);
void sv_recall_close(SvRecall *);
SvResult sv_recall_sync(SvRecall *,const SvMessageHistory *);
/* Sync and count owner-visible retained occurrences newer than after_id.
 * Counts precede display bundling and do not depend on the current page/query.
 * Closed/unavailable readers return zero; navigation follows normal sync rules. */
size_t sv_recall_count_since(SvRecall *,const SvMessageHistory *,uint64_t after_id);
SvResult sv_recall_navigate(SvRecall *,const SvMessageHistory *,SvRecallNavigation);
SvResult sv_recall_goto(SvRecall *,const SvMessageHistory *,size_t age);
SvResult sv_recall_set_page_lines(SvRecall *,const SvMessageHistory *,size_t lines);
size_t sv_recall_scroll_span(const SvRecall *);
size_t sv_recall_scroll_row(const SvRecall *);
SvResult sv_recall_scroll_to(SvRecall *,const SvMessageHistory *,size_t row);
/* Key is a semantic baseline byte after physical-key processing. */
SvResult sv_recall_key(SvRecall *,const SvMessageHistory *,unsigned char key);
SvResult sv_recall_query_begin(SvRecall *,SvRecallQuery);
const char *sv_recall_query_default(const SvRecall *);
SvResult sv_recall_query_submit(SvRecall *,const SvMessageHistory *,uint64_t epoch,const char *);
void sv_recall_query_cancel(SvRecall *);
/* Copies at most capacity rows, in newest-to-oldest order from the anchor.
 * Readers never acknowledge effects or retain unbounded snapshots. */
size_t sv_recall_rows(SvRecall *,const SvMessageHistory *,SvRecallRow *,size_t capacity);
#endif
