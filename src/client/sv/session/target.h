#ifndef SV_TARGET_H
#define SV_TARGET_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Server panel coordinates and source bytes, separate from native map pixels.
 * An empty update moves the cursor but retains the last nonempty display text. */
typedef struct {
    uint64_t revision, text_revision;
    bool available;
    uint8_t x, y;
    size_t length;
    unsigned char bytes[256], text[256];
} SvTargetInfo;
typedef enum {
    SV_TARGET_START, SV_TARGET_LOOK, SV_TARGET_FRIENDLY, SV_TARGET_DIRECTION,
    SV_TARGET_TOGGLE, SV_TARGET_CONFIRM, SV_TARGET_CANCEL
} SvTargetAction;
typedef struct {
    uint64_t generation, revision, epoch, completion_sequence, input_discard_sequence;
    bool active, look, manual, pending, cancelled, cursor_visible, description_visible;
    bool cell_inspection;
    int cell_x, cell_y;
    bool cell_valid;
    /* Immediate local pointer preview; cell_x/y remain server authority. */
    bool pointer_visible;
    int pointer_x,pointer_y;
    SvTargetInfo info;
} SvTargetInteractionView;
#endif
