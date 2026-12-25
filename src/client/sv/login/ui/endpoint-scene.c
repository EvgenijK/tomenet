#include "login/ui/scale.h"
#include "ui/cursor.h"
#include "login/ui/endpoint-scene.h"
#include "login/login-view.h"
#include "login/creation/birth-interaction.h"
#include "login/creation/native-birth.h"
#include "login/ui/server-selection-layout.h"
#include "login/ui/login-shell-layout.h"
#include "login/ui/character-selection-layout.h"
#include "login/ui/character-creation-layout.h"
#include "ui/widget-settings-config.h"
#include "login/ui/login-shell.h"
#include "login/creation/birth-descriptions.h"
#include "login/account/credentials.h"
#include "../../../../temporary/sv/stubs/pregame-ui.h"
#include <stdio.h>
#include <string.h>

static bool b2_box(SDL_Renderer *r,SvLoginRect rect,float scale,SDL_Color color,bool outline)
{
    SDL_FRect box={rect.x*scale,rect.y*scale,rect.w*scale,rect.h*scale};
    return SDL_SetRenderDrawColor(r,color.r,color.g,color.b,color.a) &&
        (outline?SDL_RenderRect(r,&box):SDL_RenderFillRect(r,&box));
}
static bool b2_text(SDL_Renderer *r,const char *text,float x,float y,float size,float scale,SDL_Color color)
{ return sv_login_shell_text(r,text,x,y,size,scale,color); }
/* Query current window coordinates so hover follows resize and surface changes
 * without retaining a second geometry or changing keyboard focus. */
static bool b2_hover(SDL_Renderer *r,SvLoginRect box,float scale)
{
    SDL_Window *window=SDL_GetRenderWindow(r);
    if(SDL_GetMouseFocus()!=window || scale<=0)return false;
    float x,y,density=SDL_GetWindowPixelDensity(window);
    SDL_GetMouseState(&x,&y);
    return density>0 && sv_login_contains(box,x*density/scale,y*density/scale);
}
static bool b2_state_action(SDL_Renderer *r,SvLoginRect box,const char *label,float scale,
    bool enabled,bool focused,const SvLoginStateUi *ui)
{
    SDL_FRect bounds={box.x*scale,box.y*scale,box.w*scale,box.h*scale};
    if(!enabled)sv_cursor_unavailable(r,bounds);
    SDL_Color ink;
    float size=ui->action_size;
    return sv_ui_control_draw(r,(SvUiControl){.bounds=bounds,.enabled=enabled},
            &ui->action,enabled && b2_hover(r,box,scale),focused,&ink) &&
        b2_text(r,label,box.x+(box.w-strlen(label)*size*.6f)/2,box.y+(box.h-size)/2,size,scale,ink);
}
static bool b2_round(SDL_Renderer *r,SvLoginRect b,float radius,float scale,SDL_Color color,bool outline)
{ return sv_login_shell_roundrect(r,(SDL_FRect){b.x,b.y,b.w,b.h},radius,scale,color,outline); }
static bool b2_center(SDL_Renderer *r,const char *value,SvLoginRect region,float y,float size,float scale,SDL_Color color)
{
    float width;
    return sv_login_shell_measure(r,value,size,scale,false,&width) &&
        b2_text(r,value,region.x+(region.w-width)/2,y,size,scale,color);
}
/* The URL's logical width also defines its mouse hit rectangle. Keep the
 * reference 10px monospace advance stable under fractional-DPI font hinting. */
static bool b2_account_guide(SDL_Renderer *r,SvLoginRect guide,float scale,const SvAccountLoginUi *ui)
{
    const char *url="https://www.tomenet.eu/guide.php";
    float actual,sx,sy;
    if(!sv_login_shell_measure(r,url,ui->help_size,scale,false,&actual) || actual<=0 ||
       !SDL_GetRenderScale(r,&sx,&sy))return false;
    float factor=guide.w/actual;
    if(!SDL_SetRenderScale(r,sx*factor,sy))return false;
    bool ok=b2_text(r,url,guide.x/factor,guide.y,ui->help_size,scale,
        b2_hover(r,guide,scale)?ui->guide_hot:ui->guide);
    bool restored=SDL_SetRenderScale(r,sx,sy);
    return ok && restored && b2_box(r,(SvLoginRect){guide.x,guide.y+ui->help_size+2,guide.w,1},
        scale,ui->guide,false);
}

static bool b2_login_action(SDL_Renderer *r,SvLoginRect b,const char *label,float scale,
    bool focused,bool secondary,const SvLoginActionUi *ui)
{
    sv_cursor_interactive(r,(SDL_FRect){b.x*scale,b.y*scale,b.w*scale,b.h*scale});
    bool hover=b2_hover(r,b,scale);
    const SvUiStyle *style=secondary?&ui->back:&ui->submit;
    const SvUiPaint *paint=hover?&style->hover:&style->normal;
    if(!b2_box(r,b,scale,paint->background,false))return false;
    if(!secondary || hover) {
        SDL_Color color=hover?ui->glow_hover:ui->glow;
        float opacity=(hover?ui->glow_hover_opacity:ui->glow_opacity)/100.f;
        float bottom=b.y+b.h*(ui->glow_height/100.f);
        SDL_FColor tint={color.r/255.f,color.g/255.f,color.b/255.f,opacity};
        SDL_FColor clear=tint;clear.a=0;
        SDL_Vertex vertices[]={
            {.position={b.x*scale,b.y*scale},.color=tint},
            {.position={(b.x+b.w)*scale,b.y*scale},.color=tint},
            {.position={(b.x+b.w)*scale,bottom*scale},.color=clear},
            {.position={b.x*scale,bottom*scale},.color=clear}};
        const int indices[]={0,1,2,0,2,3};
        if(!SDL_RenderGeometry(r,NULL,vertices,4,indices,6))return false;
    }
    if(!b2_box(r,b,scale,paint->border,true))return false;
    float gap=ui->focus_gap;
    if(focused && !b2_box(r,(SvLoginRect){b.x-gap,b.y-gap,b.w+2*gap,b.h+2*gap},scale,ui->focus,true))
        return false;
    float total=0;
    for(size_t i=0;label[i];++i) {
        char glyph[2]={label[i],0};float width;
        if(!sv_login_shell_measure(r,glyph,ui->size,scale,false,&width))return false;
        total+=width+ui->tracking;
    }
    if(total)total-=ui->tracking;
    float x=b.x+(b.w-total)/2;
    float y=b.y+(b.h-ui->size-2)/2;
    for(size_t i=0;label[i];++i) {
        char glyph[2]={label[i],0};float width;
        if(!sv_login_shell_measure(r,glyph,ui->size,scale,false,&width) ||
           !b2_text(r,glyph,x,y,ui->size,scale,paint->text))return false;
        x+=width+ui->tracking;
    }
    return true;
}

/* Private fields bypass the retained shell cache. The transient display copy
 * is wiped even if drawing fails. */
static bool b2_draft(SDL_Renderer *r,SvFont *font,SvLoginRect box,const char *bytes,
    size_t cursor,size_t anchor,float scale,bool active,int inset,SDL_Color ink,
    SDL_Color selection,SDL_Color caret)
{
    float text_x=box.x+inset;
    float text_y = box.y + (box.h-40)/2;
    float cell=sv_font_cell_width(font,scale)/scale;
    if (cell <= 0) return false;
    size_t visible=(size_t)SDL_max(1,(box.w-2*inset-2)/cell),length=strlen(bytes);
    size_t start=cursor>=visible?cursor-visible+1:0;
    if(start>length)start=length;
    size_t count=length-start;if(count>visible)count=visible;
    char draft[SV_TEXT_CAPACITY+1];
    for(size_t i=0;i<count;++i) {
        unsigned char c=(unsigned char)bytes[start+i];
        draft[i]=c>=32 && c<=126?(char)c:'?';
    }
    draft[count]=0;
    size_t lo=cursor<anchor?cursor:anchor,hi=cursor>anchor?cursor:anchor;
    if(lo<start)lo=start;
    if(hi>start+count)hi=start+count;
    bool ok=true;
    if(active && lo<hi)ok=b2_box(r,(SvLoginRect){text_x+(lo-start)*cell,text_y+6,(hi-lo)*cell,26},scale,selection,false);
    if(ok && count)ok=sv_font_draw(font,r,draft,(int)(text_x*scale),(int)((text_y+8)*scale),scale,ink);
    if(active && ok)ok=b2_box(r,(SvLoginRect){text_x+(cursor-start)*cell,text_y+7,1,24},scale,caret,false);
    volatile char *wipe=draft;for(size_t i=0;i<sizeof(draft);++i)wipe[i]=0;
    return ok;
}
static bool b2_account_field(SDL_Renderer *r,SvFont *font,SvLoginRect box,const char *bytes,
    size_t cursor,size_t anchor,float scale,bool active,bool editable,const SvAccountLoginUi *ui)
{
    if(editable)sv_cursor_text(r,(SDL_FRect){box.x*scale,box.y*scale,box.w*scale,box.h*scale});
    if(!b2_round(r,box,ui->field_radius,scale,ui->field.background,false) ||
       !b2_round(r,box,ui->field_radius,scale,ui->field.border,true))return false;
    if(active) {
        for(int gap=ui->field_focus_gap;gap>=ui->field_focus_gap-1;--gap) {
            SvLoginRect focus={box.x-gap,box.y-gap,box.w+2*gap,box.h+2*gap};
            if(!b2_round(r,focus,ui->field_radius+gap,scale,ui->field_focus,true))return false;
        }
    }
    return b2_draft(r,font,box,bytes,cursor,anchor,scale,active,ui->text_inset,
        ui->field.text,ui->selection,ui->caret);
}

static bool b2_direct_field(SDL_Renderer *r,SvFont *font,SvLoginRect box,const SvTextField *editor,
    float scale,bool active,const SvServerDirectUi *ui)
{
    sv_cursor_text(r,(SDL_FRect){box.x*scale,box.y*scale,box.w*scale,box.h*scale});
    const SvUiPaint *paint=active?&ui->field.keyboard_focus:b2_hover(r,box,scale)?&ui->field.hover:&ui->field.normal;
    return b2_box(r,box,scale,paint->background,false) && b2_box(r,box,scale,paint->border,true) &&
        b2_draft(r,font,box,editor->bytes,editor->cursor,editor->anchor,scale,active,ui->text_inset,
            paint->text,ui->selection,ui->caret);
}

static bool b2_status_lines(SDL_Renderer *r,const char *message,SvLoginRect box,float scale,SDL_Color color,
    float size,float step)
{
    if(!message || box.w<=0)return true;
    /* Fixed font size, wrapped within the status region instead of shrinking. */
    size_t columns=(size_t)SDL_max(1,box.w/(size*(7.3f/12.f)));
    size_t at=0;float y=box.y;
    while(message[at] && y+size*1.25f<=box.y+box.h) {
        size_t count=strcspn(message+at,"\n");
        if(count>columns) {
            count=columns;
            size_t split=count;while(split && message[at+split]!=' ')--split;if(split)count=split;
        }
        char row[180];if(count>=sizeof(row))count=sizeof(row)-1;
        memcpy(row,message+at,count);row[count]=0;
        if(count && !b2_text(r,row,box.x,y,size,scale,color))return false;
        at+=count;while(message[at]==' ')++at;
        if(message[at]=='\n')++at;
        y+=step;
    }
    return true;
}
static bool b2_status_color(SDL_Renderer *r,const char *message,SvLoginRect box,float scale,SDL_Color color)
{
    return b2_status_lines(r,message,box,scale,color,12,18);
}

static bool b2_state_status(SDL_Renderer *r,const char *message,SvLoginRect box,float scale,bool error,
    const SvLoginStateUi *ui)
{
    return b2_status_lines(r,message,box,scale,error?ui->error.text:ui->status,ui->body_size,ui->body_step);
}

static SvLoginRect b2_state_body(SvLoginRect card,const SvLoginStateUi *ui)
{
    return (SvLoginRect){card.x+ui->inset,card.y+ui->body_top,
        card.w-2*ui->inset,card.h-ui->body_top-ui->body_bottom};
}

/* Shared visual frame only: actions and dismissal stay with each caller. */
static bool b2_state_frame(SDL_Renderer *r,SvLoginRect shade,SvLoginRect card,
    const char *title,float scale,bool error,const SvLoginStateUi *ui)
{
    const SvUiPaint *paint=error?&ui->error:&ui->panel;
    return b2_box(r,shade,scale,ui->shade,false) &&
        b2_box(r,card,scale,paint->background,false) &&
        b2_box(r,card,scale,paint->border,true) &&
        sv_login_shell_heading(r,title,card.x+ui->inset,card.y+ui->title_top,ui->title_size,scale,paint->text);
}
static bool direct_action(SDL_Renderer *r, SvLoginRect box, const char *label,
    float scale, const SvUiStyle *style, bool focus, bool primary)
{
    sv_cursor_interactive(r,(SDL_FRect){box.x*scale,box.y*scale,box.w*scale,box.h*scale});
    bool hover = b2_hover(r,box,scale);
    const SvUiPaint *paint = focus ? &style->keyboard_focus : hover ? &style->hover : &style->normal;
    SDL_Color fill = hover && primary ? style->hover.background : paint->background;
    return b2_box(r,box,scale,fill,false) &&
        b2_box(r,box,scale,paint->border,true) &&
        b2_text(r,label,box.x+(box.w-strlen(label)*7.2f)/2,box.y+(box.h-12)/2,12,scale,paint->text);
}

static bool direct_connection(SDL_Renderer *r, SvFont *font, const SvEndpoint *endpoint,
    const SvEndpointView *input)
{
    if (!sv_login_shell_render(r,endpoint,input)) return false;
    int width,height;
    if (!SDL_GetCurrentRenderOutputSize(r,&width,&height)) return false;
    float scale = sv_login_ui_scale(SDL_GetRenderWindow(r));
    if (scale<=0) scale=1;
    const SvServerSelectionUi *ui = &input->ui->server_selection;
    SvLoginRect panel = sv_login_server_shell(&input->ui->login_shell,ui,width/scale,height/scale).panel;
    const SvServerDirectUi *direct = &ui->direct;
    SvServerDirectLayout f = sv_login_server_direct_layout(direct,panel);
    if (!b2_box(r,panel,scale,direct->shade,false) ||
        !b2_box(r,f.frame,scale,direct->frame.background,false) ||
        !b2_box(r,f.frame,scale,direct->frame.border,true) ||
        !sv_login_shell_heading(r,"Direct connection",f.address.x,f.frame.y+18,16,scale,direct->frame.text) ||
        !b2_text(r,"Enter a server hostname or IP address.",f.address.x,f.frame.y+48,11,scale,ui->muted) ||
        !b2_text(r,"Server address",f.address.x,f.address.y-22,12,scale,direct->frame.border) ||
        !b2_direct_field(r,font,f.address,&endpoint->editor,scale,input->manual_focus==0,direct) ||
        !direct_action(r,f.cancel,"Cancel",scale,&direct->cancel,input->manual_focus==1,false) ||
        !direct_action(r,f.connect,"Connect",scale,&direct->connect,input->manual_focus==2,true)) return false;
    const char *message=endpoint->invalid_address?"Invalid host or port. Edit and try again.":
        input->text_error==SV_TEXT_ENCODING_ERROR?"Cannot encode that server field byte.":
        input->clipboard_unavailable?"Clipboard unavailable; address unchanged.":
        endpoint->editor.searching?(endpoint->editor.preview[0]?endpoint->editor.preview:"No history match"):
        "Hostname or IP, optional :port";
    float status_y = f.address.y + f.address.h + 8;
    return b2_status_color(r,message,(SvLoginRect){f.address.x,status_y,f.address.w,
        SDL_min(48,f.cancel.y-status_y)},scale,endpoint->invalid_address?direct->error:ui->muted);
}

static bool b2_forms(SDL_Renderer *r,SvFont *font,const SvEndpoint *endpoint,const SvEndpointView *input)
{
    if(!sv_login_shell_render(r,endpoint,input))return false;
    int width,height;if(!SDL_GetCurrentRenderOutputSize(r,&width,&height))return false;
    float scale=sv_login_ui_scale(SDL_GetRenderWindow(r));if(scale<=0)scale=1;
    SvLoginLayout l=sv_login_layout(&input->ui->login_shell,width/scale,height/scale);
    const SvAccountLoginUi *ui=&input->ui->account_login;
    SvLoginFormLayout f=sv_login_form_layout(ui,l,height/scale);
    char server[180];SDL_snprintf(server,sizeof(server),"Logging in %.79s",endpoint->host);
    SvLoginRect heading=f.heading,footer=f.footer;
    float title_x=heading.x+ui->heading_inset,title_width;
    if(!sv_login_shell_measure(r,server,ui->title_size,scale,true,&title_width) ||
       !b2_box(r,(SvLoginRect){heading.x+1,heading.y+1,heading.w-2,heading.h-2},scale,ui->heading.background,false) ||
       !sv_login_shell_heading(r,server,title_x,heading.y+7,ui->title_size,scale,ui->heading.text) ||
       !b2_text(r,"Use an existing TomeNET account on the selected server.",title_x,
            heading.y+heading.h-20,ui->help_size-1,scale,ui->panel.text) ||
       !b2_box(r,(SvLoginRect){heading.x,heading.y+heading.h-1,heading.w,1},scale,ui->heading.border,false) ||
       !b2_box(r,(SvLoginRect){footer.x+1,footer.y+1,footer.w-2,footer.h-2},scale,ui->footer.background,false) ||
       !b2_box(r,(SvLoginRect){footer.x,footer.y,footer.w,1},scale,ui->footer.border,false))return false;
    /* The heading ornament occupies the remaining space after the title. */
    float rule_x=title_x+title_width+8, rule_w=SDL_min(48,heading.x+heading.w-ui->heading_inset-rule_x);
    if(rule_w>0) {
        SDL_Color ink=ui->ornament;
        SDL_FColor color={ink.r/255.f,ink.g/255.f,ink.b/255.f,ink.a/255.f}, clear=color;
        clear.a=0;
        float y=(heading.y+18)*scale;
        SDL_Vertex v[]={
            {.position={rule_x*scale,y},.color=color},
            {.position={(rule_x+rule_w)*scale,y},.color=clear},
            {.position={(rule_x+rule_w)*scale,y+scale},.color=clear},
            {.position={rule_x*scale,y+scale},.color=color}};
        const int indices[]={0,1,2,0,2,3};if(!SDL_RenderGeometry(r,NULL,v,4,indices,6))return false;
    }
    if(input->credentials) {
        const SvCredentialPresentation *view=input->credentials;
        const char *intro[]={
            "Welcome! In order to play, you need to create an account.",
            "If you don't have an account yet, just enter one of your choice. Remember",
            "your name and password. Players may only own one account each at a time."
        };
        for(unsigned i=0;i<SDL_arraysize(intro);++i)
            if(!b2_center(r,intro[i],l.panel,l.panel.y+ui->intro_top+i*ui->intro_step,
                ui->body_size,scale,ui->panel.text))return false;
        if(!b2_text(r,"Name",f.account.x,f.account.y-ui->label_gap,ui->label_size,scale,ui->label) ||
           !b2_account_field(r,font,f.account,view->account,view->cursor[0],view->anchor[0],scale,view->focus==0,true,ui) ||
           !b2_text(r,"Password",f.password.x,f.password.y-ui->label_gap,ui->label_size,scale,ui->label))return false;
        const char *password=input->private_password?input->private_password:view->password_mask;
        const char *reveal=view->reveal?"Hide":"Show";
        float reveal_width;
        if(!sv_login_shell_measure(r,reveal,ui->reveal_size,scale,false,&reveal_width) ||
           !b2_account_field(r,font,f.password,password,view->cursor[1],view->anchor[1],scale,view->focus==1,true,ui) ||
           !b2_text(r,reveal,f.reveal.x+f.reveal.w-reveal_width,f.reveal.y+(f.reveal.h-ui->reveal_size-4)/2,
               ui->reveal_size,scale,(view->focus==2 || b2_hover(r,f.reveal,scale))?ui->reveal_hot:ui->reveal) ||
           !b2_login_action(r,f.submit,"LOG IN",scale,view->focus==3,false,&ui->action) ||
           !b2_login_action(r,f.account_back,"BACK",scale,view->focus==4,true,&ui->action) ||
           !b2_text(r,"Name and password are case-sensitive! Name must start on upper-case letter.",
               f.account.x,f.submit.y+ui->tips_top,ui->help_size,scale,ui->footer.text) ||
           !b2_text(r,"The name may also contain numbers, spaces and these symbols: .,-'&_$%~#",
               f.account.x,f.submit.y+ui->tips_top+ui->tip_step,ui->help_size,scale,ui->footer.text) ||
           !b2_text(r,"If you are new to TomeNET, this guide may prove useful:",
               f.account.x,f.submit.y+ui->guide_intro_top,ui->help_size,scale,ui->footer.text) ||
           !b2_account_guide(r,f.guide,scale,ui))return false;
        sv_cursor_interactive(r,(SDL_FRect){f.reveal.x*scale,f.reveal.y*scale,f.reveal.w*scale,f.reveal.h*scale});
        if(!l.compact && !sv_login_shell_torches(r,l.panel.x+85,l.panel.x+l.panel.w-97,f.account.y-24,scale))return false;
        const char *message=view->incompatible_password?"Password contains '*' (unsupported by server).":
            view->text_error==SV_TEXT_ENCODING_ERROR?"Cannot encode that credential field byte.":
            view->text_error==SV_TEXT_TRUNCATED?"Field is limited to 15 server bytes.":
            view->clipboard_unavailable?"Clipboard unavailable; credential draft unchanged.":
            view->lookup_pending?"Looking up saved password...":view->vault_status;
        bool error=view->incompatible_password || view->text_error==SV_TEXT_ENCODING_ERROR;
        return b2_status_color(r,message,f.status,scale,error?ui->error:ui->panel.text);
    }
    const SvLoginStateUi *states=&input->ui->login_shell.states;
    SvContactLayout contact=sv_login_contact_layout(states,f);
    bool error=input->contact_failed;
    return b2_state_frame(r,l.panel,contact.card,error?"Connection stopped":"Connecting...",scale,error,states) &&
        b2_state_status(r,input->contact_status,contact.status,scale,error,states) &&
        b2_state_action(r,contact.cancel,"Cancel",scale,true,false,states) &&
        (!error || b2_state_action(r,contact.retry,"Retry",scale,input->retry_available,false,states));
}

/* Character overview typography stays inside its reference grid tracks. */
static bool b2_character_text(SDL_Renderer *r,const char *value,SvLoginRect box,
                              float size,float tracking,float scale,SDL_Color color,
                              bool heading,bool centered,bool right)
{
    if(!value[0] || box.w<=0 || box.h<=0)return true;
    char text[256];SDL_strlcpy(text,value,sizeof(text));
    float width=0;
    for(;;) {
        if(!sv_login_shell_measure(r,text,size,scale,heading,&width))return false;
        width+=tracking*(strlen(text)?strlen(text)-1:0);
        if(width<=box.w || !text[0])break;
        size_t length=strlen(text);
        if(length>=3 && !strcmp(text+length-3,"..."))length-=3;
        if(!length){text[0]=0;break;}
        --length;while(length && ((unsigned char)text[length]&0xc0)==0x80)--length;
        text[length]=0;SDL_strlcat(text,"...",sizeof(text));
    }
    if(!text[0])return true;
    SDL_Rect previous,clip={(int)(box.x*scale),(int)(box.y*scale),(int)(box.w*scale),(int)(box.h*scale)};
    bool clipped=SDL_RenderClipEnabled(r);
    if(!SDL_GetRenderClipRect(r,&previous))return false;
    if(clipped) {
        SDL_Rect intersection;
        if(!SDL_GetRectIntersection(&clip,&previous,&intersection))return true;
        clip=intersection;
    }
    if(!SDL_SetRenderClipRect(r,&clip))return false;
    float x=box.x+(centered?(box.w-width)/2:right?box.w-width:0);
    bool ok=true;
    if(!tracking)ok=heading?sv_login_shell_heading(r,text,x,box.y,size,scale,color):b2_text(r,text,x,box.y,size,scale,color);
    else for(size_t i=0;ok && text[i];++i) {
        char glyph[2]={text[i],0};float advance;
        ok=sv_login_shell_measure(r,glyph,size,scale,false,&advance) && b2_text(r,glyph,x,box.y,size,scale,color);
        x+=advance+tracking;
    }
    return SDL_SetRenderClipRect(r,clipped?&previous:NULL) && ok;
}
static bool b2_disabled_login_action(SDL_Renderer *r,SvLoginRect box,const char *label,float scale,
    const SvUiPaint *paint,const SvLoginActionUi *ui)
{
    sv_cursor_unavailable(r,(SDL_FRect){box.x*scale,box.y*scale,box.w*scale,box.h*scale});
    return b2_box(r,box,scale,paint->background,false) &&
        b2_box(r,box,scale,paint->border,true) &&
        b2_character_text(r,label,(SvLoginRect){box.x+4,box.y+(box.h-ui->size-2)/2,box.w-8,16},
            ui->size,ui->tracking,scale,paint->text,false,true,false);
}
static bool b2_character_action(SDL_Renderer *r,SvLoginRect box,const char *label,float scale,
    bool focused,bool enabled,bool primary,const SvCharacterSelectionUi *ui)
{
    return enabled ? b2_login_action(r,box,label,scale,focused,!primary,&ui->action) :
        b2_disabled_login_action(r,box,label,scale,&ui->disabled_action,&ui->action);
}
static bool b2_creation_action(SDL_Renderer *r,SvLoginRect box,const char *label,float scale,
    bool focused,bool enabled,bool primary,const SvWidgetSettingsConfig *ui)
{
    return enabled ? b2_login_action(r,box,label,scale,focused,!primary,&ui->account_login.action) :
        b2_disabled_login_action(r,box,label,scale,&ui->character_selection.disabled_action,
            &ui->account_login.action);
}

static SDL_FColor b2_vertex_color(SDL_Color color)
{
    return (SDL_FColor){color.r/255.f,color.g/255.f,color.b/255.f,color.a/255.f};
}

static bool b2_creation_frame(SDL_Renderer *r,SvLoginRect panel,SvLoginRect footer,float scale,
    const SvCharacterCreationUi *ui)
{
    const char *title="Create a Character",*subtitle="Shape a new adventurer for the selected world.";
    float title_width,subtitle_width,inset=ui->layout.inset-1;
    float heading_height=ui->layout.heading_height;
    if(!b2_box(r,(SvLoginRect){panel.x+1,panel.y+1,panel.w-2,heading_height},scale,ui->heading.background,false) ||
       !sv_login_shell_heading(r,title,panel.x+inset,panel.y+7,ui->title_size,scale,ui->heading.text) ||
       !b2_text(r,subtitle,panel.x+inset,panel.y+32,ui->subtitle_size,scale,ui->muted) ||
       !sv_login_shell_measure(r,title,ui->title_size,scale,true,&title_width) ||
       !sv_login_shell_measure(r,subtitle,ui->subtitle_size,scale,false,&subtitle_width) ||
       !b2_box(r,(SvLoginRect){panel.x,panel.y+heading_height+1,panel.w,1},scale,ui->heading.border,false) ||
       !b2_box(r,footer,scale,ui->footer.background,false) ||
       !b2_box(r,(SvLoginRect){footer.x,footer.y,footer.w,1},scale,ui->footer.border,false))return false;
    float x=panel.x+inset+title_width+8,y=panel.y+18;
    float end=x+SDL_max(0,subtitle_width-title_width-8);
    SDL_FColor color=b2_vertex_color(ui->ornament),clear=color;
    clear.a=0;
    SDL_Vertex rule[]={
        {.position={x*scale,y*scale},.color=color},
        {.position={end*scale,y*scale},.color=clear},
        {.position={end*scale,(y+1)*scale},.color=clear},
        {.position={x*scale,(y+1)*scale},.color=color}};
    const int indices[]={0,1,2,0,2,3};
    return SDL_RenderGeometry(r,NULL,rule,4,indices,6);
}

static bool b2_creation_notice(SDL_Renderer *r,SvLoginRect shade,SvLoginRect card,const char *title,float scale,
    const SvCharacterCreationUi *ui)
{
    float inset=ui->layout.notice_inset;
    return b2_box(r,shade,scale,ui->notice_shade,false) &&
        b2_box(r,card,scale,ui->notice.background,false) &&
        b2_box(r,card,scale,ui->notice.border,true) &&
        sv_login_shell_heading(r,title,card.x+inset,card.y+22,ui->stage_size,scale,ui->notice.text);
}
static bool b2_character_diamond(SDL_Renderer *r,float x,float y,float radius,float scale,SDL_Color color,bool fill)
{
    /* Coverage fringes follow the diagonal's normal, so its one-logical-unit
     * border remains even at fractional output scales. */
    const float dx[]={0,1,0,-1},dy[]={-1,0,1,0};
    float aa=.5f/scale,inset[]={-aa,aa,1-aa,1+aa};
    SDL_Vertex vertices[17];int indices[84],count=0,rings=fill?2:4;
    for(int ring=0;ring<rings;++ring) {
        float extent=SDL_max(0,radius-inset[ring]*SDL_sqrtf(2));
        float alpha=ring==0 || (!fill && ring==3)?0:color.a/255.f;
        for(int side=0;side<4;++side)vertices[ring*4+side]=(SDL_Vertex){
            .position={(x+dx[side]*extent)*scale,(y+dy[side]*extent)*scale},
            .color={color.r/255.f,color.g/255.f,color.b/255.f,alpha}};
        if(ring)for(int side=0;side<4;++side) {
            int outer=(ring-1)*4+side,next=(side+1)%4,inner=ring*4+side;
            int quad[]={outer,(ring-1)*4+next,inner,(ring-1)*4+next,ring*4+next,inner};
            for(int k=0;k<6;++k)indices[count++]=quad[k];
        }
    }
    if(fill) {
        vertices[8]=(SDL_Vertex){.position={x*scale,y*scale},
            .color={color.r/255.f,color.g/255.f,color.b/255.f,color.a/255.f}};
        for(int side=0;side<4;++side){indices[count++]=8;indices[count++]=4+side;indices[count++]=4+(side+1)%4;}
    }
    return SDL_RenderGeometry(r,NULL,vertices,rings*4+(fill?1:0),indices,count);
}
static bool b2_character_row_frame(SDL_Renderer *r,SvLoginRect row,float scale,
    bool selected,bool hover,const SvCharacterSelectionUi *ui)
{
    const SvUiPaint *paint=hover?&ui->row.hover:&ui->row.normal;
    float radius=ui->row_radius;
    if(!b2_round(r,row,radius,scale,paint->background,false))return false;
    if(selected) {
        SDL_Vertex vertices[29];int indices[84];
        SDL_Color center=ui->selected_center,left=ui->selected_left,right=ui->selected_right;
        vertices[0]=(SDL_Vertex){.position={(row.x+row.w/2)*scale,(row.y+row.h/2)*scale},
            .color={center.r/255.f,center.g/255.f,center.b/255.f,center.a/255.f}};
        for(int corner=0;corner<4;++corner)for(int step=0;step<=6;++step) {
            float angle=(corner*90+step*15)*SDL_PI_F/180.f;
            float cx=row.x+(corner==0 || corner==3?row.w-radius:radius);
            float cy=row.y+(corner<2?row.h-radius:radius);
            float x=cx+radius*SDL_cosf(angle),y=cy+radius*SDL_sinf(angle),t=(x-row.x)/row.w;
            vertices[1+corner*7+step]=(SDL_Vertex){.position={x*scale,y*scale},.color={
                (left.r+(right.r-left.r)*t)/255.f,(left.g+(right.g-left.g)*t)/255.f,
                (left.b+(right.b-left.b)*t)/255.f,(left.a+(right.a-left.a)*t)/255.f}};
        }
        for(int i=0;i<28;++i){indices[i*3]=0;indices[i*3+1]=i+1;indices[i*3+2]=i==27?1:i+2;}
        if(!SDL_RenderGeometry(r,NULL,vertices,29,indices,84))return false;
    }
    return b2_round(r,row,radius,scale,selected?ui->selected_border:paint->border,true);
}
static bool b2_character_placeholder(SDL_Renderer *r,SvLoginRect row,const char *label,float scale,
    bool dedicated,const SvCharacterSelectionUi *ui)
{
    const SvUiPaint *paint=dedicated?&ui->exclusive_slot:&ui->slot;
    SDL_Color border=paint->border;
    float radius=ui->row_radius;
    if(!b2_round(r,row,radius,scale,paint->background,false))return false;
    for(float x=radius;x<row.w-radius;x+=5) {
        float length=SDL_min(2,row.w-radius-x);
        if(!b2_box(r,(SvLoginRect){row.x+x,row.y,length,1},scale,border,false) ||
           !b2_box(r,(SvLoginRect){row.x+x,row.y+row.h-1,length,1},scale,border,false))return false;
    }
    for(float y=radius;y<row.h-radius;y+=5)
        if(!b2_box(r,(SvLoginRect){row.x,row.y+y,1,2},scale,border,false) ||
           !b2_box(r,(SvLoginRect){row.x+row.w-1,row.y+y,1,2},scale,border,false))return false;
    for(int corner=0;corner<4;++corner)for(int segment=0;segment<6;segment+=2) {
        float angle=(corner*90+segment*15)*SDL_PI_F/180.f,next=angle+15*SDL_PI_F/180.f;
        float cx=row.x+(corner==0 || corner==3?row.w-radius:radius);
        float cy=row.y+(corner<2?row.h-radius:radius);
        if(!SDL_SetRenderDrawColor(r,border.r,border.g,border.b,border.a) ||
           !SDL_RenderLine(r,(cx+radius*SDL_cosf(angle))*scale,(cy+radius*SDL_sinf(angle))*scale,
                            (cx+radius*SDL_cosf(next))*scale,(cy+radius*SDL_sinf(next))*scale))return false;
    }
    return b2_character_diamond(r,row.x+27,row.y+row.h/2,16.97f,scale,ui->slot_diamond,false) &&
        b2_character_diamond(r,row.x+27,row.y+row.h/2,3,scale,ui->slot_mark,false) &&
        b2_character_text(r,label,(SvLoginRect){row.x+ui->slot_text_inset,row.y+(row.h-12)/2,
            row.w-ui->slot_text_inset-ui->row_end_inset,16},ui->row_text_size,0,scale,paint->text,false,false,false);
}
static void b2_character_mode(char out[32],int16_t raw)
{
    unsigned mode=(uint16_t)raw,base=mode&0xffu;
    const char *label=NULL;
    /* Sex/body and dedicated-slot eligibility are not game-mode labels. */
    if(!(mode&~0x0fdfu))switch(base) {
    case 0:label="NORMAL";break;case 1:label="SOLO";break;
    case 2:label="HARD MODE";break;case 4:label="NO GHOST";break;
    case 5:label="SOLO";break;case 6:label="HELLISH";break;
    case 8:label="EVERLASTING";break;case 16:label="PVP";break;
    case 0x40:case 0x44:label="IDDC";break;case 0x45:label="IDDC SOLO";break;
    case 0x46:label="IDDC HELLISH";break;case 0x80:case 0x90:label="PVP";break;
    }
    if(label)SDL_strlcpy(out,label,32);else SDL_snprintf(out,32,"MODE 0x%04X",mode);
}

static bool b2_level_badge(SDL_Renderer *r,float x,float y,float scale,const SvCharacterSelectionUi *ui)
{
    return b2_character_diamond(r,x,y,15.27f,scale,ui->level_badge.background,true) &&
        b2_character_diamond(r,x,y,15.27f,scale,ui->level_badge.border,false) &&
        b2_character_diamond(r,x,y,13,scale,ui->level_ring,false);
}
static bool b2_wrap(SDL_Renderer *r,const char *text,SvLoginRect box,float size,float scale,SDL_Color color);
static bool b2_name_intro(SDL_Renderer *r,SvLoginRect box,float scale,bool short_height,
    const SvCharacterCreationUi *ui)
{
    int size=ui->layout.intro_size;
    unsigned columns=(unsigned)(box.w/(size*.61f));if(!columns)columns=1;
    size_t at=0,length=sizeof(sv_name_intro_text)-1;float y=box.y;
    while(at<length) {
        size_t count=length-at;if(count>columns)count=columns;
        if(at+count<length){size_t split=count;while(split && sv_name_intro_text[at+split]!=' ')--split;if(split)count=split;}
        char line[sizeof(sv_name_intro_text)];memcpy(line,sv_name_intro_text+at,count);line[count]=0;
        if(!b2_text(r,line,box.x,y,size,scale,ui->intro))return false;
        at+=count;while(sv_name_intro_text[at]==' ')++at;y+=size*(short_height?1.35f:1.5f);
    }
    return true;
}

/* Creation paper is shared by name entry and native birth steps. The initial
 * 10s are a presentation preview; prepared point-buy values stay authoritative. */
static bool b2_creation_value(SDL_Renderer *r,const char *text,SvLoginRect box,float scale,SDL_Color ink)
{
    unsigned columns=(unsigned)(box.w/(15*.61f));if(!columns)columns=1;
    size_t at=0,length=strlen(text);
    while(at<length) {
        size_t count=length-at;if(count>columns)count=columns;
        if(at+count<length) {size_t split=count;while(split && text[at+split]!=' ')--split;if(split)count=split;}
        char line[SV_CONTACT_NAME_CAPACITY];if(count>=sizeof(line))count=sizeof(line)-1;
        memcpy(line,text+at,count);line[count]=0;
        if(!b2_character_text(r,line,box,15,0,scale,ink,false,false,true))return false;
        at+=count;while(text[at]==' ')++at;box.y+=22.5f;
    }
    return true;
}
static unsigned b2_wrap_count(const char *text,unsigned columns);
static bool b2_creation_summary(SDL_Renderer *r,const char *name,const char *const *values,const char *const *numbers,SvBirthViewport *viewport,SvLoginRect box,float scale,bool short_height,const SvCharacterCreationUi *ui)
{
    short_height=short_height || box.h<600;
    int left=(int)SDL_floorf(box.x*scale)-1,top_edge=(int)SDL_floorf(box.y*scale)-1;
    SDL_Rect previous,clip={left,top_edge,(int)SDL_ceilf((box.x+box.w)*scale)+2-left,
        (int)SDL_ceilf((box.y+box.h)*scale)+2-top_edge};
    bool clipped=SDL_RenderClipEnabled(r);
    if(!SDL_GetRenderClipRect(r,&previous))return false;
    if(clipped && !SDL_GetRectIntersection(&clip,&previous,&clip))return true;
    if(!SDL_SetRenderClipRect(r,&clip))return false;
    SDL_Vertex paper[]={
        {.position={box.x*scale,box.y*scale},.color=b2_vertex_color(ui->summary_corner)},
        {.position={(box.x+box.w)*scale,box.y*scale},.color=b2_vertex_color(ui->summary.background)},
        {.position={(box.x+box.w)*scale,(box.y+box.h)*scale},.color=b2_vertex_color(ui->summary_end)},
        {.position={box.x*scale,(box.y+box.h)*scale},.color=b2_vertex_color(ui->summary.background)}};
    const int quad[]={0,1,2,0,2,3};
    bool ok=SDL_RenderGeometry(r,NULL,paper,4,quad,6);
    SDL_Vertex glow[34];int fan[96];
    float cx=box.x+box.w*.18f,cy=box.y+box.h*.04f,radius=box.w*.95f;
    glow[0]=(SDL_Vertex){.position={cx*scale,cy*scale},.color=b2_vertex_color(ui->summary_glow)};
    SDL_FColor clear=glow[0].color;clear.a=0;
    for(int i=0;i<=32;++i) {
        float angle=i*2*SDL_PI_F/32;
        glow[i+1]=(SDL_Vertex){.position={(cx+radius*SDL_cosf(angle))*scale,(cy+radius*SDL_sinf(angle))*scale},
            .color=clear};
        if(i<32){fan[i*3]=0;fan[i*3+1]=i+1;fan[i*3+2]=i+2;}
    }
    if(ok)ok=SDL_RenderGeometry(r,NULL,glow,34,fan,96) &&
        b2_box(r,box,scale,ui->summary.border,true) &&
        b2_box(r,(SvLoginRect){box.x+2,box.y+2,box.w-4,box.h-4},scale,ui->summary_inner,true) &&
        b2_box(r,(SvLoginRect){box.x+8,box.y+8,box.w-16,box.h-16},scale,ui->summary_trim,true) &&
        b2_box(r,(SvLoginRect){box.x+1,box.y+1,box.w-2,1},scale,ui->summary_edge,false);
    SDL_Vertex star[9];int star_indices[24];
    float sx=box.x+box.w-20,sy=box.y+20;
    star[0]=(SDL_Vertex){.position={sx*scale,sy*scale},.color=b2_vertex_color(ui->summary_star)};
    for(int i=0;i<8;++i) {
        float angle=i*SDL_PI_F/4,extent=i%2?1.4f:5;
        star[i+1]=(SDL_Vertex){.position={(sx+extent*SDL_cosf(angle))*scale,(sy+extent*SDL_sinf(angle))*scale},.color=star[0].color};
        star_indices[i*3]=0;star_indices[i*3+1]=i+1;star_indices[i*3+2]=i==7?1:i+2;
    }
    if(ok)ok=SDL_RenderGeometry(r,NULL,star,9,star_indices,24);
    SDL_Rect inner={(int)SDL_ceilf((box.x+9)*scale),(int)SDL_ceilf((box.y+9)*scale),
        (int)SDL_floorf((box.w-18)*scale),(int)SDL_floorf((box.h-18)*scale)};
    if(!SDL_GetRectIntersection(&clip,&inner,&inner))return SDL_SetRenderClipRect(r,clipped?&previous:NULL) && ok;
    if(!SDL_SetRenderClipRect(r,&inner))return false;
    float pad=short_height?ui->compact_summary_inset:ui->summary_inset,top=short_height?13:23;
    SvLoginRect content={box.x+pad,box.y+top,box.w-2*pad,35};
    float row_heights[6],rows_height=0;
    unsigned columns=(unsigned)((content.w-64)/(15*.61f));if(!columns)columns=1;
    for(unsigned i=0;i<6;++i) {
        unsigned lines=values && values[i]?b2_wrap_count(values[i],columns):1;
        row_heights[i]=lines>1?SDL_max(short_height?22:33,lines*22.5f+4):(short_height?22:33);rows_height+=row_heights[i];
    }
    float stats_y=content.y+(name && *name?35:0)+(short_height?8:14)+1+(short_height?8:20)+rows_height+
        (short_height?6:10)+15+(short_height?3:8);
    float stat_height=short_height?SDL_max(28,SDL_min(34,(box.y+box.h-12-stats_y-10)/6)):42;
    if(viewport) {
        float end=stats_y+6*stat_height+5*(short_height?2:4)+12;
        viewport->summary_max=end>box.y+box.h?(unsigned)SDL_ceilf(end-box.y-box.h):0;
        if(viewport->summary_scroll>viewport->summary_max)viewport->summary_scroll=viewport->summary_max;
        content.y-=viewport->summary_scroll;
    }
    if(ok && name && *name)ok=b2_character_text(r,name,content,ui->summary_name_size,0,scale,
        ui->summary_name,true,false,false);
    float y=content.y+(name && *name?35:0)+(short_height?8:14);
    if(ok)ok=b2_box(r,(SvLoginRect){content.x,y,content.w,1},scale,ui->summary_rule,false);
    y+=1+(short_height?8:20);
    static const char *labels[]={"SEX","CLASS","RACE","TRAIT","BODY","MODE"};
    for(unsigned i=0;ok && i<6;++i) {
        ok=b2_character_text(r,labels[i],(SvLoginRect){content.x,y+(short_height?2:0),content.w,19},15,.9f,scale,
                ui->summary_label,false,false,false) &&
            b2_box(r,(SvLoginRect){content.x,y+row_heights[i]-(short_height?1:9),content.w,1},scale,ui->summary_row_rule,false);
        if(ok && values && values[i] && strcmp(values[i],"--"))
            ok=b2_creation_value(r,values[i],(SvLoginRect){content.x+64,y+(short_height?2:0),content.w-64,19},scale,ui->summary.text);
        y+=row_heights[i];
    }
    y-=short_height?0:8;
    y+=short_height?6:18;
    if(ok)ok=b2_character_text(r,"ATTRIBUTES",(SvLoginRect){content.x,y,content.w,18},13.5f,1.62f,scale,
        ui->summary_section,false,false,false);
    y+=15+(short_height?3:8);
    static const char *stats[]={"STRENGTH","INTELLIGENCE","WISDOM","DEXTERITY","CONSTITUTION","CHARISMA"};
    for(unsigned i=0;ok && i<6;++i) {
        float height=stat_height;
        SvLoginRect stat={content.x,y,content.w,height};
        ok=b2_box(r,stat,scale,ui->summary_stat.background,false) &&
            b2_box(r,stat,scale,ui->summary_stat.border,true) &&
            b2_character_text(r,stats[i],(SvLoginRect){stat.x+9,stat.y+(height-15)/2,stat.w-115,18},13.5f,.81f,scale,
                ui->summary_stat_label,false,false,false) &&
            b2_character_text(r,numbers?numbers[i]:"10",(SvLoginRect){stat.x+stat.w-109,stat.y+(height-30)/2,99,32},25.5f,0,scale,
                ui->summary_stat.text,true,false,true);
        y+=height+(short_height?2:4);
    }
    return SDL_SetRenderClipRect(r,clipped?&previous:NULL) && ok;
}

static bool b2_character_shortcut(SDL_Renderer *r,const char *label,float x,float y,float scale,
    const SvCharacterSelectionUi *ui)
{
    SvLoginRect box={x,y,23,21};
    return (!ui->shortcut.background.a || b2_round(r,box,3,scale,ui->shortcut.background,false)) &&
        b2_round(r,box,3,scale,ui->shortcut.border,true) &&
        b2_center(r,label,box,y+4,ui->row_text_size,scale,ui->shortcut.text);
}

static bool b2_character_row(SDL_Renderer *r,SvLoginRect row,float scale,size_t slot,
    const SvLoginRowView *character,bool compact,bool selected,const SvCharacterSelectionUi *ui)
{
    char letter[4],level[16],build[160],mode[32];
    SDL_snprintf(letter,sizeof(letter),"%c)",(int)('a'+slot));
    SDL_snprintf(level,sizeof(level),"%d",character->level);
    SDL_snprintf(build,sizeof(build),"%s %s",character->race,character->class_title);
    b2_character_mode(mode,character->mode);

    float y=row.y+(row.h-(compact?44:28))/2;
    float right=row.x+row.w-ui->row_end_inset,gap=ui->column_gap;
    SvLoginRect location={right-ui->location_width,y+6,ui->location_width,18};
    SvLoginRect mode_box={(compact?right:location.x-gap)-ui->mode_width,y+(compact?22:2),
        ui->mode_width,compact?20:24};
    float name_x=row.x+ui->name_inset,identity_width=(compact?location.x:mode_box.x)-name_x-gap;
    float name_gap=gap+2,name_width=compact?identity_width:(identity_width-name_gap)*1.15f/2.15f;
    float build_x=compact?name_x:name_x+name_width+name_gap;
    bool hover=b2_hover(r,row,scale);
    const SvUiPaint *paint=hover?&ui->row.hover:&ui->row.normal;
    SDL_Color location_color=selected?ui->selected_location:ui->location;
    return b2_character_row_frame(r,row,scale,selected,hover,ui) &&
        b2_character_text(r,letter,(SvLoginRect){row.x+12,y+9,16,16},ui->row_text_size,0,scale,ui->row_key,false,true,false) &&
        b2_level_badge(r,row.x+48,y+14,scale,ui) &&
        b2_character_text(r,level,(SvLoginRect){row.x+36,y+9,24,16},ui->badge_size,0,scale,ui->level_badge.text,true,true,false) &&
        b2_character_text(r,character->name,(SvLoginRect){name_x,y+4,name_width,22},ui->row_name_size,0,scale,paint->text,true,false,false) &&
        b2_character_text(r,build,(SvLoginRect){build_x,y+(compact?25:9),mode_box.x-build_x-gap,16},
            ui->row_text_size,0,scale,ui->row_detail,false,false,false) &&
        b2_box(r,mode_box,scale,ui->mode_border,true) &&
        b2_character_text(r,mode,(SvLoginRect){mode_box.x+4,mode_box.y+(compact?5:7),mode_box.w-8,16},
            ui->mode_size,.63f,scale,ui->mode_text,false,true,false) &&
        b2_character_text(r,character->location[0]?character->location:"Unavailable",location,
            ui->location_size,0,scale,character->location[0]?location_color:ui->panel.text,false,false,false);
}

static bool b2_characters(SDL_Renderer *r,SvFont *font,const SvEndpoint *endpoint,const SvEndpointView *input)
{
    if(!sv_login_shell_render(r,endpoint,input))return false;
    int w,h;if(!SDL_GetCurrentRenderOutputSize(r,&w,&h))return false;
    float scale=sv_login_ui_scale(SDL_GetRenderWindow(r));if(scale<=0)scale=1;
    const SvLoginView *v=input->login_view;
    if(v->ordinary_name_entry) {
        const SvCharacterCreationUi *ui=&input->ui->character_creation;
        const SvAccountLoginUi *account=&input->ui->account_login;
        SvLoginLayout l=sv_creation_shell_layout(&input->ui->login_shell,&ui->layout,w/scale,h/scale);
        SvCharacterLayout c=sv_character_name_layout(&ui->layout,l,account->text_inset);
        const SvTextField *field=v->name_field;
        if(!field)return false;
        bool short_height=l.short_height;
        float stage_top=l.panel.y+ui->layout.summary_top+(short_height?0:4);
        float stage_width=l.panel.x+l.panel.w-ui->layout.inset-2-c.name.x;
        float field_row_width=c.random.x+c.random.w-c.name.x;
        if(!b2_creation_frame(r,l.panel,c.footer,scale,ui) ||
           !b2_creation_summary(r,field->bytes,NULL,NULL,NULL,c.summary,scale,short_height,ui) ||
           !sv_login_shell_heading(r,"Choose a name",c.name.x,stage_top,ui->stage_size-(short_height?2:0),scale,ui->name_title) ||
           !b2_name_intro(r,(SvLoginRect){c.name.x,stage_top+(short_height?27:33),stage_width,0},scale,short_height,ui) ||
           !b2_text(r,"Character name",c.name.x,c.name.y-19,11,scale,ui->name_label) ||
           !b2_account_field(r,font,c.name,field->bytes,field->cursor,field->anchor,scale,!v->pending,!v->pending,account) ||
           !b2_creation_action(r,c.random,"* RANDOM",scale,false,!v->pending,false,input->ui) ||
           !b2_creation_action(r,c.back,"BACK",scale,false,!v->pending,false,input->ui) ||
           !b2_creation_action(r,c.enter,"CONTINUE",scale,false,!v->pending,true,input->ui) ||
           !b2_wrap(r,"1–15 characters. Letters, numbers, spaces and . , - ' & _ $ % ~ # are allowed. The first letter is capitalised.",
                (SvLoginRect){c.name.x,c.name.y+ui->layout.name_rules_top,field_row_width,0},ui->note_size+.5f,scale,ui->name_rules) ||
           !b2_character_text(r,v->pending?"Waiting for name acceptance...":"Enter confirm · blank = random · Esc cancel",
                c.hint,ui->hint_size,0,scale,ui->name_hint,false,false,true))return false;
        const char *message=input->text_error==SV_TEXT_ENCODING_ERROR?"Cannot encode that character as a server field byte.":
            input->clipboard_unavailable?"Clipboard unavailable; name draft unchanged.":
            input->text_error==SV_TEXT_TRUNCATED?"Name is limited to 15 server bytes.":NULL;
        if(message && !b2_status_color(r,message,(SvLoginRect){c.name.x,c.name.y+c.name.h+7,field_row_width,40},scale,ui->error))return false;
        if(input->contact_status && strcmp(input->contact_status,"New character name: Escape cancels and returns to the overview."))
            return b2_status_color(r,input->contact_status,(SvLoginRect){c.name.x,c.name.y+ui->layout.name_rules_top+56,stage_width,90},scale,ui->muted);
        return true;
    }
    SvLoginLayout l=sv_login_layout(&input->ui->login_shell,w/scale,h/scale);
    const SvCharacterSelectionUi *ui=&input->ui->character_selection;
    SvCharacterLayout c=sv_character_content_layout(
        sv_character_selection_layout(ui,l.panel,v->first),v->count);
    size_t total=v->count+v->free_slots[0]+v->free_slots[1]+v->free_slots[2];
    char subtitle[120];
    SDL_snprintf(subtitle,sizeof(subtitle),"(You can create up to %zu different characters to play with)",total);
    const char *title="Character Overview";
    float title_width,title_x=l.panel.x+ui->inset;
    if(!b2_box(r,(SvLoginRect){l.panel.x+1,l.panel.y+1,l.panel.w-2,ui->heading_height},scale,ui->heading.background,false) ||
       !sv_login_shell_heading(r,title,title_x,l.panel.y+7,ui->title_size,scale,ui->heading.text) ||
       !sv_login_shell_measure(r,title,ui->title_size,scale,true,&title_width) ||
       !b2_text(r,subtitle,title_x,l.panel.y+ui->heading_height-18,ui->subtitle_size,scale,ui->footer.text) ||
       !b2_box(r,(SvLoginRect){l.panel.x,l.panel.y+ui->heading_height+1,l.panel.w,1},scale,ui->heading.border,false) ||
       !b2_box(r,c.footer,scale,ui->footer.background,false) ||
       !b2_box(r,(SvLoginRect){c.footer.x,c.footer.y,c.footer.w,1},scale,ui->footer.border,false))return false;
    float rule_x=title_x+title_width+8,rule_end=rule_x+ui->ornament_width;
    SDL_Color tint=ui->ornament;
    SDL_FColor ornament_color={tint.r/255.f,tint.g/255.f,tint.b/255.f,tint.a/255.f};
    SDL_FColor clear=ornament_color;clear.a=0;
    SDL_Vertex ornament[]={
        {.position={rule_x*scale,(l.panel.y+18)*scale},.color=ornament_color},
        {.position={rule_end*scale,(l.panel.y+18)*scale},.color=clear},
        {.position={rule_end*scale,(l.panel.y+19)*scale},.color=clear},
        {.position={rule_x*scale,(l.panel.y+19)*scale},.color=ornament_color}};
    const int indices[]={0,1,2,0,2,3};
    if(!SDL_RenderGeometry(r,NULL,ornament,4,indices,6) ||
       !b2_character_text(r,"CHOOSE AN EXISTING CHARACTER:",
            (SvLoginRect){c.list.x,l.panel.y+ui->section_top,c.list.w,16},ui->section_size,1.1f,scale,
            ui->section,false,false,false))return false;
    const char *creation_hint="Create a new slot-exclusive character (IDDC or PvP only)";
    float hint_width,quit_width,shortcut_y=l.panel.y+ui->shortcuts_top;
    if(!sv_login_shell_measure(r,creation_hint,ui->row_text_size,scale,false,&hint_width) ||
       !sv_login_shell_measure(r,"Quit the game",ui->row_text_size,scale,false,&quit_width))return false;
    float quit_group=31+quit_width;
    bool wrap_hint=31+hint_width+16+quit_group>c.list.w;
    float q_x=wrap_hint?c.list.x+c.list.w-quit_group:c.list.x+31+hint_width+16;
    if(!b2_character_shortcut(r,"E",c.list.x,shortcut_y,scale,ui) ||
       !(wrap_hint?
            b2_text(r,"Create a new slot-exclusive character",c.list.x+31,shortcut_y-2,ui->row_text_size,scale,ui->shortcut_label) &&
            b2_text(r,"(IDDC or PvP only)",c.list.x+31,shortcut_y+12,ui->row_text_size,scale,ui->shortcut_label):
            b2_text(r,creation_hint,c.list.x+31,shortcut_y+4,ui->row_text_size,scale,ui->shortcut_label)) ||
       !b2_character_shortcut(r,"Q",q_x,shortcut_y,scale,ui) ||
       !b2_text(r,"Quit the game",q_x+31,shortcut_y+4,ui->row_text_size,scale,ui->shortcut_label) ||
       !b2_box(r,(SvLoginRect){c.list.x,c.list.y-8,c.list.w-4,1},scale,ui->heading.border,false))return false;
    /* Keep the tips and AA fringe of the level diamonds above the row visible. */
    int vertical_fringe=(int)SDL_ceilf(1.3f*scale+1);
    SDL_Rect clip={(int)SDL_floorf(c.list.x*scale)-1,(int)SDL_floorf(c.list.y*scale)-vertical_fringe,0,0};
    clip.w=(int)SDL_ceilf((c.list.x+c.list.w)*scale)-clip.x+1;
    clip.h=(int)SDL_ceilf((c.list.y+c.list.h)*scale)-clip.y+vertical_fringe;
    if(!SDL_SetRenderClipRect(r,&clip))return false;
    bool ok=true;
    for(size_t i=c.first;ok && i<total && i<c.first+c.rows;++i) {
        SvLoginRect row=sv_character_row(c,i);
        if(i<v->count) {
            ok=b2_character_row(r,row,scale,i,&v->rows[i],c.compact_rows,i==v->selected,ui);
        } else {
            size_t placeholder=i-v->count;
            bool dedicated=placeholder>=v->free_slots[0];
            const char *label=!dedicated?"<free slot>":placeholder<v->free_slots[0]+v->free_slots[1]?"<free IDDC-exclusive slot>":"<free PvP-exclusive slot>";
            ok=b2_character_placeholder(r,row,label,scale,dedicated,ui);
        }
    }
    if(!total)ok=b2_text(r,"No characters or free slots available.",c.list.x,c.list.y+10,ui->location_size,scale,ui->panel.text);
    if(!SDL_SetRenderClipRect(r,NULL) || !ok)return false;
    if(total>c.rows) {
        float thumb=c.list.h*c.rows/total;
        float progress=SDL_min(1.f,(float)c.first/(total-c.rows));
        if(!b2_box(r,(SvLoginRect){c.list.x+c.list.w-ui->scroll_width,c.list.y+(c.list.h-thumb)*progress,ui->scroll_width,thumb},scale,ui->scroll,false))return false;
    }
    char status[100],hint[80];
    SDL_snprintf(status,sizeof(status),"%zu existing character%s",v->count,v->count==1?"":"s");
    bool ordinary_hint=v->focus==1 || b2_hover(r,c.ordinary,scale);
    bool exclusive_hint=v->focus==2 || b2_hover(r,c.exclusive,scale);
    if((ordinary_hint || exclusive_hint) && !v->creation_supported)
        SDL_strlcpy(status,"Character creation unavailable",sizeof(status));
    else if(exclusive_hint && !v->exclusive_creation_available)
        SDL_strlcpy(status,v->first_run?"First login: exclusive disabled":"No exclusive slots available",sizeof(status));
    else if(ordinary_hint && !v->ordinary_creation_available)
        SDL_strlcpy(status,"No ordinary slots available",sizeof(status));
    if(v->count)SDL_snprintf(hint,sizeof(hint),"Up/Down Enter a-%c",(int)('a'+v->count-1));
    else hint[0]=0;
    if(!(b2_character_action(r,c.quit,"BACK",scale,v->focus==4,true,false,ui) &&
        b2_character_action(r,c.ordinary,"N CREATE CHARACTER",scale,v->focus==1,v->ordinary_creation_available && v->creation_supported,false,ui) &&
        b2_character_action(r,c.exclusive,"E EXCLUSIVE CHARACTER",scale,v->focus==2,v->exclusive_creation_available && v->creation_supported,false,ui) &&
        b2_character_text(r,status,c.status,ui->row_text_size,0,scale,ui->panel.text,false,true,false) &&
        (c.hint.w<=0 || b2_character_text(r,hint,c.hint,ui->hint_size,0,scale,ui->hint,false,true,false)) &&
        b2_character_action(r,c.enter,v->pending?"WAIT...":"PLAY",scale,v->focus==3,v->count && !v->pending,true,ui)))return false;
    if(!input->character_wait)return true;
    float width=SDL_min(ui->notice_width,l.panel.w-48),height=ui->notice_height;
    SvLoginRect card={l.panel.x+(l.panel.w-width)/2,l.panel.y+(l.panel.h-height)/2,width,height};
    sv_cursor_select(r,SV_CURSOR_NORMAL);
    const SvLoginStateUi *states=&input->ui->login_shell.states;
    int inset=states->inset,top=states->character_body_top;
    return b2_state_frame(r,l.panel,card,"Character unavailable",scale,false,states) &&
        b2_state_status(r,input->character_wait,(SvLoginRect){card.x+inset,card.y+top,card.w-2*inset,
            card.h-top-states->character_footer},scale,false,states) &&
        b2_text(r,"Press any key or click to close",card.x+inset,card.y+card.h-states->character_hint_bottom,
            states->body_size,scale,states->panel.text);
}

static bool b2_clip(SDL_Renderer *r,SvLoginRect box,float scale)
{
    SDL_Rect clip={(int)(box.x*scale),(int)(box.y*scale),(int)(box.w*scale),(int)(box.h*scale)};
    return SDL_SetRenderClipRect(r,&clip);
}
/* Word wrap is shared by measurement and drawing, preserving long server
 * titles and descriptions without reducing their font size. */
static unsigned b2_wrap_count(const char *text,unsigned columns)
{
    unsigned lines=0;size_t at=0;
    if(!columns)columns=1;
    while(text[at]) {
        size_t count=strlen(text+at);if(count>columns)count=columns;
        if(text[at+count]) {size_t split=count;while(split && text[at+split]!=' ')--split;if(split)count=split;}
        at+=count;while(text[at]==' ')++at;++lines;
    }
    return lines;
}
static bool b2_wrap_leading(SDL_Renderer *r,const char *text,SvLoginRect box,float size,float scale,SDL_Color color,float leading)
{
    unsigned columns=(unsigned)(box.w/(size*.61f));if(!columns)columns=1;
    size_t at=0;float y=box.y;
    while(text[at]) {
        size_t count=strlen(text+at);if(count>columns)count=columns;
        if(text[at+count]) {size_t split=count;while(split && text[at+split]!=' ')--split;if(split)count=split;}
        char line[256];if(count>=sizeof(line))count=sizeof(line)-1;
        memcpy(line,text+at,count);line[count]=0;
        if(!b2_text(r,line,box.x,y,size,scale,color))return false;
        at+=count;while(text[at]==' ')++at;y+=size*leading;
    }
    return true;
}
static bool b2_wrap(SDL_Renderer *r,const char *text,SvLoginRect box,float size,float scale,SDL_Color color)
{ return b2_wrap_leading(r,text,box,size,scale,color,1.5f); }
/* Short card copy from frozen reference login.html creationData; native
 * IDs and legal lists are the only source of availability and ordering. */
static const char *b2_birth_card_copy(const SvBirthView *v,int id)
{
    if(v->owner==SV_BIRTH_SEX)return id==SV_BIRTH_SEX_MALE?"Male character.":"Female character.";
    if(v->owner==SV_BIRTH_BODY)return id==SV_BIRTH_BODY_NORMAL?
        sv_birth_normal_copy:sv_birth_bat_copy;
    if(v->owner!=SV_BIRTH_MODE)return "";
    switch((SvBirthMode)id) {
    case SV_BIRTH_MODE_NORMAL:return "Three lives and the standard TomeNET progression.";
    case SV_BIRTH_MODE_NO_GHOST:return "One life only — the traditional roguelike way.";
    case SV_BIRTH_MODE_SOLOIST:return "One life and no trading, parties or guilds.";
    case SV_BIRTH_MODE_EVERLASTING:return "Unlimited resurrection, but no high-score entry.";
    case SV_BIRTH_MODE_HELLISH:return "One life with additional difficulty.";
    case SV_BIRTH_MODE_IDDC:return "Ironman Deep Dive Challenge — one life in an isolated dungeon.";
    case SV_BIRTH_MODE_IDDC_SOLOIST:return "IDDC without trading with other players.";
    case SV_BIRTH_MODE_IDDC_HELLISH:return "An extra-hard Ironman Deep Dive Challenge.";
    case SV_BIRTH_MODE_PVP:case SV_BIRTH_MODE_DEDICATED_PVP:return "Special player-versus-player rules replace normal victory.";
    case SV_BIRTH_MODE_FRUIT_BAT:return "Use the fruit bat body in this server's historical mode selection.";
    default:return "";
    }
}
static char b2_birth_hotkey(const SvBirthView *v,unsigned p)
{
    int id=sv_birth_choice_id(v,p);
    if(v->owner==SV_BIRTH_SEX)return id==SV_BIRTH_SEX_MALE?'m':'f';
    if(v->owner==SV_BIRTH_BODY)return id==SV_BIRTH_BODY_NORMAL?'n':'f';
    if(v->owner==SV_BIRTH_MODE) {
        switch((SvBirthMode)id) {
        case SV_BIRTH_MODE_NORMAL:return 'n';case SV_BIRTH_MODE_NO_GHOST:return 'g';
        case SV_BIRTH_MODE_SOLOIST:case SV_BIRTH_MODE_IDDC_SOLOIST:return 's';
        case SV_BIRTH_MODE_HELLISH:case SV_BIRTH_MODE_IDDC_HELLISH:return 'H';
        case SV_BIRTH_MODE_EVERLASTING:return 'e';case SV_BIRTH_MODE_FRUIT_BAT:return 'f';
        case SV_BIRTH_MODE_PVP:case SV_BIRTH_MODE_DEDICATED_PVP:return 'p';
        case SV_BIRTH_MODE_IDDC:return 'i';default:return 0;
        }
    }
    unsigned index=v->owner==SV_BIRTH_RACE || v->owner==SV_BIRTH_STATS?(unsigned)id:p;
    return index<26?(char)('a'+index):0;
}
static void b2_stat_format(char *text,size_t capacity,int value)
{
    if(value>18)snprintf(text,capacity,"18/%02d",(value-18)*10);
    else snprintf(text,capacity,"%d",value);
}
static const char *b2_birth_description(SvBirthOwner owner,const char *title)
{
    for(size_t i=0;i<sizeof(birth_descriptions)/sizeof(birth_descriptions[0]);++i)
        if(birth_descriptions[i].owner==owner && !strcmp(birth_descriptions[i].title,title))return birth_descriptions[i].copy;
    if(owner==SV_BIRTH_BODY)return !strcmp(title,"Fruit bat")?
        "Use the fruit bat body. Body choice and its restrictions are supplied by the native creation interaction.":
        "Use the normal body for your selected race.";
    return "No description is available for this server-defined choice.";
}
static const char *b2_setup_title(const SvBirthView *v,int id,SvBirthOwner owner)
{
    if(id<0 || !v->setup)return "--";
    if(owner==SV_BIRTH_CLASS && id<v->setup->class_count)return v->setup->classes[id].title;
    if(owner==SV_BIRTH_RACE && id<v->setup->race_count)return v->setup->races[id].title;
    if(owner==SV_BIRTH_TRAIT && id<v->setup->trait_count)return v->setup->traits[id].title;
    return "--";
}
static bool b2_birth_summary(SDL_Renderer *r,const SvEndpointView *input,SvBirthLayout l,float scale,SvEndpointRenderMetrics *metrics)
{
    const SvBirthView *v=input->birth_view;
    SvBirthViewport local_viewport = *input->birth_viewport;
    SvBirthViewport *viewport=&local_viewport;
    const char *name=input->login_view->character_name_draft;
    const char *values[]={v->chosen_sex==SV_BIRTH_SEX_NONE?"--":v->chosen_sex==SV_BIRTH_SEX_MALE?"Male":"Female",
        b2_setup_title(v,v->class_confirmed?v->chosen_class:-1,SV_BIRTH_CLASS),
        b2_setup_title(v,v->race_confirmed?v->chosen_race:-1,SV_BIRTH_RACE),
        b2_setup_title(v,v->trait_confirmed?v->chosen_trait:-1,SV_BIRTH_TRAIT),
        v->body_confirmed?(v->chosen_body==SV_BIRTH_BODY_FRUIT_BAT?"Fruit bat":"Normal body"):"--",
        v->mode_confirmed?sv_birth_mode_title(v->chosen_mode):"--"};
    for(unsigned p=0;p<sv_birth_choice_count(v);++p) {
        if(sv_birth_choice_id(v,p)!=sv_birth_highlight(v))continue;
        unsigned index=v->owner==SV_BIRTH_SEX?0:v->owner==SV_BIRTH_CLASS?1:
            v->owner==SV_BIRTH_RACE?2:v->owner==SV_BIRTH_TRAIT?3:
            v->owner==SV_BIRTH_BODY?4:v->owner==SV_BIRTH_MODE?5:6;
        if(index<6)values[index]=sv_birth_choice_title(v,p);
    }
    char formatted[6][24];const char *numbers[6];
    for(unsigned i=0;i<6;++i) {
        /* Preview the current selection without changing the birth allocation. */
        int effective=v->stats_point_buy && v->stats_prepared?v->stats[i]:10;
        int cls=v->owner==SV_BIRTH_CLASS?v->highlighted_class:v->class_confirmed?v->chosen_class:-1;
        int race=v->owner==SV_BIRTH_RACE?v->highlighted_race:v->race_confirmed?v->chosen_race:-1;
        if(v->setup && cls>=0 && cls<v->setup->class_count)effective+=v->setup->classes[cls].adjustment[i];
        if(v->setup && race>=0 && race<v->setup->race_count)effective+=v->setup->races[race].adjustment[i];
        b2_stat_format(formatted[i],sizeof(formatted[i]),effective);numbers[i]=formatted[i];
    }
    bool ok = b2_creation_summary(r,name,values,numbers,viewport,l.summary,scale,l.summary.h<600,&input->ui->character_creation);
    metrics->summary_max = viewport->summary_max;
    return ok;
}
static bool b2_stat_button(SDL_Renderer *r,SvLoginRect box,const char *label,float scale,bool enabled,
    const SvUiStyle *style,int size)
{
    sv_cursor_region(r,(SDL_FRect){box.x*scale,box.y*scale,box.w*scale,box.h*scale},
        enabled?SV_CURSOR_INTERACTIVE:SV_CURSOR_UNAVAILABLE);
    float line_height=size*1.2f;
    SvLoginRect text=box;text.y+=(box.h-line_height)/2;text.h=line_height;
    const SvUiPaint *paint=enabled?&style->normal:&style->disabled;
    return b2_box(r,box,scale,paint->background,false) &&
        b2_box(r,box,scale,paint->border,true) &&
        b2_character_text(r,label,text,size,0,scale,paint->text,false,true,true);
}
static bool b2_birth_stat_selection(SDL_Renderer *r,SvLoginRect row,float scale,
                                    bool chosen,const SvBirthViewport *viewport,const SvCharacterCreationUi *ui)
{
    bool ok=(!chosen || b2_box(r,row,scale,ui->stat_selected.background,false)) &&
        b2_box(r,(SvLoginRect){row.x,row.y+row.h-1,row.w,1},scale,ui->stat_rule,false);
    if(ok && chosen)ok=b2_box(r,(SvLoginRect){row.x,row.y,3,row.h},scale,ui->stat_mark,false);
    /* CSS :focus-visible is separate from the persistent selected-row fill. */
    if(ok && chosen && viewport->choice_keyboard_focus && viewport->focus==0)
        ok=b2_box(r,(SvLoginRect){row.x,row.y,row.w-1,row.h-1},scale,ui->stat_selected.border,true);
    return ok;
}
static bool b2_birth_stat_row(SDL_Renderer *r,const SvBirthView *v,unsigned id,
                               SvLoginRect row,float scale,const SvCharacterCreationUi *ui)
{
    static const char *names[]={"Strength","Intelligence","Wisdom","Dexterity","Constitution","Charisma"};
    const SvContactClass *cls=&v->setup->classes[v->chosen_class];
    const SvContactRace *race=&v->setup->races[v->chosen_race];
    int effective=v->stats[id]+cls->adjustment[id]+race->adjustment[id];
    bool chosen=(int)id==v->highlighted_stat;
    char base[16],cm[16],rm[16],current[24],recommend[32],minimum[24];
    snprintf(base,sizeof(base),"%d",v->stats[id]);
    snprintf(cm,sizeof(cm),cls->adjustment[id]>0?"+%d":"%d",cls->adjustment[id]);
    snprintf(rm,sizeof(rm),race->adjustment[id]>0?"+%d":"%d",race->adjustment[id]);
    b2_stat_format(current,sizeof(current),effective);
    unsigned rec=cls->recommendation[id],min=rec>=100?rec-100:rec;
    b2_stat_format(minimum,sizeof(minimum),(int)min);
    snprintf(recommend,sizeof(recommend),"%s%s",min?minimum:"",rec>=100?" (main)":"");
    const SvCreationStatTextUi *text=&ui->stat_text;
    const SvCreationNumberUi *value=&text->current;
    /* Limit colors describe the point-buy allocation, before class/race mods. */
    if(v->stats[id]==8)value=&text->minimum;
    if(v->stats[id]==17)value=&text->maximum;
    const SvCreationStatsLayoutUi *table=&ui->layout.stats_table;
    const SvCreationStatsDensityUi *density=sv_birth_stat_density(table,row.w);
    SvLoginRect cells[8];
    for(unsigned i=0;i<8;++i)cells[i]=sv_birth_stat_cell(table,row,i);
    bool ok=b2_box(r,(SvLoginRect){cells[4].x+cells[4].w/2,row.y+7,1,row.h-14},scale,ui->stat_separator,false);
    const char *texts[]={names[id],base,cm,rm,"",current,"",recommend};
    float sizes[]={density->name_size,text->base_size,text->adjustment_size,text->adjustment_size,
        0,text->current_size,0,text->recommendation_size};
    SDL_Color colors[]={ui->stat_selected.text,text->base,
        cls->adjustment[id]<0?text->negative_adjustment:text->adjustment,
        race->adjustment[id]<0?text->negative_adjustment:text->adjustment,
        {0},chosen?value->selected:value->normal,{0},text->recommendation};
    for(unsigned i=0;ok && i<8;++i)if(i!=4 && i!=6) {
        SvLoginRect cell=cells[i];cell.y+=(row.h-sizes[i]*1.2f)/2;cell.h=sizes[i]*1.3f;
        ok=b2_character_text(r,texts[i],cell,sizes[i],0,scale,colors[i],false,i!=0,false);
    }
    return ok && b2_stat_button(r,sv_birth_stat_button(&ui->layout,row,false),"-",scale,
            v->stat_can_decrease[id],&ui->stat_button,text->button_size) &&
        b2_stat_button(r,sv_birth_stat_button(&ui->layout,row,true),"+",scale,
            v->stat_can_increase[id],&ui->stat_button,text->button_size);
}
static bool b2_birth_choices_clip(SDL_Renderer *r,SvBirthLayout layout,SvBirthOwner owner,float scale)
{
    if(owner!=SV_BIRTH_CLASS && owner!=SV_BIRTH_RACE && owner!=SV_BIRTH_TRAIT)return b2_clip(r,layout.choices,scale);
    SvLoginRect box=layout.choices;
    int x=(int)SDL_floorf(box.x*scale)-1,y=(int)SDL_floorf(box.y*scale)-1;
    SDL_Rect clip={x,y,(int)SDL_ceilf((box.x+box.w)*scale)+2-x,(int)SDL_ceilf((box.y+box.h)*scale)+2-y};
    return SDL_SetRenderClipRect(r,&clip);
}
static bool b2_birth_detail_title(SDL_Renderer *r,const char *text,SvLoginRect box,float scale,
    const SvCharacterCreationUi *ui)
{
    unsigned columns=(unsigned)(box.w/(ui->stage_size*.61f));if(!columns)columns=1;
    size_t at=0,length=strlen(text);
    while(at<length) {
        size_t count=length-at;if(count>columns)count=columns;
        if(at+count<length){size_t split=count;while(split && text[at+split]!=' ')--split;if(split)count=split;}
        char line[SV_CONTACT_NAME_CAPACITY];if(count>=sizeof(line))count=sizeof(line)-1;
        memcpy(line,text+at,count);line[count]=0;
        if(!sv_login_shell_heading(r,line,box.x,box.y,ui->stage_size,scale,ui->detail_title))return false;
        at+=count;while(text[at]==' ')++at;box.y+=ui->stage_size*1.5f;
    }
    return true;
}
static bool b2_class_guidance(SDL_Renderer *r,SvLoginRect box,float scale,const SvCharacterCreationUi *ui)
{
    if(!b2_box(r,box,scale,ui->guidance.background,false) || !b2_box(r,box,scale,ui->guidance.border,true))return false;
    int size=ui->layout.intro_size;
    const SDL_Color colors[]={{85,189,114,255},{220,159,62,255},{217,88,78,255}};
    unsigned columns=(unsigned)((box.w-26)/(size*.61f));if(!columns)columns=1;
    float y=box.y+11;
    for(unsigned i=0;i<3;++i) {
        char text[160];SDL_snprintf(text,sizeof(text),"%s%s",sv_class_guidance_prefix[i],sv_class_guidance_suffix[i]);
        size_t at=0,length=strlen(text),prefix_length=strlen(sv_class_guidance_prefix[i]);
        while(at<length) {
            size_t count=length-at;if(count>columns)count=columns;
            if(at+count<length){size_t split=count;while(split && text[at+split]!=' ')--split;if(split)count=split;}
            size_t colored=at<prefix_length?SDL_min(count,prefix_length-at):0;
            char line[160];memcpy(line,text+at,colored);line[colored]=0;
            float width=0;
            if(colored && (!b2_text(r,line,box.x+13,y,size,scale,colors[i]) || !sv_login_shell_measure(r,line,size,scale,false,&width)))return false;
            memcpy(line,text+at+colored,count-colored);line[count-colored]=0;
            if(*line && !b2_text(r,line,box.x+13+width,y,size,scale,ui->guidance.text))return false;
            at+=count;while(text[at]==' ')++at;y+=size*1.5f;
        }
        y+=5;
    }
    return true;
}
static bool b2_birth(SDL_Renderer *r,const SvEndpoint *endpoint,const SvEndpointView *input,SvEndpointRenderMetrics *metrics)
{
    if(!sv_login_shell_render(r,endpoint,input))return false;
    int w,h;if(!SDL_GetCurrentRenderOutputSize(r,&w,&h))return false;
    float scale=sv_login_ui_scale(SDL_GetRenderWindow(r));if(scale<=0)scale=1;
    const SvBirthView *v=input->birth_view;SvBirthViewport local_viewport = *input->birth_viewport;
    SvBirthViewport *viewport=&local_viewport;
    if(!v || !viewport)return false;
    const SvCharacterCreationUi *ui=&input->ui->character_creation;
    const SvCreationLayoutUi *layout=&ui->layout;
    SvBirthLayout l=sv_birth_layout(&input->ui->login_shell,layout,w/scale,h/scale,v->owner);
    static const char *titles[]={"","Choose sex","Choose a class","Choose a race","Choose a trait","Choose a body","Distribute attributes","Choose a game mode","Creation submitted"};
    bool waiting=v->owner==SV_BIRTH_READY;
    SvLoginRect footer=l.footer;
    char stage_title[150];
    if(v->owner==SV_BIRTH_STATS && v->stats_point_buy)
        snprintf(stage_title,sizeof(stage_title),"Distribute your attribute points — use them all %d left",v->stats_remaining);
    else SDL_strlcpy(stage_title,titles[v->owner],sizeof(stage_title));
    if(!b2_creation_frame(r,l.panel,footer,scale,ui) || !b2_birth_summary(r,input,l,scale,metrics) ||
       !sv_login_shell_heading(r,stage_title,l.heading.x,l.heading.y,ui->stage_size,scale,ui->title))return false;
    char intro[140];
    if(waiting)snprintf(intro,sizeof(intro),"Waiting for authoritative play acknowledgement...");
    else if(v->owner==SV_BIRTH_TRAIT)snprintf(intro,sizeof(intro),"%s",sv_birth_trait_intro);
    else if(v->owner==SV_BIRTH_BODY)snprintf(intro,sizeof(intro),"%s",sv_birth_body_intro);
    else if(v->owner==SV_BIRTH_SEX)snprintf(intro,sizeof(intro),"%s",sv_birth_sex_intro);
    else if(v->owner==SV_BIRTH_MODE)snprintf(intro,sizeof(intro),"%s",sv_birth_mode_intro);
    else if(v->owner==SV_BIRTH_STATS && v->stats_point_buy) {
        if(v->stats_confirmation_pending)snprintf(intro,sizeof(intro),"%d unused points. Confirm again to continue.",v->stats_remaining);
        else SDL_strlcpy(intro,"If any values are shown under 'recommended minimum', try to reach those.",sizeof(intro));
    }
    else if(v->owner==SV_BIRTH_STATS)snprintf(intro,sizeof(intro),"Choose stat priority %u of 6. Enter accepts the highlighted attribute.",v->stats_order_count+1);
    else snprintf(intro,sizeof(intro),"Select a choice, then press Enter or Continue. Double-click also accepts.");
    if(v->owner!=SV_BIRTH_CLASS && v->owner!=SV_BIRTH_RACE && !b2_wrap(r,intro,(SvLoginRect){l.heading.x,l.heading.y+33,l.heading.w,0},(v->owner==SV_BIRTH_TRAIT || v->owner==SV_BIRTH_SEX || v->owner==SV_BIRTH_BODY || v->owner==SV_BIRTH_MODE)?layout->intro_size:v->owner==SV_BIRTH_STATS?ui->note_size+.5f:11,scale,v->stats_confirmation_pending?ui->error:ui->muted))return false;
    if(v->owner==SV_BIRTH_CLASS && !b2_class_guidance(r,l.guidance,scale,ui))return false;
    if(v->owner==SV_BIRTH_STATS && v->stats_point_buy) {
        const SvCreationStatTextUi *text=&ui->stat_text;
        const SvCreationStatsLayoutUi *table=&layout->stats_table;
        SvLoginRect header={l.choices.x,l.choices.y-text->header_height,l.choices.w-l.choice_gap,text->header_height};
        const SvCreationStatsDensityUi *density=sv_birth_stat_density(table,header.w);
        const char *labels[]={"ATTRIBUTE","BASE",v->setup->classes[v->chosen_class].title,
            v->setup->races[v->chosen_race].title,"","CURRENT","","RECOMMENDED MIN"};
        if(!b2_box(r,(SvLoginRect){header.x,header.y+header.h-1,header.w,1},scale,text->header_rule,false))return false;
        for(unsigned i=0;i<8;++i)if(i!=4 && i!=6) {
            SvLoginRect cell=sv_birth_stat_cell(table,header,i);cell.y+=text->header_top;cell.h=20;
            char title[100];SDL_strlcpy(title,labels[i],sizeof(title));for(char *c=title;*c;++c)if(*c>='a' && *c<='z')*c-=32;
            if(!b2_character_text(r,title,cell,density->header_size,0,scale,ui->stat_header,false,i!=0,false))return false;
        }
    }
    if(!b2_birth_choices_clip(r,l,v->owner,scale))return false;
    bool reference_cards=v->owner==SV_BIRTH_SEX || v->owner==SV_BIRTH_BODY || v->owner==SV_BIRTH_MODE;
    bool ok=true;unsigned count=sv_birth_choice_count(v);int selected=sv_birth_highlight(v);
    const char *detail_title="";
    for(unsigned p=0;p<count;++p)if(sv_birth_choice_id(v,p)==selected)detail_title=sv_birth_choice_title(v,p);
    for(unsigned p=viewport->first;ok && p<count && p<viewport->first+viewport->rows;++p) {
        SvLoginRect row=sv_birth_choice_rect(l,p,viewport->first);
        int id=sv_birth_choice_id(v,p);bool legal=sv_birth_choice_legal(v,p),chosen=id==selected;
        const SvUiStyle *style=reference_cards?&ui->card:&ui->option;
        const SvUiPaint *paint=chosen?(reference_cards?&ui->card_selected:&ui->option_selected):
            viewport->hover==(int)p && legal?&style->hover:&style->normal;
        bool stat_row=v->owner==SV_BIRTH_STATS && v->stats_point_buy;
        if(stat_row) {
            ok=b2_birth_stat_selection(r,row,scale,chosen,viewport,ui);
        } else if(reference_cards || v->owner==SV_BIRTH_CLASS || v->owner==SV_BIRTH_RACE || v->owner==SV_BIRTH_TRAIT) {
            ok=b2_round(r,row,ui->option_radius,scale,paint->background,false) &&
                b2_round(r,row,ui->option_radius,scale,paint->border,true);
        } else {
            ok=b2_box(r,row,scale,paint->background,false) && b2_box(r,row,scale,paint->border,true);
        }
        if(ok && (v->owner==SV_BIRTH_SEX || v->owner==SV_BIRTH_MODE) && chosen)
            ok=b2_box(r,(SvLoginRect){row.x+1,row.y+3,3,row.h-6},scale,ui->selected_mark,false);
        char caption[160];
        char hotkey=b2_birth_hotkey(v,p);
        if(hotkey)snprintf(caption,sizeof(caption),"%c) %s",hotkey,sv_birth_choice_title(v,p));
        else snprintf(caption,sizeof(caption),"%s",sv_birth_choice_title(v,p));
        unsigned card_lines=reference_cards?sv_birth_card_lines(b2_birth_card_copy(v,id),(unsigned)((row.w-24)/(13.5f*.61f))):0;
        float card_top=reference_cards?(row.h-16.8f-4-card_lines*18.225f)/2:8;
        SvLoginRect text={row.x+12,row.y+card_top,row.w-24,row.h-10};
        if(ok && stat_row)
            ok=b2_birth_stat_row(r,v,(unsigned)id,row,scale,ui) && b2_birth_choices_clip(r,l,v->owner,scale);
        else if(ok)ok=b2_clip(r,text,scale) && b2_text(r,caption,text.x,text.y,
            v->owner==SV_BIRTH_STATS?ui->note_size:reference_cards?14:16.5f,scale,
            legal?paint->text:ui->disabled_label) && b2_birth_choices_clip(r,l,v->owner,scale);
        if(ok && reference_cards) {
            float top=card_top+20.8f;
            SvLoginRect copy={row.x+12,row.y+top,row.w-24,row.h-top};
            ok=b2_clip(r,copy,scale) && b2_wrap_leading(r,b2_birth_card_copy(v,id),copy,13.5f,scale,
                chosen?ui->card_selected_copy:ui->card_copy,1.35f) && b2_birth_choices_clip(r,l,v->owner,scale);
        }
    }
    if(!SDL_SetRenderClipRect(r,NULL) || !ok)return false;
    if(count>viewport->rows) {
        char scroll[64];snprintf(scroll,sizeof(scroll),"%u-%u of %u  (wheel / PgUp / PgDn)",viewport->first+1,viewport->first+viewport->rows<count?viewport->first+viewport->rows:count,count);
        if(!b2_text(r,scroll,l.choices.x,l.choices.y+l.choices.h-11,ui->subtitle_size,scale,ui->muted))return false;
    }
    if(l.detail.h>0) {
        const char *copy=v->owner==SV_BIRTH_BODY?b2_birth_card_copy(v,selected):b2_birth_description(v->owner,detail_title);
        bool modifiers=v->setup && selected>=0 &&
            ((v->owner==SV_BIRTH_CLASS && selected<v->setup->class_count) ||
             (v->owner==SV_BIRTH_RACE && selected<v->setup->race_count));
        float inset=ui->detail_inset,body_width=l.detail.w-2*inset;
        float title_width=0;
        if(!sv_login_shell_measure(r,detail_title,ui->stage_size,scale,true,&title_width))return false;
        float title_height=b2_wrap_count(detail_title,(unsigned)(body_width/(ui->stage_size*.61f)))*ui->stage_size*1.5f;
        static const char *labels[]={"Str","Int","Wis","Dex","Con","Cha"};
        const SvCreationModifierUi *m=&ui->modifier;
        float modifiers_width=SDL_arraysize(labels)*(m->width+m->gap)-m->gap;
        bool inline_mods=modifiers && title_width+inset+modifiers_width<=body_width+8;
        float header_height=inline_mods?m->height+2:title_height+(modifiers?m->height+6:0);
        bool reference_copy=modifiers || v->owner==SV_BIRTH_TRAIT || v->owner==SV_BIRTH_STATS;
        float body_size=reference_copy?16.5f:15;
        float content=header_height+40+b2_wrap_count(copy,(unsigned)(body_width/(body_size*.61f)))*body_size*1.5f;
        viewport->detail_max=content>l.detail.h?(unsigned)(content-l.detail.h):0;
        metrics->detail_max=viewport->detail_max;
        if(viewport->detail_scroll>viewport->detail_max)viewport->detail_scroll=viewport->detail_max;
        if(!b2_box(r,(SvLoginRect){l.detail.x,l.detail.y,l.detail.w,1},scale,ui->detail_rule,false) || !b2_clip(r,l.detail,scale))return false;
        float y=l.detail.y+inset-viewport->detail_scroll;
        ok=b2_birth_detail_title(r,detail_title,(SvLoginRect){l.detail.x+inset,y,body_width,title_height},scale,ui);
        if(ok && modifiers) {
            const int16_t *mods=v->owner==SV_BIRTH_CLASS?v->setup->classes[selected].adjustment:v->setup->races[selected].adjustment;
            float x=l.detail.x+inset+(inline_mods?title_width+inset:0),my=y+(inline_mods?1:title_height+4);
            for(unsigned i=0;ok && i<SDL_arraysize(labels);++i) {
                char number[16];SDL_snprintf(number,sizeof(number),"%+d",mods[i]);
                SvLoginRect badge={x+i*(m->width+m->gap),my,m->width,m->height};
                SvLoginRect value={badge.x+badge.w-m->value_width-5,badge.y+m->text_top,
                    m->value_width,m->text_size*1.5f};
                ok=(!m->paint.background.a || b2_box(r,badge,scale,m->paint.background,false)) &&
                    b2_box(r,badge,scale,m->paint.border,true) &&
                    b2_text(r,labels[i],badge.x+m->label_inset,badge.y+m->text_top,m->text_size,scale,m->paint.text) &&
                    b2_character_text(r,number,value,m->text_size,0,scale,
                        mods[i]<0?ui->stat_text.negative_adjustment:m->positive,false,false,true);
            }
        }
        if(ok)ok=b2_wrap(r,copy,(SvLoginRect){l.detail.x+inset,y+header_height+12,body_width,0},body_size,scale,
            reference_copy?ui->detail_body:ui->title);
        if(!SDL_SetRenderClipRect(r,NULL) || !ok)return false;
    }
    char keys[300];SDL_strlcpy(keys,waiting?"Waiting for server acknowledgement · Esc quit":
        v->owner==SV_BIRTH_STATS && v->stats_point_buy?"Up/Down select · +/- adjust · Enter/Esc confirm · Backspace back":
        (v->owner==SV_BIRTH_SEX || v->owner==SV_BIRTH_BODY || v->owner==SV_BIRTH_CLASS || v->owner==SV_BIRTH_RACE || v->owner==SV_BIRTH_TRAIT)?
        "Letter selects+advances · Arrows highlight · Enter · Backspace back":
        "Arrows select · Enter confirm · Backspace back",sizeof(keys));
    if(!waiting) {
        if(sv_birth_action_available(v,SV_BIRTH_RANDOM))SDL_strlcat(keys," · * random",sizeof(keys));
        if(sv_birth_action_available(v,SV_BIRTH_DNA))SDL_strlcat(keys," · # DNA",sizeof(keys));
        if(sv_birth_action_available(v,SV_BIRTH_AUTOMATIC_DNA))SDL_strlcat(keys," · % Auto",sizeof(keys));
        if(v->owner>=SV_BIRTH_CLASS && !(v->owner==SV_BIRTH_STATS && !v->stats_point_buy))SDL_strlcat(keys," · ? guide",sizeof(keys));
        SDL_strlcat(keys," · Ctrl+Q quit",sizeof(keys));
    }
    SvLoginRect key_box=footer.h>layout->footer_height?(SvLoginRect){footer.x+layout->inset-1,footer.y+8,footer.w-2*(layout->inset-1),18}:
        (SvLoginRect){l.back.x+l.back.w+16,l.back.y+9,l.confirm.x-l.back.x-l.back.w-26,18};
    if(!b2_character_text(r,keys,key_box,ui->hint_size,0,scale,ui->birth_hint,false,false,true) ||
       !b2_creation_action(r,l.back,"BACK",scale,viewport->focus==1,sv_birth_action_available(v,SV_BIRTH_BACK),false,input->ui))return false;
    if(waiting) {
        const SvLoginStateUi *states=&input->ui->login_shell.states;
        SvLoginRect card={l.heading.x,l.choices.y,l.choices.w,l.choices.h};
        return b2_state_frame(r,card,card,"Please wait",scale,false,states) &&
            b2_state_status(r,input->contact_status,b2_state_body(card,states),scale,false,states) &&
            b2_creation_action(r,l.confirm,"WAIT...",scale,false,false,true,input->ui);
    }
    ok=b2_creation_action(r,l.confirm,v->stats_confirmation_pending?"CONFIRM":v->owner==SV_BIRTH_MODE?"CREATE & ENTER":"CONTINUE",scale,viewport->focus==7,true,true,input->ui);
    if(!ok || !v->stats_confirmation_pending)return ok;
    return b2_creation_notice(r,l.panel,l.warning,"Unused attribute points",scale,ui) &&
        b2_wrap(r,intro,(SvLoginRect){l.warning.x+layout->notice_inset,l.warning.y+67,
            l.warning.w-2*layout->notice_inset,0},ui->note_size,scale,ui->notice_text) &&
        direct_action(r,l.warning_cancel,"Keep editing",scale,&ui->notice_back,viewport->focus==1,false) &&
        direct_action(r,l.warning_confirm,"Continue",scale,&ui->notice_continue,viewport->focus!=1,true);
}

static bool render_scene(SDL_Renderer *renderer, SvFont *font,
                        const SvEndpoint *endpoint, const SvEndpointView *input, SvEndpointRenderMetrics *metrics)
{
    const SvLoginStateUi *states=&input->ui->login_shell.states;
    /* C is whole-window and has priority over all shell D adapters. */
    if(!input->temporary_surface_text && !input->contact_failed && input->login_view && input->login_view->motd) {
        SvMotd motd=sv_motd_prepare(input->login_view->motd,input->login_view->motd_size);
        return sv_login_shell_motd(renderer,&motd,&input->ui->login_shell.motd);
    }
    if(input->temporary_surface_text && input->birth_view && input->birth_viewport) {
        if(!b2_birth(renderer,endpoint,input,metrics))return false;
        int w,h;if(!SDL_GetCurrentRenderOutputSize(renderer,&w,&h))return false;
        float scale=sv_login_ui_scale(SDL_GetRenderWindow(renderer));if(scale<=0)scale=1;
        const SvCharacterCreationUi *ui=&input->ui->character_creation;
        SvBirthLayout l=sv_birth_layout(&input->ui->login_shell,&ui->layout,w/scale,h/scale,input->birth_view->owner);
        SvLoginRect card=l.warning, action=l.warning_confirm;
        /* Grow the card if the shared typography needs more room above Return. */
        unsigned columns=(unsigned)((card.w-2*states->inset)/(states->body_size*.61f));
        unsigned lines=b2_wrap_count(input->temporary_surface_text,columns);
        float text_end=states->body_top+states->body_bottom+
            SDL_ceilf(states->body_size*1.25f)+(SDL_max(1u,lines)-1)*states->body_step;
        float extra=SDL_max(0.f,text_end-(action.y-card.y));
        card.y-=extra/2;
        card.h+=extra;
        action.y+=extra/2;
        SvLoginRect body=b2_state_body(card,states);
        body.h=action.y-states->body_bottom-body.y;
        return b2_state_frame(renderer,l.panel,card,"Guide",scale,false,states) &&
            b2_state_status(renderer,input->temporary_surface_text,body,scale,false,states) &&
            b2_state_action(renderer,action,"Return",scale,true,true,states);
    }
    if(!input->temporary_surface_text && !input->contact_failed && input->birth_view && input->birth_viewport)
        return b2_birth(renderer,endpoint,input,metrics);
    if(input->character_wait || (!input->temporary_surface_text && !input->contact_failed && input->login_view &&
       (input->login_view->overview || input->login_view->ordinary_name_entry)))
        return b2_characters(renderer,font,endpoint,input);
    if(!input->temporary_surface_text && !input->contact_failed &&
       (input->preparation_identity || (input->login_view && input->login_view->live_handoff))) {
        if(!sv_login_shell_render(renderer,endpoint,input))return false;
        int w,h;if(!SDL_GetCurrentRenderOutputSize(renderer,&w,&h))return false;
        float scale=sv_login_ui_scale(SDL_GetRenderWindow(renderer));if(scale<=0)scale=1;
        SvLoginLayout l=sv_login_layout(&input->ui->login_shell,w/scale,h/scale);
        SvLoginRect card=sv_login_state_card(states,l.panel);
        int inset=states->inset;
        return b2_state_frame(renderer,l.panel,card,input->preparation_identity?
                "Session preparation":SV_STUB_LIVE_HANDOFF_TITLE,scale,false,states) &&
            b2_wrap(renderer,input->preparation_identity?input->contact_status:SV_STUB_LIVE_HANDOFF_TEXT,
                (SvLoginRect){card.x+inset,card.y+states->body_top,card.w-2*inset,0},
                states->preparation_size,scale,states->preparation_text);
    }
    if (endpoint->phase == SV_ENDPOINT_LIST && !input->temporary_surface_text)
        return sv_login_shell_render(renderer, endpoint,input);
    if (!input->temporary_surface_text && endpoint->phase == SV_ENDPOINT_MANUAL)
        return direct_connection(renderer,font,endpoint,input);
    if (!input->temporary_surface_text && endpoint->phase == SV_ENDPOINT_SELECTED &&
        (input->credentials || input->contact_failed || !input->login_view ||
         (!input->login_view->overview && !input->login_view->birth && !input->login_view->motd)))
        return b2_forms(renderer,font,endpoint,input);
    if(!sv_login_shell_render(renderer,endpoint,input))return false;
    int width,height;
    if(!SDL_GetCurrentRenderOutputSize(renderer,&width,&height))return false;
    float scale=sv_login_ui_scale(SDL_GetRenderWindow(renderer));if(scale<=0)scale=1;
    SvLoginLayout l=sv_login_layout(&input->ui->login_shell,width/scale,height/scale);
    SvLoginRect card=sv_login_state_card(states,l.panel);
    return b2_state_frame(renderer,l.panel,card,input->temporary_surface_text?"Guide":"Please wait",scale,false,states) &&
        b2_state_status(renderer,input->temporary_surface_text?input->temporary_surface_text:input->contact_status,
            b2_state_body(card,states),scale,false,states);
}

static SvEndpointFrameObserver frame_observer;
static const char ui_notice_property[] = "sv.endpoint.ui-config-notice";

void sv_endpoint_note_builtin_ui(SDL_Renderer *renderer)
{
    SDL_SetNumberProperty(SDL_GetRendererProperties(renderer), ui_notice_property,
        (Sint64)SDL_GetTicks() + 7000);
}

static bool draw_ui_notice(SDL_Renderer *renderer,const SvLoginStateUi *ui)
{
    if (SDL_GetNumberProperty(SDL_GetRendererProperties(renderer), ui_notice_property, 0) <=
        (Sint64)SDL_GetTicks()) return true;
    int width, height;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) return false;
    float scale = sv_login_ui_scale(SDL_GetRenderWindow(renderer));
    if (scale <= 0) scale = 1;
    const char message[] = "Using built-in interface settings. See log.";
    float text_width;
    if (!sv_login_shell_measure(renderer,message,ui->notice_size,scale,false,&text_width)) return false;
    float w=text_width+2*ui->notice_inset;
    SvLoginRect box={(width/scale-w)/2,height/scale-ui->notice_bottom-ui->notice_height,w,ui->notice_height};
    return b2_box(renderer,box,scale,ui->notice.background,false) &&
        b2_box(renderer,box,scale,ui->notice.border,true) &&
        b2_text(renderer,message,box.x+ui->notice_inset,box.y+ui->notice_top,ui->notice_size,scale,ui->notice.text);
}

static bool draw_exit_button(SDL_Renderer *r,const SvLoginShellUi *shell)
{
    float scale=sv_login_ui_scale(SDL_GetRenderWindow(r));
    int width,height;
    if(scale<=0 || !SDL_GetCurrentRenderOutputSize(r,&width,&height))return false;
    const SvLoginExitUi *ui=&shell->exit_button;
    SvLoginRect box=sv_login_exit_button(shell,width/scale,height/scale);
    SDL_FRect bounds={box.x*scale,box.y*scale,box.w*scale,box.h*scale};
    bool hover=b2_hover(r,box,scale);
    SDL_Color ink;
    if(!sv_ui_control_draw(r,(SvUiControl){.bounds=bounds,.enabled=true},&ui->style,hover,false,&ink) ||
       !sv_login_shell_draw_exit_frame(r,bounds,hover))return false;
    box.x+=ui->text_inset;
    box.w-=ui->text_inset;
    return b2_center(r,"EXIT",box,box.y+(box.h-ui->text_size-2)/2,ui->text_size,scale,ink);
}

bool sv_endpoint_render(SDL_Renderer *renderer, SvFont *font,
                        const SvEndpoint *endpoint, const SvEndpointView *input, SvEndpointRenderMetrics *metrics)
{
    sv_cursor_begin(renderer);
    bool ok=render_scene(renderer,font,endpoint,input,metrics) && draw_ui_notice(renderer,&input->ui->login_shell.states);
    if(ok && input->show_exit)ok=draw_exit_button(renderer,&input->ui->login_shell);
    sv_cursor_wait(renderer,input->blocking_wait && !input->contact_failed && !input->temporary_surface_text);
    sv_cursor_end(renderer);
    return ok;
}

void sv_endpoint_observe_frames(SvEndpointFrameObserver observer)
{
    frame_observer = observer;
}

bool sv_endpoint_draw(SDL_Renderer *renderer, SvFont *font,
                      const SvEndpoint *endpoint, const SvEndpointView *input, SvEndpointRenderMetrics *metrics)
{
    if(!sv_endpoint_render(renderer,font,endpoint,input,metrics))return false;
    if(frame_observer.before_present &&
       (!input->credentials || !input->credentials->reveal) &&
       !frame_observer.before_present(frame_observer.context,renderer))return false;
    return SDL_RenderPresent(renderer);
}
