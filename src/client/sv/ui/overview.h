#ifndef SV_UI_OVERVIEW_H
#define SV_UI_OVERVIEW_H
#include "ui/hud.h"
#include "settings/graphics.h"
typedef struct {
    SDL_FRect window,body,cells,key,current_sector,local,world,close;
    int columns,rows;
    bool marker_blink; /* Actual phase used in the most recently drawn frame. */
    float cell_width,cell_height,scale;
} SvOverviewLayout;
typedef struct SvOverviewUi SvOverviewUi;
typedef struct {
    bool current_sector_available,sector_known,full_key;
    int x,y;
    unsigned char sector_colour;
} SvOverviewInformation;
/* Derived from the same coherent state consumed by drawing; no retained data. */
SvOverviewInformation sv_overview_information(const SvOverviewView *,const SvHud *);
SvOverviewUi *sv_overview_ui_create(void);
void sv_overview_ui_destroy(SvOverviewUi *);
void sv_overview_ui_reset(SvOverviewUi *);
/* Borrowed state only: draw never sends commands or changes session data. */
bool sv_overview_ui_draw(SvOverviewUi *,SvApp *,SDL_Renderer *,SvFont *text,
    SvFont *map,SvGraphics *,SvAppView,float output_scale,SvResourceFilter);
bool sv_overview_ui_locate(SvOverviewUi *,SvAppView,SDL_Renderer *,SvFont *,
    SDL_FRect map_bounds,float output_scale,const SvMapEffects *);
bool sv_overview_ui_event(SvOverviewUi *,SvApp *,SDL_Renderer *,const SDL_Event *);
const SvOverviewLayout *sv_overview_ui_layout(const SvOverviewUi *);
#endif
