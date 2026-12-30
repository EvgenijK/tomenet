#ifndef SV_MAP_ROUTE_H
#define SV_MAP_ROUTE_H

#include "protocol/visuals.h"
#include "session/map.h"

typedef struct {
    bool text_glyphs[128];
    struct {
        uint32_t glyph;
        bool needs_levitation, run_floor;
    } glyphs[512];
    struct {
        uint32_t glyph;
        bool needs_rock_colour;
    } run_walls[32];
    size_t count, run_wall_count;
} SvMapRouteTiles;

typedef struct { int x, y; } SvMapRouteCell;
typedef enum { SV_MAP_ROUTE_WALK, SV_MAP_ROUTE_RUN, SV_MAP_ROUTE_RUN_OPEN } SvMapRouteMode;
typedef struct {
    SvMapRouteCell next, end;
    SvMapRouteMode mode;
} SvMapRouteStep;

void sv_map_route_tiles(SvMapRouteTiles *, const SvVisualDefinitions *);
bool sv_map_route_next(const SvMap *, const SvMapRouteTiles *, bool levitating, SvMapRouteCell from,
                       SvMapRouteCell goal, bool allow_run, unsigned brake_cells, SvMapRouteStep *);

#endif
