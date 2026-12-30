#include "login/ui/character-creation-layout.h"
#include "login/ui/scale.h"
#include "ui/cursor.h"
#include "ui/font.h"
/* D shell, derived from tomenet_interface/login.html in the external UX prototype.
 * Source commit: 1bb2d5d45b9001bf2a6f2084f78184c29a73fca7. See docs/evidence/sv-login/PROVENANCE.md. */
#include "login/ui/login-shell.h"
#include "login/ui/server-selection-layout.h"
#include "login/ui/login-shell-layout.h"
#include "ui/widget-settings-config.h"
#include "login/motd/motd-colors.h"
#include "login/login-view.h"
#include "login/chronicle.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <png.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../../../../lib/xtra/sv/login/logo-data.h"

#define SHELL_PROPERTY "sv.login.shell"
#define TEXT_CACHE_SIZE 128
enum { BACKGROUND_SHOW_MS = 30000, BACKGROUND_FADE_MS = 2000 };
typedef struct {
    SDL_Thread *thread;
    SDL_AtomicInt ready;
    SDL_Surface *surface;
    char path[8192], error[256];
    int output_width, output_height, lower, count;
    float scale;
} BackgroundLoad;
typedef struct {
    SDL_Texture *texture;
    char value[256];
    float size, width, height;
    SDL_Color color;
    bool bold;
} TextCache;
typedef struct {
    TTF_Font *font, *heading;
    SvFont *selected_text;
    TextCache text[TEXT_CACHE_SIZE];
    unsigned next_text;
    SDL_Texture *background[2], *icons[6][2], *doors[2], *exit_button, *motd_texture, *glow;
    int background_lower[2],background_count[2];
    SvMotd motd;
    float motd_available_w,motd_available_h;
    int motd_raster_width,motd_raster_height;
    float motd_dpi;
    uint32_t motd_tick;
    bool motd_valid;
    char directory[4096];
    unsigned current, previous;
    Uint64 elapsed, last, frame, rotation, previous_rotation;
    bool reduced;
    BackgroundLoad *next_background;
} Shell;
static void close_background_load(BackgroundLoad *load)
{
    if(!load)return;
    if(load->thread)SDL_WaitThread(load->thread,NULL);
    SDL_DestroySurface(load->surface);
    SDL_free(load);
}
static const char *const backgrounds[] = {
    "cirith_ungol_ascii_seed06.png",
    "cloud_planes_ascii_seed14.png",
    "erebor_ascii_seed19.png",
    "halls_of_mandos_ascii_seed9.png",
    "heart_of_earth_ascii_seed17.png",
    "helcaraxe_ascii_seed31.png",
    "illusory_castle_ascii_seed16.png",
    "land_of_rhun_ascii_seed36.png",
    "mirkwood_ascii_seed01.png",
    "moria_ascii_seed22.png",
    "mount_doom_ascii_seed24.png",
    "nether_realm_depth195_ascii_seed34.png",
    "old_forest_ascii_seed04.png",
    "orc_caves_ascii_3168x1584.png",
    "sacred_land_of_mountains_ascii_seed70.png",
    "sandworm_lair_ascii_seed31.png",
    "small_water_cave_ascii_seed44.png",
    "submerged_ruins_ascii_seed01.png",
    "training_tower_ascii_seed404.png",
};
static void SDLCALL close_shell(void *unused, void *value)
{
    (void)unused;
    Shell *s=value;
    close_background_load(s->next_background);
    for (int i=0;i<2;++i) SDL_DestroyTexture(s->background[i]);
    for (int i=0;i<6;++i)for(int state=0;state<2;++state) SDL_DestroyTexture(s->icons[i][state]);
    for (int i=0;i<2;++i) SDL_DestroyTexture(s->doors[i]);
    SDL_DestroyTexture(s->exit_button);
    for(unsigned i=0;i<TEXT_CACHE_SIZE;++i) SDL_DestroyTexture(s->text[i].texture);
    SDL_DestroyTexture(s->motd_texture);
    SDL_DestroyTexture(s->glow);
    sv_font_close(s->selected_text);
    if (s->font) TTF_CloseFont(s->font);
    if (s->heading) TTF_CloseFont(s->heading);
    SDL_free(s);
}
/* Three box convolutions approximate CSS Gaussian blur at the decoded
 * resolution. O(pixels) preparation needs one temporary surface, only when
 * loading artwork or changing the blur kernel, never on an ordinary frame. */
static void background_box(SDL_Surface *source,SDL_Surface *target,int radius,bool vertical)
{
    int lines=vertical?source->w:source->h,length=vertical?source->h:source->w;
    int step=vertical?source->pitch:4,line_step=vertical?4:source->pitch;
    int target_step=vertical?target->pitch:4,target_line=vertical?4:target->pitch;
    int count=radius*2+1;
    for(int line=0;line<lines;++line) {
        Uint8 *in=(Uint8 *)source->pixels+line*line_step;
        Uint8 *out=(Uint8 *)target->pixels+line*target_line;
        int sums[4]={0};
        for(int k=-radius;k<=radius;++k) {
            Uint8 *pixel=in+SDL_clamp(k,0,length-1)*step;
            for(int c=0;c<4;++c)sums[c]+=pixel[c];
        }
        for(int pos=0;pos<length;++pos) {
            for(int c=0;c<4;++c)out[pos*target_step+c]=(Uint8)((sums[c]+count/2)/count);
            Uint8 *remove=in+SDL_clamp(pos-radius,0,length-1)*step;
            Uint8 *add=in+SDL_clamp(pos+radius+1,0,length-1)*step;
            for(int c=0;c<4;++c)sums[c]+=add[c]-remove[c];
        }
    }
}
static void background_kernel_size(int width,int height,int w,int h,float scale,
                                   int *lower,int *low_count)
{
    if(scale<=0)scale=1;
    float fit=SDL_max((float)w/width,(float)h/height)*1.1024f;
    /* CSS 2 logical px, scaled by the 1.04 layer transform, expressed in
     * source pixels before cover sampling. Flight adds at most 1.4%. */
    float sigma=2.08f*scale/fit;
    *lower=(int)SDL_floorf(SDL_sqrtf(4*sigma*sigma+1));
    if(!(*lower&1))--*lower;
    *lower=SDL_max(1,*lower);
    *low_count=(int)SDL_roundf((12*sigma*sigma-3*(*lower)*(*lower)-12*(*lower)-9)/(-4*(*lower)-4));
}
static void background_kernel(SDL_Renderer *r,int width,int height,int *lower,int *low_count)
{
    int w=width,h=height;
    SDL_GetCurrentRenderOutputSize(r,&w,&h);
    background_kernel_size(width,height,w,h,sv_login_ui_scale(SDL_GetRenderWindow(r)),lower,low_count);
}
static bool filter_background(SDL_Surface *surface,int lower,int low_count)
{
    SDL_Surface *scratch=SDL_CreateSurface(surface->w,surface->h,SDL_PIXELFORMAT_RGBA32);
    if(!scratch)return false;
    /* CSS contrast(.78) precedes blur(2px), centered on the midpoint. */
    for(int y=0;y<surface->h;++y) {
        Uint8 *row=(Uint8 *)surface->pixels+y*surface->pitch;
        for(int x=0;x<surface->w;++x)
            for(int c=0;c<3;++c)row[x*4+c]=(Uint8)SDL_roundf(row[x*4+c]*.78f+255*.11f);
    }
    for(int pass=0;pass<3;++pass) {
        int radius=((pass<low_count?lower:lower+2)-1)/2;
        background_box(surface,scratch,radius,false);
        background_box(scratch,surface,radius,true);
    }
    SDL_DestroySurface(scratch);
    return true;
}
static SDL_Surface *decode_image(const char *path)
{
    png_image png={0}; png.version=PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&png,path)) {
        SDL_SetError("B2 background unavailable: %s",path); return NULL;
    }
    png.format=PNG_FORMAT_RGBA;
    SDL_Surface *surface=SDL_CreateSurface((int)png.width,(int)png.height,SDL_PIXELFORMAT_RGBA32);
    if (!surface || !png_image_finish_read(&png,NULL,surface->pixels,surface->pitch,NULL)) {
        png_image_free(&png); SDL_DestroySurface(surface);
        SDL_SetError("B2 background decode failed: %s",path); return NULL;
    }
    png_image_free(&png);
    return surface;
}
static int SDLCALL prepare_background(void *opaque)
{
    BackgroundLoad *load=opaque;
    SDL_Surface *surface=decode_image(load->path);
    if(surface) {
        background_kernel_size(surface->w,surface->h,load->output_width,
            load->output_height,load->scale,&load->lower,&load->count);
        if(!filter_background(surface,load->lower,load->count)) {
            SDL_DestroySurface(surface);surface=NULL;
        }
    }
    load->surface=surface;
    if(!surface)SDL_strlcpy(load->error,SDL_GetError(),sizeof(load->error));
    SDL_SetAtomicInt(&load->ready,1);
    return 0;
}
static bool queue_background(SDL_Renderer *r,Shell *s)
{
    if(s->reduced || s->next_background)return true;
    BackgroundLoad *load=SDL_calloc(1,sizeof(*load));
    if(!load)return false;
    SDL_snprintf(load->path,sizeof(load->path),"%s/%s",s->directory,backgrounds[(s->current+1)%19]);
    if(!SDL_GetCurrentRenderOutputSize(r,&load->output_width,&load->output_height)) {
        SDL_free(load);return false;
    }
    load->scale=sv_login_ui_scale(SDL_GetRenderWindow(r));
    load->thread=SDL_CreateThread(prepare_background,"sv-login-background",load);
    if(!load->thread) {SDL_free(load);return false;}
    s->next_background=load;
    return true;
}
static SDL_Texture *load_filtered_image(SDL_Renderer *r,Shell *s,const char *name,int *lower,int *count)
{
    char path[8192];
    SDL_snprintf(path,sizeof(path),"%s/%s",s->directory,name);
    SDL_Surface *surface=decode_image(path);
    if(!surface)return NULL;
    if(lower) {
        background_kernel(r,surface->w,surface->h,lower,count);
        if(!filter_background(surface,*lower,*count)) {SDL_DestroySurface(surface);return NULL;}
    }
    SDL_Texture *texture=SDL_CreateTextureFromSurface(r,surface);
    SDL_DestroySurface(surface);
    if (texture) SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_LINEAR);
    return texture;
}
static SDL_Texture *load_image(SDL_Renderer *r,Shell *s,const char *name)
{ return load_filtered_image(r,s,name,NULL,NULL); }
static SDL_Texture *image(SDL_Renderer *r,Shell *s,unsigned index,int slot)
{ return load_filtered_image(r,s,backgrounds[index],&s->background_lower[slot],&s->background_count[slot]); }
bool sv_login_shell_reset(SDL_Renderer *r)
{
    Shell *s=SDL_GetPointerProperty(SDL_GetRendererProperties(r),SHELL_PROPERTY,NULL);
    if (!s) return true;
    close_background_load(s->next_background);s->next_background=NULL;
    for(int i=0;i<2;++i) {SDL_DestroyTexture(s->background[i]);s->background[i]=NULL;}
    for(int i=0;i<6;++i)for(int state=0;state<2;++state) {SDL_DestroyTexture(s->icons[i][state]);s->icons[i][state]=NULL;}
    for(unsigned i=0;i<TEXT_CACHE_SIZE;++i) {
        SDL_DestroyTexture(s->text[i].texture);s->text[i].texture=NULL;
    }
    for(int i=0;i<2;++i) {SDL_DestroyTexture(s->doors[i]);s->doors[i]=NULL;}
    SDL_DestroyTexture(s->exit_button);s->exit_button=NULL;
    s->next_text=0;
    SDL_DestroyTexture(s->glow);s->glow=NULL;
    SDL_DestroyTexture(s->motd_texture);s->motd_texture=NULL;s->motd_valid=false;
    s->background[0]=image(r,s,s->current,0);
    for(int i=0;i<6;++i)for(int state=0;state<2;++state) {
        char name[32];SDL_snprintf(name,sizeof(name),state?"realm-%d-hover.png":"realm-%d.png",i);
        s->icons[i][state]=load_image(r,s,name);
        if(!s->icons[i][state])return false;
    }
    for(int i=0;i<2;++i) {
        s->doors[i]=load_image(r,s,i?"server-door-open.png":"server-door.png");
        if(!s->doors[i])return false;
    }
    s->exit_button=load_image(r,s,"exit-button.png");
    return s->exit_button && s->background[0] && queue_background(r,s);
}
bool sv_login_shell_open_options(SDL_Renderer *r,const char *library,
                                SvLoginShellOptions options)
{
    Shell *s=SDL_calloc(1,sizeof(*s));
    if (!s) return false;
    char path[8192];
    if (SDL_snprintf(s->directory,sizeof(s->directory),"%s/xtra/sv/login",library)>=(int)sizeof(s->directory)) {
        close_shell(NULL,s); return SDL_SetError("B2 resource path too long");
    }
    SDL_snprintf(path,sizeof(path),"%s/LiberationMono-Regular.ttf",s->directory);
    s->font=TTF_OpenFont(path,14);
    if (options.text_font_path) {
        s->selected_text=sv_font_open_file(options.text_font_path);
        if (!s->selected_text) { close_shell(NULL,s); return false; }
    }
    SDL_snprintf(path,sizeof(path),"%s/LiberationSerif-Regular.ttf",s->directory);
    s->heading=TTF_OpenFont(path,19);
    s->reduced=options.reduced_motion;
    s->current=options.background_selected?options.background%19:(unsigned)(SDL_GetTicksNS()%19);
    s->last=SDL_GetTicks();
    if (!s->font || !s->heading) {close_shell(NULL,s);return false;}
    if (!SDL_SetPointerPropertyWithCleanup(SDL_GetRendererProperties(r),SHELL_PROPERTY,s,close_shell,NULL)) {
        close_shell(NULL,s);return false;
    }
    return sv_login_shell_reset(r);
}
bool sv_login_shell_open(SDL_Renderer *r,const char *library)
{
    return sv_login_shell_open_options(r,library,(SvLoginShellOptions){0});
}
static bool box(SDL_Renderer *r,SvLoginRect b,float scale,SDL_Color c,bool outline)
{
    SDL_FRect rect={b.x*scale,b.y*scale,b.w*scale,b.h*scale};
    return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a) &&
        (outline?SDL_RenderRect(r,&rect):SDL_RenderFillRect(r,&rect));
}
/* Pixel-wide alpha fringes smooth rounded CSS edges on both software and
 * GPU renderers. Geometry remains in logical units at the current DPI. */
static bool roundbox(SDL_Renderer *r,SvLoginRect b,float radius,float scale,SDL_Color color,bool outline)
{
    enum { N=68, RINGS=4 };
    SDL_Vertex vertices[N*RINGS+1];int indices[N*6*3];
    float aa=.5f/scale;
    float inset[4]={-aa,aa,1-aa,1+aa};
    int rings=outline?4:2,nindices=0;
    radius=SDL_min(radius,SDL_min(b.w,b.h)/2);
    for(int ring=0;ring<rings;++ring) {
        float d=inset[ring],rad=SDL_max(0,radius-d);
        float alpha=ring==0 || (outline && ring==3)?0:color.a/255.f;
        for(int corner=0;corner<4;++corner)for(int step=0;step<17;++step) {
            int i=corner*17+step;
            float angle=(-90+corner*90+step*90.f/16)*3.14159265f/180;
            float cx=b.x+(corner<2?b.w-radius:radius),cy=b.y+(corner==0 || corner==3?radius:b.h-radius);
            vertices[ring*N+i]=(SDL_Vertex){.position={(cx+rad*SDL_cosf(angle))*scale,
                (cy+rad*SDL_sinf(angle))*scale},.color={color.r/255.f,color.g/255.f,color.b/255.f,alpha}};
        }
        if(ring)for(int i=0;i<N;++i) {
            int a=(ring-1)*N+i,bb=(ring-1)*N+(i+1)%N,c=ring*N+i,d2=ring*N+(i+1)%N;
            int pair[]={a,bb,c,bb,d2,c};
            for(int k=0;k<6;++k)indices[nindices++]=pair[k];
        }
    }
    if(!outline) {
        vertices[rings*N]=(SDL_Vertex){.position={(b.x+b.w/2)*scale,(b.y+b.h/2)*scale},
            .color={color.r/255.f,color.g/255.f,color.b/255.f,color.a/255.f}};
        for(int i=0;i<N;++i) {indices[nindices++]=rings*N;indices[nindices++]=N+i;indices[nindices++]=N+(i+1)%N;}
    }
    return SDL_RenderGeometry(r,NULL,vertices,rings*N+(!outline),indices,nindices);
}
bool sv_login_shell_roundrect(SDL_Renderer *r,SDL_FRect rect,float radius,
                              float scale,SDL_Color color,bool outline)
{
    return roundbox(r,(SvLoginRect){rect.x,rect.y,rect.w,rect.h},radius,scale,color,outline);
}
/* D ::before: vertical black veil and a subtle gold radial glow. The
 * tiny radial mask is created once; the renderer interpolates it at output DPI. */
static bool background_veil(SDL_Renderer *r,Shell *s,int width,int height)
{
    if(!s->glow) {
        SDL_Surface *surface=SDL_CreateSurface(128,128,SDL_PIXELFORMAT_RGBA32);
        if(!surface)return false;
        for(int y=0;y<128;++y)for(int x=0;x<128;++x) {
            float dx=(x+.5f)/128-.5f,dy=(y+.5f)/128-.38f;
            float distance=SDL_sqrtf(dx*dx/.25f+dy*dy/.3844f);
            Uint8 *pixel=(Uint8 *)surface->pixels+y*surface->pitch+x*4;
            pixel[0]=146;pixel[1]=112;pixel[2]=52;
            pixel[3]=(Uint8)(20.4f*SDL_max(0,1-distance/.7354f));
        }
        s->glow=SDL_CreateTextureFromSurface(r,surface);SDL_DestroySurface(surface);
        if(!s->glow || !SDL_SetTextureBlendMode(s->glow,SDL_BLENDMODE_BLEND) ||
           !SDL_SetTextureScaleMode(s->glow,SDL_SCALEMODE_LINEAR))return false;
    }
    SDL_Vertex vertices[]={
        {.position={0,0},.color={0,0,0,.44f}},
        {.position={(float)width,0},.color={0,0,0,.44f}},
        {.position={(float)width,(float)height},.color={0,0,0,.56f}},
        {.position={0,(float)height},.color={0,0,0,.56f}}};
    const int indices[]={0,1,2,0,2,3};
    return SDL_RenderGeometry(r,NULL,vertices,4,indices,6) && SDL_RenderTexture(r,s->glow,NULL,NULL);
}
static bool text_style(SDL_Renderer *r,Shell *s,const char *value,float x,float y,
                 float points,float scale,SDL_Color color,bool bold)
{
    if (!*value) return true;
    char clean[256];size_t n=0;
    for (;value[n] && n+1<sizeof(clean);++n)
        clean[n]=(unsigned char)value[n]>=32?value[n]:' ';
    clean[n]=0;
    float size=points*scale;
    TextCache *cached=NULL;
    for(unsigned i=0;i<TEXT_CACHE_SIZE;++i) {
        TextCache *entry=&s->text[i];
        if(entry->texture && entry->size==size && entry->bold==bold && !strcmp(entry->value,clean) &&
           entry->color.r==color.r && entry->color.g==color.g &&
           entry->color.b==color.b && entry->color.a==color.a) {cached=entry;break;}
    }
    if(!cached) {
        SDL_Surface *surface;
        if (s->selected_text) surface=sv_font_render_surface(s->selected_text,clean,points,scale,color,bold);
        else {
            TTF_SetFontStyle(s->font,bold?TTF_STYLE_BOLD:TTF_STYLE_NORMAL);
            if (!TTF_SetFontSize(s->font,size)) return false;
            surface=TTF_RenderText_Blended(s->font,clean,0,color);
            TTF_SetFontStyle(s->font,TTF_STYLE_NORMAL);
        }
        if (!surface) return false;
        SDL_Texture *texture=SDL_CreateTextureFromSurface(r,surface);
        if(!texture) {SDL_DestroySurface(surface);return false;}
        cached=&s->text[s->next_text++%TEXT_CACHE_SIZE];
        SDL_DestroyTexture(cached->texture);
        *cached=(TextCache){.texture=texture,.size=size,.width=(float)surface->w,
                            .height=(float)surface->h,.color=color,.bold=bold};
        SDL_strlcpy(cached->value,clean,sizeof(cached->value));
        SDL_DestroySurface(surface);
    }
    SDL_FRect rect={x*scale,y*scale,cached->width,cached->height};
    return SDL_RenderTexture(r,cached->texture,NULL,&rect);
}
static bool text(SDL_Renderer *r,Shell *s,const char *value,float x,float y,
                 float points,float scale,SDL_Color color)
{ return text_style(r,s,value,x,y,points,scale,color,false); }
/* Use exactly the output font size/style used by text_style. A nominal
 * monospace advance is not reliable after hinting or synthetic bold at DPI. */
static bool text_width(Shell *s,const char *value,float points,float scale,bool bold,float *width)
{
    int w,h;
    bool ok;
    if (s->selected_text) ok=sv_font_measure(s->selected_text,value,points,scale,&w,&h,bold);
    else {
        TTF_SetFontStyle(s->font,bold?TTF_STYLE_BOLD:TTF_STYLE_NORMAL);
        ok=TTF_SetFontSize(s->font,points*scale) && TTF_GetStringSize(s->font,value,0,&w,&h);
        TTF_SetFontStyle(s->font,TTF_STYLE_NORMAL);
    }
    if(ok)*width=w/scale;
    return ok;
}
bool sv_login_shell_measure(SDL_Renderer *r,const char *value,float size,
                            float scale,bool heading,float *width)
{
    Shell *s=SDL_GetPointerProperty(SDL_GetRendererProperties(r),SHELL_PROPERTY,NULL);
    if(!s || !width || scale<=0)return false;
    if(!heading)return text_width(s,value,size,scale,false,width);
    int w,h;
    bool ok=TTF_SetFontSize(s->heading,size*scale) && TTF_GetStringSize(s->heading,value,0,&w,&h);
    if(ok)*width=w/scale;
    return ok;
}
/* Preserve the shared logical hint advances while rasterizing at output DPI.
 * Only this fixed-width paragraph compensates for FreeType pixel hinting. */
static bool hint_text(SDL_Renderer *r,Shell *s,const char *value,float x,float y,
                      float width,float scale,SDL_Color color)
{
    float actual,sx,sy;
    if(!text_width(s,value,SV_SERVER_HINT_TEXT_SIZE,scale,false,&actual) || actual<=0 ||
       !SDL_GetRenderScale(r,&sx,&sy))return false;
    float factor=width/actual;
    if(!SDL_SetRenderScale(r,sx*factor,sy))return false;
    bool ok=text(r,s,value,x/factor,y,SV_SERVER_HINT_TEXT_SIZE,scale,color);
    bool restored=SDL_SetRenderScale(r,sx,sy);
    return ok && restored;
}
static bool server_shortcuts(SDL_Renderer *r, Shell *s, const SvServerSelectionUi *ui,
    const SvServerSelectionLayout *layout, float scale, size_t count, const SvEndpointView *input)
{
    char last[2]={(char)('a'+(count?SDL_min(count,26)-1:0)),0};
    const char *pieces[]={"↑"," ","↓"," select · ","a","–",last," select directly · ","Enter"," connect · press ","Q"," for direct connection"};
    for (unsigned i = 0; i < SV_SERVER_HINT_COUNT; ++i) {
        SvLoginRect rect = layout->hints[i];
        bool key = sv_server_hint_key(i);
        const SvUiPaint *paint = &ui->hint_key.normal;
        if (i == SV_SERVER_HINT_DIRECT) {
            if (input->list_focus_manual) paint = &ui->hint_key.keyboard_focus;
            else if (input->hover_manual) paint = &ui->hint_key.hover;
        }
        if (key && (!roundbox(r,rect,ui->hint_radius,scale,paint->background,false) ||
                    !roundbox(r,rect,ui->hint_radius,scale,paint->border,true))) return false;
        float inset = key ? SV_SERVER_HINT_TEXT_INSET : 0;
        if (!hint_text(r,s,pieces[i],rect.x+inset,rect.y+2,rect.w-2*inset,scale,
                       key ? paint->text : ui->hint_text)) return false;
    }
    return true;
}
static SDL_Color flame(unsigned row,unsigned column,Uint64 frame,bool reduced)
{
    static const SDL_Color colors[]={{0,0,0,255},{255,141,0,255},{183,0,0,255},{255,255,0,255},{255,48,48,255}};
    static const unsigned still[]={2,3,2,2,4,2};
    unsigned hash=(unsigned)frame*1664525u+column*1013904223u+row*374761393u;
    unsigned color=still[row];
    if (!reduced) {
        hash^=hash>>13;
        color=row==0?(hash%2?0:hash%3?3:2):row==1?(hash%5>2?1:3):
            row==2 || row==3?(hash%7==6?3:hash%3>1?2:4):
            row==4?(hash%5==0?2:4):(hash%6?2:hash%2?1:4);
    }
    return colors[color];
}
static bool logo(SDL_Renderer *r,Shell *s,SvLoginRect rect,float scale)
{
    float cw=rect.w/80, ch=rect.h/6;
    for (unsigned row=0;row<6;++row) for (unsigned col=0;col<80;++col) {
        char c=logo_lines[row][col];
        if (c==' ' || c=='|') continue;
        SDL_Color color=flame(row,col,s->frame,s->reduced);
        SvLoginRect cell={rect.x+col*cw,rect.y+row*ch,cw,ch};
        if (c=='#') {
            cell.x=SDL_floorf(cell.x*scale)/scale;cell.y=SDL_floorf(cell.y*scale)/scale;
            cell.w+=1/scale;cell.h+=1/scale;
            if (!box(r,cell,scale,color,false)) return false;
        }
        else if (c=='^') {
            unsigned hash=(unsigned)s->frame*1664525u+col*1013904223u;
            hash^=hash>>13;
            char glyph[2]={s->reduced?'^':"')(."[hash%4],0};
            if (!text(r,s,glyph,cell.x,cell.y,ch*.83f,scale,color)) return false;
        } else {
            bool left=(col>0 && logo_lines[row][col-1]=='#') || (col<79 && logo_lines[row][col+1]==' ');
            SDL_FPoint a={cell.x*scale,cell.y*scale},b={(cell.x+cw)*scale,cell.y*scale},
                       d={cell.x*scale,(cell.y+ch)*scale},e={(cell.x+cw)*scale,(cell.y+ch)*scale};
            SDL_FColor fc={color.r/255.f,color.g/255.f,color.b/255.f,1};
            SDL_Vertex v[3]={0};
            v[0].position=c=='\\'?(left?a:a):(left?a:b);
            v[1].position=c=='\\'?(left?d:b):(left?b:e);
            v[2].position=c=='\\'?e:d;
            for(int i=0;i<3;++i)v[i].color=fc;
            if(!SDL_RenderGeometry(r,NULL,v,3,NULL,0))return false;
        }
    }
    return true;
}
/* Shared account decoration: account consumer owns placement; the shell owns
 * elapsed animation and text/font resources. Narrow layouts omit this call. */
bool sv_login_shell_torches(SDL_Renderer *r,float left,float right,float top,float scale)
{
    Shell *s=SDL_GetPointerProperty(SDL_GetRendererProperties(r),SHELL_PROPERTY,NULL);
    if(!s)return false;
    static const char *const glyphs[]={"^","*","#","|","|","|","|","~"};
    for(unsigned side=0;side<2;++side)for(unsigned row=0;row<8;++row) {
        char animated[2]={0};
        const char *glyph=glyphs[row];
        if(!s->reduced && row<2) {
            unsigned hash=(unsigned)s->frame*1664525u+(side*7+row)*1013904223u;
            hash^=hash>>13;
            animated[0]=row==0?"')(."[hash%4]:"0o*"[hash%3];
            glyph=animated;
        }
        SDL_Color color=row<3?(s->reduced?(SDL_Color){183,0,0,255}:
            flame(row==2?5:2,side+row*7,s->frame,false)):
            row==7?(SDL_Color){85,89,80,255}:(SDL_Color){140,101,15,255};
        float x=side?right:left,y=top+row*17.2f;
        if(row>=3 && row<7 && !text_style(r,s,glyph,x+1,y,20,scale,
                                         (SDL_Color){53,38,10,255},true))return false;
        if(!text_style(r,s,glyph,x,y,20,scale,color,true))return false;
    }
    return true;
}
bool sv_login_shell_text(SDL_Renderer *r,const char *value,float x,float y,
                         float size,float scale,SDL_Color color)
{
    Shell *s=SDL_GetPointerProperty(SDL_GetRendererProperties(r),SHELL_PROPERTY,NULL);
    return s && text(r,s,value,x,y,size,scale,color);
}

bool sv_login_shell_heading(SDL_Renderer *r,const char *value,float x,float y,
                            float size,float scale,SDL_Color color)
{
    Shell *s=SDL_GetPointerProperty(SDL_GetRendererProperties(r),SHELL_PROPERTY,NULL);
    if(!s || !TTF_SetFontSize(s->heading,size*scale))return false;
    SDL_Surface *surface=TTF_RenderText_Blended(s->heading,value,0,color);
    if(!surface)return false;
    SDL_Texture *texture=SDL_CreateTextureFromSurface(r,surface);
    SDL_FRect rect={x*scale,y*scale,(float)surface->w,(float)surface->h};
    SDL_DestroySurface(surface);
    bool ok=texture && SDL_RenderTexture(r,texture,NULL,&rect);
    SDL_DestroyTexture(texture);
    return ok;
}

/* Wrap public UTF-8 at word boundaries. Glyph preparation stays at output DPI;
 * no source/news pixels are cached or scaled as a fixed-size UI surface. */
static bool news_text(SDL_Renderer *r,Shell *s,const char *value,float x,float y,float width,
                      float scale,SDL_Color color,const SvChronicleUi *ui,bool draw,float *height)
{
    size_t columns=(size_t)SDL_max(1,SDL_floorf(width/(7.2f*(ui->text_size/12.f))));
    float used=0;
    while(*value) {
        size_t end=0,space=0,characters=0;
        while(value[end] && value[end]!='\n' && characters<columns && end<sizeof(((TextCache *)0)->value)-5) {
            if(value[end]==' ')space=end;
            ++end;
            while(((unsigned char)value[end]&0xc0)==0x80)++end;
            ++characters;
        }
        if(value[end] && value[end]!='\n' && space)end=space;
        char line[256];SDL_memcpy(line,value,end);line[end]=0;
        if(draw && !text(r,s,line,x,y+used,ui->text_size,scale,color))return false;
        used+=ui->line_step;value+=end;
        if(*value=='\n')++value;
        while(*value==' ')++value;
    }
    *height=used;return true;
}
static bool chronicle(SDL_Renderer *r,Shell *s,SvLoginRect area,float scale,
                      const SvEndpointView *input,const SvChronicleUi *ui)
{
    if(area.w<=0 || area.h<=0)return true;
    const SvChronicleSnapshot *snapshot=input->chronicle;
    float width=area.w-2*ui->inset,heights[SV_CHRONICLE_EVENTS],total=0;
    size_t count=snapshot?snapshot->count:0;
    for(size_t i=0;i<count;++i) {
        float height;
        if(!news_text(r,s,snapshot->events[i].text,0,0,width,scale,ui->panel.text,ui,false,&height))return false;
        heights[i]=height+ui->body_top+ui->event_gap;total+=heights[i];
    }
    SDL_Rect clip={(int)(area.x*scale),(int)(area.y*scale),(int)(area.w*scale),(int)(area.h*scale)};
    if(!box(r,area,scale,ui->panel.background,false) || !SDL_SetRenderClipRect(r,&clip))return false;
    bool ok=true;
    float x=area.x+ui->inset;
    float y=area.y+ui->top-SDL_clamp(input->chronicle_scroll,0,1)*SDL_max(0,total-area.h+ui->top+ui->bottom);
    static const char *const regions[]={"EU","NA","APAC"};
    for(size_t i=0;ok && i<count;++i) {
        const SvChronicleEvent *event=&snapshot->events[i];
        if(y+heights[i]>area.y && y<area.y+area.h) {
            float ignored;unsigned rgb=event->color;
            SDL_Color color={(Uint8)(((rgb>>16)&255)*.78f+255*.22f),
                             (Uint8)(((rgb>>8)&255)*.78f+255*.22f),
                             (Uint8)((rgb&255)*.78f+255*.22f),255};
            SvLoginRect badge={x,y,ui->badge_width,ui->badge_height};
            float date_x=x+ui->badge_width+ui->date_gap,meta_y=y+ui->meta_top;
            ok=(i==0 || box(r,(SvLoginRect){area.x+ui->divider_inset,y-ui->divider_gap,
                    SDL_max(0,area.w-2*ui->divider_inset),1},scale,ui->panel.border,false)) &&
               (!ui->badge.background.a || box(r,badge,scale,ui->badge.background,false)) &&
               box(r,badge,scale,ui->badge.border,true) &&
               text(r,s,regions[event->server<3?event->server:0],x+ui->badge_inset,meta_y,ui->meta_size,scale,ui->badge.text) &&
               text(r,s,event->date_label,date_x,meta_y,ui->meta_size,scale,ui->date) &&
               news_text(r,s,event->text,x,y+ui->body_top,width,scale,color,ui,true,&ignored);
        }
        y+=heights[i];
    }
    if(!count) {
        const char *message=snapshot && snapshot->loading?"Loading World Chronicle...":
            snapshot && !snapshot->failed_sources?"No recent events.":"World Chronicle unavailable.";
        float ignored;
        ok=news_text(r,s,message,area.x+ui->empty_inset,area.y+ui->empty_top,width,scale,ui->panel.text,ui,true,&ignored);
    } else if(snapshot->failed_sources || snapshot->loading) {
        float ignored;
        ok=ok && news_text(r,s,snapshot->loading?"Updating other sources...":"Some sources unavailable.",
                           x,y+ui->status_gap,width,scale,ui->panel.text,ui,true,&ignored);
    }
    return SDL_SetRenderClipRect(r,NULL) && ok;
}

static bool server_list(SDL_Renderer *r, Shell *s, const SvServerSelectionUi *ui,
    const SvServerSelectionLayout *layout, const SvEndpoint *endpoint,
    const SvEndpointView *input, float scale)
{
    SvLoginLayout l = layout->shell;
    bool interactive = endpoint->phase == SV_ENDPOINT_LIST;
    if (interactive)
        sv_cursor_interactive(r,(SDL_FRect){l.manual.x*scale,l.manual.y*scale,l.manual.w*scale,l.manual.h*scale});
    if (!server_shortcuts(r,s,ui,layout,scale,endpoint->server_count,input)) return false;
    /* Rows reach both horizontal list edges. Round outward and retain the
     * one-output-pixel antialias fringe instead of clipping their borders. */
    int clip_left=(int)SDL_floorf(l.list.x*scale)-1;
    int clip_right=(int)SDL_ceilf((l.list.x+l.list.w)*scale)+1;
    SDL_Rect clip={clip_left,(int)(l.list.y*scale),clip_right-clip_left,(int)(l.list.h*scale)};
    if(!SDL_SetRenderClipRect(r,&clip))return false;
    bool ok=true;
    if(!endpoint->server_count)ok=text(r,s,"No server list available.",l.list.x+12,l.list.y+14,14,scale,ui->panel.text);
    for(size_t i=l.first;ok && i<endpoint->server_count && i<l.first+l.rows;++i) {
        SvLoginRect row=sv_login_row(ui,l,i),door=sv_login_server_door(ui,row);
        if (interactive) {
            SvLoginRect hit = sv_login_server_row_hit(l,row);
            sv_cursor_interactive(r,(SDL_FRect){hit.x*scale,hit.y*scale,hit.w*scale,hit.h*scale});
        }
        const SvServer *server=&endpoint->servers[i];
        bool selected=i==endpoint->selected;
        bool hover=input && input->hover==i;
        bool door_hover=hover && input->hover_enter;
        if(l.group_headers & (UINT32_C(1)<<i)) {
            bool official=sv_login_server_official(server);
            ok=text(r,s,official?"OFFICIAL SERVERS":"UNOFFICIAL SERVERS",row.x,row.y-ui->group_height,11,scale,
                        official?ui->group_title:ui->muted) &&
               box(r,(SvLoginRect){row.x,row.y-10,row.w,1},scale,ui->group_rule,false);
            if(!ok)break;
        }
        char address[128],health[48],badge[4],detail_text[128],count_text[48];
        SDL_snprintf(badge,sizeof(badge),"%c",(int)('a'+i));
        if(server->ping_ms>=0)SDL_snprintf(health,sizeof(health),"%d ms",server->ping_ms);
        else SDL_strlcpy(health,server->ping_ms==-1?"ping pending":"ping unavailable",sizeof(health));
        if(server->metadata_available)
            SDL_snprintf(count_text,sizeof(count_text),"%u %s",server->player_count,
                         server->player_count==1?"player":"players");
        else SDL_strlcpy(count_text,"players unavailable",sizeof(count_text));
        float address_width,health_width,players_width,region_width;
        if(!text_width(s,health,12,scale,false,&health_width) ||
           !text_width(s,count_text,10,scale,false,&players_width)) {ok=false;break;}
        float health_right=door.x-ui->column_gap-6;
        float health_left=health_right-SDL_max(health_width,players_width);
        float address_x=row.x+ui->address_inset;
        float address_budget=health_left-address_x-ui->column_gap;
        int host_chars=(int)SDL_strlen(server->host);
        do {
            SDL_snprintf(address,sizeof(address),"%.*s:%u",host_chars,server->host,server->port);
            if(!text_width(s,address,14,scale,true,&address_width)) {ok=false;break;}
        } while(address_width>address_budget && --host_chars>0);
        if(!ok)break;
        const char *detail=strcmp(server->label,server->host)?server->label:"Version unavailable";
        if(*server->version)SDL_snprintf(detail_text,sizeof(detail_text),"%s %s",
            *server->game?server->game:"TomeNET",server->version);
        else SDL_strlcpy(detail_text,detail,sizeof(detail_text));
        float detail_width;
        for(;;) {
            if(!text_width(s,detail_text,11,scale,false,&detail_width)) {ok=false;break;}
            if(detail_width<=address_budget || !*detail_text)break;
            size_t n=SDL_strlen(detail_text)-1;
            while(n && ((unsigned char)detail_text[n]&0xc0)==0x80)--n;
            detail_text[n]=0;
        }
        if(!ok)break;
        char region_text[160];
        const char *region=!strcmp(server->host,"europe.tomenet.eu")?"(Europe)":
            !strcmp(server->host,"na.tomenet.eu")?"(North America)":
            !strcmp(server->host,"apac.tomenet.eu")?"(Asia-Pacific)":"";
        if(*server->notes) {
            SDL_snprintf(region_text,sizeof(region_text),"(%s)",server->notes);
            region=region_text;
        }
        bool show_players=server->metadata_available && server->player_count && *server->players;
        float main_y=row.y+(row.h-(show_players?64:48))/2;
        const SvUiPaint *card = selected ? &ui->selected : hover ? &ui->card.hover : &ui->card.normal;
        SvLoginRect badge_box = {row.x+ui->badge_inset,main_y+4,36,30};
        ok=roundbox(r,row,ui->row_radius,scale,card->background,false) &&
           roundbox(r,row,ui->row_radius,scale,card->border,true) &&
           box(r,badge_box,scale,ui->badge.background,false) &&
           box(r,badge_box,scale,ui->badge.border,true) &&
           text_style(r,s,badge,badge_box.x+15,main_y+13,10,scale,ui->badge.text,true) &&
           text_style(r,s,address,address_x,main_y+3,14,scale,card->text,true) &&
           text(r,s,detail_text,address_x,main_y+25,11,scale,ui->detail) &&
           text(r,s,health,health_right-health_width,main_y+3,12,scale,
                    server->ping_ms>=0?ui->ping_online:ui->muted) &&
           text(r,s,count_text,health_right-players_width,main_y+25,10,scale,ui->player_count);
        if(ok && show_players) {
            char names[sizeof(server->players)+10];float names_width;
            SDL_snprintf(names,sizeof(names),"Players: %s",server->players);
            for(;;) {
                if(!text_width(s,names,10,scale,false,&names_width)) {ok=false;break;}
                if(names_width<=health_right-address_x || !*names)break;
                size_t n=SDL_strlen(names)-1;
                while(n && ((unsigned char)names[n]&0xc0)==0x80)--n;
                names[n]=0;
            }
            if(ok)ok=text(r,s,names,address_x,main_y+47,10,scale,ui->players);
        }
        float note_x=address_x+address_width+8;
        if(ok && *region) {
            ok=text_width(s,region,12,scale,false,&region_width);
            if(ok && note_x+region_width<=health_left-ui->column_gap)
                ok=text(r,s,region,note_x,main_y+4,12,scale,ui->muted);
        }
        const SvUiPaint *entry = door_hover ? &ui->door.hover : &ui->door.normal;
        SDL_Color rim = selected && !door_hover ? ui->door_selected : entry->border;
        ok=ok && roundbox(r,door,ui->door_radius,scale,entry->background,false) &&
           roundbox(r,door,ui->door_radius,scale,rim,true);
        float inset = ui->door_icon_inset, icon_size = door.w - 2*inset;
        SDL_FRect icon={(door.x+inset)*scale,(door.y+inset)*scale,icon_size*scale,icon_size*scale};
        ok=ok && SDL_RenderTexture(r,s->doors[door_hover?1:0],NULL,&icon);
    }
    return SDL_SetRenderClipRect(r,NULL) && ok;
}

bool sv_login_shell_draw_exit_frame(SDL_Renderer *r,SDL_FRect bounds,bool hover)
{
    Shell *s=SDL_GetPointerProperty(SDL_GetRendererProperties(r),SHELL_PROPERTY,NULL);
    float width,height;
    if(!s || !SDL_GetTextureSize(s->exit_button,&width,&height))return false;
    width/=2;
    SDL_FRect src={hover?width:0,0,width,height};
    return SDL_RenderTexture(r,s->exit_button,&src,&bounds);
}

bool sv_login_shell_render(SDL_Renderer *r,const SvEndpoint *endpoint,const SvEndpointView *input)
{
    Shell *s=SDL_GetPointerProperty(SDL_GetRendererProperties(r),SHELL_PROPERTY,NULL);
    if (!s) return SDL_SetError("B2 shell resources have not been initialized");
    Uint64 now=SDL_GetTicks(),delta=now-s->last;s->last=now;
    SDL_Window *window=SDL_GetRenderWindow(r);
    if (SDL_GetWindowFlags(window)&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED))return true;
    /* Decorative flight must not jump through a long suspended/blocked frame. */
    if (!s->reduced) s->elapsed+=SDL_min(delta,50);
    s->frame=s->elapsed/100;
    for(int layer=0;layer<2;++layer)if(s->background[layer]) {
        float tw,th;
        if(!SDL_GetTextureSize(s->background[layer],&tw,&th))return false;
        int lower,count;background_kernel(r,(int)tw,(int)th,&lower,&count);
        if(lower!=s->background_lower[layer] || count!=s->background_count[layer]) {
            SDL_Texture *next=image(r,s,layer?s->previous:s->current,layer);
            if(!next)return false;
            SDL_DestroyTexture(s->background[layer]);s->background[layer]=next;
        }
    }
    if (!s->reduced && s->elapsed-s->rotation>=BACKGROUND_SHOW_MS &&
        s->next_background && SDL_GetAtomicInt(&s->next_background->ready)) {
        int lower=s->background_lower[0],count=s->background_count[0];
        BackgroundLoad *load=s->next_background;
        if(!load->surface)return SDL_SetError("B2 background preparation failed: %s",load->error);
        int wanted_lower,wanted_count;
        background_kernel(r,load->surface->w,load->surface->h,&wanted_lower,&wanted_count);
        if(wanted_lower!=load->lower || wanted_count!=load->count) {
            /* Resize/DPI changed during preparation. Keep flying the current
             * image while a replacement is filtered for the new geometry. */
            close_background_load(load);s->next_background=NULL;
            if(!queue_background(r,s))return false;
        } else {
            SDL_Texture *next=SDL_CreateTextureFromSurface(r,load->surface);
            if (!next) return false;
            SDL_SetTextureScaleMode(next,SDL_SCALEMODE_LINEAR);
            s->background_lower[0]=load->lower;s->background_count[0]=load->count;
            close_background_load(load);s->next_background=NULL;
            SDL_DestroyTexture(s->background[1]);s->background[1]=s->background[0];
            s->background_lower[1]=lower;s->background_count[1]=count;
            s->background[0]=next;s->previous=s->current;s->current=(s->current+1)%19;
            s->previous_rotation=s->rotation;s->rotation=s->elapsed;
            if(!queue_background(r,s))return false;
        }
    }
    int w,h;if (!SDL_GetCurrentRenderOutputSize(r,&w,&h))return false;
    float scale=sv_login_ui_scale(window);if(scale<=0)scale=1;
    if (!input || !input->ui) return SDL_SetError("Login shell UI is unavailable");
    const SvLoginShellUi *ui = &input->ui->login_shell;
    bool selecting = endpoint->phase == SV_ENDPOINT_LIST || endpoint->phase == SV_ENDPOINT_MANUAL;
    SvServerSelectionLayout selection;
    const SvServerSelectionUi *selection_ui = NULL;
    SvLoginLayout l;
    if (selecting) {
        selection_ui = &input->ui->server_selection;
        selection = sv_login_server_layout(ui,selection_ui,w/scale,h/scale,endpoint);
        l = selection.shell;
    } else {
        l = sv_login_layout(ui,w/scale,h/scale);
    }
    SDL_Color bg = ui->background;
    if(!SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND) ||
       !SDL_SetRenderDrawColor(r,bg.r,bg.g,bg.b,bg.a) || !SDL_RenderClear(r))return false;
    for(int layer=1;layer>=0;--layer) if(s->background[layer]) {
        float tw,th;if(!SDL_GetTextureSize(s->background[layer],&tw,&th))return false;
        float zoom=0,pan=0;
        if(!s->reduced) {
            unsigned index=layer?s->previous:s->current;
            Uint64 started=layer?s->previous_rotation:s->rotation;
            const Uint64 duration=BACKGROUND_SHOW_MS+BACKGROUND_FADE_MS;
            float progress=(float)SDL_min(s->elapsed-started,duration)/duration;
            /* Keep one movement for each image, including during fade-out. */
            switch(index%4) {
            case 0: zoom=progress; break;
            case 1: pan=progress-.5f; break;
            case 2: zoom=1-progress; break;
            case 3: pan=.5f-progress; break;
            }
        }
        float fit=SDL_max(w/tw,h/th)*(1.1024f+.015f*zoom);
        SDL_FRect dest={(w-tw*fit)/2+w*.032f*pan,(h-th*fit)/2,tw*fit,th*fit};
        Uint8 alpha=layer==0 && s->background[1]?
            (Uint8)SDL_min(255,(s->elapsed-s->rotation)*255/BACKGROUND_FADE_MS):255;
        if(!SDL_SetTextureBlendMode(s->background[layer],SDL_BLENDMODE_BLEND) ||
           !SDL_SetTextureAlphaMod(s->background[layer],alpha) ||
           !SDL_RenderTexture(r,s->background[layer],NULL,&dest))return false;
    }
    if(s->background[1] && s->elapsed-s->rotation>=BACKGROUND_FADE_MS) {
        SDL_DestroyTexture(s->background[1]);s->background[1]=NULL;
    }
    bool name_entry=input->login_view && (input->login_view->ordinary_name_entry || input->birth_view);
    const SvUiPaint *panel = selection_ui ? &selection_ui->panel : &ui->panel;
    float radius = selection_ui ? selection_ui->panel_radius : ui->panel_radius;
    if (name_entry) {
        const SvCharacterCreationUi *creation = &input->ui->character_creation;
        l=sv_creation_shell_layout(ui,&creation->layout,w/scale,h/scale);
        radius=creation->panel_radius;
        panel=&creation->panel;
    } else if (input->login_view && input->login_view->overview) {
        const SvCharacterSelectionUi *character = &input->ui->character_selection;
        radius = character->panel_radius;
        panel = &character->panel;
    }
    if (input->credentials) {
        const SvAccountLoginUi *account = &input->ui->account_login;
        radius = account->panel_radius;
        panel = &account->panel;
    }
    if(!background_veil(r,s,w,h) ||
       !logo(r,s,l.logo,scale) ||
       !roundbox(r,l.panel,radius,scale,panel->background,false) ||
       !roundbox(r,l.panel,radius,scale,panel->border,true))return false;
    if(!name_entry) {
        SvLoginSideLayout sides=sv_login_side_layout(ui,l,w/scale,h/scale);
        if(!l.compact && !chronicle(r,s,sides.chronicle,scale,input,&ui->chronicle))return false;
        const SvLoginLinksUi *links=&ui->links;
        for(size_t i=0;i<SDL_arraysize(sides.icons);++i) {
            bool interactive=endpoint->phase!=SV_ENDPOINT_MANUAL;
            bool hover=interactive && input->hover_link==i;
            SvLoginRect bounds=sides.icons[i],hit=sides.hits[i];
            const SvUiPaint *paint=sv_ui_control_paint(&links->label,true,hover,false);
            if(interactive)sv_cursor_interactive(r,(SDL_FRect){hit.x*scale,hit.y*scale,hit.w*scale,hit.h*scale});
            if(paint->background.a && !box(r,hit,scale,paint->background,false))return false;
            if(paint->border.a && !box(r,hit,scale,paint->border,true))return false;
            if(hover)bounds.x+=links->hover_shift;
            SDL_FRect icon={bounds.x*scale,bounds.y*scale,bounds.w*scale,bounds.h*scale};
            if(!SDL_RenderTexture(r,s->icons[i][hover?1:0],NULL,&icon))return false;
            if(!l.compact && !text(r,s,sv_login_link_labels[i],bounds.x+bounds.w+links->label_gap,
                bounds.y+links->label_top,links->label_size,scale,paint->text))return false;
        }
    }
    return !selection_ui || server_list(r,s,selection_ui,&selection,endpoint,input,scale);
}

/* C has its own whole-window composition. Prepare glyphs at the final output
 * metrics: the complete fixed-cell scene is presented 1:1 without steady-state
 * texture scaling. Markers never occupy columns; empty rows retain height. */
bool sv_login_shell_motd(SDL_Renderer *r,const SvMotd *motd,const SvMotdFrameUi *ui)
{
    Shell *s=SDL_GetPointerProperty(SDL_GetRendererProperties(r),SHELL_PROPERTY,NULL);
    SDL_Color background=ui->frame.background;
    if(!s || !SDL_SetRenderDrawColor(r,background.r,background.g,background.b,background.a) ||
       !SDL_RenderClear(r))return false;
    /* Canonical default client_color_map, independent of shell D palette. */
    static const SDL_Color colors[]={
        {0,0,0,255},{255,255,255,255},{157,157,157,255},{255,141,0,255},
        {183,0,0,255},{0,157,68,255},{0,0,255,255},{141,102,0,255},
        {102,102,102,255},{205,205,205,255},{175,0,255,255},{255,255,0,255},
        {255,48,48,255},{0,255,0,255},{0,255,255,255},{199,157,85,255}};
    int w,h;
    if(!SDL_GetCurrentRenderOutputSize(r,&w,&h))return false;
    float dpi=sv_login_ui_scale(SDL_GetRenderWindow(r));if(dpi<=0)dpi=1;
    SvLoginRect viewport={ui->inset_x,ui->inset_y,w/dpi-2*ui->inset_x,h/dpi-2*ui->inset_y};
    float padding=SDL_max(ui->padding,ui->frame.border.a ? 1 : 0);
    float available_w=w-2*(ui->inset_x+padding)*dpi,available_h=h-2*(ui->inset_y+padding)*dpi;
    if(available_w<=0 || available_h<=0)return SDL_SetError("Invalid MOTD geometry");
    if(ui->frame.border.a && !box(r,viewport,dpi,ui->frame.border,true))return false;
    if(!motd->columns)return true;
    bool animated=false;
    for(size_t row=0;row<SV_MOTD_ROWS;++row)for(size_t col=0;col<motd->length[row];++col) {
        unsigned role=motd->colors[row][col];
        if(role>=16 && (!s->reduced || role==56 || role==57 || role==58 || role==59 || role==61))animated=true;
    }
    uint32_t tick=animated?(uint32_t)(SDL_GetTicks()/100):0;
    if(s->motd_valid && s->motd_available_w==available_w && s->motd_available_h==available_h && s->motd_dpi==dpi &&
       s->motd_tick==tick && !memcmp(&s->motd,motd,sizeof(*motd))) {
        SDL_FRect dest={(w-s->motd_raster_width)/2.f,(h-s->motd_raster_height)/2.f,
                        (float)s->motd_raster_width,(float)s->motd_raster_height};
        return SDL_RenderTexture(r,s->motd_texture,NULL,&dest);
    }
    /* Search final font metrics rather than assuming integer glyph sizes are
     * a continuous multiple of a base raster. Both axes constrain the fit. */
    float low=.1f,high=available_h;int cell=0,height=0;
    for(unsigned step=0;step<24;++step) {
        float points=(low+high)/2;int cw,ch;
        if(!TTF_SetFontSize(s->font,points) || !TTF_GetStringSize(s->font,"M",1,&cw,&ch))return false;
        if(cw>0 && ch>0 && cw*motd->columns<=available_w && ch*SV_MOTD_ROWS<=available_h)low=points;
        else high=points;
    }
    if(!TTF_SetFontSize(s->font,low) || !TTF_GetStringSize(s->font,"M",1,&cell,&height))return false;
    SDL_Surface *scene=SDL_CreateSurface((int)motd->columns*cell,SV_MOTD_ROWS*height,SDL_PIXELFORMAT_RGBA32);
    if(!scene)return false;
    bool ok=SDL_ClearSurface(scene,0,0,0,1);
    for(size_t row=0;ok && row<SV_MOTD_ROWS;++row)for(size_t start=0;ok && start<motd->length[row];) {
        size_t end=start+1;
        while(motd->glyphs[row][start]!=2 && motd->colors[row][start]<16 && end<motd->length[row] &&
              motd->glyphs[row][end]!=2 && motd->colors[row][end]==motd->colors[row][start])++end;
        SDL_Color color=colors[sv_motd_color(motd->colors[row][start],tick,(uint32_t)(row*120+start+1),s->reduced)];
        if(motd->glyphs[row][start]==2) {
            /* FONT_MAP_SOLID_X11 is a filled cell, not a Unicode control. */
            SDL_Rect solid={(int)start*cell,(int)row*height,cell,height};
            Uint32 pixel=SDL_MapSurfaceRGBA(scene,color.r,color.g,color.b,255);
            ok=SDL_FillSurfaceRect(scene,&solid,pixel);start=end;continue;
        }
        /* Numeric byte profile for non-ASCII text; ASCII remains unchanged.
         * The vein byte has its explicit diamond identity. Unassigned control
         * bytes retain one visible replacement cell, never UTF-8 structure. */
        char text[SV_MOTD_STRIDE*3+1];size_t at=0;
        for(size_t col=start;col<end;++col) {
            unsigned char c=motd->glyphs[row][col];
            if(c==1) {text[at++]=(char)0xe2;text[at++]=(char)0x97;text[at++]=(char)0x86;}
            else if(c<32 || c==127 || (c>=128 && c<160))text[at++]='?';
            else if(c<128)text[at++]=(char)c;
            else {text[at++]=(char)(0xc0|(c>>6));text[at++]=(char)(0x80|(c&63));}
        }
        text[at]=0;
        SDL_Surface *run=TTF_RenderText_Blended(s->font,text,at,color);
        SDL_Rect dest={(int)start*cell,(int)row*height,0,0};
        ok=run && SDL_BlitSurface(run,NULL,scene,&dest);SDL_DestroySurface(run);
        start=end;
    }
    SDL_Texture *texture=ok?SDL_CreateTextureFromSurface(r,scene):NULL;
    if(texture) {
        SDL_FRect dest={(w-scene->w)/2.f,(h-scene->h)/2.f,(float)scene->w,(float)scene->h};
        ok=SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_NEAREST) && SDL_RenderTexture(r,texture,NULL,&dest);
    } else ok=false;
    if(ok) {
        SDL_DestroyTexture(s->motd_texture);s->motd_texture=texture;texture=NULL;
        s->motd=*motd;s->motd_available_w=available_w;s->motd_available_h=available_h;
        s->motd_dpi=dpi;s->motd_tick=tick;
        s->motd_raster_width=scene->w;s->motd_raster_height=scene->h;s->motd_valid=true;
    }
    SDL_DestroyTexture(texture);SDL_DestroySurface(scene);return ok;
}
