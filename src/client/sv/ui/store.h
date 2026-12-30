#ifndef SV_UI_STORE_H
#define SV_UI_STORE_H
#include "app.h"
#include "ui/item-lists.h"
#include "ui/widget-settings-config.h"

typedef struct {
    uint64_t generation, sequence, revision;
    const char *library;
    SvItemLists *pack;
    SvFont *serif;
    uint64_t pack_revision, pack_sequence;
    int index, top, scroll, maximum;
    int click_id;
    uint64_t click_revision;
    bool valid, chat, weights, colour_numbers;
    SvStoreStage stage;
    SDL_FRect bounds, body;
    SvUiControl controls[26 + SV_STORE_ACTIONS + 10 + 12 + 32];
    size_t count;
} SvNativeStore;

static inline bool sv_store_pack_picker(SvAppView v)
{
    return v.store_stage==SV_STORE_ITEM &&
        (v.item_selector.phase==SV_ITEM_SELECT_PICK || v.item_selector.phase==SV_ITEM_SELECT_BAGS);
}

void sv_native_store_reset(SDL_Renderer *);
bool sv_native_store_draw(SvNativeStore *, SvApp *, SvAppView, SDL_Renderer *,
    SvFont *, float scale, bool child, const SvWidgetSettingsConfig *);
SvResult sv_native_store_pointer(SvNativeStore *, SvApp *, SvAppView,
    SDL_Renderer *, const SDL_Event *);
#endif
