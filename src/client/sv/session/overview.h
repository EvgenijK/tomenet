#ifndef SV_SESSION_OVERVIEW_H
#define SV_SESSION_OVERVIEW_H
#include "result.h"
#include "session/map-update.h"
#define SV_OVERVIEW_COLUMNS 80
#define SV_OVERVIEW_NORMAL_ROWS 24
#define SV_OVERVIEW_BIG_ROWS 46
typedef struct {
    int x, y, y_offset;
    uint32_t glyph;
    unsigned char attribute;
    bool received, available;
} SvOverviewMarker;
typedef enum { SV_OVERVIEW_ROW, SV_OVERVIEW_MARKER, SV_OVERVIEW_TRAILER } SvOverviewUpdateKind;
typedef struct {
    SvOverviewUpdateKind kind;
    int row;
    bool two_mask;
    uint32_t solid_glyph;
    SvOverviewMarker marker;
    SvMapUpdateCell cells[SV_OVERVIEW_COLUMNS];
} SvOverviewUpdate;
typedef struct {
    uint64_t generation, revision, marker_revision;
    bool open, receiving, ready, world;
    unsigned requested_mode, rows, received_rows;
    SvOverviewMarker marker;
} SvOverviewView;
typedef struct SvOverview SvOverview;
/* One in-flight reply. The interaction owner retains at most one unsent action.
 * Its output preflight calls can_request, queues MAP, then request_sent without
 * allocation or another fallible operation. Cells are borrowed until mutation. */
SvOverview *sv_overview_create(uint64_t generation);
void sv_overview_destroy(SvOverview *);
const SvOverviewView *sv_overview_view(const SvOverview *);
const SvMapCell *sv_overview_cell(const SvOverview *, int x, int y);
SvResult sv_overview_can_request(const SvOverview *, uint64_t generation);
void sv_overview_request_sent(SvOverview *, uint64_t generation,
    unsigned mode, bool world, int wire_rows);
/* Surface closure retains the strict row boundary of an in-flight response. */
void sv_overview_close(SvOverview *, uint64_t generation);
SvResult sv_overview_apply(SvOverview *, uint64_t generation, const SvOverviewUpdate *);
#endif
