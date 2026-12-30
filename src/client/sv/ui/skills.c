#include "ui/skills.h"
#include "input/menu-key.h"
#include "ui/frame.h"
#include "ui/cursor.h"
#include "ui/hud.h"
#include <stdio.h>
#include <string.h>

enum { CLOSE=1,SEARCH,TRAIN,GOTO,COLLAPSE,EXPAND,FIELD,APPLY,CANCEL,PREVIOUS,NEXT,
       TREE,DETAIL,TOGGLE_UNAVAILABLE,USE,ROW=1000 };

static SDL_FRect inset(SDL_FRect b,float n)
{ return (SDL_FRect){b.x+n,b.y+n,SDL_max(0,b.w-2*n),SDL_max(0,b.h-2*n)}; }
static bool field_text_box(SvFont *font,SDL_FRect field,float size,float scale,float gap,SDL_FRect *out)
{
    int width=0,height=0;
    if(!sv_font_measure(font,"Mg",size,scale,&width,&height,false))return false;
    float line=SDL_min((float)height,SDL_max(1,field.h-2*scale));
    *out=(SDL_FRect){field.x+gap,field.y+(field.h-line)/2,SDL_max(0,field.w-2*gap),line};
    return true;
}
static SDL_FPoint pointer(SDL_Renderer *r)
{
    SDL_FPoint p={-1,-1};SDL_Window *w=SDL_GetRenderWindow(r);
    if(SDL_GetMouseFocus()==w){SDL_GetMouseState(&p.x,&p.y);float d=SDL_GetWindowPixelDensity(w);p.x*=d;p.y*=d;}
    return p;
}
static void control(SvNativeSkills *n,int id,SDL_FRect b,bool enabled)
{
    if(n->control_count<SDL_arraysize(n->controls))
        n->controls[n->control_count++]=(SvUiControl){id,b,enabled};
}
/* Card rows keep their fractional CSS spacing; snap the text bitmap only so
 * accelerated renderers do not filter the small labels a second time.
 * align: 0 left, 1 centre, 2 right. */
static bool surface_label(const SvNativeSkills *n,SDL_Renderer *r,SvFont *font,
    SDL_FRect b,const char *label,float size,float scale,SDL_Color ink,int align)
{
    if(n->surface!=SV_SKILLS_ABILITIES){
        if(align==2)return sv_ui_label_right(r,font,b,label,size,scale,ink);
        return sv_ui_label(r,font,b,label,size,scale,ink,align==1);
    }
    if(!label||!*label||b.w<=0||b.h<=0)return true;
    int width,height;if(!sv_font_measure(font,label,size,scale,&width,&height,false))return false;
    float w=SDL_min(b.w,(float)width),h=SDL_min(b.h,(float)height);
    b.x=SDL_roundf(b.x+(align==2?b.w-w:align==1?(b.w-w)/2:0));
    b.y=SDL_roundf(b.y+(b.h-h)/2);b.w=w;b.h=h;
    return sv_ui_label_top(r,font,b,label,size,scale,ink);
}
static bool button(SvNativeSkills *n,SDL_Renderer *r,SvFont *font,int id,SDL_FRect b,
    const char *label,bool enabled,const SvSkillsUiConfig *ui,float size)
{
    control(n,id,b,enabled);SDL_FPoint p=pointer(r);SDL_Color ink;
    return sv_ui_control_draw(r,(SvUiControl){id,b,enabled},&ui->button,
        SDL_PointInRectFloat(&p,&b),n->focus==id,&ink)&&
        surface_label(n,r,font,b,label,size,n->scale,ink,1);
}
/* Game strings keep their exact bytes in the model. Convert only this frame's
 * projection, stripping the legacy inline colour control from prose. */
static void visual(const char *source,char *out,size_t cap)
{
    size_t at=0;
    for(size_t i=0;source[i]&&at+3<cap;++i){
        unsigned char c=(unsigned char)source[i];
        if(c==255){if(source[i+1])++i;continue;}
        if(c=='\r')continue;
        if(c<32&&c!='\n')c=' ';
        if(c>=128){out[at++]=(char)(0xc0|(c>>6));out[at++]=(char)(0x80|(c&63));}
        else out[at++]=(char)c;
    }
    out[at]=0;
}
static void number(char *out,size_t size,int32_t value)
{
    int64_t v=value,absolute=v<0?-v:v;
    snprintf(out,size,"%s%02lld.%03lld",v<0?"-":"",(long long)(absolute/1000),
        (long long)(absolute%1000));
}
static int maximum(const SvSkill *skill)
{
    if(skill->flags&8)return 1000;if(skill->flags&16)return 10000;
    if(skill->flags&32)return 20000;if(skill->flags&64)return 25000;return SV_SKILL_MAX;
}
/* A presentation limit, never an optimistic change to the server's value. */
static int presentation_cap(const SvSkill *skill,const SvHud *hud)
{
    int cap=maximum(skill);
    if(sv_hud_has(hud,SV_HUD_EXPERIENCE))cap=SDL_min(cap,SDL_clamp(hud->experience.level+2,0,50)*1000);
    return cap;
}
static const char *status(const SvSkill *s,const SvHud *hud)
{
    if(s->flags&4)return "STRUCTURAL GROUP";
    if(s->flags&128)return "AUTOMATIC";
    if(!s->state_available)return "WAITING FOR SERVER";
    if(!s->value&&!s->mod)return "UNAVAILABLE";
    if(s->value>=presentation_cap(s,hud))return "LIMIT REACHED";
    return s->value?"TRAINED":"AVAILABLE / UNTRAINED";
}
static SDL_Color skill_ink(const SvSkill *s,const SvSkillsUiConfig *ui,const SvHud *hud)
{
    if(s->flags&4)return ui->muted;
    if(s->value>=presentation_cap(s,hud)||(s->flags&128))return ui->maxed;
    if(!s->value)return s->mod?ui->zero:ui->unavailable;return ui->text;
}
typedef struct {
    bool route[SV_SKILL_COUNT], trained[SV_SKILL_COUNT];
    int parent[SV_SKILL_COUNT], next[SV_SKILL_COUNT], last_trained[SV_SKILL_COUNT];
    int selected;
} SkillTreePaint;

/* Presentation-only paths are derived from the production projection. They do
 * not expand a branch, expose a hidden row, or change server skill values. */
static SkillTreePaint tree_paint(const SvSkills *skills,const SvSkillsView *v)
{
    SkillTreePaint paint={.selected=-1};
    int stack[SV_SKILL_COUNT];
    for(int id=1;id<SV_SKILL_COUNT;++id){
        const SvSkill *s=sv_skills_get(skills,id);
        if(!s||!s->metadata_available||s->value<=0)continue;
        for(int at=id,limit=0;at>0&&at<SV_SKILL_COUNT&&limit<SV_SKILL_COUNT;++limit){
            const SvSkill *ancestor=sv_skills_get(skills,at);if(!ancestor||!ancestor->metadata_available)break;
            paint.trained[at]=true;at=ancestor->father;
        }
    }
    for(int at=v->selected,limit=0;at>0&&at<SV_SKILL_COUNT&&limit<SV_SKILL_COUNT;++limit){
        const SvSkill *s=sv_skills_get(skills,at);if(!s||!s->metadata_available)break;
        paint.route[at]=true;at=s->father;
    }
    for(int i=0;i<v->row_count;++i){
        int depth=v->rows[i].depth;
        paint.parent[i]=depth?stack[depth-1]:-1;stack[depth]=i;
        paint.next[i]=-1;paint.last_trained[i]=-1;
        if(v->rows[i].id==v->selected)paint.selected=i;
        for(int j=i+1;j<v->row_count;++j)if(v->rows[j].depth<=depth){
            if(v->rows[j].depth==depth)paint.next[i]=j;break;
        }
    }
    for(int i=0;i<v->row_count;++i){
        int last=-1;
        for(int j=i+1;j<v->row_count&&v->rows[j].depth>v->rows[i].depth;++j)
            if(v->rows[j].depth==v->rows[i].depth+1&&paint.trained[v->rows[j].id])last=j;
        paint.last_trained[i]=last;
    }
    return paint;
}
static bool tree_line(SDL_Renderer *r,float x,float y,float w,float h,float scale,SDL_Color ink)
{ return sv_ui_fill(r,(SDL_FRect){x,y,SDL_max(w,scale),SDL_max(h,scale)},ink); }
static bool tree_connectors(SDL_Renderer *r,SvFont *font,const SvSkillsView *v,const SkillTreePaint *paint,
    int index,SDL_FRect row,const SvSkillsUiConfig *ui,float scale,bool children,bool expanded)
{
    int depth=v->rows[index].depth,id=v->rows[index].id;
    float step=ui->indent*scale,x=row.x+ui->inset*scale+depth*step+step/2,y=row.y+row.h/2;
    int branch=index;
    for(int parent=paint->parent[index];parent>=0;branch=parent,parent=paint->parent[parent]){
        bool continuing=paint->next[branch]>=0;
        bool route=paint->route[v->rows[parent].id]&&index<=paint->selected;
        int last=paint->last_trained[parent];
        bool trained=last>=0&&branch<=last;
        SDL_Color line=route?ui->tree_route:trained?ui->tree_trained:ui->tree_line;
        float gx=row.x+ui->inset*scale+v->rows[parent].depth*step+step/2;
        float height=continuing?row.h:row.h/2;
        if(!route&&trained&&branch==last&&continuing){
            if(!tree_line(r,gx,row.y,scale,row.h,scale,ui->tree_line)||
               !tree_line(r,gx,row.y,scale,row.h/2,scale,line))return false;
        }else if(!tree_line(r,gx,row.y,scale,height,scale,line))return false;
    }
    SDL_Color ink=paint->route[id]?ui->tree_route:paint->trained[id]?ui->tree_trained:ui->tree_line;
    if(depth&&!tree_line(r,x-step,y,step,scale,scale,ink))return false;
    if(expanded){
        SDL_Color child_ink=paint->last_trained[index]>=0?ui->tree_trained:ui->tree_line;
        if(!tree_line(r,x,y,scale,row.h/2,scale,child_ink))return false;
    }
    float size=(children?ui->node_size:ui->leaf_size)*scale;
    SDL_FRect node={x-size/2,y-size/2,size,size};
    if(children){
        const char *mark=expanded?(sv_font_is_pcf(font)?"-":"−"):"+";
        int width,height;
        if(!sv_font_measure(font,mark,ui->node_text_size,scale,&width,&height,false))return false;
        float w=SDL_min((float)width,node.w),h=SDL_min((float)height,node.h);
        /* Snap only the small glyph bitmap: fractional row layout otherwise
         * filters a one-pixel stroke twice in accelerated renderers. */
        SDL_FRect label={SDL_roundf(node.x+(node.w-w)/2),
            SDL_roundf(node.y+(node.h-h)/2+ui->node_text_offset_y*scale),w,h};
        if(!sv_ui_box(r,node,ui->leaf_background,ink)||
           !sv_ui_label_top(r,font,label,mark,ui->node_text_size,scale,ink))return false;
    }else{
        SDL_Color glow=paint->route[id]?ui->leaf_route_glow:paint->trained[id]?ui->leaf_trained_glow:(SDL_Color){0};
        if(!sv_ui_circle_draw(r,node,ui->leaf_outline*scale,ui->leaf_halo*scale,
            glow.a?ui->leaf_glow*scale:0,ink,ui->leaf_background,glow,paint->trained[id]))return false;
    }
    return true;
}
/* Wrap source prose without discarding its tail. The detail has its own scroll
 * owner, independent of tree selection and server skill identity. */
static int prose(SDL_Renderer *r,SvFont *font,SDL_FRect box,const char *source,
    int scroll,float scale,const SvSkillsUiConfig *ui,bool draw)
{
    char copy[2*SV_SKILL_TEXT+1];visual(source,copy,sizeof(copy));
    float y=box.y-scroll,step=ui->line_height*scale;size_t at=0;
    while(copy[at]){
        size_t end=at,last_space=at;int width=0,height=0;
        while(copy[end]&&copy[end]!='\n'){
            size_t next=end+1;while(((unsigned char)copy[next]&0xc0)==0x80)++next;
            char save=copy[next];copy[next]=0;
            bool ok=sv_font_measure(font,copy+at,ui->prose_size,scale,&width,&height,false);copy[next]=save;
            if(!ok)return -1;
            if(width>box.w&&end>at)break;
            if(copy[end]==' ')last_space=end;
            end=next;if(width>box.w)break;
        }
        if(copy[end]&&copy[end]!='\n'&&last_space>at)end=last_space;
        if(end==at)++end;
        char save=copy[end];copy[end]=0;
        if(draw&&y+step>box.y&&y<box.y+box.h&&
            !sv_ui_label_top(r,font,(SDL_FRect){box.x,y,box.w,step},copy+at,
                ui->prose_size,scale,ui->text)){copy[end]=save;return -1;}
        copy[end]=save;at=end;if(copy[at]=='\n'||copy[at]==' ')++at;y+=step;
    }
    return (int)SDL_ceilf(y-box.y+scroll);
}
static bool scroll_draw(SDL_Renderer *r,SDL_FRect track,SDL_FRect thumb,const SvSkillsUiConfig *ui)
{
    if(thumb.h<=0)return true;
    sv_cursor_interactive(r,thumb);
    return sv_ui_fill(r,track,ui->scroll_track)&&sv_ui_fill(r,thumb,ui->scroll_thumb);
}
static bool shortcuts(SvAppView view,SDL_Renderer *r,SvFont *f,
    const SvHudShortcutLayout *layout,bool suspended,const SvSkillsUiConfig *ui,
    const SvHudShortcutsUi *buttons)
{
    const SDL_FRect boxes[]={layout->skills,layout->abilities};
    const SvHudShortcut ids[]={SV_HUD_SHORTCUT_SKILLS,SV_HUD_SHORTCUT_ABILITIES};
    SDL_FPoint p=pointer(r);
    for(int i=0;i<2;++i){
        if(boxes[i].w<=0)continue;bool hover=!suspended&&SDL_PointInRectFloat(&p,&boxes[i]);
        if(!sv_hud_shortcut_draw(r,f,boxes[i],layout->scale,ids[i],hover,buttons))return false;
        if(hover&&!sv_hud_shortcut_tooltip(r,f,boxes[i],layout->scale,ids[i],&buttons->tooltip))return false;
        if(i==0&&sv_hud_has(&view.hud,SV_HUD_STUDY)&&view.hud.study){
            float s=layout->scale,b=ui->badge_size*s;
            if(!sv_ui_fill(r,(SDL_FRect){boxes[i].x+ui->gap*s,boxes[i].y+ui->gap*s,b,b},ui->green))return false;
        }
    }
    return true;
}
void sv_native_skills_invalidate(SvNativeSkills *n)
{ if(n){n->valid=false;n->drag=0;} }

static bool abilities_help_draw(SvNativeSkills *n,const SvSkillsView *v,SDL_Renderer *r,SvFont *font,
    SDL_FRect box,const SvSkillsUiConfig *ui)
{
    char notice[2*sizeof(v->hint)+1];visual(v->hint,notice,sizeof(notice));
    SvUiHelp help={.instruction="Choose an ability. Click a row or press its letter.",.notice=notice,
        .bindings={{"↑↓ / Num 8·2","Move"},{"Enter","Use"},{"Esc","Close"}},.count=3};
    if(v->prompt){
        help.instruction="Type an ability name or number.";
        help.bindings[0]=(SvUiHelpBinding){"Enter","Select"};help.bindings[1]=(SvUiHelpBinding){"Esc","Back"};help.count=2;
    }else if(!v->list_visible){
        help.instruction="List hidden. Press Space to show it.";
        help.bindings[0]=(SvUiHelpBinding){"Space","Show list"};help.bindings[1]=(SvUiHelpBinding){"Esc","Close"};help.count=2;
    }else if(v->ability_count>20)help.bindings[help.count++]=(SvUiHelpBinding){"−/+","Page"};
    n->help=box;return sv_ui_help_draw(r,font,box,n->scale,&ui->ability_help,&help);
}

bool sv_native_skills_draw(SvNativeSkills *n,SvApp *app,SvAppView view,SDL_Renderer *r,SvFont *f,SvFont *serif,SvFont *marks,
    const SvHudShortcutLayout *tray,float scale,bool suspended,const SvSkillsUiConfig *ui,
    const SvHudShortcutsUi *buttons)
{
    if(!shortcuts(view,r,f,tray,suspended,ui,buttons))return false;
    const SvSkillsView *v=sv_app_skills_view(app);
    n->valid=false;n->control_count=0;
    n->skills_shortcut=tray->skills;n->abilities_shortcut=tray->abilities;
    if(!v||v->surface==SV_SKILLS_CLOSED||!view.active){n->surface=SV_SKILLS_CLOSED;return true;}
    if(n->generation!=view.generation||n->surface!=v->surface){
        *n=(SvNativeSkills){.generation=view.generation,.surface=v->surface,.selected=-1,.focus=TREE};
    }
    n->skills_shortcut=tray->skills;n->abilities_shortcut=tray->abilities;
    bool tree=v->surface==SV_SKILLS_TREE;
    const SvAbilitiesUiConfig *ability=&ui->abilities;
    bool selection_changed=n->selected!=v->selected;
    if(selection_changed){
        n->detail_scroll=0;n->selected=v->selected;
        if(!tree&&n->focus>=ROW)n->focus=TREE;
    }
    if(n->page!=v->page){n->list_scroll=0;n->page=v->page;}
    if(n->prompt!=v->prompt){n->focus=v->prompt?FIELD:TREE;n->prompt=v->prompt;n->editor_first=0;}
    n->scale=scale;n->revision=v->revision;n->line_step=ui->line_height*scale;
    n->model_revision=sv_skills_revision(sv_app_skills(app));
    n->indent=ui->indent*scale;n->inset=ui->inset*scale;n->scroll_lines=ui->scroll_lines;
    int width,height;if(!SDL_GetCurrentRenderOutputSize(r,&width,&height))return false;
    float margin=ui->margin*scale,header=(tree?ui->header_height:ability->header_height+1)*scale,footer=ui->footer_height*scale;
    float prompt=tree?(v->prompt?ui->prompt_height*scale:0):(2*ability->prompt_inset+ability->prompt_field_height)*scale;
    float top_hint=tree?0:ui->ability_help.height*scale;
    if(!tree)footer=SDL_max(footer,prompt);
    float pages=!tree&&v->ability_count>20?ui->pages_height*scale:0;
    int ability_count=SDL_clamp(v->ability_count-v->page,0,20);
    float ability_content=(2*ability->list_inset+ability_count*ability->row_height+
        SDL_max(0,ability_count-1)*ability->row_gap)*scale;
    float w=SDL_min((tree?ui->width:ui->abilities_width)*scale,
        SDL_min(width-2*margin,tree?width*ui->width_ratio:(float)width));
    float h=SDL_min((tree?ui->height:ui->abilities_height)*scale,
        SDL_min(height-2*margin,height*(tree?ui->height_ratio:ability->height_ratio)));
    if(!tree)h=SDL_min(h,header+footer+scale+prompt+top_hint+pages+
        SDL_max(ability->minimum_body_height*scale,ability_content));
    if(w<=0||h<=header+footer)return true;
    n->panel=(SDL_FRect){(width-w)/2,(height-h)/2,w,h};
    SDL_FRect body={n->panel.x+scale,n->panel.y+header+top_hint+(tree?0:prompt),w-2*scale,h-header-footer-prompt-pages-top_hint-(tree?0:scale)};
    if(body.h<=0)return true;
    if(!sv_ui_fill(r,(SDL_FRect){0,0,width,height},ui->backdrop)||
       !sv_ui_dialog_frame(r,n->panel,scale,header,&ui->frame))return false;
    float close_w=ui->close_width*scale;
    SDL_FRect close={n->panel.x+w-close_w,n->panel.y,close_w,header};
    n->close=close;n->train=n->editor=(SDL_FRect){0};
    if(tree){
        if(!button(n,r,serif?serif:f,CLOSE,close,"×",!suspended,ui,ui->close_size))return false;
    }else{
        SDL_Color ink;SDL_FPoint p=pointer(r);control(n,CLOSE,close,!suspended);
        if(!sv_ui_control_draw(r,(SvUiControl){CLOSE,close,!suspended},&ability->close,
            SDL_PointInRectFloat(&p,&close),n->focus==CLOSE,&ink)||
           !sv_ui_fill(r,(SDL_FRect){close.x,close.y,scale,close.h},ui->divider)||
           !surface_label(n,r,serif?serif:f,close,"×",ui->close_size,scale,ink,1))return false;
    }
    SDL_FRect search={close.x-ui->toggle_width*scale,n->panel.y,ui->toggle_width*scale,header};
    if(tree){
        bool enabled=!suspended&&!v->prompt;SDL_Color ink;SDL_FPoint p=pointer(r);
        control(n,TOGGLE_UNAVAILABLE,search,enabled);
        const SvUiStyle *style=v->show_unavailable?&ui->train:&ui->button;
        if(!sv_ui_control_draw(r,(SvUiControl){TOGGLE_UNAVAILABLE,search,enabled},style,SDL_PointInRectFloat(&p,&search),n->focus==TOGGLE_UNAVAILABLE,&ink)||
           !sv_ui_label(r,f,search,v->show_unavailable?"HIDE UNAVAILABLE":"SHOW UNAVAILABLE",ui->small_size,scale,ink,true))return false;
    }
    SDL_FRect title={n->panel.x+ui->inset*scale,n->panel.y,
        SDL_max(0,search.x-n->panel.x-ui->inset*scale),header};
    char summary[160];
    if(tree){
        SDL_FRect points={search.x-ui->points_width*scale,title.y,ui->points_width*scale,header};
        SDL_FRect limit={points.x-ui->limit_width*scale,title.y,ui->limit_width*scale,header};
        title.w=SDL_max(0,limit.x-title.x-ui->gap*scale);
        char pts[32],cap[40];
        if(sv_skills_points_available(sv_app_skills(app)))snprintf(pts,sizeof(pts),"%d",sv_skills_points(sv_app_skills(app)));else snprintf(pts,sizeof(pts),"--");
        if(sv_hud_has(&view.hud,SV_HUD_EXPERIENCE))number(cap,sizeof(cap),SDL_clamp(view.hud.experience.level+2,0,50)*1000);else snprintf(cap,sizeof(cap),"--");
        const SDL_FRect cells[]={limit,points};const char *labels[]={"CURRENT LIMIT","SKILL POINTS"};const char *values[]={cap,pts};
        for(int i=0;i<2;++i){
            SDL_FRect cell=cells[i];int tw=0,th=0;
            if(!sv_font_measure(f,values[i],ui->title_size,scale,&tw,&th,false)||
               !sv_ui_fill(r,(SDL_FRect){cell.x,cell.y,scale,cell.h},ui->divider))return false;
            float end=cell.x+cell.w-ui->inset*scale;
            if(!sv_ui_label_right(r,f,(SDL_FRect){cell.x,cell.y,cell.w-ui->inset*scale,cell.h},values[i],ui->title_size,scale,ui->green)||
               !sv_ui_label(r,f,(SDL_FRect){cell.x+ui->inset*scale,cell.y,SDL_max(0,end-tw-cell.x-2*ui->inset*scale),cell.h},labels[i],ui->small_size,scale,ui->muted,false))return false;
        }
        snprintf(summary,sizeof(summary),"CHARACTER SKILLS");
        if(sv_hud_has(&view.hud,SV_HUD_STUDY)&&view.hud.study){
            SDL_FRect study={limit.x-ui->study_width*scale,title.y,ui->study_width*scale,header};
            title.w=SDL_max(0,study.x-title.x-ui->gap*scale);
            if(!sv_ui_label(r,f,study,"STUDY AVAILABLE",ui->small_size,scale,ui->green,true))return false;
        }
    }else{
        title.x=n->panel.x+(1+ability->header_inset)*scale;
        title.w=SDL_max(0,close.x-title.x-ui->points_width*scale);
        SDL_FRect count={title.x+title.w,title.y,SDL_max(0,close.x-title.x-title.w-ability->header_inset*scale),header};
        snprintf(summary,sizeof(summary),"%d AVAILABLE",v->ability_count);
        if(!surface_label(n,r,f,count,summary,ui->small_size,scale,ability->count,2))return false;
        snprintf(summary,sizeof(summary),"ABILITIES");
    }
    if(!surface_label(n,r,f,title,summary,ui->title_size,scale,ui->title,0))return false;
    SDL_FRect footer_box=tree?(SDL_FRect){body.x,n->panel.y+h-footer,body.w,footer}:
        (SDL_FRect){body.x,n->panel.y+header,body.w,top_hint};
    n->help=(SDL_FRect){0};
    if(!tree){if(!abilities_help_draw(n,v,r,f,footer_box,ui))return false;}
    else if(!surface_label(n,r,f,inset(footer_box,ui->gap*scale),v->hint[0]?v->hint:
        "2/8 move  6 train  Enter fold  # line  / search  c/o fold all  Esc close",ui->small_size,scale,
        v->hint[0]?ui->gold:ui->muted,0))return false;
    SDL_FPoint mouse=pointer(r);const SvSkills *skills=sv_app_skills(app);
    n->tree=(SDL_FRect){0};n->guide=(SDL_FRect){0};n->detail=(SDL_FRect){0};
    n->list_track=n->list_thumb=n->detail_track=n->detail_thumb=(SDL_FRect){0};
    if(tree){
        n->tree=(SDL_FRect){body.x,body.y,body.w*ui->tree_ratio,body.h};
        n->detail=(SDL_FRect){n->tree.x+n->tree.w,body.y,body.w-n->tree.w,body.h};
        if(!sv_ui_box(r,n->tree,ui->tree_background,ui->divider)||
           !sv_ui_box(r,n->detail,ui->background,ui->divider))return false;
        float row_h=ui->row_height*scale,table_head=ui->table_header_height*scale,top=ui->tree_top*scale;
        int visible=SDL_max(1,(int)((n->tree.h-table_head-top)/row_h));
        n->visible_rows=visible;
        control(n,TREE,(SDL_FRect){0},!suspended&&!v->prompt);
        SDL_FRect columns={n->tree.x+(1+ui->inset)*scale,n->tree.y,
            n->tree.w-(2+ui->scrollbar_width+2*ui->inset)*scale,table_head};
        float modw=ui->modifier_width*scale,valw=ui->value_width*scale;
        if(!sv_ui_label(r,f,(SDL_FRect){columns.x,columns.y,SDL_max(0,columns.w-valw-modw),columns.h},"SKILL",ui->small_size,scale,ui->gold,false)||
           !sv_ui_label_right(r,f,(SDL_FRect){columns.x+columns.w-valw-modw,columns.y,valw,columns.h},"CURRENT",ui->small_size,scale,ui->gold)||
           !sv_ui_label_right(r,f,(SDL_FRect){columns.x+columns.w-modw,columns.y,modw,columns.h},"INCREASE / POINT",ui->small_size,scale,ui->gold)||
           !tree_line(r,n->tree.x,n->tree.y+table_head,n->tree.w,scale,scale,ui->divider))return false;
        SkillTreePaint paint=tree_paint(skills,v);
        for(int i=v->top;i<v->row_count&&i<v->top+visible;++i){
            const SvSkill *skill=sv_skills_get(skills,v->rows[i].id);if(!skill)continue;
            SDL_FRect row={n->tree.x+scale,n->tree.y+table_head+top+row_h*(i-v->top),n->tree.w-2*scale-ui->scrollbar_width*scale,row_h};
            int id=ROW+v->rows[i].id;control(n,id,row,!suspended&&!v->prompt);
            SDL_Color ink;bool selected=v->selected==v->rows[i].id,hover=SDL_PointInRectFloat(&mouse,&row);
            const SvUiStyle *style=selected?&ui->selected:&ui->row;
            const SvUiPaint *row_paint=sv_ui_control_paint(style,!suspended&&!v->prompt,hover,n->focus==id);
            if(selected){
                if(!sv_ui_gradient_horizontal(r,row,row_paint->background,ui->selected_end))return false;
            }else{
                SDL_Color background=paint.route[v->rows[i].id]?ui->route_background:
                    paint.trained[v->rows[i].id]?ui->trained_background:row_paint->background;
                if(!sv_ui_gradient_horizontal(r,row,background,(SDL_Color){0}))return false;
            }
            if(n->focus==id&&!sv_ui_outline(r,row,row_paint->border))return false;
            if(!suspended&&!v->prompt)sv_cursor_interactive(r,row);
            ink=selected?ui->green:skill_ink(skill,ui,&view.hud);
            if(!selected&&!hover&&!paint.route[v->rows[i].id]&&!paint.trained[v->rows[i].id]){
                ink.r=(Uint8)(ink.r*ui->unrelated_opacity);ink.g=(Uint8)(ink.g*ui->unrelated_opacity);ink.b=(Uint8)(ink.b*ui->unrelated_opacity);
            }
            float indent=ui->inset*scale+v->rows[i].depth*ui->indent*scale;
            bool children=false;for(int j=1;j<SV_SKILL_COUNT;++j){const SvSkill *child=sv_skills_get(skills,j);if(child&&child->metadata_available&&!(child->flags&1)&&child->father==v->rows[i].id){children=true;break;}}
            bool expanded=i+1<v->row_count&&v->rows[i+1].depth>v->rows[i].depth;
            char safe[2*SV_SKILL_TEXT+1],val[40],mod[40];visual(skill->name,safe,sizeof(safe));
            number(val,sizeof(val),skill->value);
            int64_t increase=skill->mod,absolute=increase<0?-increase:increase;
            snprintf(mod,sizeof(mod),"[%c%lld.%03lld]",increase<0?'-':'+',
                (long long)(absolute/1000),(long long)(absolute%1000));
            float name_w=SDL_max(0,row.w-indent-valw-modw);
            float marker=SDL_min(name_w,(ui->indent+ui->gap)*scale);
            SDL_Rect old_clip;bool clipped=SDL_RenderClipEnabled(r);
            if(!SDL_GetRenderClipRect(r,&old_clip))return false;
            SDL_Rect name_clip={(int)SDL_ceilf(row.x),(int)SDL_floorf(row.y),
                SDL_max(0,(int)SDL_floorf(row.w-ui->inset*scale-valw-modw)),(int)SDL_ceilf(row.h)};
            if(clipped){SDL_Rect intersection;if(SDL_GetRectIntersection(&old_clip,&name_clip,&intersection))name_clip=intersection;else name_clip=(SDL_Rect){0};}
            if(!SDL_SetRenderClipRect(r,&name_clip))return false;
            bool connectors=tree_connectors(r,marks?marks:f,v,&paint,i,row,ui,scale,children,expanded);
            if(!SDL_SetRenderClipRect(r,clipped?&old_clip:NULL)||!connectors||
               !sv_ui_label(r,f,(SDL_FRect){row.x+indent+marker,row.y,name_w-marker,row.h},safe,ui->text_size,scale,ink,false))return false;
            if(!(skill->flags&4)&&(!sv_ui_label_right(r,f,(SDL_FRect){row.x+row.w-ui->inset*scale-valw-modw,row.y,valw,row.h},val,ui->text_size,scale,ink)||
                !sv_ui_label_right(r,f,(SDL_FRect){row.x+row.w-ui->inset*scale-modw,row.y,modw,row.h},skill->mod?mod:"",ui->text_size,scale,ink)))return false;
        }
        n->list_track=(SDL_FRect){n->tree.x+n->tree.w-ui->scrollbar_width*scale,n->tree.y+table_head,ui->scrollbar_width*scale,n->tree.h-table_head};
        n->list_max=SDL_max(0,v->row_count-visible);
        n->list_thumb=sv_ui_scroll_thumb(n->list_track,v->top,v->row_count,visible,ui->scrollbar_minimum*scale);
        if(!scroll_draw(r,n->list_track,n->list_thumb,ui))return false;
        const SvSkill *skill=sv_skills_get(skills,v->selected);
        if(skill){
            float pad=ui->detail_inset*scale,head=ui->detail_heading_height*scale;
            float step=ui->line_height*scale,gap=ui->mechanics_gap*scale,grid_pad=ui->mechanics_padding*scale;
            SDL_FRect detail=inset(n->detail,pad);char name[2*SV_SKILL_TEXT+1];visual(skill->name,name,sizeof(name));
            for(size_t j=0;name[j];++j)if(name[j]>='a'&&name[j]<='z')name[j]-='a'-'A';
            SvFont *prose_font=serif?serif:f;int nw=0,nh=0;
            if(!sv_font_measure(prose_font,name,ui->detail_title_size,scale,&nw,&nh,false)||
               !sv_ui_label(r,prose_font,(SDL_FRect){detail.x,detail.y,detail.w,step},name,ui->detail_title_size,scale,ui->title,false)||
               !sv_ui_fill(r,(SDL_FRect){detail.x+SDL_min(detail.w,nw+ui->inset*scale),detail.y+step/2,SDL_max(0,detail.w-nw-ui->inset*scale),scale},ui->divider)||
               !sv_ui_label(r,f,(SDL_FRect){detail.x,detail.y+step+ui->gap*scale,detail.w,step},status(skill,&view.hud),ui->small_size,scale,ui->muted,false))return false;
            const char *reason=NULL;
            if(!skill->state_available||!sv_skills_points_available(skills))reason="Waiting for server";
            else if(skill->flags&4)reason="Structural group";
            else if(skill->flags&128)reason="Automatic skill";
            else if(sv_skills_points(skills)<=0)reason="No skill points available";
            else if(skill->mod<=0)reason="This skill cannot be trained";
            else if(skill->value>=maximum(skill))reason="Maximum value reached";
            else if(sv_hud_has(&view.hud,SV_HUD_EXPERIENCE)&&skill->value/1000>=view.hud.experience.level+2)reason="Current level limit reached";
            int grid_rows=1+(skill->mod!=0)+(maximum(skill)!=SV_SKILL_MAX);
            float grid_h=2*grid_pad+grid_rows*step;
            float reason_h=reason?ui->reason_height*scale+ui->gap*scale:0;
            float mechanics=ui->progress_height*scale+gap+grid_h+gap+ui->train_height*scale+reason_h;
            float y=detail.y+detail.h-mechanics;
            float guide_label=detail.y+head;
            n->guide=(SDL_FRect){detail.x,guide_label+step+ui->gap*scale,detail.w-ui->scrollbar_width*scale,
                SDL_max(step,y-gap-guide_label-step-ui->gap*scale)};
            if(!sv_ui_fill(r,(SDL_FRect){detail.x,guide_label,detail.w,scale},ui->divider)||
               !sv_ui_label(r,f,(SDL_FRect){detail.x,guide_label+ui->gap*scale,detail.w,step},"GUIDE",ui->small_size,scale,ui->gold,false))return false;
            int content=prose(r,prose_font,n->guide,skill->desc,0,scale,ui,false);if(content<0)return false;
            n->detail_max=SDL_max(0,content-(int)n->guide.h);n->detail_scroll=sv_ui_scroll_set(n->detail_scroll,n->detail_max);
            SDL_Rect clip={(int)n->guide.x,(int)n->guide.y,(int)n->guide.w,(int)n->guide.h};
            if(!SDL_SetRenderClipRect(r,&clip)||prose(r,prose_font,n->guide,skill->desc,n->detail_scroll,scale,ui,true)<0||!SDL_SetRenderClipRect(r,NULL))return false;
            control(n,DETAIL,n->guide,!suspended&&!v->prompt);
            n->detail_track=(SDL_FRect){n->guide.x+n->guide.w,n->guide.y,ui->scrollbar_width*scale,n->guide.h};
            n->detail_thumb=sv_ui_scroll_thumb(n->detail_track,n->detail_scroll,content,(int)n->guide.h,ui->scrollbar_minimum*scale);
            if(!scroll_draw(r,n->detail_track,n->detail_thumb,ui)||
               !sv_ui_fill(r,(SDL_FRect){detail.x,n->guide.y+n->guide.h,detail.w,scale},ui->divider))return false;
            SDL_FRect progress={detail.x,y,detail.w,ui->progress_height*scale};
            if(!sv_ui_box(r,progress,ui->progress_background,ui->button.normal.border))return false;
            SDL_FRect fill=inset(progress,scale);fill.w*=SDL_clamp((float)skill->value/SDL_max(1,presentation_cap(skill,&view.hud)),0.f,1.f);
            if(fill.w>0&&!sv_ui_fill(r,fill,skill->value>=presentation_cap(skill,&view.hud)?ui->maxed:ui->progress_fill))return false;
            y+=progress.h+gap;
            SDL_FRect grid={detail.x,y,detail.w,grid_h};
            if(!sv_ui_fill(r,(SDL_FRect){grid.x,grid.y,grid.w,scale},ui->divider)||
               !sv_ui_fill(r,(SDL_FRect){grid.x,grid.y+grid.h,grid.w,scale},ui->divider))return false;
            char val[40],mod[40],max[40];
            number(val,sizeof(val),skill->value);number(max,sizeof(max),maximum(skill));
            char raw[32];number(raw,sizeof(raw),skill->mod);snprintf(mod,sizeof(mod),"[%s]",raw);
            const char *labels[]={"Current value","Increase by skill point","Maximum value"};
            const char *values[]={val,mod,max};int row=0;
            for(int j=0;j<3;++j){
                if((j==1&&!skill->mod)||(j==2&&maximum(skill)==SV_SKILL_MAX))continue;
                SDL_FRect line={grid.x+grid_pad,grid.y+grid_pad+row++*step,SDL_max(0,grid.w-2*grid_pad),step};
                if(!sv_ui_label(r,f,line,labels[j],ui->text_size,scale,ui->muted,false)||
                   !sv_ui_label_right(r,f,line,values[j],ui->text_size,scale,ui->text))return false;
            }
            SDL_FRect train={detail.x,grid.y+grid.h+gap,SDL_min(detail.w,ui->train_width*scale),ui->train_height*scale};
            n->train=train;bool enabled=!suspended&&!v->prompt&&!reason;
            control(n,TRAIN,train,enabled);SDL_FPoint pointer_pos=pointer(r);SDL_Color ink;
            bool hover=SDL_PointInRectFloat(&pointer_pos,&train);
            if(!sv_ui_control_draw(r,(SvUiControl){TRAIN,train,enabled},&ui->train,hover,n->focus==TRAIN,&ink))return false;
            if(enabled&&!hover&&n->focus!=TRAIN&&!sv_ui_gradient_vertical(r,inset(train,scale),ui->train.normal.background,ui->train_bottom))return false;
            if(!sv_ui_label(r,f,train,sv_font_is_pcf(f)?"TRAIN / 6":"TRAIN · 6",ui->small_size,scale,ink,true))return false;
            if(reason&&!sv_ui_label(r,f,(SDL_FRect){detail.x,train.y+train.h+ui->gap*scale,detail.w,ui->reason_height*scale},reason,ui->small_size,scale,ui->reason,false))return false;
        }else if(!sv_ui_label(r,f,inset(n->detail,ui->detail_inset*scale),"Waiting for skill definitions",ui->text_size,scale,ui->muted,true))return false;
    }else{
        n->tree=body;float row_h=ability->row_height*scale,gap=ability->row_gap*scale;
        int start=v->page,count=ability_count;
        int content=(int)SDL_ceilf(ability_content);
        if(selection_changed)for(int i=0;i<count;++i)if(v->ability_ids[start+i]==v->selected){
            float top=ability->list_inset*scale+i*(row_h+gap),bottom=top+row_h;
            if(top<n->list_scroll)n->list_scroll=(int)SDL_floorf(top);
            else if(bottom>n->list_scroll+body.h)n->list_scroll=(int)SDL_ceilf(bottom-body.h);
            break;
        }
        n->list_max=SDL_max(0,content-(int)SDL_ceilf(body.h));n->list_scroll=sv_ui_scroll_set(n->list_scroll,n->list_max);
        control(n,TREE,(SDL_FRect){0},!suspended&&!v->prompt);
        if(v->list_visible){
            SDL_Rect clip={(int)body.x,(int)body.y,(int)body.w,(int)body.h};if(!SDL_SetRenderClipRect(r,&clip))return false;
            for(int i=0;i<count;++i){
                int id=v->ability_ids[start+i];const SvSkill *skill=sv_skills_get(skills,id);
                const char *local=sv_skills_local_ability_name(id);if(!skill&&!local)continue;
                SDL_FRect row={body.x+ability->list_inset*scale,body.y+ability->list_inset*scale+i*(row_h+gap)-n->list_scroll,
                    body.w-2*ability->list_inset*scale-(n->list_max?ui->scrollbar_width*scale:0),row_h};
                if(row.y+row.h<=body.y||row.y>=body.y+body.h)continue;
                SDL_FRect hit=row;hit.y=SDL_max(hit.y,body.y);hit.h=SDL_min(row.y+row.h,body.y+body.h)-hit.y;
                control(n,ROW+id,hit,!suspended&&!v->prompt);SDL_Color ink;
                bool selected=v->selected==id,hover=SDL_PointInRectFloat(&mouse,&hit);
                const SvUiStyle *style=selected?&ability->selected:&ability->row;
                if(!sv_ui_control_draw(r,(SvUiControl){ROW+id,row,!suspended},style,
                    hover,n->focus==ROW+id,&ink))return false;
                SDL_FRect fill=inset(row,scale);
                if(!sv_ui_gradient_horizontal(r,fill,selected?ability->selected_left:ability->row_tint,
                    selected?ability->selected_right:(SDL_Color){0})||
                   !sv_ui_outline(r,fill,selected?ability->selected_inner:ability->inner_border))return false;
                char label[2*SV_SKILL_TEXT+1],key[4]={(char)('a'+i),')',0};
                visual(local?local:skill->action_desc,label,sizeof(label));
                float text_x=row.x+(1+ability->row_inset+ui->key_width+ability->column_gap)*scale;
                float text_y=row.y+(row.h-ability->name_line_height*scale)/2;
                float text_w=SDL_max(0,row.x+row.w-(1+ability->row_inset)*scale-text_x);
                if(!surface_label(n,r,f,(SDL_FRect){row.x+(1+ability->row_inset)*scale,text_y,
                        ui->key_width*scale,ability->name_line_height*scale},key,ui->text_size,scale,ui->gold,0)||
                   !surface_label(n,r,f,(SDL_FRect){text_x,text_y,text_w,ability->name_line_height*scale},label,ui->text_size,scale,ink,0))return false;
            }
            if(!SDL_SetRenderClipRect(r,NULL))return false;
        }else if(!sv_ui_label(r,f,inset(body,ui->inset*scale),"List hidden / press Space to show",ui->text_size,scale,ui->muted,true))return false;
        n->list_track=(SDL_FRect){body.x+body.w-ui->scrollbar_width*scale,body.y,ui->scrollbar_width*scale,body.h};
        n->list_thumb=sv_ui_scroll_thumb(n->list_track,n->list_scroll,content,(int)SDL_ceilf(body.h),ui->scrollbar_minimum*scale);
        if(v->list_visible&&!scroll_draw(r,n->list_track,n->list_thumb,ui))return false;
        if(pages>0){
            SDL_FRect band={body.x,body.y+body.h,body.w,pages},prev={band.x,band.y,pages,pages},next={band.x+band.w-pages,band.y,pages,pages};
            char page[48];snprintf(page,sizeof(page),"PAGE %d / %d",v->page/20+1,SDL_max(1,(v->ability_count+19)/20));
            if(!sv_ui_fill(r,(SDL_FRect){band.x,band.y,band.w,scale},ui->divider)||
               !button(n,r,f,PREVIOUS,prev,"-",!suspended&&!v->prompt&&v->page>0,ui,ui->text_size)||
               !button(n,r,f,NEXT,next,"+",!suspended&&!v->prompt&&v->page+20<v->ability_count,ui,ui->text_size)||
               !surface_label(n,r,f,(SDL_FRect){prev.x+prev.w,band.y,band.w-2*pages,pages},page,ui->small_size,scale,ui->muted,1))return false;
        }
    }
    if(!tree){
        float pad=ability->prompt_inset*scale,bw=ui->study_width*scale,bh=ability->prompt_field_height*scale;
        SDL_FRect bar={body.x,n->panel.y+h-footer-scale,body.w,footer};
        SDL_FRect use={bar.x+bar.w-pad-bw,bar.y+pad,bw,bh};
        if(!sv_ui_box(r,bar,ability->footer_background,ui->divider)||
           (!v->prompt&&!button(n,r,f,USE,use,"USE / Enter",!suspended&&v->ability_count>0,ui,ui->small_size)))return false;
        if(!v->prompt){
            SDL_FRect band={body.x,n->panel.y+header+top_hint,body.w,prompt};
            n->editor=(SDL_FRect){band.x+pad,band.y+pad,band.w-2*pad,bh};SDL_Color ink;
            control(n,SEARCH,n->editor,!suspended);if(!suspended)sv_cursor_text(r,n->editor);
            SDL_FPoint mouse=pointer(r);SDL_FRect text_box;
            if(!field_text_box(f,n->editor,ui->text_size,scale,ui->gap*scale,&text_box))return false;
            if(!sv_ui_control_draw(r,(SvUiControl){SEARCH,n->editor,!suspended},&ui->field,
                SDL_PointInRectFloat(&mouse,&n->editor),n->focus==SEARCH,&ink)||
               !sv_ui_help_search_label(r,f,text_box,"Find an ability by name or number…",scale,&ui->ability_help))return false;
        }
    }
    if(v->prompt){
        SDL_FRect band=tree?(SDL_FRect){body.x,body.y+body.h+pages,body.w,prompt}:
            (SDL_FRect){body.x,n->panel.y+header+top_hint,body.w,prompt};float pad=ui->inset*scale;
        float bw=ui->study_width*scale;
        SDL_FRect cancel={band.x+band.w-pad-bw,band.y+pad,bw,band.h-2*pad};
        SDL_FRect apply={cancel.x-ui->gap*scale-bw,cancel.y,bw,cancel.h};
        SDL_FRect field={band.x+pad,cancel.y,SDL_max(1,apply.x-band.x-2*pad),cancel.h};
        if(!tree){
            pad=ability->prompt_inset*scale;float bh=ability->prompt_field_height*scale;
            float y=n->panel.y+h-footer-scale+pad;
            apply=(SDL_FRect){band.x+band.w-pad-bw,y,bw,bh};
            cancel=(SDL_FRect){apply.x-bw-ui->gap*scale,y,bw,bh};
            field=(SDL_FRect){band.x+pad,band.y+pad,band.w-2*pad,bh};
        }
        n->editor=field;SDL_FRect text_box;
        if(!field_text_box(f,field,ui->text_size,scale,ui->gap*scale,&text_box))return false;
        SDL_Color ink;control(n,FIELD,field,!suspended);
        if(!sv_ui_control_draw(r,(SvUiControl){FIELD,field,!suspended},&ui->field,false,n->focus==FIELD,&ink))return false;
        size_t cursor=SDL_min(v->cursor,strlen(v->text));
        if(n->editor_first>cursor)n->editor_first=cursor;
        char prefix[164],raw[81];int cw=0,ch=0;
        for(;;){
            size_t length=cursor-n->editor_first;memcpy(raw,v->text+n->editor_first,length);raw[length]=0;
            visual(raw,prefix,sizeof(prefix));
            if(!*prefix)cw=0;
            else if(!sv_font_measure(f,prefix,ui->text_size,scale,&cw,&ch,false))return false;
            if(cw<text_box.w-SDL_max(1,scale)||n->editor_first==cursor)break;
            ++n->editor_first;
        }
        char text[164];visual(v->text+n->editor_first,text,sizeof(text));
        if(!surface_label(n,r,f,text_box,text,ui->text_size,scale,ink,0)||
           !button(n,r,f,tree?APPLY:USE,apply,!tree?"SELECT / Enter":v->prompt==SV_SKILLS_PROMPT_LINE?"GO":"APPLY",!suspended,ui,ui->small_size)||
           !button(n,r,f,CANCEL,cancel,"CANCEL",!suspended,ui,ui->small_size))return false;
        if(!suspended){sv_cursor_text(r,field);if(n->focus==FIELD){
            float caret_w=SDL_max(1,scale),x=SDL_min(text_box.x+text_box.w-caret_w,text_box.x+cw);
            if(!sv_ui_fill(r,(SDL_FRect){x,text_box.y,caret_w,text_box.h},ui->gold))return false;
        }}
    }
    n->valid=!suspended;return true;
}

static SvResult activate(SvNativeSkills *n,SvApp *app,SvAppView view,int id)
{
    if(id>=ROW){
        int skill=id-ROW;
        return n->surface==SV_SKILLS_ABILITIES?sv_app_skills_choose(app,view.generation,skill):
            sv_app_skills_pick(app,view.generation,skill);
    }
    switch(id){
    case CLOSE:return sv_app_skills_key(app,view.generation,27);
    case SEARCH:
        if(view.skills.prompt!=SV_SKILLS_PROMPT_NONE){n->focus=FIELD;return SV_OK;}
        return sv_app_skills_prompt(app,view.generation,n->surface==SV_SKILLS_TREE?SV_SKILLS_PROMPT_SEARCH:SV_SKILLS_PROMPT_ABILITY);
    case USE:return view.skills.prompt!=SV_SKILLS_PROMPT_NONE?
        sv_app_skills_edit(app,view.generation,SV_EDIT_ACCEPT):sv_app_skills_choose(app,view.generation,view.skills.selected);
    case TOGGLE_UNAVAILABLE:return sv_app_skills_toggle_unavailable(app,view.generation);
    case TRAIN:return sv_app_skills_raise(app,view.generation);
    case PREVIOUS:return sv_app_skills_key(app,view.generation,'-');
    case NEXT:return sv_app_skills_key(app,view.generation,'+');
    case APPLY:return sv_app_skills_edit(app,view.generation,SV_EDIT_ACCEPT);
    case CANCEL:return sv_app_skills_edit(app,view.generation,SV_EDIT_CANCEL);
    default:return SV_WAITING;
    }
}
bool sv_native_skills_event(SvNativeSkills *n,SvApp *app,SvAppView view,SDL_Renderer *r,
    const SDL_Event *event,bool suspended)
{
    const SvSkillsView *v=sv_app_skills_view(app);
    if(!v||v->surface==SV_SKILLS_CLOSED||suspended)return false;
    bool pointer_event=event->type==SDL_EVENT_MOUSE_MOTION||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||
        event->type==SDL_EVENT_MOUSE_BUTTON_UP||event->type==SDL_EVENT_MOUSE_WHEEL;
    if(!n->valid||n->generation!=view.generation)return pointer_event;
    /* A server update or earlier input can replace the rows under this frame.
     * Wait for its presentation before accepting any old pointer hit. */
    if((pointer_event||event->type==SDL_EVENT_KEY_DOWN)&&
       (n->revision!=v->revision||n->model_revision!=sv_skills_revision(sv_app_skills(app)))){
        n->drag=0;return pointer_event;
    }
    if(event->type==SDL_EVENT_KEY_DOWN&&event->key.key==SDLK_TAB){
        n->focus=sv_ui_control_step(n->controls,n->control_count,n->focus,(event->key.mod&SDL_KMOD_SHIFT)!=0);return true;
    }
    if(event->type==SDL_EVENT_KEY_DOWN&&(event->key.key==SDLK_RETURN||event->key.key==SDLK_KP_ENTER)&&
       n->focus!=TREE&&n->focus!=DETAIL&&n->focus!=FIELD){
        if(!event->key.repeat&&sv_ui_control_enabled(n->controls,n->control_count,n->focus))
            (void)activate(n,app,view,n->focus);
        return true;
    }
    if(event->type==SDL_EVENT_KEY_DOWN&&n->focus==DETAIL){
        int delta=0;
        switch(sv_menu_key(event->key.key)){case SDLK_DOWN:delta=(int)n->line_step;break;case SDLK_UP:delta=-(int)n->line_step;break;
        case SDLK_PAGEDOWN:delta=(int)n->guide.h;break;case SDLK_PAGEUP:delta=-(int)n->guide.h;break;
        case SDLK_HOME:n->detail_scroll=0;return true;case SDLK_END:n->detail_scroll=n->detail_max;return true;default:break;}
        if(delta){n->detail_scroll=sv_ui_scroll_set(n->detail_scroll+delta,n->detail_max);return true;}
    }
    if(!pointer_event)return false;
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(r));
    SDL_FPoint p={0};
    if(event->type==SDL_EVENT_MOUSE_WHEEL)p=(SDL_FPoint){event->wheel.mouse_x*density,event->wheel.mouse_y*density};
    else if(event->type==SDL_EVENT_MOUSE_MOTION)p=(SDL_FPoint){event->motion.x*density,event->motion.y*density};
    else p=(SDL_FPoint){event->button.x*density,event->button.y*density};
    if(event->type==SDL_EVENT_MOUSE_WHEEL){
        float direction=event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1:1;
        if(SDL_PointInRectFloat(&p,&n->detail))n->detail_scroll=sv_ui_scroll_set(n->detail_scroll-(int)(event->wheel.y*direction*n->scroll_lines*n->line_step),n->detail_max);
        else if(n->surface==SV_SKILLS_TREE)(void)sv_app_skills_scroll(app,view.generation,-(int)(event->wheel.y*direction*n->scroll_lines));
        else n->list_scroll=sv_ui_scroll_set(n->list_scroll-(int)(event->wheel.y*direction*n->scroll_lines*n->line_step),n->list_max);
        return true;
    }
    if(event->type==SDL_EVENT_MOUSE_BUTTON_UP){n->drag=0;return true;}
    if(event->type==SDL_EVENT_MOUSE_MOTION){
        if(n->drag==DETAIL)n->detail_scroll=sv_ui_scroll_drag(n->detail_track,n->detail_thumb,p.y,n->grab,n->detail_max);
        else if(n->drag==TREE){
            int next=sv_ui_scroll_drag(n->list_track,n->list_thumb,p.y,n->grab,n->list_max);
            if(n->surface==SV_SKILLS_TREE)(void)sv_app_skills_scroll(app,view.generation,next-v->top);
            else n->list_scroll=next;
        }
        return true;
    }
    if(event->button.button!=SDL_BUTTON_LEFT)return true;
    if(SDL_PointInRectFloat(&p,&n->detail_thumb)){n->drag=DETAIL;n->grab=p.y-n->detail_thumb.y;return true;}
    if(SDL_PointInRectFloat(&p,&n->list_thumb)){n->drag=TREE;n->grab=p.y-n->list_thumb.y;return true;}
    const SvUiControl *c=sv_ui_control_at(n->controls,n->control_count,p);
    if(c){
        n->focus=c->id;
        if(c->id==DETAIL||c->id==FIELD)return true;
        if(c->id>=ROW&&n->surface==SV_SKILLS_TREE){
            (void)sv_app_skills_pick(app,view.generation,c->id-ROW);
            const SvSkill *skill=sv_skills_get(sv_app_skills(app),c->id-ROW);
            int depth=0;for(int i=0;i<v->row_count;++i)if(v->rows[i].id==c->id-ROW){depth=v->rows[i].depth;break;}
            float fold_x=n->tree.x+depth*n->indent+n->inset+n->indent;
            if(skill&&(p.x<fold_x||event->button.clicks>1))(void)sv_app_skills_toggle(app,view.generation);
            n->focus=TREE;return true;
        }
        (void)activate(n,app,view,c->id);return true;
    }
    if(!SDL_PointInRectFloat(&p,&n->panel))(void)sv_app_skills_key(app,view.generation,27);
    return true;
}
