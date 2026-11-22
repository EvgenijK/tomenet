#ifndef SV_PROTOCOL_TEMPORARY_COLLECTIONS_H
#define SV_PROTOCOL_TEMPORARY_COLLECTIONS_H
#include "protocol/startup-prefix.h"
#include "session/temporary.h"

/* Only private framing progress survives between calls. No discarded list,
 * store stock, terminal raster, or transport pointers are retained. */
typedef struct {
    bool playerlist_active;
    bool overview_active;
} SvTemporaryCollections;

bool sv_temporary_collections_supports(unsigned char type);
bool sv_temporary_collections_at_boundary(const SvTemporaryCollections *);
/* A PLAYERLIST header and each complete pair are separate private progress
 * chunks. While not at a boundary, the next bytes are fields, never packet IDs.
 * WAITING/error leave state, update and consumed unchanged (consumed is zero).
 * Config includes the actual sent graphics/glyph width for MINI_MAP rows. */
SvResult sv_temporary_collections_decode(SvTemporaryCollections *,
    const SvStartupPrefixConfig *, const void *, size_t,
    SvTemporaryUpdate *, size_t *consumed);
#endif
