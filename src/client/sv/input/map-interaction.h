#ifndef SV_MAP_INTERACTION_H
#define SV_MAP_INTERACTION_H
#include <stdbool.h>
#include <stdint.h>
#include "result.h"
#include "session/overview.h"
#include "session/status-state.h"
#include "protocol/protocol.h"
#include "input/keymap.h"
typedef enum {
    SV_MAP_OPEN_LOCAL, SV_MAP_OPEN_WORLD, SV_MAP_LOCATE, SV_MAP_CLOSE,
    SV_MAP_ESCAPE, SV_MAP_RECENTER, SV_MAP_SELECT_TOGGLE, SV_MAP_DIRECTION,
    SV_MAP_SELECT_CELL
} SvMapAction;
/* DIRECTION uses x=keypad direction (1..9), y=0; SELECT_CELL uses wire x/y. */
typedef struct {
    uint64_t generation, revision, epoch;
    uint64_t input_discard_sequence; /* Invalid locate key: unconditional keyboard-tail boundary. */
    bool overview, locate, selecting, pending;
    unsigned mode;
    int selection_x, selection_y;
    int world_x, world_y, offset_x, offset_y, distance;
    unsigned char distance_attribute;
    char status[256];
} SvMapInteractionView;
typedef struct {
    SvMapInteractionView view;
    SvMapAction pending_action;
    int pending_x;
    uint64_t marker_revision;
} SvMapInteraction;
void sv_map_interaction_reset(SvMapInteraction *, uint64_t generation);
void sv_map_interaction_location_changed(SvMapInteraction *);
void sv_map_interaction_sync(SvMapInteraction *, const SvOverview *, SvHud);
SvResult sv_map_interaction_action(SvMapInteraction *, SvOverview *, SvProtocol *,
    SvHud hud, int map_rows, SvMapAction, int x, int y);
SvResult sv_map_interaction_tick(SvMapInteraction *, SvOverview *, SvProtocol *,
    SvHud hud, int map_rows);
/* Pure classification shared by ordinary keys and direction-only repeats. */
bool sv_map_interaction_key_action(const SvMapInteraction *, const SvKeymap *,
    unsigned char key, SvMapAction *, int *direction);
SvResult sv_map_interaction_key(SvMapInteraction *, SvOverview *, SvProtocol *,
    SvHud hud, int map_rows, const SvKeymap *, unsigned char key);
void sv_map_interaction_message(SvMapInteraction *, const unsigned char *, size_t);
#endif
