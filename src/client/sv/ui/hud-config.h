#ifndef SV_HUD_CONFIG_H
#define SV_HUD_CONFIG_H

#include "ui/kit.h"

typedef struct {
    int left_width, right_width;
    int feed_height, feed_gap, fit_bottom;
    bool fit_height;
} SvHudModeUi;

typedef struct {
    int inset, top, effects_inset, effects_heading_height;
    int effects_title_top, effects_title_size, effects_rule_top, tile_height, tile_gap;
    int effects_bottom, expanded_minimum;
} SvHudDensityUi;

typedef struct {
    int content_inset, experience, gold, encumbrance, ping, stats, stat_step, sanity, armor_only;
    int resource_step, enemy, speed, blows;
} SvHudGroupsUi;

typedef enum {
    SV_HUD_SHORTCUT_CHARACTER, SV_HUD_SHORTCUT_INVENTORY, SV_HUD_SHORTCUT_EQUIPMENT,
    SV_HUD_SHORTCUT_MENU, SV_HUD_SHORTCUT_SKILLS, SV_HUD_SHORTCUT_ABILITIES,
    SV_HUD_SHORTCUT_COUNT
} SvHudShortcut;

typedef struct {
    int text_size, inset_x, inset_y, gap;
    bool centered[SV_HUD_SHORTCUT_COUNT];
    SvUiPaint paint;
} SvHudShortcutTooltipUi;

typedef struct {
    int text_size, inset_x, text_top, height, bottom, map_gap, effect_gap, encumbrance_gap;
    SvUiPaint paint;
} SvHudStatusTooltipUi;

typedef struct {
    int inset, gap, height, bottom, tray_height, tray_inset;
    int icon_size, inner_inset, key_size, badge_width, long_badge_width, badge_height, badge_right, badge_bottom;
    int character_icon_size, character_icon_offset_y, character_key_right, character_key_bottom;
    SDL_Point positions[SV_HUD_SHORTCUT_COUNT];
    SDL_Color key, key_background, inner, inner_hover;
    SvUiPaint base, character_hover, action_hover;
    SvHudShortcutTooltipUi tooltip;
} SvHudShortcutsUi;

typedef struct {
    SDL_FRect character, inventory, equipment, menu;
    float scale;
    SDL_FRect skills, abilities;
} SvHudShortcutLayout;

typedef struct {
    int inset, feed_minimum, character_minimum, character_share;
} SvHudSidebarUi;

typedef struct {
    int inset_x, inset_y, minimum_width, location_height, location_inset, well_inset;
} SvHudMapUi;

typedef struct {
    SDL_Color clear, panel_rim[3], left_edge, left_inner_edge;
    SDL_Color map_well, map_border, map_background;
    SDL_Color card_fill, card_top, card_shadow, card_rule, widget_border, block_corner;
    SDL_Color heading, label, secondary_label, detail_label, effects_rule;
} SvHudChromeUi;

typedef struct {
    SDL_Color start, middle, end;
    float midpoint;
} SvHudMeterGradient;

typedef struct {
    SvHudMeterGradient gradient;
    SDL_Color highlight;
    float highlight_end;
} SvHudEnamelUi;

typedef struct {
    SDL_Color outer_rim, middle_rim, top_rule, segment;
    int segment_step;
    SvUiPaint paint;
} SvHudEnamelFrameUi;

typedef struct {
    int duration;
    float scale, glow_radius, text_glow_radius, inner_glow_radius, midpoint, easing[4];
    SDL_Color edge, inner, detail, light, middle, dark, text, glow, text_glow, inner_glow;
} SvHudLevelHoverUi;

typedef struct {
    float bar_inset, bar_top, badge_radius;
    int height, value_right, value_top, value_size, value_shadow;
    int level_size, cap_left, cap_top, cap_reserve, cap_size;
    SDL_Color border, near_level_border, value_text, cap_text, badge_edge, badge_outer, badge_inner, badge_detail;
    SDL_Color badge_light, badge_middle, badge_dark;
    SvHudEnamelUi normal, near_level, drained;
    SvHudLevelHoverUi hover;
} SvHudExperienceUi;

typedef struct {
    int height, top, bottom, expanded_top, expanded_bottom, tall_stamina;
    int label_inset, value_inset, label_size, value_size, label_line_height, value_line_height, shadow;
    SDL_Color unavailable;
    SvHudEnamelUi health, mana, stamina;
} SvHudResourcesUi;

typedef struct {
    float bar_top;
    int label_width, label_top, label_size, height, value_inset, value_top, value_size, shadow;
    SDL_Color outer_rim, good, fair, slow, poor;
    SvUiPaint paint;
} SvHudPingUi;

typedef struct {
    int top, bottom, column_gap, tick_inset, badge_width, badge_height, badge_inset;
    int value_top, value_size, maximum_top, maximum_size;
    SDL_Color outer_rim, middle_rim, border, graphics_border, tick;
    SDL_Color badge_top, badge_inner, badge_rule, maximum_text;
    SvUiPaint badge;
    SvHudMeterGradient health_background, mana_background, health_fill, mana_fill;
} SvHudExpandedMetersUi;

typedef struct {
    SvHudEnamelFrameUi enamel;
    SvHudExperienceUi experience;
    SvHudResourcesUi resources;
    SvHudPingUi ping;
    SvHudExpandedMetersUi expanded;
} SvHudMetersUi;

typedef struct {
    int icon_top, icon_size, label_left, label_top, label_size, value_top, value_size;
} SvHudDetailRowUi;

typedef struct {
    int regular_inset, compact_inset, top, height;
    int regular_icon, compact_icon, icon_top, text_top, text_size, divider_inset;
    float text_offset;
    SvUiPaint paint;
    SDL_Color divider;
} SvHudEncumbranceStripUi;

typedef struct {
    int compact_icon, regular_icon, heading_gap, afk_size;
    int extra_top, extra_size, extra_step, extra_padding, extra_rule_top;
    SDL_Color afk, extra_rule;
} SvHudEffectsContentUi;

typedef struct {
    int width, reserve, top, height;
    SDL_Color outer_rim, background, border;
} SvHudSanityMeterUi;

typedef struct {
    int inset, top, height;
    SvHudEnamelFrameUi frame;
    SvHudEnamelUi enamel;
    SDL_Color inactive_fill, inactive_outer, inactive_border, inactive_rule;
} SvHudEnemyMeterUi;

typedef struct {
    int size, gap, marker_gap;
} SvHudLocationTextUi;

typedef struct {
    int width, height, gap, value_gap, size, label_size;
    SvUiStyle style;
} SvHudCombatBadgesUi;

typedef struct {
    SvHudDetailRowUi gold, attribute, sanity, armour, action;
    int armour_top, armour_only_top, armour_only_frame_inset;
    SDL_Color gold_text;
    SvHudEncumbranceStripUi encumbrance;
    SvHudEffectsContentUi effects;
    SvHudSanityMeterUi sanity_meter;
    SvHudEnemyMeterUi enemy_meter;
    SvHudLocationTextUi location;
    SvHudCombatBadgesUi combat_badges;
} SvHudDetailsUi;

typedef struct {
    int reference_width, width_min_percent, width_max_percent, compact_below, minimum_left_content;
    SvHudModeUi wide, small;
    SvHudDensityUi compact, regular;
    SvHudGroupsUi groups;
    SvHudMapUi map;
    SvHudSidebarUi sidebar;
    SvHudShortcutsUi shortcuts;
    SvHudStatusTooltipUi status_tooltip;
    SvHudChromeUi chrome;
    SvHudMetersUi meters;
    SvHudDetailsUi details;
} SvHudUi;

#endif
