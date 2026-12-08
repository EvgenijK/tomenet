#include "ui/frame.h"
#include "ui/kit.h"
#include "ui/raster-colour.h"

/* Rasterize the prototype's metal texture from back to front. */
static SvUiRgb forged_pixel(float x, float y, float width, float height)
{
    static const SvUiColourStop base[] = {
        {0, {36, 41, 37, 255}}, {.42, {23, 28, 25, 255}}, {1, {12, 16, 14, 255}}
    };
    static const SvUiColourStop slope[] = {
        {0, {211, 222, 216, 18}}, {.18, {211, 222, 216, 0}}, {.44, {0, 0, 0, 46}},
        {.66, {0, 0, 0, 0}}, {1, {185, 198, 192, 13}}
    };
    static const SvUiColourStop seams[] = {
        {0, {0, 0, 0, 0}}, {.11, {0, 0, 0, 0}}, {.114, {220, 229, 224, 15}}, {.119, {220, 229, 224, 0}},
        {.39, {0, 0, 0, 0}}, {.395, {0, 0, 0, 41}}, {.402, {0, 0, 0, 0}},
        {.74, {0, 0, 0, 0}}, {.744, {204, 214, 209, 11}}, {.75, {204, 214, 209, 0}}, {1, {0, 0, 0, 0}}
    };
    SvUiRgb colour = rgb(gradient(base, SDL_arraysize(base), y / height));
    colour = over(colour, gradient(slope, SDL_arraysize(slope), css_angle(x, y, width, height, 107)), 1);
    colour = over(colour, gradient(seams, SDL_arraysize(seams), css_angle(x, y, width, height, 91)), 1);
    float angle = 96 * .01745329252f;
    float projection = x * SDL_sinf(angle) - y * SDL_cosf(angle);
    float stripe = SDL_fmodf(projection, 17);
    if (stripe < 1) colour = over(colour, (SDL_Color){220, 228, 224, 5}, 1);
    else if (stripe >= 8 && stripe < 9) colour = over(colour, (SDL_Color){0, 0, 0, 6}, 1);

    static const struct {
        float cx, cy, rx, ry;
        SDL_Color middle, edge;
        float middle_at, end;
    } spots[] = {
        {.57, .46, 31, 22, {182, 193, 188, 17}, {182, 193, 188, 0}, 0, .73f},
        {.74, .87, 74, 38, {0, 0, 0, 64}, {0, 0, 0, 0}, 0, .76f},
        {.36, .71, 43, 29, {158, 171, 164, 23}, {158, 171, 164, 0}, 0, .71f},
        {.84, .28, 68, 42, {0, 0, 0, 71}, {42, 48, 45, 15}, .52, .76f},
        {.13, .16, 54, 31, {178, 190, 184, 27}, {65, 73, 69, 11}, .42, .72f}
    };
    for (size_t i = 0; i < SDL_arraysize(spots); ++i) {
        float dx = (x - width * spots[i].cx) / spots[i].rx;
        float dy = (y - height * spots[i].cy) / spots[i].ry;
        float t = SDL_sqrtf(dx * dx + dy * dy);
        float start = spots[i].middle_at, end = spots[i].end;
        if (t >= end) continue;

        SDL_Color tint;
        if (start && t < start) {
            tint = colour_mix(spots[i].middle, spots[i].edge, t / start);
        } else {
            SDL_Color from = start ? spots[i].edge : spots[i].middle;
            SDL_Color transparent = from;
            transparent.a = 0;
            tint = colour_mix(from, transparent, (t - start) / (end - start));
        }
        colour = over(colour, tint, 1);
    }

    /* Black inset shadow and the broad reflection along the left edge. */
    float distance = SDL_min(SDL_min(x, width - x), SDL_min(y, height - y));
    float shade = .65f * SDL_expf(-distance * distance / (2 * 13.5f * 13.5f));
    colour = over(colour, (SDL_Color){0, 0, 0, 255}, shade);
    return over(colour, (SDL_Color){195, 207, 200, 14}, SDL_expf(-x * x / (2 * 35.f * 35.f)));
}

typedef struct {
    int width, height;
    float scale;
    SDL_Texture *texture;
} SvFrameRaster;

typedef struct {
    SvFrameRaster raster[24];
    unsigned next;
} SvFrameRasterCache;

static void SDLCALL raster_cache_free(void *userdata, void *value)
{
    (void)userdata;
    SDL_free(value); /* The renderer owns the remaining textures. */
}

static SDL_Texture *forged_texture(SDL_Renderer *renderer, int width, int height, float scale)
{
    SDL_PropertiesID properties = SDL_GetRendererProperties(renderer);
    const char *key = "sv.ui.forged-raster-cache";
    SvFrameRasterCache *cache = SDL_GetPointerProperty(properties, key, NULL);
    if (!cache) {
        cache = SDL_calloc(1, sizeof(*cache));
        if (!cache || !SDL_SetPointerPropertyWithCleanup(properties, key, cache, raster_cache_free, NULL))
            return NULL;
    }
    for (size_t i = 0; i < SDL_arraysize(cache->raster); ++i) {
        SvFrameRaster *item = &cache->raster[i];
        if (item->texture && item->width == width && item->height == height && item->scale == scale)
            return item->texture;
    }

    SDL_Surface *surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return NULL;
    for (int y = 0; y < height; ++y) {
        unsigned char *pixel = (unsigned char *)surface->pixels + y * surface->pitch;
        for (int x = 0; x < width; ++x) {
            SvUiRgb colour = forged_pixel((x + .5f) / scale, (y + .5f) / scale, width / scale, height / scale);
            pixel[x * 4] = (unsigned char)SDL_clamp(colour.r, 0, 255);
            pixel[x * 4 + 1] = (unsigned char)SDL_clamp(colour.g, 0, 255);
            pixel[x * 4 + 2] = (unsigned char)SDL_clamp(colour.b, 0, 255);
            pixel[x * 4 + 3] = 255;
        }
    }
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    if (!texture) return NULL;
    SvFrameRaster *slot = &cache->raster[cache->next++ % SDL_arraysize(cache->raster)];
    if (slot->texture) SDL_DestroyTexture(slot->texture);
    *slot = (SvFrameRaster){width, height, scale, texture};
    return texture;
}

bool sv_ui_forged_frame(SDL_Renderer *renderer, SDL_FRect logical, float scale, const SDL_Color rims[3])
{
    if (logical.w <= 0 || logical.h <= 0) return true;
    SDL_FRect output = {logical.x * scale, logical.y * scale, logical.w * scale, logical.h * scale};
    SDL_Texture *texture = forged_texture(renderer, (int)SDL_ceilf(output.w), (int)SDL_ceilf(output.h), scale);
    if (!texture || !SDL_RenderTexture(renderer, texture, NULL, &output)) return false;
    SDL_FRect middle = {(logical.x + 2) * scale, (logical.y + 2) * scale,
        (logical.w - 4) * scale, (logical.h - 4) * scale};
    SDL_FRect inner = {(logical.x + 3) * scale, (logical.y + 3) * scale,
        (logical.w - 6) * scale, (logical.h - 6) * scale};
    return sv_ui_outline(renderer, output, rims[0]) &&
        sv_ui_outline(renderer, middle, rims[1]) &&
        sv_ui_outline(renderer, inner, rims[2]);
}

bool sv_ui_surface_with_rim(SDL_Renderer *renderer, SDL_FRect output, float scale, const SDL_Color rims[3])
{
    return renderer && scale > 0 && sv_ui_forged_frame(renderer,
        (SDL_FRect){output.x / scale, output.y / scale, output.w / scale, output.h / scale}, scale, rims);
}

bool sv_ui_dialog_frame(SDL_Renderer *renderer, SDL_FRect output, float scale, float header,
    const SvDialogFrameUi *style)
{
    float x = output.x + scale, y = output.y + scale;
    float right = output.x + output.w - scale, end = output.y + header;
    const SDL_Vertex vertices[] = {
        {{x, y}, style->header_top, {0}}, {{right, y}, style->header_top, {0}},
        {{right, end}, style->header_bottom, {0}}, {{x, end}, style->header_bottom, {0}}
    };
    const int indices[] = {0, 1, 2, 0, 2, 3};
    return sv_ui_surface_with_rim(renderer, output, scale, style->rims) &&
        sv_ui_fill(renderer, (SDL_FRect){x, end, output.w - 2 * scale, output.h - header - scale}, style->body) &&
        SDL_RenderGeometry(renderer, NULL, vertices, SDL_arraysize(vertices), indices, SDL_arraysize(indices)) &&
        SDL_SetRenderDrawColor(renderer, style->rule.r, style->rule.g, style->rule.b, style->rule.a) &&
        SDL_RenderLine(renderer, x, end, right, end) &&
        sv_ui_outline(renderer, output, style->border);
}
