#include "input/map-route.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"

/* Nominally walkable features. The server confirms every actual step. */
static const unsigned walk_features[] = {
    FEAT_FLOOR, FEAT_FLOOR_SPAL, FEAT_FLOOR_CLOUD, FEAT_FLOOR_PERMANENT,
    133, /* Off-grid floor */
    FEAT_INN, FEAT_ALPHA, FEAT_MARKER, FEAT_PROTECT, FEAT_XPROTECT,
    FEAT_SICKBAY_AREA, FEAT_BARRED_FLOOR,
    FEAT_CROP, FEAT_LOOSE_DIRT, FEAT_SNOW, FEAT_DIRT, FEAT_GRASS, FEAT_SAND,
    FEAT_ASH, FEAT_VOLCANIC, FEAT_FLOWER,
    200, 201, /* Cobblestone road and cobblestone with outlet */
    FEAT_ROCKY, FEAT_MUD, FEAT_NETHER_MIST,
    FEAT_OPEN, FEAT_BROKEN, FEAT_HOME_OPEN, FEAT_UNSEALED_DOOR,
    FEAT_LESS, FEAT_MORE, FEAT_CYCLIC_LESS, FEAT_CYCLIC_MORE, FEAT_WAY_LESS, FEAT_WAY_MORE,
    FEAT_QUEST_ENTER, FEAT_QUEST_EXIT, FEAT_QUEST_DOWN, FEAT_QUEST_UP,
    FEAT_SHAFT_DOWN, FEAT_SHAFT_UP, FEAT_BEACON,
    12 /* Town exit */
};

static bool water_feature(unsigned feature)
{
    return (feat_is_water(feature) && feature != FEAT_GLIT_WATER) || feature == FEAT_PUDDLE;
}

static bool walk_feature(unsigned feature)
{
    if (water_feature(feature) || feat_is_lava(feature)) return true;
    for (size_t i = 0; i < sizeof(walk_features) / sizeof(*walk_features); ++i)
        if (walk_features[i] == feature) return true;
    return false;
}

static bool flight_feature(unsigned feature)
{
    switch (feature) {
    case FEAT_DARK_PIT: case FEAT_RIFT: case FEAT_TREE: case FEAT_DEAD_TREE:
    case FEAT_BUSH: case FEAT_RUBBLE:
    case 206: /* Permanent rubble */
        return true;
    default:
        return false;
    }
}

static bool run_floor_feature(unsigned feature)
{
    switch (feature) {
    case FEAT_FLOOR: case FEAT_FLOOR_SPAL: case FEAT_FLOOR_CLOUD: case FEAT_FLOOR_PERMANENT:
    case 133: /* Off-grid floor */
    case FEAT_INN: case FEAT_ALPHA: case FEAT_MARKER: case FEAT_PROTECT: case FEAT_XPROTECT:
    case FEAT_SICKBAY_AREA: case FEAT_BARRED_FLOOR:
    case FEAT_SNOW: case FEAT_DIRT: case FEAT_GRASS: case FEAT_SAND: case FEAT_ASH:
    case FEAT_VOLCANIC: case FEAT_ROCKY: case FEAT_NETHER_MIST:
    case 200: case 201: /* Cobblestone road */
        return true;
    default:
        return false;
    }
}

static bool run_wall_feature(unsigned feature)
{
    if (feature >= FEAT_WALL_EXTRA && feature <= FEAT_PERM_SOLID) return true;
    switch (feature) {
    case FEAT_WALL_HOUSE: case FEAT_WALL_HOUSEUPPER: case FEAT_PERM_FILL: case FEAT_PERM_SPIRIT:
    case FEAT_QUEST1: case FEAT_QUEST2: case FEAT_QUEST3: case FEAT_QUEST4:
    case FEAT_PERM_EXTRA_BOUND: case FEAT_PERM_EXTRA_BOUND_SPEC_EXTCOL:
    case FEAT_PERM_EXTRA_BOUND_SPEC_ANICOL:
    case 125: /* Marble wall */
        return true;
    default:
        return false;
    }
}

static bool run_wall_visual(unsigned feature)
{
    return run_wall_feature(feature) || feature == FEAT_ILLUS_WALL || feature == 227; /* Arcade wall */
}

static bool shared_with_non_terrain(uint32_t glyph, const SvVisualDefinitions *visuals)
{
    if (!visuals) return false;
    for (unsigned i = 0; i < sizeof(visuals->unknown) / sizeof(*visuals->unknown); ++i)
        if (visuals->unknown[i].character == glyph) return true;
    for (unsigned i = 0; i < sizeof(visuals->kinds) / sizeof(*visuals->kinds); ++i)
        if (visuals->kinds[i].character == glyph || visuals->monsters[i].character == glyph) return true;
    return false;
}

static bool shared_with_obstacle(uint32_t glyph, unsigned feature, bool flight,
                                 const SvVisualDefinitions *visuals)
{
    for (unsigned i = 0; i < sizeof(visuals->features) / sizeof(*visuals->features); ++i) {
        if (visuals->features[i].character != glyph || walk_feature(i) ||
            (flight && flight_feature(i))) continue;
        /* Standard tilesets share water glyphs with fountains and boundaries. */
        if ((i == FEAT_DECO_WATER || i == FEAT_GLIT_WATER) &&
            (water_feature(feature) || feature == FEAT_MUD)) continue;
        /* The standard deep-lava glyph is also used for decorative lava. */
        if (i == 218 && feat_is_lava(feature)) continue;
        return true;
    }
    return false;
}

static bool exclusively_features(uint32_t glyph, const SvVisualDefinitions *visuals,
                                 bool (*matches)(unsigned))
{
    for (unsigned i = 0; i < sizeof(visuals->features) / sizeof(*visuals->features); ++i)
        if (visuals->features[i].character == glyph && !matches(i)) return false;
    return true;
}

void sv_map_route_tiles(SvMapRouteTiles *tiles, const SvVisualDefinitions *visuals)
{
    tiles->count = 0;
    tiles->run_wall_count = 0;
    memset(tiles->text_glyphs, 0, sizeof(tiles->text_glyphs));
    for (const char *glyph = ".'<>~^#*:"; *glyph; ++glyph)
        tiles->text_glyphs[(unsigned char)*glyph] = !shared_with_non_terrain(*glyph, visuals);
    if (!visuals) return;
    if (shared_with_obstacle('.', FEAT_FLOOR, false, visuals)) tiles->text_glyphs['.'] = false;
    if (shared_with_obstacle('\'', FEAT_OPEN, false, visuals)) tiles->text_glyphs['\''] = false;
    for (unsigned i = 0; i < sizeof(visuals->features) / sizeof(*visuals->features); ++i) {
        uint32_t glyph = visuals->features[i].character;
        /* Printable glyphs use the text terrain colours below. */
        if (!glyph || glyph == 2 || (glyph >= 32 && glyph <= 127)) continue;
        if (shared_with_non_terrain(glyph, visuals)) continue;
        if (run_wall_feature(i) && tiles->run_wall_count < sizeof(tiles->run_walls) / sizeof(*tiles->run_walls) &&
            exclusively_features(glyph, visuals, run_wall_visual)) {
            tiles->run_walls[tiles->run_wall_count].glyph = glyph;
            tiles->run_walls[tiles->run_wall_count++].needs_rock_colour =
                visuals->features[FEAT_ILLUS_WALL].character == glyph;
        }
        bool flight = flight_feature(i);
        if ((!flight && !walk_feature(i)) || shared_with_obstacle(glyph, i, flight, visuals)) continue;
        tiles->glyphs[tiles->count].glyph = glyph;
        tiles->glyphs[tiles->count].needs_levitation = flight;
        tiles->glyphs[tiles->count++].run_floor = run_floor_feature(i) &&
            exclusively_features(glyph, visuals, run_floor_feature);
    }
}

static unsigned base_colour(unsigned colour)
{
#ifdef TERMA_OFFSET
    if (colour >= TERMA_OFFSET && colour < TERMA_OFFSET + BASE_PALETTE_SIZE)
        colour -= TERMA_OFFSET;
#endif
    return colour;
}

static bool text_passable(const SvMapVisual *ground, bool levitating)
{
    unsigned colour = base_colour(ground->attribute);
    switch (ground->glyph) {
    case '<': case '>':
        return true;
    case '~':
#ifdef TERM_ANIM_WATER_EAST
        if (colour >= TERM_ANIM_WATER_EAST && colour <= TERM_ANIM_WATER_SOUTH) return true;
#endif
#ifdef TERM_ANIM_LAVA_EAST
        if (colour >= TERM_ANIM_LAVA_EAST && colour <= TERM_ANIM_LAVA_SOUTH) return true;
#endif
        return colour == TERM_BLUE || colour == TERM_L_BLUE || colour == TERM_UMBER ||
            colour == TERM_RED || colour == TERM_L_RED || colour == TERM_YELLOW || colour == TERM_ORANGE ||
            (levitating && colour == TERM_L_DARK); /* Rift */
    case '^':
        return levitating && colour == TERM_L_DARK; /* Dark pit */
    case '#':
        return levitating && (colour == TERM_GREEN || colour == TERM_L_GREEN); /* Tree */
    case '*':
        return levitating && (colour == TERM_SLATE || colour == TERM_L_DARK ||
            colour == TERM_GREEN || colour == TERM_L_GREEN); /* Dead tree or bush */
    case ':':
        return levitating && (colour == TERM_SLATE || colour == TERM_L_DARK); /* Rubble */
    case '.':
        if (colour == TERM_VIOLET || colour == TERM_RED || colour == TERM_L_RED) return true;
        /* fall through */
    case '\'':
        switch (colour) {
        case TERM_WHITE: case TERM_SLATE: case TERM_GREEN: case TERM_UMBER:
        case TERM_L_DARK: case TERM_L_WHITE: case TERM_YELLOW: case TERM_L_GREEN:
        case TERM_L_UMBER:
#ifdef TERM_LAMP
        case TERM_LAMP: case TERM_LAMP_DARK:
#endif
            return true;
        default:
            return false;
        }
    default:
        return false;
    }
}

static const SvMapVisual *unoccupied_ground(const SvMapCell *cell)
{
    if (!cell || !cell->foreground.present || cell->foreground.solid) return NULL;
    const SvMapVisual *ground = cell->terrain.present ? &cell->terrain : &cell->foreground;
    return !ground->solid && ground->glyph == cell->foreground.glyph ? ground : NULL;
}

static bool passable(const SvMapRouteTiles *tiles, const SvMapCell *cell, bool levitating)
{
    const SvMapVisual *ground = unoccupied_ground(cell);
    if (!ground) return false;
    if (ground->glyph >= 32 && ground->glyph <= 127)
        return tiles->text_glyphs[ground->glyph] && text_passable(ground, levitating);
    for (size_t i = 0; i < tiles->count; ++i)
        if (tiles->glyphs[i].glyph == ground->glyph)
            return levitating || !tiles->glyphs[i].needs_levitation;
    return false;
}

/* CS_SHOP uses the sign from st_info even in graphics mode. A '+' may
 * also be a closed door. Only attempt the explicitly requested last step,
 * never plan a shortcut through a building or send a door command. */
static bool shop_goal(const SvMapCell *cell)
{
    const SvMapVisual *ground = unoccupied_ground(cell);
    return ground && ((ground->glyph >= '1' && ground->glyph <= '9') || ground->glyph == '+');
}

typedef enum { RUN_UNKNOWN, RUN_FLOOR, RUN_WALL } RunTerrain;

static RunTerrain run_terrain(const SvMap *map, const SvMapRouteTiles *tiles, int x, int y)
{
    const SvMapVisual *ground = unoccupied_ground(sv_map_cell(map, x, y));
    if (!ground) return RUN_UNKNOWN;
    unsigned colour = base_colour(ground->attribute);
    bool rock_colour = colour == TERM_SLATE || colour == TERM_L_WHITE;
    if (ground->glyph == '#' && tiles->text_glyphs['#'] && rock_colour) return RUN_WALL;
    if (ground->glyph == '.' && tiles->text_glyphs['.'] &&
        colour != TERM_RED && colour != TERM_L_RED && text_passable(ground, false))
        return RUN_FLOOR;
    for (size_t i = 0; i < tiles->run_wall_count; ++i)
        if (tiles->run_walls[i].glyph == ground->glyph && colour != TERM_ORANGE &&
            (!tiles->run_walls[i].needs_rock_colour || rock_colour)) return RUN_WALL;
    for (size_t i = 0; i < tiles->count; ++i)
        if (tiles->glyphs[i].glyph == ground->glyph && tiles->glyphs[i].run_floor) return RUN_FLOOR;
    return RUN_UNKNOWN;
}

static void run_segment(const SvMap *map, const SvMapRouteTiles *tiles, SvMapRouteCell from,
                        uint16_t distance[SV_MAP_BIG_ROWS][SV_MAP_COLUMNS], SvMapRouteStep *step)
{
    /* A cardinal corridor can turn. Follow only corridors bounded by known
     * walls through their end, or ending where all three forward cells open.
     * A cardinal run started in open area stays straight up to a known wall. */
    int dx = step->next.x - from.x, dy = step->next.y - from.y;
    if (dx && dy) return;
    bool corridor = false;
    RunTerrain left[2], right[2];
    for (int i = 0; i < 2; ++i) {
        int x = step->next.x + i*dx, y = step->next.y + i*dy;
        left[i] = run_terrain(map, tiles, x-dy, y+dx);
        right[i] = run_terrain(map, tiles, x+dy, y-dx);
    }
    if (left[0] == RUN_WALL && left[1] == RUN_WALL &&
        right[0] == RUN_WALL && right[1] == RUN_WALL) corridor = true;
    else if ((left[0] != RUN_FLOOR || left[1] != RUN_FLOOR) &&
        (right[0] != RUN_FLOOR || right[1] != RUN_FLOOR)) return;

    SvMapRouteCell cell = step->next;
    unsigned layer = distance[cell.y][cell.x];
    for (unsigned length = 1; run_terrain(map, tiles, cell.x, cell.y) == RUN_FLOOR; ++length) {
        int x = cell.x + dx, y = cell.y + dy;
        RunTerrain forward = run_terrain(map, tiles, x, y);
        bool end = forward == RUN_WALL;
        if (corridor) {
            RunTerrain l = run_terrain(map, tiles, x-dy, y+dx);
            RunTerrain r = run_terrain(map, tiles, x+dy, y-dx);
            if (l == RUN_FLOOR && r == RUN_FLOOR && forward == RUN_FLOOR) end = true;
            else if (l != RUN_WALL || r != RUN_WALL) return;
        }
        if (end) {
            if (length >= 3) {
                step->end = cell;
                step->mode = SV_MAP_ROUTE_RUN;
            }
            return;
        }
        if (forward != RUN_FLOOR || layer <= 1 || distance[y][x] != layer - 1) return;
        cell = (SvMapRouteCell){x, y};
        --layer;
    }
}

static bool open_at(const SvMap *map, const SvMapRouteTiles *tiles, SvMapRouteCell from,
                    SvMapRouteCell cell)
{
    /* A run initialized with both sides open keeps its direction. Leave
     * room around the planned line for the server's own running checks. */
    static const SvMapRouteCell neighbours[] = {{0,0}, {-1,0}, {1,0}, {0,-1}, {0,1}};
    for (size_t i = 0; i < sizeof(neighbours) / sizeof(*neighbours); ++i) {
        int x = cell.x + neighbours[i].x, y = cell.y + neighbours[i].y;
        if (x == from.x && y == from.y) continue;
        if (run_terrain(map, tiles, x, y) != RUN_FLOOR) return false;
    }
    return true;
}

static void run_open_segment(const SvMap *map, const SvMapRouteTiles *tiles, SvMapRouteCell from,
                             uint16_t distance[SV_MAP_BIG_ROWS][SV_MAP_COLUMNS], unsigned brake_cells,
                             SvMapRouteStep *step)
{
    int dx = step->next.x - from.x, dy = step->next.y - from.y;
    SvMapRouteCell cell = step->next;
    unsigned length = 0, layer = distance[cell.y][cell.x];
    while (open_at(map, tiles, from, cell) && distance[cell.y][cell.x] == layer) {
        ++length;
        if (layer == 1) break;
        --layer;
        cell.x += dx;
        cell.y += dy;
    }
    if (length < brake_cells + 3) return;
    /* The stop command can arrive several steps later. Start braking while
     * the rest of the known straight segment is still available. */
    int until_brake = (int)(length - brake_cells);
    step->end = (SvMapRouteCell){from.x + dx*until_brake, from.y + dy*until_brake};
    step->mode = SV_MAP_ROUTE_RUN_OPEN;
}

static int distance_squared(SvMapRouteCell a, SvMapRouteCell b)
{
    int dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy;
}

bool sv_map_route_next(const SvMap *map, const SvMapRouteTiles *tiles, bool levitating, SvMapRouteCell from,
                       SvMapRouteCell goal, bool allow_run, unsigned brake_cells, SvMapRouteStep *step)
{
    const SvMapCell *destination = sv_map_cell(map, goal.x, goal.y);
    if ((from.x == goal.x && from.y == goal.y) || !sv_map_cell(map, from.x, from.y) ||
        (!passable(tiles, destination, levitating) && !shop_goal(destination)))
        return false;

    /* Walk the map backwards from the goal. Finish the shortest layer so
     * equal-length routes can favour a step toward the destination. */
    static const SvMapRouteCell deltas[] = {
        {0,-1}, {-1,0}, {1,0}, {0,1}, {-1,-1}, {1,-1}, {-1,1}, {1,1}
    };
    uint16_t distance[SV_MAP_BIG_ROWS][SV_MAP_COLUMNS] = {{0}};
    SvMapRouteCell queue[SV_MAP_COLUMNS * SV_MAP_BIG_ROWS] = {goal};
    size_t tail = 1, shortest_layer = 0;
    int nearest_goal = 0;
    distance[goal.y][goal.x] = 1;
    for (size_t head = 0; head < tail; ++head) {
        SvMapRouteCell current = queue[head];
        unsigned layer = distance[current.y][current.x];
        if (shortest_layer && layer > shortest_layer) break;
        if (distance_squared(current, from) <= 2) {
            int goal_distance = distance_squared(current, goal);
            if (!shortest_layer || goal_distance < nearest_goal) {
                shortest_layer = layer;
                nearest_goal = goal_distance;
                *step = (SvMapRouteStep){.next = current, .end = current};
            }
            continue;
        }
        if (shortest_layer) continue;
        for (size_t d = 0; d < sizeof(deltas) / sizeof(*deltas); ++d) {
            int x = current.x + deltas[d].x, y = current.y + deltas[d].y;
            const SvMapCell *cell = sv_map_cell(map, x, y);
            if (!cell || distance[y][x] || !passable(tiles, cell, levitating)) continue;
            distance[y][x] = layer + 1;
            queue[tail++] = (SvMapRouteCell){x, y};
        }
    }
    if (!shortest_layer) return false;
    if (allow_run) {
        run_segment(map, tiles, from, distance, step);
        if (step->mode == SV_MAP_ROUTE_WALK && brake_cells)
            run_open_segment(map, tiles, from, distance, brake_cells, step);
    }
    return true;
}
