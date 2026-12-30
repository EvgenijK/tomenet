#include "ui/resource-preparation.h"

void sv_native_store_reset(SDL_Renderer *renderer)
{
    SDL_PropertiesID props=SDL_GetRendererProperties(renderer);
    static const char *const keys[]={"sv.ui.store.atlas","sv.store.item-sheet"};
    for (size_t i=0;i<SDL_arraysize(keys);++i) {
        SDL_Texture *texture=SDL_GetPointerProperty(props,keys[i],NULL);
        if (texture) SDL_DestroyTexture(texture);
        SDL_ClearProperty(props,keys[i]);
    }
    SDL_ClearProperty(props,"sv.ui.store.missing");
    SDL_ClearProperty(props,"sv.store.no-sheet");
}

/* Original C027 artwork in one RGBA atlas. The renderer owns the texture,
 * including its lifetime across visits. A missing optional asset should not
 * block trade, or trigger disk reads on every frame. */
static SDL_Texture *store_atlas(Canvas *c)
{
    SDL_PropertiesID props=SDL_GetRendererProperties(c->renderer);
    const char *key="sv.ui.store.atlas";
    const char *missing="sv.ui.store.missing";
    SDL_Texture *atlas=SDL_GetPointerProperty(props,key,NULL);
    const char *library=c->layout->library;
    if (atlas || !library || !*library || SDL_GetBooleanProperty(props,missing,false))
        return atlas;

    SvFilePath path;
    if (!sv_file_path(&path,library,"xtra/sv/ui/store/atlas.png",SV_FILE_BUNDLED)) return NULL;
    SDL_Surface *surface=sv_resource_load_image(path.path,NULL);
    if (surface && surface->w==1536 && surface->h==1088)
        atlas=SDL_CreateTextureFromSurface(c->renderer,surface);
    SDL_DestroySurface(surface);
    if (!atlas || !SDL_SetTextureScaleMode(atlas,SDL_SCALEMODE_LINEAR) ||
        !SDL_SetTextureBlendMode(atlas,SDL_BLENDMODE_BLEND) ||
        !SDL_SetPointerProperty(props,key,atlas)) {
        if (atlas) SDL_DestroyTexture(atlas);
        SDL_SetBooleanProperty(props,missing,true);
        SDL_LogWarn(SDL_LOG_CATEGORY_RENDER,"Store artwork unavailable: %s",path.path);
        return NULL;
    }
    return atlas;
}

static const SDL_Color store_untinted={255,255,255,255};

static bool store_sprite(Canvas *c, SDL_FRect dst, SDL_FRect src, SDL_Color ink)
{
    if (dst.w<=0 || dst.h<=0) return true;
    SDL_Texture *atlas=store_atlas(c);
    return !atlas || (SDL_SetTextureColorMod(atlas,ink.r,ink.g,ink.b) &&
        SDL_SetTextureAlphaMod(atlas,ink.a) && SDL_RenderTexture(c->renderer,atlas,&src,&dst));
}

static bool store_vista(Canvas *c, SDL_FRect dst, bool underground)
{
    return store_sprite(c,dst,(SDL_FRect){0,underground?152:0,1520,152},store_untinted);
}

static bool store_crest(Canvas *c, SDL_FRect dst, int store_num)
{
    /* The dungeon templates repeat 0–9. The travelling merchant uses the
     * vacant slot 69. Unknown shops fall back to the general store scales. */
    int i=store_num;
    if (i>=STORE_GENERAL_DUN && i<=STORE_RUNE_DUN) i-=STORE_GENERAL_DUN;
    else if (i<=-2) i=STORE_PLAYER;
    else if (i==80) i=69;
    else if (i<0 || i>STORE_DUNGEON_INN) i=STORE_GENERAL;
    return store_sprite(c,dst,(SDL_FRect){96*(i%14),304+96*(i/14),96,96},store_untinted);
}

enum {
    STORE_ART_INVENTORY=-32, STORE_ART_EQUIPMENT, STORE_ART_BAGS, STORE_ART_RIGHT,
    STORE_ART_CLOSE, STORE_ART_COIN, STORE_ART_SHARE, STORE_ART_CHAT, STORE_ART_LEFT
};

/* Action numbers refer to ba_info, independent of the shortcut or BACT. */
static bool store_icon(Canvas *c, SDL_FRect dst, int action, SDL_Color ink)
{
    int i;
    switch (action) {
    case 1: case 59: i=0; break;                  /* sell, donate */
    case 2: case 55: i=1; break;                  /* buy, take */
    case 3: i=2; break;                          /* examine */
    case 4: i=3; break;                          /* steal */
    case 72: i=4; break;                         /* order */
    case 77: case 78: case 85: i=5; break;       /* repair */
    case 54: i=6; break;                         /* store item */
    case 82: i=13; break;                        /* contact owner */
    default:
        if (action<STORE_ART_INVENTORY || action>STORE_ART_LEFT) return true;
        i=6+action-STORE_ART_INVENTORY;
        if (action==STORE_ART_COIN) ink=store_untinted;
        if (action==STORE_ART_CLOSE && !store_atlas(c))
            return sv_ui_label(c->renderer,c->font,dst,"X",c->theme->store.text_size,c->scale,ink,true);
    }
    return store_sprite(c,dst,(SDL_FRect){1344+48*(i%4),304+48*(i/4),48,48},ink);
}

static bool store_service_vista(Canvas *c, SDL_FRect dst, int store_num)
{
    /* Crop the shared scenery around its medallion. Both layers must keep
     * the same scale, even when more service rows shorten the landscape. */
    static const unsigned char insignia[]={
        [14]=3,[15]=4,[16]=6,[17]=1,[18]=5,[19]=8,[20]=2,[21]=7,[23]=9,
        [24]=3,[25]=5,[26]=8,[27]=3,[30]=1,[31]=10,[32]=12,[33]=5,[35]=11,
        [36]=7,[37]=2,[80]=13
    };
    int i=store_num>=0 && store_num<(int)SDL_arraysize(insignia)?insignia[store_num]:0;
    if (dst.w<=0 || dst.h<=0) return true;
    float scale=SDL_max(dst.w/870,dst.h/264);
    float width=dst.w/scale, height=dst.h/scale;
    float y=SDL_clamp(139-height/2,0,264-height);
    SDL_FRect art={435-width/2,800+y,width,height};
    float size=SDL_min(64*scale,SDL_min(dst.w,dst.h));
    SDL_FRect icon={dst.x+(dst.w-size)/2,dst.y+(139-y)*scale-size/2,size,size};
    return store_sprite(c,dst,art,store_untinted) &&
        store_sprite(c,icon,(SDL_FRect){1280+64*(i%4),800+64*(i/4),64,64},store_untinted);
}

static bool store_dice(Canvas *c, SDL_FRect dst)
{
    return store_sprite(c,dst,(SDL_FRect){880,800,360,195},store_untinted);
}
