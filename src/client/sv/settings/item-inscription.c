#include "settings/item-inscription.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include <regex.h>
#include <string.h>

bool sv_item_inscription_matches(const char *pattern, const char *name)
{
    if (!pattern || !name || strlen(pattern) >= SV_INS_MATCH) return false;
#ifdef REGEX_SEARCH
    if (*pattern == '$') {
        regex_t expression;
        if (regcomp(&expression, pattern + 1, REG_EXTENDED | REG_ICASE)) return false;
        regmatch_t match;
        bool matches = !regexec(&expression, name, 1, &match, 0) &&
            match.rm_so >= 0 && match.rm_eo > match.rm_so;
        regfree(&expression);
        return matches;
    }
#endif
    const char *wildcard;
    while ((wildcard = strchr(pattern, '#')) != NULL) {
        char literal[SV_INS_MATCH];
        size_t length = (size_t)(wildcard - pattern);
        memcpy(literal, pattern, length); literal[length] = 0;
        name = strstr(name, literal);
        if (!name) return false;
        name += length;
        pattern = wildcard + 1;
        if (!*pattern || !*name) return false;
    }
    return strstr(name, pattern) != NULL;
}

static const char *inscription(const SvStartupIns *ins, const SvItem *item,
    bool in_bag, bool force, bool *already_inscribed)
{
    if (already_inscribed) *already_inscribed = false;
    if (!item || !item->tval) return NULL;
    const char *requirement = strchr(item->name, '{');
    if (!requirement) return NULL;
    const char *original = strchr(requirement + 1, '{');
    char existing[2 * SV_ITEM_NAME + 3] = {0};
    if (original) strcpy(existing, original);
    if (already_inscribed && original)
        *already_inscribed = !NAME_DISCARDABLE_INSCR(original);
    if (!ins) return NULL;
    if (item->inscription_start && item->inscription_length) {
        if (!original) strcpy(existing, "{");
        size_t used = strlen(existing);
        if (existing[used - 1] == '}') --used;
        existing[used++] = '#';
        memcpy(existing + used, item->name + item->inscription_start, item->inscription_length);
        used += item->inscription_length;
        existing[used++] = '}';
        existing[used] = 0;
    }
    bool replace = force || !*existing || NAME_DISCARDABLE_INSCR_FLOOR(existing);
    char tag[sizeof(existing)] = {0};
    size_t length = strlen(existing);
    if (length > 2) memcpy(tag, existing + 1, length - 2);
    for (size_t i = 0; i < ins->count; ++i) {
        const SvStartupInsRule *rule = &ins->rules[i];
        if (!rule->match[0] || rule->disabled || (rule->bags_only && !in_bag)) continue;
        if (!rule->tag[0] && (rule->ignore || rule->autopickup || rule->autodestroy)) continue;
        if (!replace && (!rule->force || !strcmp(rule->tag, tag))) continue;
        if (!strcmp(rule->match, "#") || !sv_item_inscription_matches(rule->match, item->name)) continue;
        return DISCARDABLE_INSCR_FLOOR(rule->tag) ? NULL : rule->tag;
    }
    return NULL;
}

const char *sv_item_inscription(const SvStartupIns *ins, const SvItem *item, bool in_bag)
{
    return inscription(ins, item, in_bag, false, NULL);
}

const char *sv_item_inscription_forced(const SvStartupIns *ins, const SvItem *item,
    bool in_bag, bool *already_inscribed)
{
    return inscription(ins, item, in_bag, true, already_inscribed);
}
