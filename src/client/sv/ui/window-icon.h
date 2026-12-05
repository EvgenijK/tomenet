#ifndef SV_UI_WINDOW_ICON_H
#define SV_UI_WINDOW_ICON_H
#include <SDL3/SDL.h>
#include <png.h>
#include "ui/window-icon-data.h"

/* Embed the legacy icon so an ordinary launch needs no source-tree path. */
static inline bool sv_window_set_icon(SDL_Window *window)
{
    png_image image={0};image.version=PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_memory(&image,sv_window_icon_png,sizeof(sv_window_icon_png))){png_image_free(&image);return false;}
    image.format=PNG_FORMAT_RGBA;
    SDL_Surface *surface=SDL_CreateSurface((int)image.width,(int)image.height,SDL_PIXELFORMAT_RGBA32);
    bool ok=surface && png_image_finish_read(&image,NULL,surface->pixels,surface->pitch,NULL);
    png_image_free(&image);
    if(ok)ok=SDL_SetWindowIcon(window,surface);
    SDL_DestroySurface(surface);
    return ok;
}
#endif
