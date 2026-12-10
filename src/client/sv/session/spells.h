#ifndef SV_SESSION_SPELLS_H
#define SV_SESSION_SPELLS_H
#include "result.h"
#include <stdbool.h>
#include <stdint.h>
enum { SV_SPELL_REALMS = 17, SV_SPELL_BOOKS = 9, SV_SPELL_LINES = 9, SV_SPELL_LINE_BYTES = 80 };
typedef enum {
    SV_SPELL_METADATA_LINE,
    SV_SPELL_METADATA_POWERS,
    SV_SPELL_METADATA_TECHNIQUES
} SvSpellUpdateKind;
typedef struct {
    SvSpellUpdateKind kind;
    uint16_t realm, book, line;
    uint32_t powers[4], melee, ranged;
    char text[SV_SPELL_LINE_BYTES];
} SvSpellUpdate;
typedef struct SvSpells SvSpells;
SvSpells *sv_spells_create(void);
void sv_spells_destroy(SvSpells *);
SvResult sv_spells_apply(SvSpells *, const SvSpellUpdate *);
uint64_t sv_spells_revision(const SvSpells *);
const char *sv_spells_line(const SvSpells *, unsigned realm, unsigned book, unsigned line);
uint32_t sv_spells_powers(const SvSpells *, unsigned group);
uint32_t sv_spells_techniques(const SvSpells *, bool ranged);
bool sv_spells_powers_available(const SvSpells *);
bool sv_spells_techniques_available(const SvSpells *);
#endif
