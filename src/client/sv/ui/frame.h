#ifndef SV_UI_FRAME_H
#define SV_UI_FRAME_H

#include "ui/frame-config.h"
#include <SDL3/SDL_render.h>

/* The forged material is sampled in logical units at the output scale. */
bool sv_ui_forged_frame(SDL_Renderer *, SDL_FRect logical_area, float output_scale,
    const SDL_Color rims[3]);
bool sv_ui_surface_with_rim(SDL_Renderer *, SDL_FRect output_area, float output_scale,
    const SDL_Color rims[3]);
bool sv_ui_dialog_frame(SDL_Renderer *, SDL_FRect output_area, float output_scale,
    float output_header_height, const SvDialogFrameUi *);

#endif
