#ifndef SV_NATIVE_MAP_H
#define SV_NATIVE_MAP_H
#include "ui/hud.h"
#include "input/native-input.h"
#include "ui/map-renderer.h"
#include "settings/graphics.h"
#include "ui/overview.h"
#include "ui/messages.h"
#include "ui/item-lists.h"
#include "ui/skills.h"
#include "ui/spells.h"
#include "ui/widget-settings-config.h"
typedef struct SvNativeMap SvNativeMap;
/* Presented target controls use output pixels and the same interaction epoch
 * as keyboard input. No arbitrary cell-coordinate command is implied. */
typedef struct {
    uint64_t generation, epoch, entered_ns, completion_sequence;
    bool valid, suspended;
    SDL_FRect frame, head, description, close, toggle, confirm, directions[10];
} SvTargetLayout;
/* Apply effective local options exactly once, before the first network
 * map/effect input. Reapplying the base palette would reset server colours. */
SvResult sv_native_map_configure_effects(SvApp *,const SvSettingsConfig *,
    const SvSettingsOptions *,int graphics_mode);
/* Effects must already be configured before network input; create never
 * reapplies options/palette over prepared server state. All arguments are
 * borrowed from the retained session/resource owner. Draw is
 * read-only and deliberately does not present; C008 controls own submission. */
SvNativeMap *sv_native_map_create(SvApp *,SDL_Renderer *,SvFont *text_font,
    SvFont *map_font,SvGraphics *,const SvSettingsConfig *,const SvSettingsOptions *);
void sv_native_map_destroy(SvNativeMap *);
void sv_native_map_reset(SvNativeMap *);
/* Saved visibility belongs to the client profile across live sessions. */
void sv_native_map_set_widget_settings(SvNativeMap *,unsigned *visibility,const char *profile_root);
void sv_native_map_set_widget_ui(SvNativeMap *, const SvWidgetSettingsConfig *);
/* Bundled prose face; the user's terminal font remains independent. */
void sv_native_map_set_library(SvNativeMap *, const char *library);
bool sv_native_map_settings_open(const SvNativeMap *);
bool sv_native_map_draw(void *,SvAppView);
/* Ordered FLUSH submission can reuse unchanged chrome while repainting map. */
bool sv_native_map_draw_animation(void *,SvAppView);
bool sv_native_map_event(SvNativeMap *,const SDL_Event *);
/* Live dispatcher: resolves paired physical/text ownership before local UI. */
bool sv_native_map_input_event(SvNativeMap *,SvNativeInput *,const SDL_Event *);
SvResult sv_native_map_tick(SvNativeMap *,uint64_t now_ms);
bool sv_native_map_message_text_input(const SvNativeMap *);
const SvMessagesLayout *sv_native_map_messages_layout(const SvNativeMap *);
const SvRecall *sv_native_map_recall(const SvNativeMap *);
const SvMapGeometry *sv_native_map_geometry_view(const SvNativeMap *);
const SvOverviewLayout *sv_native_map_overview_layout(const SvNativeMap *);
const SvHudRequestLayout *sv_native_map_request_layout(const SvNativeMap *);
const SvTargetLayout *sv_native_map_target_layout(const SvNativeMap *);
const SvItemLists *sv_native_map_item_lists(const SvNativeMap *);
const SvNativeSkills *sv_native_map_skills_layout(const SvNativeMap *);
const SvNativeSpells *sv_native_map_spells_layout(const SvNativeMap *);
#endif
