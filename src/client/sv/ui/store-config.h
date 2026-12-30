#ifndef SV_STORE_CONFIG_H
#define SV_STORE_CONFIG_H
#include <SDL3/SDL_pixels.h>
typedef struct {
    int width, height, min_width, margin, header_height, inset, gap;
    int title_size, text_size, small_size, line_height, row_height;
    int key_width, count_width, weight_width, price_width;
    int action_height;
    int icon_width, column_height, service_height, footer_height, page_head;
    int page_foot, shop_percent, crest_size, vista_width, close_size;
    int pocket_width, page_inset;
    SDL_Color shop, pack, stock_bg, stock_alt, pack_bg;
    SDL_Color pack_alt, parchment, brown, border, selection;
    SDL_Color service_bg, danger, cover, trim, rule;
    SDL_Color focus, hover, corner;
} SvStoreUi;
static inline int sv_store_min_height(const SvStoreUi *u)
{
    return u->header_height+u->footer_height+u->page_head+u->page_foot+
        u->column_height+2*u->gap+26*u->line_height;
}
#endif
