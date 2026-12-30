#ifndef SV_UI_RASTER_COLOUR_H
#define SV_UI_RASTER_COLOUR_H

#include <SDL3/SDL_pixels.h>

/* CSS colour compositing uses sRGB values, as the prototype's gradients do. */
typedef struct { float r, g, b; } SvUiRgb;
typedef struct { float at; SDL_Color colour; } SvUiColourStop;

static inline SvUiRgb rgb(SDL_Color c)
{
    return (SvUiRgb){c.r, c.g, c.b};
}

static inline SvUiRgb over(SvUiRgb b, SDL_Color c, float opacity)
{
    float a = c.a / 255.f * opacity;
    return (SvUiRgb){b.r + (c.r - b.r) * a, b.g + (c.g - b.g) * a, b.b + (c.b - b.b) * a};
}

static inline SDL_Color colour_mix(SDL_Color a, SDL_Color b, float t)
{
    return (SDL_Color){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

static inline SDL_Color gradient(const SvUiColourStop *stops, size_t count, float t)
{
    if (t <= stops[0].at) return stops[0].colour;
    for (size_t i = 1; i < count; ++i) {
        if (t <= stops[i].at) {
            return colour_mix(stops[i - 1].colour, stops[i].colour,
                (t - stops[i - 1].at) / (stops[i].at - stops[i - 1].at));
        }
    }
    return stops[count - 1].colour;
}

static inline float css_angle(float x, float y, float w, float h, float degrees)
{
    float angle = degrees * .01745329252f;
    float dx = SDL_sinf(angle), dy = -SDL_cosf(angle);
    return .5f + ((x - w * .5f) * dx + (y - h * .5f) * dy) /
        (SDL_fabsf(w * dx) + SDL_fabsf(h * dy));
}

#endif
