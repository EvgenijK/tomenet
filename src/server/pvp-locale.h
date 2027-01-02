#ifndef TOMENET_PVP_LOCALE_H
#define TOMENET_PVP_LOCALE_H

/* Hitting another player does not prove that they can see the attacker.
 * Decide once, before the hit can change visibility. Never send a hidden
 * name even in the English fallback (also used by observers). */
struct pvp_name {
	const char *en;
	const char *ru;
};

static inline struct pvp_name pvp_seen_by(const player_type *viewer, int other) {
	if (viewer->play_vis[other] && !viewer->image)
		return (struct pvp_name){Players[other]->name, Players[other]->name};
	return (struct pvp_name){"Someone", locale_server_text(LANG_RU, "msg.pvp.hidden", "Someone")};
}

#endif
