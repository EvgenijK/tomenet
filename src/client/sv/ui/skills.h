#ifndef SV_NATIVE_SKILLS_H
#define SV_NATIVE_SKILLS_H
#include "app.h"
#include "ui/hud-config.h"
#include "ui/skills-config.h"

typedef struct {
    uint64_t generation, revision, model_revision;
    SvSkillsSurface surface;
    SvSkillsPrompt prompt;
    int selected, focus, detail_scroll, detail_max, list_scroll, list_max, page;
    int drag, visible_rows, scroll_lines;
    size_t editor_first;
    float grab, scale, line_step, indent, inset;
    bool valid;
    SDL_FRect panel, tree, detail, guide, list_track, list_thumb, detail_track, detail_thumb;
    SDL_FRect close, train, editor, help, skills_shortcut, abilities_shortcut;
    SvUiControl controls[SV_SKILL_COUNT+20];
    size_t control_count;
} SvNativeSkills;

bool sv_native_skills_draw(SvNativeSkills *,SvApp *,SvAppView,SDL_Renderer *,SvFont *,SvFont *,SvFont *,
    const SvHudShortcutLayout *,float scale,bool suspended,const SvSkillsUiConfig *,
    const SvHudShortcutsUi *);
/* Ordinary key/text events keep the app's production macro and text routing. */
bool sv_native_skills_event(SvNativeSkills *,SvApp *,SvAppView,SDL_Renderer *,
    const SDL_Event *,bool suspended);
void sv_native_skills_invalidate(SvNativeSkills *);
#endif
