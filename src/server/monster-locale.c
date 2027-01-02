#define SERVER
#include "angband.h"
#include "monster-locale.h"
#include "../common/item-locale.h"

/* re_info can add a prefix or a suffix, either of which may contain spaces.
 * Match both parts of the visible text. Looking up m_ptr->ego here could
 * disclose the real modifier during a hallucination. */
static const char *monster_ego_name(const char *seen) {
	static char names[8][LOCALE_TEXT];
	static unsigned cursor;
	char left[LOCALE_TEXT];
	for (const char *space = strchr(seen, ' '); space; space = strchr(space + 1, ' ')) {
		size_t len = space - seen;
		const char *base, *modifier;
		if (len >= sizeof(left)) break;
		memcpy(left, seen, len);
		left[len] = 0;
		modifier = locale_key_for("monster.ego.before.", left);
		base = modifier ? locale_key_for("monster.name.", space + 1) : NULL;
		if (!base) {
			modifier = locale_key_for("monster.ego.after.", space + 1);
			if (!modifier) continue;
			base = locale_key_for("monster.name.", left);
			if (!base) continue;
		}
		base = locale_noun_form(locale_monster(LANG_RU, base), 0);
		modifier = locale_monster(LANG_RU, modifier);
		if (!base || !*base || !modifier || strpbrk(modifier, "|{}")) return NULL;
		char *out = names[cursor++ % 8];
		int n = snprintf(out, LOCALE_TEXT, "%s (%s)", base, modifier);
		return n > 0 && n < LOCALE_TEXT ? out : NULL;
	}
	return NULL;
}

/* Do not read m_list, force visibility or roll a second hallucination. In
 * particular, "it" is not the unique called "It". Custom names stay intact. */
const char *monster_display_forms(const monster_type *m_ptr, const char *seen) {
	const char *key;
	if (!strcmp(seen, "it") || !strcmp(seen, "something")) return locale_monster(LANG_RU, "monster.hidden");
	if (m_ptr->questor || m_ptr->special || m_ptr->related || m_ptr->owner) return NULL;
	if (!strncmp(seen, "the ", 4)) seen += 4;
	else if (!strncmp(seen, "a ", 2) || !strncmp(seen, "A ", 2)) seen += 2;
	else if (!strncmp(seen, "an ", 3) || !strncmp(seen, "An ", 3)) seen += 3;
	key = locale_key_for("monster.name.", seen);
	return key ? locale_monster(LANG_RU, key) : monster_ego_name(seen);
}

void monster_message(int Ind, const monster_type *m_ptr, const char *seen, const char *key, int damage, const char *legacy) {
	const char *forms = monster_display_forms(m_ptr, seen);
	const char *pattern = forms ? locale_monster(LANG_RU, key) : NULL;
	if (forms && !strcmp(key, "monster.hit") && strchr(forms, '|'))
		pattern = locale_monster(LANG_RU, "monster.hit.acc");
	struct locale_args args = {
		.name = locale_noun_form(forms, 0), .acc = locale_noun_form(forms, 3), .number = damage
	};
	char translated[MSG_LEN], original[MSG_LEN];
	if (!locale_expand(translated, sizeof(translated), pattern, args)) {
		msg_print(Ind, legacy);
		return;
	}
	/* The legacy string may be format()'s shared buffer. ESP forwarding
	 * can invoke format() again while delivering the first copy. */
	snprintf(original, sizeof(original), "%s", legacy);
	msg_translated(Ind, translated, original);
}

/* Speech and status changes use the phrase already chosen by the game,
 * including its punctuation. Do not select a second random phrase. */
void monster_action(int Ind, const monster_type *m_ptr, const char *seen, const char *action, bool orange) {
	char pattern[MSG_LEN], legacy[MSG_LEN];
	const char *phrase = (*action == '\377' && action[1]) ? action + 2 : action;
	snprintf(pattern, sizeof(pattern), "{name} %s", phrase);
	const char *key = locale_key_for("monster.act.", pattern);
	strnfmt(legacy, sizeof(legacy), orange ? "\377o%^s %s" : "%^s %s", seen, action);
	if (key) monster_message(Ind, m_ptr, seen, key, 0, legacy);
	else msg_print(Ind, legacy);
}

/* One item can disappear from a stack, including inside a bag. Only
 * the label and the already visible description belong in the message. */
void monster_item_loss(int Ind, const object_type *obj, cptr visible, char slot, char subslot, bool eaten) {
	char label[8], display[ITEM_DISPLAY_BYTES], legacy[MSG_LEN];
	bool stack = obj->number > 1;
	const char *key = eaten ? (stack ? "msg.mob.eat.stack" : "msg.mob.eat.one") :
	    (stack ? "msg.mob.theft.stack" : "msg.mob.theft.one");
	if (subslot) snprintf(label, sizeof(label), "(%c)(%c)", slot, subslot);
	else snprintf(label, sizeof(label), "(%c)", slot);
	snprintf(legacy, sizeof(legacy), "\376\377o%sour %s %s was %s!", stack ? "One of y" : "Y",
	    visible, label, eaten ? "eaten" : "stolen");
	/* object_desc(pref=FALSE) omits the quantity but keeps the plural.
	 * Restore the stack count for the owner's localized item renderer. */
	if (stack) {
		char counted[ONAME_LEN + 12];
		snprintf(counted, sizeof(counted), "%d %s", obj->number, visible);
		display_item_ru(display, obj, counted);
	} else display_item_ru(display, obj, visible);
	msg_composed(Ind, key, (struct locale_args){.name = display, .extra = label}, legacy);
}

void monster_item_message(int Ind, const monster_type *m_ptr, const char *seen,
    const object_type *obj, const char *item, const char *key, const char *legacy) {
	char display[ITEM_DISPLAY_BYTES];
	display_item_ru(display, obj, item);
	msg_composed(Ind, key, (struct locale_args){
	    .name = locale_noun_form(monster_display_forms(m_ptr, seen), 0), .extra = display
	}, legacy);
}

/* project() capitalizes only the first byte. Do not translate a source
 * that differs from the name this particular target is allowed to see.
 * In particular, never infer an attacker's identity from the damage type. */
void monster_projectile(int Ind, const monster_type *m_ptr, const char *seen,
    const char *attacker, char colour, int damage) {
	/* A shared projectile may carry the caster's name as seen by another
	 * target. Even the English fallback must not reveal that name. */
	if (m_ptr && (!strcmp(seen, "it") || Players[Ind]->image)) {
		msg_composed(Ind, "msg.incoming.13", (struct locale_args){.number = damage},
		    format("You are hit by something for \377%c%d \377wdamage!", colour, damage));
		return;
	}
	const char *legacy = format("%s \377%c%d \377wdamage!", attacker, colour, damage);
	if (m_ptr && *seen && *attacker && toupper((unsigned char)*seen) == (unsigned char)*attacker) {
		size_t len = strlen(seen);
		if (!strncmp(seen + 1, attacker + 1, len - 1) && attacker[len] == ' ') {
			const char *key = locale_key_for("monster.ranged.", attacker + len + 1);
			if (key) {
				struct locale_args args = {
					.name = locale_noun_form(monster_display_forms(m_ptr, seen), 0),
					.extra = locale_monster(LANG_RU, key), .number = damage
				};
				msg_composed(Ind, "msg.ranged", args, legacy);
				return;
			}
		}
	}
	msg_print(Ind, legacy);
}

/* Reuse the already chosen spell outcome, including the absence of a
 * numeric damage report. An unknown custom outcome stays in English. */
void monster_effect_message(int Ind, const monster_type *m_ptr, const char *seen,
    const char *note, int damage, bool show_damage, const char *legacy) {
	const char *forms = monster_display_forms(m_ptr, seen);
	const char *key = locale_key_for("monster.note.", *note == ' ' ? note + 1 : note);
	const char *effect = key ? locale_monster(LANG_RU, key) : NULL;
	struct locale_args args = {.name = locale_noun_form(forms, 0), .extra = effect, .number = damage};
	msg_composed(Ind, show_damage ? "msg.effect.damage" : "msg.effect", args, legacy);
}

/* Build the XP suffix separately. A fractional award must not appear
 * as zero, and no gain is reported if the original did not show one. */
void monster_victory(int Ind, const monster_type *m_ptr, const char *seen,
    const char *kind, const char *note, int damage, int xp, bool fraction, const char *legacy) {
	const char *forms = monster_display_forms(m_ptr, seen);
	const char *pattern = NULL;
	char line[2 * LOCALE_TEXT], suffix[LOCALE_TEXT] = "", original[MSG_LEN];
	struct locale_args args = {.name = locale_noun_form(forms, 0), .number = damage};
	if (!forms) goto fallback;
	if (note) {
		const char *key = locale_key_for("monster.note.", *note == ' ' ? note + 1 : note);
		args.extra = key ? locale_monster(LANG_RU, key) : NULL;
		pattern = locale_server_text(LANG_RU, "msg.effect.damage", NULL);
	} else {
		char key[LOCALE_KEY];
		const char *acc = locale_noun_form(forms, 3);
		bool direct = strcmp(acc, args.name) != 0;
		snprintf(key, sizeof(key), "msg.victory.%s%s", kind, direct ? ".acc" : "");
		if (direct) args.name = acc;
		pattern = locale_server_text(LANG_RU, key, NULL);
	}
	if (!locale_expand(line, sizeof(line), pattern, args)) goto fallback;
	if (fraction || xp != -1) {
		const char *award = locale_server_text(LANG_RU, fraction ? "msg.xp.fraction" : "msg.xp", NULL);
		if (!locale_expand(suffix, sizeof(suffix), award, (struct locale_args){.number = xp}) ||
		    strlen(line) + 1 + strlen(suffix) >= sizeof(line)) goto fallback;
		strcat(line, " ");
		strcat(line, suffix);
	}
	snprintf(original, sizeof(original), "%s", legacy);
	msg_translated(Ind, line, original);
	return;
fallback:
	msg_print(Ind, legacy);
}

void monster_blow_message(int Ind, const monster_type *m_ptr, const char *seen, int method, int damage, const char *legacy) {
	char key[LOCALE_KEY];
	snprintf(key, sizeof(key), "monster.blow.%d", method);
	monster_message(Ind, m_ptr, seen, key, damage, legacy);
}

/* Only used for ordinary, visible monsters. Keep the legacy line in shared
 * views and when a longer translation would be clipped by Send_target_info. */
void localize_monster_look(int Ind, const monster_type *m_ptr, char *out, const char *seen, int level, const char *health, int slain, int clone) {
	const char *forms, *status, *key, *label, *suffix;
	char text[MAX_CHARS];
	int n;
	if (player_language(Ind) != LANG_RU || Players[Ind]->esp_link || Players[Ind]->image) return;
	forms = monster_display_forms(m_ptr, seen);
	key = locale_key_for("monster.health.", health);
	status = key ? locale_monster(LANG_RU, key) : NULL;
	label = locale_monster(LANG_RU, "monster.level");
	suffix = clone ? locale_monster(LANG_RU, "monster.clone") : "";
	if (!forms || !status || !label || !suffix) return;
	n = snprintf(text, sizeof(text), "%s%s (%s %d, %s%s)", slain ? "\377D" : "",
	    locale_noun_form(forms, 0), label, level, status, suffix);
	if (n > 0 && n + (int)strlen(" [<dir>, p, q]") < MAX_CHARS) strcpy(out, text);
}

/* Called only where the game already reveals this race's description.
 * Verify the English name before using an index from a different data set. */
void msg_monster_lore(int Ind, int race, const char *name, const char *description) {
	char key[LOCALE_KEY], original[2048 + 4];
	const char *source, *ru = NULL;
	if (!description || !*description) return;
	snprintf(key, sizeof(key), "monster.name.%d", race);
	source = locale_source(key);
	if (source && !strcmp(source, name)) {
		snprintf(key, sizeof(key), "monster.lore.%d", race);
		ru = locale_monster(LANG_RU, key);
	}
	snprintf(original, sizeof(original), "\374\377u%s", description);
	msg_translated(Ind, ru, original);
}

/* Only connected observers on this floor with the actor's grid in sight. */
bool monster_observer_sees_actor(int Ind, int i) {
	player_type *actor = Players[Ind], *viewer = Players[i];
	return i != Ind && viewer->conn != NOT_CONNECTED && inarea(&viewer->wpos, &actor->wpos) &&
	    (viewer->cave_flag[actor->py][actor->px] & CAVE_VIEW) != 0;
}

/* Seeing the grid alone does not establish a player's identity. */
const char *monster_actor_name(int Ind, int i) {
	return Players[i]->play_vis[Ind] && !Players[i]->image ? Players[Ind]->name : NULL;
}

/* The second name comes from the actor. A hallucinating viewer must
 * never receive an unaltered name from a non-hallucinating actor. */
const char *monster_observer_name(const player_type *actor, const player_type *viewer,
    int m_idx, const char *real, const char *garbled) {
	if (!viewer->mon_vis[m_idx]) return "it";
	if (!viewer->image) return real;
	return actor->image && strcmp(real, garbled) ? garbled : "it";
}

/* Pick the same visible/garbled/pronoun variant as msg_print_near_monvar
 * before rendering. Never borrow the killer's unaltered perspective
 * for a hallucinating viewer, or transmit the killer's XP or lore. */
void msg_near_victory(int Ind, int m_idx, cptr real, cptr garbled, cptr kind, cptr note, int damage) {
	player_type *actor = Players[Ind];
	monster_type *m_ptr = &m_list[m_idx];
	if (actor->admin_dm) return;
	for (int i = 1; i <= NumPlayers; i++) {
		if (!monster_observer_sees_actor(Ind, i)) continue;
		player_type *viewer = Players[i];
		const char *seen = monster_observer_name(actor, viewer, m_idx, real, garbled);
		bool visible = strcmp(seen, "it") != 0;
		if (note) {
			monster_effect_message(i, m_ptr, seen, note, damage, TRUE,
			    format("\377y%^s%s from \377g%d \377ydamage.", seen, note, damage));
		} else {
			const char *killer = monster_actor_name(Ind, i);
			const char *verb = visible || !strcmp(kind, "slain") ? kind : "killed";
			struct locale_args args = {
				.name = locale_noun_form(monster_display_forms(m_ptr, seen), 0),
				.extra = killer ? killer : locale_server_text(LANG_RU, "msg.mob.near.killer", "someone"),
				.number = damage
			};
			msg_composed(i, !strcmp(verb, "destroyed") ? "msg.near.destroy" : "msg.near.kill", args,
			    format("\377y%^s has been %s from \377g%d \377ydamage by %s.", seen, verb, damage, killer ? killer : "someone"));
		}
	}
}
