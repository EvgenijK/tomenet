#ifndef SV_HUD_H
#define SV_HUD_H
#include "app.h"
#include "settings/config.h"
#include "settings/options.h"
#include "ui/font.h"
#include "ui/document.h"
#include "ui/hud-icons.h"
#include "ui/sidebar-items.h"
#include "ui/gameplay-dialogs-config.h"
#include "ui/hud-config.h"
#include "ui/message-text.h"
#define SV_HUD_ROWS 96
#define SV_HUD_ROW_TEXT 256
typedef struct {
    bool small, bar[4], huge[5], solid, graphics;
    bool experience_bar, linear_stats, depth_in_feet;
    int ui_scale_percent;
    /* Zero selects the initial viewport-derived default; explicit selections
     * are logical panel extents and survive resize/DPI changes. */
    int left_width, right_width;
    unsigned widget_visibility;
    int bags_height;
    bool controls_blocked;
} SvHudPreferences;
typedef struct {
    bool available, next_floor;
    char sector[32], depth[SV_STATUS_TEXT], name[2*SV_STATUS_TEXT];
    SDL_Color sector_colour, depth_colour;
} SvHudLocation;
typedef struct {
    char label[32], value[SV_HUD_ROW_TEXT];
    SDL_Color colour;
    bool formatted;
    unsigned char colours[SV_HUD_ROW_TEXT];
} SvHudRow;
typedef struct {
    char stance[3], hand[3];
    SDL_Color stance_colour, hand_colour;
    SvMessageText remaining;
} SvHudCombatStatus;
SvHudCombatStatus sv_hud_combat_status(const SvHud *);
typedef enum {
    SV_HUD_CONDITION_FOOD, SV_HUD_CONDITION_VISION, SV_HUD_CONDITION_CONFUSION,
    SV_HUD_CONDITION_FEAR, SV_HUD_CONDITION_POISON, SV_HUD_CONDITION_ACTIVITY,
    SV_HUD_CONDITION_CUT, SV_HUD_CONDITION_STUN, SV_HUD_CONDITION_COUNT
} SvHudConditionIndex;
typedef struct {
    bool available, active, critical;
    int severity;
    SDL_Color colour;
    SvHudIcon icon;
} SvHudCondition;
typedef enum {
    SV_HUD_CHARACTER_PROFILE, SV_HUD_CHARACTER_SKILLS, SV_HUD_CHARACTER_RESISTS,
    SV_HUD_CHARACTER_COUNT
} SvHudCharacterPage;
/* Output-pixel geometry of the currently presented request child. Its identity
 * and timestamp fence prevent pointer events from selecting a replacement. */
typedef struct {
    uint64_t generation, sequence, entered_ns;
    bool valid, editable, confirm;
    SDL_FRect window, editor, accept, cancel;
    int cell_width, cell_height;
    size_t first;
    float editor_text_x;
} SvHudRequestLayout;
typedef struct {
    SDL_FRect panel, header, body, title, tabs[SV_HUD_CHARACTER_COUNT], dump, close, notice;
} SvHudCharacterLayout;
typedef struct {
    uint64_t generation, revision, movement_revision, redraw_revision;
    bool valid, character_open, pointer_known, widths_selected;
    int left_width, right_width;
    float left_scale, left_content_height, initial_width_factor, left_extent, right_extent;
    SvHudCondition conditions[SV_HUD_CONDITION_COUNT];
    /* Derived outputs consumed by the ordinary HUD and Character rows. */
    int encumbrance_slots[12], sanity_bar_segments;
    char level_value[32];
    SvHudLocation location;
    SDL_Color level_colour, experience_colour;
    double experience_fraction, experience_maximum_fraction;
    float pointer_x, pointer_y;
    int scroll, widget_scroll, scroll_max, widget_scroll_max, width, height;
    SvHudCharacterPage character_page, summary_page;
    int page_scroll[SV_HUD_CHARACTER_COUNT], page_widget_scroll[SV_HUD_CHARACTER_COUNT];
    bool dump_notice;
    float scale;
    uint64_t font_revision;
    SvHudPreferences preferences;
    SvHudRow rows[SV_HUD_ROWS];
    size_t row_count;
    SDL_FRect widget, messages;
    SvHudCharacterLayout character_primary, character_widget;
    SvHudShortcutLayout shortcuts;
    SDL_FRect combat_badges[2]; /* Stance and hand mode, in output pixels. */
    bool status_tooltip_visible;
    SDL_FRect level_badge; /* Output-pixel bounds of the experience level icon. */
    float level_hover, level_hover_from;
    bool level_hover_target;
    uint64_t level_hover_started;
    SvSidebarLayout sidebar;
    SvHudRequestLayout request;
    SDL_FRect store;
    SvDocumentViewport document;
} SvHudPresentation;
SvHudPreferences sv_hud_preferences(const SvSettingsConfig *, const SvSettingsOptions *);
SvHudLocation sv_hud_location(const SvHud *, bool depth_in_feet);
bool sv_hud_draw_map_location(SDL_Renderer *, SvFont *, SDL_FRect footer, float scale,
    const SvHudLocation *, int inset, const SvHudLocationTextUi *);
/* Pure derived presentation: holds copies, never takes effects or sends commands. */
bool sv_hud_prepare(SvHudPresentation *, SvAppView, SvHudPreferences,
    int width, int height, float display_scale, uint64_t font_revision);
bool sv_hud_draw(SvHudPresentation *, SDL_Renderer *, SvFont *, SvAppView,
    SvHudPreferences, float display_scale, uint64_t font_revision);
/* Session background is drawn after clear and before HUD/primary surfaces.
 * Area uses output pixels; it excludes both persistent side panels. */
typedef bool (*SvHudBackground)(void *, SDL_FRect area);
typedef bool (*SvHudForeground)(void *, SvAppView);
bool sv_hud_draw_scene(SvHudPresentation *, SDL_Renderer *, SvFont *, SvAppView,
    SvHudPreferences, float display_scale, uint64_t font_revision,
    SvHudBackground background, void *context);
/* Live foreground layers after HUD, below Character's backdrop and server dialogs. */
struct SvWidgetSettingsConfig;
bool sv_hud_draw_scene_layered(SvHudPresentation *,SDL_Renderer *,SvFont *,SvAppView,
    SvHudPreferences,float display_scale,uint64_t font_revision,
    SvHudBackground,void *,SvHudForeground,void *,const struct SvWidgetSettingsConfig *);
/* Inset widget material used by Character and the permanent message feed. */
bool sv_hud_widget_surface(SDL_Renderer *,SDL_FRect area,float output_scale,const SvHudChromeUi *);
bool sv_hud_shortcut_draw(SDL_Renderer *, SvFont *, SDL_FRect, float scale, SvHudShortcut,
    bool hover, const SvHudShortcutsUi *);
bool sv_hud_shortcut_tooltip(SDL_Renderer *, SvFont *, SDL_FRect anchor, float scale, SvHudShortcut,
    const SvHudShortcutTooltipUi *);
/* Caller routes events here only in ordinary game input. Pending requests retain ownership. */
bool sv_hud_event(SvHudPresentation *, SvAppView, const SDL_Event *);
bool sv_hud_action_event(SvHudPresentation *,SvApp *,SDL_Renderer *,const SDL_Event *,SvResult *);
/* Pointer actions use the same production interaction as native keyboard
 * input. BACKPRESSURE retains the core result; the app tick retries it. */
const char *sv_hud_direction_topline(SvDirectionView);
bool sv_hud_request_event(SvHudPresentation *,SvApp *,SDL_Renderer *,
    const SDL_Event *,SvResult *);
#endif
