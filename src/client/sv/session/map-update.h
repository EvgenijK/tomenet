#ifndef SV_SESSION_MAP_UPDATE_H
#define SV_SESSION_MAP_UPDATE_H
#include "session/map.h"
#define SV_MAP_WIRE_COLUMNS 80
#define SV_MAP_AUX_CAPACITY 32
/* Complete decoded display input. Coordinates retain the protocol's signed
 * display-space values; the session translates the main-map region once.
 * Direct inputs have a separate destination, never persistent map cells. */
typedef struct {
    SvMapVisual foreground, terrain;
    bool self;
} SvMapUpdateCell;
typedef struct {
    int x, y;
    unsigned count;
    bool row, direct, two_mask;
    /* Confirmed legacy status-row raster cleanup has no native HUD action. */
    bool legacy_status_clear;
    uint32_t solid_glyph;
    uint64_t generation, sequence;
    SvMapUpdateCell cells[SV_MAP_WIRE_COLUMNS];
} SvMapUpdate;
#endif
