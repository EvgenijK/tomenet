#ifndef TOMENET_MONSTER_LOCALE_H
#define TOMENET_MONSTER_LOCALE_H

/* Pass only the name already rendered for the observer by monster_desc().
 * Composed names remain valid for the next seven calls. */
const char *monster_display_forms(const monster_type *m_ptr, const char *seen);
void msg_monster_lore(int Ind, int race, const char *name, const char *description);
void monster_message(int Ind, const monster_type *m_ptr, const char *seen, const char *key, int damage, const char *legacy);
void monster_action(int Ind, const monster_type *m_ptr, const char *seen, const char *action, bool orange);
void monster_item_loss(int Ind, const object_type *obj, const char *visible, char slot, char subslot, bool eaten);
void monster_item_message(int Ind, const monster_type *m_ptr, const char *seen,
    const object_type *obj, const char *item, const char *key, const char *legacy);
void monster_eats_nearby(int m_idx, object_type *obj);
const char *monster_observer_name(const player_type *actor, const player_type *viewer,
    int m_idx, const char *real, const char *garbled);
bool monster_observer_sees_actor(int Ind, int i);
const char *monster_actor_name(int Ind, int i);
void monster_projectile(int Ind, const monster_type *m_ptr, const char *seen,
    const char *attacker, char colour, int damage);
void monster_effect_message(int Ind, const monster_type *m_ptr, const char *seen,
    const char *note, int damage, bool show_damage, const char *legacy);
void monster_victory(int Ind, const monster_type *m_ptr, const char *seen,
    const char *kind, const char *note, int damage, int xp, bool fraction, const char *legacy);
void monster_blow_message(int Ind, const monster_type *m_ptr, const char *seen, int method, int damage, const char *legacy);
void localize_monster_look(int Ind, const monster_type *m_ptr, char *out, const char *seen, int level, const char *health, int slain, int clone);

#endif
