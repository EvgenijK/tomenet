#ifndef SV_DOCUMENT_UI_H
#define SV_DOCUMENT_UI_H
#include "app.h"
#include "ui/font.h"
#include "ui/document-config.h"
#include "ui/gameplay-dialogs-config.h"

typedef struct {
    uint64_t generation, sequence, page_revision, entered_ns, preserve_for_page;
    int32_t first;
    int offset, limit;
    bool valid, pinned_end;
    SDL_FRect bounds;
} SvDocumentViewport;

bool sv_document_draw(SvDocumentViewport *, SDL_Renderer *, SvFont *, uint64_t font_revision, SvAppView,
    SDL_FRect safe_area, float scale, const SvServerDocumentsUi *, const SvDialogFrameUi *);
void sv_document_draw_reset(SDL_Renderer *);
bool sv_document_scroll_event(SvDocumentViewport *, SvApp *, SvAppView, SDL_Renderer *,
    const SDL_Event *, SvResult *);

#endif
