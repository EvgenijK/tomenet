#include "session/spells.h"
#include <stdlib.h>
#include <string.h>
struct SvSpells {
    uint64_t revision;
    uint32_t powers[4], melee, ranged;
    bool powers_available, techniques_available;
    char lines[SV_SPELL_REALMS][SV_SPELL_BOOKS][SV_SPELL_LINES][SV_SPELL_LINE_BYTES];
};
SvSpells *sv_spells_create(void)
{
    return calloc(1, sizeof(SvSpells));
}
void sv_spells_destroy(SvSpells *spells)
{
    free(spells);
}
uint64_t sv_spells_revision(const SvSpells *spells)
{
    return spells ? spells->revision : 0;
}
const char *sv_spells_line(const SvSpells *s, unsigned realm, unsigned book, unsigned line)
{
    return s && realm < SV_SPELL_REALMS && book < SV_SPELL_BOOKS && line < SV_SPELL_LINES
               ? s->lines[realm][book][line]
               : NULL;
}
uint32_t sv_spells_powers(const SvSpells *s, unsigned group)
{
    return s && group < 4 ? s->powers[group] : 0;
}
uint32_t sv_spells_techniques(const SvSpells *s, bool ranged)
{
    return !s ? 0 : ranged ? s->ranged : s->melee;
}
bool sv_spells_powers_available(const SvSpells *s)
{
    return s && s->powers_available;
}
bool sv_spells_techniques_available(const SvSpells *s)
{
    return s && s->techniques_available;
}
SvResult sv_spells_apply(SvSpells *s, const SvSpellUpdate *u)
{
    if (!s || !u)
        return SV_INVALID;
    if (s->revision == UINT64_MAX)
        return SV_EVENT_OVERFLOW;
    if (u->kind == SV_SPELL_METADATA_LINE) {
        if (u->realm >= SV_SPELL_REALMS || u->book >= SV_SPELL_BOOKS || u->line >= SV_SPELL_LINES ||
            !memchr(u->text, 0, sizeof(u->text)))
            return SV_DECODE_ERROR;
        memcpy(s->lines[u->realm][u->book][u->line], u->text, sizeof(u->text));
        memcpy(s->powers, u->powers, 3 * sizeof(uint32_t));
        s->powers_available = true;
    } else if (u->kind == SV_SPELL_METADATA_POWERS) {
        memcpy(s->powers, u->powers, sizeof(s->powers));
        s->powers_available = true;
    } else if (u->kind == SV_SPELL_METADATA_TECHNIQUES) {
        s->melee = u->melee;
        s->ranged = u->ranged;
        s->techniques_available = true;
    } else
        return SV_INVALID;
    ++s->revision;
    return SV_OK;
}
