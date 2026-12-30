#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "ui/spells.h"
#include "ui/frame.h"
#include "ui/cursor.h"
#include "ui/item-lists.h"
#include "input/menu-key.h"
#include "session/map-effects.h"
#include <stdio.h>
#include <string.h>

enum { LIST=1, DETAIL, CLOSE, USE, DESCRIBE, BACK, YES, NO, FIELD, NAME, LIMIT, BOOKS, RUNE_BACK=30, ROW=100, BOOK_ROW=300 };
static SDL_FRect inset(SDL_FRect b,float p)
{ return (SDL_FRect){b.x+p,b.y+p,SDL_max(0,b.w-2*p),SDL_max(0,b.h-2*p)}; }
static bool field_text_box(SvFont *font,SDL_FRect field,float size,float scale,float gap,SDL_FRect *out)
{
    int width=0,height=0;
    if(!sv_font_measure(font,"Mg",size,scale,&width,&height,false))return false;
    float line=SDL_min((float)height,SDL_max(1,field.h-2*scale));
    *out=(SDL_FRect){field.x+gap,field.y+(field.h-line)/2,SDL_max(0,field.w-2*gap),line};
    return true;
}
static void control(SvNativeSpells *n,int id,SDL_FRect bounds,bool enabled)
{
    if(n->control_count<SDL_arraysize(n->controls))
        n->controls[n->control_count++]=(SvUiControl){id,bounds,enabled};
}
static SDL_FPoint pointer(SDL_Renderer *r)
{
    SDL_FPoint p={-1,-1};SDL_Window *w=SDL_GetRenderWindow(r);
    if(SDL_GetMouseFocus()==w){SDL_GetMouseState(&p.x,&p.y);float d=SDL_GetWindowPixelDensity(w);p.x*=d;p.y*=d;}
    return p;
}
/* Session prose remains byte-exact in the model. This is only its native
 * visual projection, with legacy colour controls omitted from plain prose. */
static void visual(const char *source,char *out,size_t cap)
{
    size_t at=0;
    for(size_t i=0;source&&source[i]&&at+2<cap;++i){
        unsigned char c=(unsigned char)source[i];
        if(c==255&&source[i+1]){++i;continue;}
        if(c==0xe2&&(unsigned char)source[i+1]==0x80&&(unsigned char)source[i+2]==0x94){
            if(at+3>=cap)break;out[at++]=source[i++];out[at++]=source[i++];out[at++]=source[i];continue;}
        if(c>=128){out[at++]=(char)(0xc0|(c>>6));out[at++]=(char)(0x80|(c&63));}
        else out[at++]=(char)c;
    }
    out[at]=0;
}
static bool label(SDL_Renderer *r,SvFont *font,SDL_FRect box,const char *s,float size,float scale,SDL_Color ink)
{
    char copy[2*SV_SPELL_DETAIL+1];visual(s,copy,sizeof(copy));
    return sv_ui_label(r,font,box,copy,size,scale,ink,false);
}
static int prose(SDL_Renderer *r,SvFont *font,SDL_FRect box,const char *source,int scroll,float scale,
    const SvSpellsUiConfig *ui,bool draw)
{
    char copy[2*SV_SPELL_DETAIL+1];visual(source,copy,sizeof(copy));
    size_t at=0;float y=box.y-scroll,step=ui->line_height*scale;
    while(copy[at]){
        size_t end=at,last_space=at;
        while(copy[end]&&copy[end]!='\n'){
            size_t next=end+1;while(((unsigned char)copy[next]&0xc0)==0x80)++next;
            char save=copy[next];copy[next]=0;int width=0,height=0;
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
           !sv_ui_label_top(r,font,(SDL_FRect){box.x,y,box.w,step},copy+at,ui->prose_size,scale,ui->text))return -1;
        copy[end]=save;at=end;if(copy[at]=='\n'||copy[at]==' ')++at;y+=step;
    }
    return (int)SDL_ceilf(y-box.y+scroll);
}
static bool button(SvNativeSpells *n,SDL_Renderer *r,SvFont *font,int id,SDL_FRect box,
    const char *text,bool enabled,const SvSpellsUiConfig *ui)
{
    control(n,id,box,enabled);SDL_FPoint p=pointer(r);SDL_Color ink;
    bool over=SDL_PointInRectFloat(&p,&box);
    if(enabled)sv_cursor_interactive(r,box);
    if(!sv_ui_control_draw(r,(SvUiControl){id,box,enabled},&ui->button,over,n->focus==id,&ink))return false;
    if(enabled&&!over&&n->focus!=id&&!sv_ui_gradient_vertical(r,inset(box,n->scale),ui->button_top,ui->button_bottom))return false;
    float size=n->flow==SV_SPELL_FLOW_MIMIC&&n->step==0?ui->text_size:ui->small_size;
    return sv_ui_label(r,font,box,text,size,n->scale,ink,true);
}
static SvSpellUiKind kind(SvSpellFlow flow)
{
    switch(flow){
    case SV_SPELL_FLOW_MIMIC:return SV_SPELL_UI_MIMIC;
    case SV_SPELL_FLOW_STANCE:return SV_SPELL_UI_STANCE;
    case SV_SPELL_FLOW_MELEE:return SV_SPELL_UI_MELEE;
    case SV_SPELL_FLOW_RANGED:return SV_SPELL_UI_RANGED;
    case SV_SPELL_FLOW_RUNE:return SV_SPELL_UI_RUNE;
    case SV_SPELL_FLOW_BREATH:case SV_SPELL_FLOW_BREATH_PREFERENCE:return SV_SPELL_UI_BREATH;
    case SV_SPELL_FLOW_GHOST:return SV_SPELL_UI_GHOST;
    case SV_SPELL_FLOW_TRAP:return SV_SPELL_UI_TRAP;
    case SV_SPELL_FLOW_MYCORRHIZA:return SV_SPELL_UI_MYCORRHIZA;
    default:return SV_SPELL_UI_SCHOOL;
    }
}
static bool metrics_row(SDL_Renderer *r,SvFont *f,SDL_FRect box,const SvSpellRow *row,
    bool school,bool header,bool mimic,float scale,const SvSpellsUiConfig *ui)
{
    const char *names[]={"LEVEL","MANA","FAIL"};int values[]={row?row->level:0,row?row->cost:0,row?row->fail:0};
    int first=school?0:1;float col=box.w/(3-first);
    for(int i=first;i<3;++i){
        SDL_FRect cell={box.x+(i-first)*col,box.y,col-ui->gap*scale,box.h};
        char text[32];const char *value="—";
        if(header)value=names[i];
        else if(row&&row->metrics_available){snprintf(text,sizeof(text),i==2?"%d%%":"%d",values[i]);value=text;}
        SDL_Color ink=!header&&row&&mimic?
            (i==1?ui->mimic_layout.mana:ui->gold):ui->muted;
        if(!sv_ui_label_right(r,f,cell,value,header?ui->small_size:ui->text_size,scale,ink))return false;
    }
    return true;
}
static bool row_draw(SvNativeSpells *n,SvApp *app,const SvSpellView *v,SDL_Renderer *r,SvFont *font,
    SDL_FRect area,int index,float y,bool columns,bool school,bool enabled,const SvSpellsUiConfig *ui)
{
    const SvSpellRow *row=&v->rows[index];float s=n->scale;
    SDL_FRect box={area.x,y,area.w,n->row_height*s};
    if(box.y+box.h<=area.y||box.y>=area.y+area.h)return true;
    SDL_FRect hit=box;hit.y=SDL_max(box.y,area.y);hit.h=SDL_min(box.y+box.h,area.y+area.h)-hit.y;
    bool selected=v->selected==index;SDL_FPoint p=pointer(r);SDL_Color ink;
    /* Unavailable rows still accept selection/description; the production
     * interaction owns eligibility and its specific failure feedback. */
    control(n,ROW+index,hit,enabled);
    if(!sv_ui_control_draw(r,(SvUiControl){ROW+index,box,enabled},selected?&ui->selected:&ui->row,
        SDL_PointInRectFloat(&p,&hit),n->focus==ROW+index,&ink))return false;
    if(selected){
        ink=ui->green;
        if(!sv_ui_gradient_horizontal(r,box,ui->selected_start,ui->selected_end))return false;
    }else if(!row->available)ink=ui->muted;
    char key[5]={row->key?(char)row->key:' ',')',0};
    float pad=ui->gap*s,keyw=ui->key_width*s,metrics=columns?area.w*(school?.33f:.27f):0;
    float schools=school?area.w*.24f:0;
    SDL_FRect keybox={box.x+pad,box.y,keyw,box.h};
    SDL_FRect name={keybox.x+keyw,box.y,SDL_max(0,box.w-keyw-2*pad-metrics-schools),box.h};
    bool attributed=v->flow==SV_SPELL_FLOW_LEGACY||v->flow==SV_SPELL_FLOW_GHOST;
    const char *name_text=row->name;
    if(v->flow==SV_SPELL_FLOW_MIMIC&&v->step==0&&row->id>=0&&row->id<4){
        static const char *actions[]={"Next known form","Next fitting form","Choose specific form","Set preferred immunity"};
        name_text=actions[row->id];
    }
    if(!label(r,font,keybox,key,ui->text_size,s,ui->gold)||
       !(attributed?sv_item_list_name(app,r,font,NULL,row->name,name,ui->text_size,s):
         label(r,font,name,name_text,ui->text_size,s,ink)))return false;
    if(school&&!label(r,font,(SDL_FRect){name.x+name.w,box.y,schools,box.h},row->schools,ui->small_size,s,ui->muted))return false;
    if(selected&&!sv_ui_outline(r,box,ui->selected.normal.border))return false;
    if(columns&&!metrics_row(r,font,(SDL_FRect){box.x+box.w-metrics,box.y,metrics,box.h},row,school,false,v->flow==SV_SPELL_FLOW_MIMIC,s,ui))return false;
    return true;
}
static bool list_draw(SvNativeSpells *n,SvApp *app,const SvSpellView *v,SDL_Renderer *r,SvFont *font,
    SDL_FRect box,int begin,int end,bool columns,bool school,bool enabled,const SvSpellsUiConfig *ui)
{
    float s=n->scale,head=ui->table_height*s;
    if(!sv_ui_fill(r,box,ui->pane))return false;
    if(school&&n->focus!=BOOKS&&!sv_ui_gradient_horizontal(r,box,ui->active_start,ui->active_end))return false;
    if(!sv_ui_outline(r,box,school&&n->focus!=BOOKS?ui->gold:ui->divider))return false;
    const char *heading=(v->flow==SV_SPELL_FLOW_SCHOOL||v->flow==SV_SPELL_FLOW_BROWSE)?"SPELL":v->flow==SV_SPELL_FLOW_STANCE?"COMBAT STANCE":
        v->flow==SV_SPELL_FLOW_RUNE?"RUNE / COMPOSITION":v->flow==SV_SPELL_FLOW_BREATH_PREFERENCE?"ELEMENT":
        v->flow==SV_SPELL_FLOW_MIMIC&&v->step==1?"PREFERRED IMMUNITY":
        v->flow==SV_SPELL_FLOW_MIMIC&&begin<4?"FORM ACTIONS":"POWER / TECHNIQUE";
    SDL_FRect header={box.x+ui->gap*s,box.y,box.w-2*ui->gap*s,head};
    if(!sv_ui_label(r,font,header,heading,ui->small_size,s,ui->gold,false))return false;
    if(school&&!sv_ui_label(r,font,(SDL_FRect){box.x+box.w*.43f,box.y,box.w*.24f,head},"SCHOOL",ui->small_size,s,ui->muted,false))return false;
    if(columns){float mw=box.w*(school?.33f:.27f);
        if(!metrics_row(r,font,(SDL_FRect){box.x+box.w-mw,box.y,mw,head},NULL,school,true,false,s,ui))return false;}
    SDL_FRect body={box.x,box.y+head,box.w,SDL_max(0,box.h-head)};
    int visible=SDL_max(1,(int)(body.h/(n->row_height*s)));
    if(v->selected>=begin&&v->selected<end){
        if(n->top>v->selected-begin)n->top=v->selected-begin;
        if(n->top+visible<=v->selected-begin)n->top=v->selected-begin-visible+1;
    }
    int top=SDL_clamp(n->top,0,SDL_max(0,end-begin-visible));
    /* The actions column is short and independently anchored. */
    if(v->flow==SV_SPELL_FLOW_MIMIC&&v->step==0&&begin==0)top=0;
    if(begin>0||v->flow!=SV_SPELL_FLOW_MIMIC)n->list=body;
    SDL_Rect clip={(int)body.x,(int)body.y,(int)body.w,(int)body.h};
    if(!SDL_SetRenderClipRect(r,&clip))return false;
    if(v->list_visible)for(int i=begin;i<end;++i){
        if(!row_draw(n,app,v,r,font,body,i,body.y+(i-begin-top)*n->row_height*s,columns,school,enabled,ui)){
            SDL_SetRenderClipRect(r,NULL);return false;}
    }
    if(!v->list_visible&&!sv_ui_label(r,font,inset(body,ui->inset*s),"List hidden / Space to show",ui->text_size,s,ui->muted,true))return false;
    if(begin==end&&!sv_ui_label(r,font,inset(body,ui->inset*s),school&&v->stage==SV_SPELL_ITEM?"Choose a book to see its spells":"No available entries",ui->text_size,s,ui->muted,true))return false;
    if(!SDL_SetRenderClipRect(r,NULL))return false;
    if(end-begin>visible){
        n->track=(SDL_FRect){body.x+body.w-ui->scrollbar_width*s,body.y,ui->scrollbar_width*s,body.h};
        n->thumb=sv_ui_scroll_thumb(n->track,top*n->row_height*s,(end-begin)*n->row_height*s,body.h,ui->scrollbar_minimum*s);
        if(!sv_ui_fill(r,n->track,ui->scroll_track)||!sv_ui_fill(r,n->thumb,ui->scroll_thumb))return false;
    }
    return true;
}

/* Mimic has two reading tasks, not several independently framed tables:
 * four form controls, then one or two stable columns of powers. */
static bool mimic_draw(SvNativeSpells *n,SvApp *app,const SvSpellView *v,SDL_Renderer *r,
    SvFont *font,SDL_FRect area,bool enabled,const SvSpellsUiConfig *ui)
{
    float s=n->scale,pad=ui->inset*s,gap=ui->mimic_layout.group_gap*s,head=ui->table_height*s;
    SDL_FRect inner=inset(area,pad);
    float action_h=ui->mimic_layout.action_row_height*s;
    n->actions=(SDL_FRect){inner.x,inner.y,inner.w,head+2*action_h};
    if(!label(r,font,(SDL_FRect){inner.x,inner.y,inner.w,head},"FORM ACTIONS",ui->small_size,s,ui->gold))return false;
    int power_height=n->row_height;SvSpellsUiConfig actions_ui=*ui;actions_ui.row=ui->button;
    for(int col=0;col<2;++col){
        float width=(inner.w-gap)/2;SDL_FRect column={inner.x+col*(width+gap),inner.y+head,width,2*action_h};
        n->row_height=ui->mimic_layout.action_row_height-ui->mimic_layout.action_gap;
        if(v->list_visible)for(int row=0;row<2;++row)
            if(!row_draw(n,app,v,r,font,column,col*2+row,column.y+row*action_h,false,false,enabled,&actions_ui))return false;
    }
    n->row_height=power_height;
    float y=n->actions.y+n->actions.h+gap;
    if(!label(r,font,(SDL_FRect){inner.x,y,inner.w,head},"POWERS",ui->small_size,s,ui->gold))return false;
    float width=(inner.w-(n->power_columns-1)*gap)/n->power_columns;
    for(int col=0;col<n->power_columns;++col){
        SDL_FRect pane={inner.x+col*(width+gap),y,width,SDL_max(0,inner.y+inner.h-y)};
        n->power_panes[col]=pane;
        if(!metrics_row(r,font,(SDL_FRect){pane.x+pane.w*.73f,y,pane.w*.27f,head},NULL,false,true,true,s,ui))return false;
        SDL_FRect body={pane.x,y+head,pane.w,SDL_max(0,pane.h-head)};
        if(col==0)n->list=body;
        int begin=4+col*n->power_rows,end=SDL_min(v->row_count,begin+n->power_rows);
        SDL_Rect clip={(int)body.x,(int)body.y,(int)body.w,(int)body.h};
        if(!SDL_SetRenderClipRect(r,&clip))return false;
        if(v->list_visible)for(int i=begin;i<end;++i){
            if(!row_draw(n,app,v,r,font,body,i,body.y+(i-begin)*n->row_height*s,true,false,enabled,ui)){
                SDL_SetRenderClipRect(r,NULL);return false;
            }
        }
        if(!SDL_SetRenderClipRect(r,NULL))return false;
    }
    if(!v->list_visible)return label(r,font,n->list,"List hidden / Space to show",ui->text_size,s,ui->muted);
    if(v->row_count==4)return label(r,font,n->list,"No powers available in this form",ui->text_size,s,ui->muted);
    return true;
}
static bool school_detail_draw(SvNativeSpells *n,const SvSpellView *v,SDL_Renderer *r,SvFont *font,SvFont *serif,
    SDL_FRect area,bool enabled,const SvSpellsUiConfig *ui)
{
    float s=n->scale,pad=ui->school_inset*s,gap=ui->gap*s,line=ui->school_line_height*s;
    const SvSpellRow *row=v->selected>=0&&v->selected<v->row_count?&v->rows[v->selected]:NULL;
    SvSpellsUiConfig prose_ui=*ui;prose_ui.prose_size=ui->school_prose_size;prose_ui.line_height=ui->school_line_height;
    const char *description=!row?"Select a carried spellbook to see its spells.":v->detail[0]?v->detail:row->detail[0]?row->detail:"—";
    SDL_FRect inner=inset(area,pad),prosebox={inner.x,0,inner.w,1};
    int content=prose(r,serif?serif:font,prosebox,description,0,s,&prose_ui,false);if(content<0)return false;
    float title=ui->school_title_size*s+gap;
    float total=2*pad+title+content+gap+(row?line+gap+6*line+gap:0);
    n->detail=area;control(n,DETAIL,area,enabled);n->detail_max=SDL_max(0,(int)SDL_ceilf(total-area.h));
    n->detail_scroll=sv_ui_scroll_set(n->detail_scroll,n->detail_max);
    if(!sv_ui_gradient_horizontal(r,area,ui->detail_start,ui->detail_end)||!sv_ui_outline(r,area,ui->divider))return false;
    SDL_Rect clip={(int)area.x+1,(int)area.y+1,(int)area.w-2,(int)area.h-2};if(!SDL_SetRenderClipRect(r,&clip))return false;
    float y=inner.y-n->detail_scroll;
    bool ok=label(r,serif?serif:font,(SDL_FRect){inner.x,y,inner.w,title},row?row->name:"Choose a book",ui->school_title_size,s,ui->title);
    y+=title;
    if(row){if(ok)ok=sv_ui_label(r,font,(SDL_FRect){inner.x,y,inner.w,line},v->browse?"BROWSE":row->available?"AVAILABLE":"UNAVAILABLE",ui->school_small_size,s,row->available?ui->green:ui->muted,false);y+=line;}
    prosebox=(SDL_FRect){inner.x,y,inner.w,content};
    if(ok)ok=prose(r,serif?serif:font,prosebox,description,0,s,&prose_ui,true)>=0;
    y+=content+gap;
    if(row){
        if(ok)ok=sv_ui_fill(r,(SDL_FRect){inner.x,y,inner.w,s},ui->divider);
        y+=gap;
        const char *names[]={"School","Source","Spell level","Mana cost","Failure","Info"};
        for(int i=0;i<6&&ok;++i){
            char number[32];const char *value="—";
            if(i>=2&&i<5&&row->metrics_available){snprintf(number,sizeof(number),i==4?"%d%%":"%d",i==2?row->level:i==3?row->cost:row->fail);value=number;}
            if(i==0&&row->schools[0])value=row->schools;
            if(i==1&&v->book_name[0])value=v->book_name;
            if(i==5&&row->info[0])value=row->info;
            ok=sv_ui_label(r,font,(SDL_FRect){inner.x,y,inner.w*.5f,line},names[i],ui->school_small_size,s,ui->muted,false)&&
                label(r,font,(SDL_FRect){inner.x+inner.w*.35f,y,inner.w*.65f,line},value,ui->school_small_size,s,ui->text);
            y+=line;
        }
        y+=gap;
    }
    if(!SDL_SetRenderClipRect(r,NULL)||!ok)return false;
    if(n->detail_max){
        n->detail_track=(SDL_FRect){area.x+area.w-ui->scrollbar_width*s,area.y,ui->scrollbar_width*s,area.h};
        n->detail_thumb=sv_ui_scroll_thumb(n->detail_track,n->detail_scroll,total,area.h,ui->scrollbar_minimum*s);
        if(!sv_ui_fill(r,n->detail_track,ui->scroll_track)||!sv_ui_fill(r,n->detail_thumb,ui->scroll_thumb))return false;
    }
    return true;
}
static bool detail_draw(SvNativeSpells *n,const SvSpellView *v,SDL_Renderer *r,SvFont *font,SvFont *serif,
    SDL_FRect area,bool enabled,const SvSpellsUiConfig *ui)
{
    bool school=v->flow==SV_SPELL_FLOW_SCHOOL||v->flow==SV_SPELL_FLOW_BROWSE;
    if(school)return school_detail_draw(n,v,r,font,serif,area,enabled,ui);
    float s=n->scale,pad=ui->inset*s,gap=ui->gap*s,line=ui->line_height*s;
    if(!sv_ui_gradient_horizontal(r,area,ui->detail_start,ui->detail_end)||!sv_ui_outline(r,area,ui->divider))return false;
    SDL_FRect inner=inset(area,pad);const SvSpellRow *row=v->selected>=0&&v->selected<v->row_count?&v->rows[v->selected]:NULL;
    if(!label(r,serif?serif:font,(SDL_FRect){inner.x,inner.y,inner.w,line},row?((v->flow==SV_SPELL_FLOW_MIMIC&&v->step==0&&row->id>=0&&row->id<4)?(const char*[]){"Next known form","Next fitting form","Choose specific form","Set preferred immunity"}[row->id]:row->name):((v->flow==SV_SPELL_FLOW_SCHOOL||v->flow==SV_SPELL_FLOW_BROWSE)&&v->stage==SV_SPELL_ITEM?"Choose a book":v->title),school?ui->school_title_size:ui->prose_size,s,ui->title))return false;
    inner.y+=line+gap;inner.h=SDL_max(0,inner.h-line-gap);
    float controls=ui->button_height*s+gap;
    bool technique=v->flow==SV_SPELL_FLOW_MELEE||v->flow==SV_SPELL_FLOW_RANGED;
    int number_count=technique||(school&&!row)?0:school?4:v->flow==SV_SPELL_FLOW_STANCE?2:3;
    float metrics_h=number_count?number_count*line+2*gap:0;
    SDL_FRect prosebox={inner.x,inner.y,inner.w,SDL_max(line,inner.h-metrics_h-controls-gap)};
    n->detail=prosebox;control(n,DETAIL,prosebox,enabled);
    const char *description=v->detail[0]?v->detail:row&&row->detail[0]?row->detail:school&&!row?"Select a carried spellbook to see its spells.":"—";
    int content=prose(r,serif?serif:font,prosebox,description,0,s,ui,false);if(content<0)return false;
    if(school&&row)prosebox.h=SDL_min(prosebox.h,SDL_max(line,content));
    n->detail=prosebox;
    n->detail_max=SDL_max(0,content-(int)prosebox.h);
    n->detail_scroll=sv_ui_scroll_set(n->detail_scroll,n->detail_max);
    SDL_Rect clip={(int)prosebox.x,(int)prosebox.y,(int)prosebox.w,(int)prosebox.h};
    if(!SDL_SetRenderClipRect(r,&clip))return false;
    bool ok=prose(r,serif?serif:font,prosebox,description,n->detail_scroll,s,ui,true)>=0;
    if(!SDL_SetRenderClipRect(r,NULL)||!ok)return false;
    if(n->detail_max){
        n->detail_track=(SDL_FRect){prosebox.x+prosebox.w-ui->scrollbar_width*s,prosebox.y,ui->scrollbar_width*s,prosebox.h};
        n->detail_thumb=sv_ui_scroll_thumb(n->detail_track,n->detail_scroll,content,prosebox.h,ui->scrollbar_minimum*s);
        if(!sv_ui_fill(r,n->detail_track,ui->scroll_track)||!sv_ui_fill(r,n->detail_thumb,ui->scroll_thumb))return false;
    }
    float y=prosebox.y+prosebox.h+gap;
    if(number_count&&!sv_ui_fill(r,(SDL_FRect){inner.x,y,inner.w,s},ui->divider))return false;
    y+=gap;
    const char *names[4]={"Spell level","Mana cost","Failure","Info"};
    if(!school){names[0]=v->flow==SV_SPELL_FLOW_STANCE?"Rank":"Cost";
        names[1]=v->flow==SV_SPELL_FLOW_STANCE?"Effects":"Failure";names[2]="Info";}
    for(int i=0;i<number_count;++i){
        const char *value="—";char number[64];
        if(row&&row->metrics_available){
            int raw=school?(i==0?row->level:i==1?row->cost:row->fail):(i==0?row->cost:row->fail);
            if((school&&i<3)||(!school&&i<2&&v->flow!=SV_SPELL_FLOW_STANCE)){
                snprintf(number,sizeof(number),((school&&i==2)||(!school&&i==1))?"%d%%":"%d",raw);value=number;}
        }
        if(row&&i==number_count-1&&row->info[0]&&v->flow!=SV_SPELL_FLOW_STANCE)value=row->info;
        SDL_FRect cell={inner.x,y+i*line,inner.w,line};
        if(!sv_ui_label(r,font,(SDL_FRect){cell.x,cell.y,cell.w*.5f,cell.h},names[i],ui->small_size,s,ui->muted,false)||
           !label(r,font,(SDL_FRect){cell.x+cell.w*.5f,cell.y,cell.w*.5f,cell.h},value,ui->small_size,s,ui->text))return false;
    }
    return true;
}
static bool book_draw(SvNativeSpells *n,SvApp *app,const SvSpellView *v,SDL_Renderer *r,SvFont *font,
    SDL_FRect box,bool enabled,const SvSpellsUiConfig *ui)
{
    float s=n->scale,pad=ui->gap*s*.5f,head=ui->table_height*s,rh=ui->source_row_height*s;
    if(!sv_ui_fill(r,box,ui->pane)||
       (n->focus==BOOKS&&!sv_ui_gradient_horizontal(r,box,ui->active_start,ui->active_end))||!sv_ui_outline(r,box,ui->divider)||
       !sv_ui_label(r,font,(SDL_FRect){box.x+pad,box.y,box.w-2*pad,head},"BOOKS / SOURCES",ui->small_size,s,ui->gold,false))return false;
    const SvItems *items=sv_app_items(app);n->book_count=0;n->book_revision=sv_items_revision(items);
    bool stock=v->book_slot<0&&v->book_name[0];
    if(stock||v->fixed_book)n->book_slots[n->book_count++]=v->book_slot;
    else for(int slot=0;slot<SV_ITEM_TOTAL;++slot){
        if(slot>=SV_ITEM_PACK&&slot<SV_ITEM_EQUIPMENT)continue;
        const SvItem *book=sv_items_find(items,slot);
        if(book&&book->available&&book->tval==TV_BOOK)n->book_slots[n->book_count++]=slot;
    }
    n->books=(SDL_FRect){box.x,box.y+head,box.w,SDL_max(1,box.h-head)};
    control(n,BOOKS,(SDL_FRect){0},enabled&&!stock&&!v->fixed_book);
    int visible=SDL_max(1,(int)(n->books.h/rh)),selected=-1;
    for(int i=0;i<n->book_count;++i)if(n->book_slots[i]==v->book_slot)selected=i;
    if(sv_app_spells_choosing_book(app)){
        n->book_selected=SDL_clamp(n->book_selected,0,SDL_max(0,n->book_count-1));selected=n->book_selected;
    }else n->book_selected=selected;
    if(selected>=0){
        if(n->book_top>selected)n->book_top=selected;
        if(n->book_top+visible<=selected)n->book_top=selected-visible+1;
    }
    n->book_top=SDL_clamp(n->book_top,0,SDL_max(0,n->book_count-visible));
    SDL_Rect clip={(int)n->books.x,(int)n->books.y,(int)n->books.w,(int)n->books.h};
    if(!SDL_SetRenderClipRect(r,&clip))return false;
    SDL_FPoint mouse=pointer(r);
    for(int i=n->book_top;i<n->book_count;++i){
        SDL_FRect row={n->books.x,n->books.y+(i-n->book_top)*rh,n->books.w,rh};
        if(row.y>=n->books.y+n->books.h)break;
        bool active=i==selected;SDL_Color ink;
        SDL_FRect hit=row;hit.h=SDL_min(hit.h,n->books.y+n->books.h-hit.y);
        control(n,BOOK_ROW+i,hit,enabled&&!stock&&!v->fixed_book);
        if(!sv_ui_control_draw(r,(SvUiControl){BOOK_ROW+i,row,enabled&&!stock&&!v->fixed_book},active?&ui->selected:&ui->row,
            SDL_PointInRectFloat(&mouse,&hit),n->focus==BOOKS&&active,&ink)){SDL_SetRenderClipRect(r,NULL);return false;}
        if(active&&!sv_ui_gradient_horizontal(r,row,ui->book_start,ui->book_end)){SDL_SetRenderClipRect(r,NULL);return false;}
        SvSpellsUiConfig small=*ui;small.prose_size=ui->source_text_size;small.line_height=ui->source_line_height;
        small.text=active?ui->gold:ui->text;
        const SvItem *book=sv_app_spell_book(app,n->book_slots[i]);const char *name=stock?v->book_name:book?book->name:"—";
        SDL_FRect name_box=inset(row,pad);
        int source_slot=n->book_slots[i];char key[5]="";
        if(source_slot>=SV_ITEM_EQUIPMENT)snprintf(key,sizeof(key),"/%c)",'a'+source_slot-SV_ITEM_EQUIPMENT);
        else if(source_slot>=0)snprintf(key,sizeof(key),"%c)",'a'+source_slot);
        if(!label(r,font,(SDL_FRect){name_box.x,name_box.y,ui->key_width*s,name_box.h},key,ui->source_text_size,s,ui->gold)){SDL_SetRenderClipRect(r,NULL);return false;}
        name_box.x+=ui->key_width*s;name_box.w=SDL_max(1,name_box.w-ui->key_width*s);
        float icon=ui->source_icon_size*s;SDL_FRect cover={name_box.x,name_box.y+(name_box.h-icon)/2,icon,icon};
        char glyph[2]={book?sv_item_ascii_symbol(book):'?',0};
        SvMapColour colour=sv_map_effects_colour(sv_app_map_effects(app),book?book->attr:0,0,0,SV_EFFECT_MAP);
        if(!sv_ui_label(r,font,cover,glyph,ui->source_icon_size,s,(SDL_Color){colour.r,colour.g,colour.b,255},true)){SDL_SetRenderClipRect(r,NULL);return false;}
        name_box.x+=icon+ui->source_icon_gap*s;name_box.w=SDL_max(1,name_box.w-icon-ui->source_icon_gap*s);
        if(prose(r,font,name_box,name,0,s,&small,true)<0){SDL_SetRenderClipRect(r,NULL);return false;}
        if(active&&!sv_ui_outline(r,row,ui->gold)){SDL_SetRenderClipRect(r,NULL);return false;}
    }
    if(!SDL_SetRenderClipRect(r,NULL))return false;
    if(n->focus==BOOKS&&enabled&&!sv_ui_outline(r,box,ui->gold))return false;
    return true;
}
static bool editor_draw(SvNativeSpells *n,const SvSpellView *v,SDL_Renderer *r,SvFont *font,
    SDL_FRect band,bool enabled,const SvSpellsUiConfig *ui)
{
    float s=n->scale,gap=ui->gap*s;
    SDL_FRect field=inset(band,gap*.5f);
    SDL_FRect text_box;if(!field_text_box(font,field,ui->text_size,s,gap,&text_box))return false;
    n->editor=field;control(n,FIELD,field,enabled);SDL_Color ink;
    if(!sv_ui_control_draw(r,(SvUiControl){FIELD,field,enabled},&ui->field,false,n->focus==FIELD,&ink))return false;
    char text[2*SV_TEXT_CAPACITY+1],prefix[2*SV_TEXT_CAPACITY+1];visual(v->text,text,sizeof(text));
    /* Scroll the visual editor by complete source bytes to keep its caret in
     * the bounded field; the production text editor retains authoritative bytes. */
    size_t cursor=SDL_min(v->cursor,strlen(v->text)),start=0;int width=0,height=0;
    char raw[SV_TEXT_CAPACITY+1];
    for(;;){size_t count=cursor-start;memcpy(raw,v->text+start,count);raw[count]=0;visual(raw,prefix,sizeof(prefix));
        if(!*prefix)width=0;else if(!sv_font_measure(font,prefix,ui->text_size,s,&width,&height,false))return false;
        if(width<text_box.w-SDL_max(1,s)||start==cursor)break;++start;}
    visual(v->text+start,text,sizeof(text));
    if(!sv_ui_label(r,font,text_box,text,ui->text_size,s,ink,false))return false;
    if(enabled){sv_cursor_text(r,field);
        float caret_w=SDL_max(1,s),x=SDL_min(text_box.x+text_box.w-caret_w,text_box.x+width);
        if(!sv_ui_fill(r,(SDL_FRect){x,text_box.y,caret_w,text_box.h},ui->gold))return false;}
    return true;
}
/* The prototype has three numbered progress chips over four protocol steps.
 * Preview text comes from the current Lua DTO, not UI-side spell arithmetic. */
static bool rune_progress_draw(SvNativeSpells *n,const SvSpellView *v,SDL_Renderer *r,
    SvFont *font,SDL_FRect area,bool enabled,const SvSpellsUiConfig *ui)
{
    const SvRuneLayoutUi *style=&ui->rune_layout;const SvLuaGameRune *rule=&v->rune;
    float s=n->scale,gap=style->progress_gap*s;
    int group=v->step<2?0:v->step-1;
    const char *first=rule->selected_rune_names[0],*second=rule->selected_rune_names[1],*element=rule->element;
    bool cursor=v->selected>=0&&v->selected<(int)rule->count;
    if(v->step==0&&cursor)first=rule->runes[0][v->selected].name;
    if(v->step==1&&cursor){second=rule->runes[1][v->selected].name;element=rule->runes[1][v->selected].element;}
    char pair[256];snprintf(pair,sizeof(pair),"%s + %s%s%s%s",*first?first:"—",*second?second:"—",
        *element?" (":"",element,*element?")":"");
    const char *names[]={"RUNES","MODE","TYPE"};
    const char *values[]={pair,rule->selected_mode_name[0]?rule->selected_mode_name:"—",
        rule->selected_type_name[0]?rule->selected_type_name:"—"};
    if(cursor&&v->step>=2)values[v->step-1]=rule->rows[v->selected].name;
    if(!sv_ui_fill(r,area,style->progress_background))return false;
    SDL_FRect band={area.x+style->progress_inset*s,area.y+style->progress_top*s,
        area.w-2*style->progress_inset*s,area.h-(style->progress_top+style->progress_bottom)*s};
    float width=(band.w-2*gap)/3;
    int measured=0,label_h=0,value_h=0;
    if(!sv_font_measure(font,"Mg",style->label_size,s,&measured,&label_h,false)||
       !sv_font_measure(font,"Mg",style->value_size,s,&measured,&value_h,false))return false;
    for(int i=0;i<3;++i){
        bool active=i==group,back=i<group;
        SDL_FRect box={band.x+i*(width+gap),band.y,width,band.h};
        SDL_Color border=active?style->active_border:back?style->complete_border:style->chip_border;
        SDL_Color caption=active?ui->green:back?style->complete_text:style->chip_text;
        SDL_Color value=active?ui->green:back?style->complete_value:style->chip_value;
        if(!sv_ui_box(r,box,style->progress_background,border)||
           (active&&!sv_ui_gradient_horizontal(r,inset(box,s),style->selected_start,style->selected_end)))return false;
        control(n,RUNE_BACK+i,box,enabled&&back);if(enabled&&back)sv_cursor_interactive(r,box);
        SDL_FRect badge={box.x+style->chip_inset*s,box.y+(box.h-style->badge_size*s)/2,style->badge_size*s,style->badge_size*s};
        char number[4];snprintf(number,sizeof(number),"%d",i+1);
        if(!sv_ui_outline(r,badge,active?style->active_badge:back?style->complete_badge:style->badge_border)||
           !sv_ui_label(r,font,badge,number,ui->small_size,s,active?ui->green:back?ui->gold:style->badge_text,true))return false;
        float x=badge.x+badge.w+style->badge_gap*s,total=label_h+value_h+style->preview_gap*s;
        SDL_FRect caption_box={x,box.y+(box.h-total)/2,SDL_max(0,box.x+box.w-style->chip_inset*s-x),(float)label_h};
        if(!sv_ui_label(r,font,caption_box,names[i],style->label_size,s,caption,false))return false;
        caption_box.y+=label_h+style->preview_gap*s;caption_box.h=value_h;
        if(!label(r,font,caption_box,values[i],style->value_size,s,value))return false;
    }
    return sv_ui_fill(r,(SDL_FRect){area.x,area.y+area.h-s,area.w,s},style->rule);
}
static bool rune_row_paint(SvNativeSpells *n,SDL_Renderer *r,SDL_FRect box,int id,
    bool enabled,bool selected,const SvSpellsUiConfig *ui)
{
    SDL_Color ink;SDL_FPoint mouse=pointer(r);const SvRuneLayoutUi *style=&ui->rune_layout;
    return sv_ui_control_draw(r,(SvUiControl){id,box,enabled},&ui->row,
            enabled&&SDL_PointInRectFloat(&mouse,&box),false,&ink)&&
        (!selected||sv_ui_gradient_horizontal(r,box,style->selected_start,style->selected_end))&&
        sv_ui_fill(r,(SDL_FRect){box.x,box.y+box.h-n->scale,box.w,n->scale},style->rule)&&
        (!selected||sv_ui_outline(r,box,ui->gold));
}
static bool rune_draw(SvNativeSpells *n,const SvSpellView *v,SDL_Renderer *r,SvFont *font,SvFont *serif,
    SDL_FRect body,bool enabled,const SvSpellsUiConfig *ui)
{
    const SvLuaGameRune *rule=&v->rune;const SvRuneLayoutUi *style=&ui->rune_layout;
    float s=n->scale,pad=style->pane_inset*s;
    SDL_FRect progress={body.x,body.y,body.w,ui->rune_progress_height*s};
    if(!rune_progress_draw(n,v,r,font,progress,enabled,ui))return false;
    body.y+=progress.h;body.h=SDL_max(1,body.h-progress.h);
    const char *steps[]={"CHOOSE FIRST RUNE","CHOOSE SECOND RUNE","CHOOSE SPELL MODE","CHOOSE SPELL TYPE"};
    SDL_FRect step={body.x,body.y,body.w,ui->rune_title_height*s};
    if(!sv_ui_fill(r,step,ui->background)||
       !sv_ui_fill(r,(SDL_FRect){step.x,step.y+step.h-s,step.w,s},style->rule)||
       !label(r,font,(SDL_FRect){step.x+pad,step.y,step.w-2*pad,step.h},steps[SDL_clamp(v->step,0,3)],ui->small_size,s,style->header_text))return false;
    body.y+=step.h;body.h-=step.h;
    /* The keyboard prompt/notice already has its sole place in the top help.
     * Retain authoritative descriptions or numeric information when supplied. */
    const char *description=v->detail;
    if(!*description&&v->selected>=0&&v->selected<(int)rule->count){
        const SvLuaGameRuneRow *row=&rule->rows[v->selected];description=row->detail[0]?row->detail:row->info;
    }
    if(*description&&strcmp(description,v->prompt)&&strcmp(description,v->notice)){
        SvSpellsUiConfig prose_ui=*ui;prose_ui.prose_size=ui->rune_prose_size;prose_ui.line_height=ui->rune_line_height;
        float warning_pad=style->warning_inset*s;
        int content=prose(r,serif?serif:font,(SDL_FRect){0,0,body.w-2*warning_pad,1},description,0,s,&prose_ui,false);if(content<0)return false;
        float height=SDL_min(SDL_max(style->warning_min_height*s,content+2*ui->gap*s),body.h*.25f);
        SDL_FRect note={body.x,body.y,body.w,height};
        if(!sv_ui_fill(r,note,style->progress_background)||
           !sv_ui_fill(r,(SDL_FRect){note.x,note.y+note.h-s,note.w,s},style->rule))return false;
        n->detail=(SDL_FRect){note.x+warning_pad,note.y+ui->gap*s,note.w-2*warning_pad,SDL_max(1,note.h-2*ui->gap*s)};control(n,DETAIL,n->detail,enabled);
        n->detail_max=SDL_max(0,content-(int)n->detail.h);n->detail_scroll=sv_ui_scroll_set(n->detail_scroll,n->detail_max);
        SDL_Rect clip={(int)n->detail.x,(int)n->detail.y,(int)n->detail.w,(int)n->detail.h};
        if(!SDL_SetRenderClipRect(r,&clip))return false;
        bool ok=prose(r,serif?serif:font,n->detail,description,n->detail_scroll,s,&prose_ui,true)>=0;
        if(!SDL_SetRenderClipRect(r,NULL)||!ok)return false;
        body.y+=note.h;body.h-=note.h;
    }
    if(!v->list_visible)return sv_ui_label(r,font,inset(body,pad),"List hidden / Space to show",ui->text_size,s,ui->muted,true);
    /* Each rune step is a bounded list (six runes, eight modes, seven types).
     * Fit complete rows into the available pane instead of scrolling them. */
    int rows=v->step<2?SV_LUA_GAME_RUNES:SDL_max(1,v->row_count);
    float head=ui->table_height*s;
    n->row_height=SDL_min(n->row_height,SDL_max(1,(int)((body.h-head)/(rows*s))));
    float rh=n->row_height*s;n->top=0;
    if(v->step<2){
        for(int slot=0;slot<2;++slot){
            SDL_FRect pane={body.x+slot*body.w/2,body.y,body.w/2,body.h};bool active=slot==v->step;
            if(!sv_ui_gradient_horizontal(r,pane,active?style->active_start:style->list_start,active?style->active_end:style->list_end))return false;
            SDL_FRect header={pane.x,pane.y,pane.w,head};
            if(!sv_ui_fill(r,header,active?style->active_header_background:style->header_background)||
               !sv_ui_fill(r,(SDL_FRect){pane.x,pane.y+head-s,pane.w,s},style->rule)||
               (slot&&!sv_ui_fill(r,(SDL_FRect){pane.x,pane.y,s,pane.h},style->rule)))return false;
            header.x+=pad;header.w-=2*pad;
            SDL_Color header_ink=active?style->active_header_text:style->header_text;
            if(!label(r,font,header,slot?"RUNE 2":"RUNE 1",style->table_text_size,s,header_ink)||
               !sv_ui_label_right(r,font,header,"SKILL",style->table_text_size,s,header_ink))return false;
            SDL_FRect list={pane.x,pane.y+head,pane.w,SDL_max(1,pane.h-head)};
            if(active)n->list=list;
            SDL_Rect clip={(int)list.x,(int)list.y,(int)list.w,(int)list.h};if(!SDL_SetRenderClipRect(r,&clip))return false;
            for(int i=0;i<SV_LUA_GAME_RUNES;++i){
                const SvLuaGameRuneRow *row=&rule->runes[slot][i];
                SDL_FRect box={list.x,list.y+i*rh,list.w,rh};
                if(box.y+rh<=list.y||box.y>=list.y+list.h)continue;
                SDL_FRect hit=box;hit.h=SDL_min(hit.h,list.y+list.h-hit.y);
                bool selected=active?v->selected==i:rule->selected_runes[slot]==i;
                if(active)control(n,ROW+i,hit,enabled);
                if(!rune_row_paint(n,r,box,ROW+i,enabled&&active,selected,ui)){SDL_SetRenderClipRect(r,NULL);return false;}
                float x=box.x+pad;char key[4]={(char)('a'+i),')',0};int key_w=0,key_h=0;
                if(!sv_font_measure(font,key,ui->text_size,s,&key_w,&key_h,false)||
                   !label(r,font,(SDL_FRect){x,box.y,key_w,rh},key,ui->text_size,s,ui->gold)){SDL_SetRenderClipRect(r,NULL);return false;}
                x+=key_w+style->key_gap*s;
                SDL_FRect mark={x,box.y+(rh-ui->rune_mark_size*s)/2,ui->rune_mark_size*s,ui->rune_mark_size*s};
                if(!sv_ui_circle_draw(r,mark,0,0,ui->rune_mark_glow*s,ui->rune_colors[i],style->list_end,ui->rune_colors[i],true)){SDL_SetRenderClipRect(r,NULL);return false;}
                x+=mark.w+style->mark_gap*s;
                char name[192];snprintf(name,sizeof(name),"%s%s%s%s",row->name,row->element[0]?" (":"",row->element,row->element[0]?")":"");
                bool zero=row->skill_available&&row->skill==0;
                float skillw=style->skill_width*s;SDL_Color ink=selected?ui->green:zero?style->low_text:ui->text;
                if(!label(r,font,(SDL_FRect){x,box.y,SDL_max(0,box.x+box.w-skillw-x-pad),rh},name,ui->text_size,s,ink)){SDL_SetRenderClipRect(r,NULL);return false;}
                char skill[32];if(row->skill_available)snprintf(skill,sizeof(skill),"%.3f",row->skill/1000.0);else snprintf(skill,sizeof(skill),"—");
                if(!sv_ui_label_right(r,font,(SDL_FRect){box.x+box.w-skillw,box.y,skillw-pad,rh},skill,ui->text_size,s,zero?style->low_skill:ink)){SDL_SetRenderClipRect(r,NULL);return false;}
            }
            if(!SDL_SetRenderClipRect(r,NULL))return false;
        }
        return true;
    }
    int output_w=0,output_h=0;if(!SDL_GetRenderOutputSize(r,&output_w,&output_h))return false;
    bool modes=v->step==2,compact=output_w<=style->compact_width*s;
    const char *mode_head[]={"MODE","LEVEL","COST","FAIL","DAMAGE","RADIUS","DURATION","ENERGY"};
    const char *type_head[]={"TYPE","LEVEL","COST","FAIL","INFO"};
    int columns=modes?(compact?5:8):5;float widths[8]={0},x=body.x+pad;
    float inner=body.w-2*pad;
    if(modes){
        const int *metrics=compact?style->compact_mode_widths:style->mode_widths;
        float fixed=0;for(int i=1;i<columns;++i){widths[i]=metrics[i-1]*s;fixed+=widths[i];}
        widths[0]=SDL_max(1,inner-fixed);
    }else{
        const int *metrics=compact?style->compact_type_widths:style->type_widths;
        float fixed=0;for(int i=1;i<4;++i){widths[i]=metrics[i-1]*s;fixed+=widths[i];}
        int a=compact?style->compact_type_name_weight:style->type_name_weight,b=compact?style->compact_type_info_weight:style->type_info_weight;
        widths[0]=SDL_max(1,(inner-fixed)*a/(a+b));widths[4]=SDL_max(1,inner-fixed-widths[0]);
    }
    n->list=(SDL_FRect){body.x,body.y+head,body.w,SDL_max(1,body.h-head)};
    if(!sv_ui_gradient_horizontal(r,body,style->list_start,style->list_end)||
       !sv_ui_fill(r,(SDL_FRect){body.x,body.y,body.w,head},style->header_background)||
       !sv_ui_fill(r,(SDL_FRect){body.x,body.y+head-s,body.w,s},style->rule))return false;
    for(int i=0;i<columns;++i){
        SDL_FRect cell={x,body.y,widths[i],head};const char *name=modes?mode_head[i]:type_head[i];
        if(!(i?sv_ui_label_right(r,font,cell,name,style->table_text_size,s,style->header_text):
             label(r,font,cell,name,style->table_text_size,s,style->header_text)))return false;
        x+=widths[i];
    }
    SDL_Rect clip={(int)n->list.x,(int)n->list.y,(int)n->list.w,(int)n->list.h};if(!SDL_SetRenderClipRect(r,&clip))return false;
    for(int i=0;i<v->row_count;++i){
        SDL_FRect box={n->list.x,n->list.y+(i-n->top)*rh,n->list.w,rh};
        if(box.y+rh<=n->list.y||box.y>=n->list.y+n->list.h)continue;
        bool selected=i==v->selected;const SvLuaGameRuneRow *row=&rule->rows[i];
        SDL_FRect hit=box;hit.h=SDL_min(hit.h,n->list.y+n->list.h-hit.y);control(n,ROW+i,hit,enabled);
        if(!rune_row_paint(n,r,box,ROW+i,enabled,selected,ui)){SDL_SetRenderClipRect(r,NULL);return false;}
        SDL_Color ink=selected?ui->green:!modes&&row->numbers_available&&row->level<1?ui->muted:ui->text;
        x=box.x+pad;char key[4]={(char)('a'+i),')',0};int key_w=0,key_h=0;
        if(!sv_font_measure(font,key,ui->text_size,s,&key_w,&key_h,false)||
           !label(r,font,(SDL_FRect){x,box.y,key_w,rh},key,ui->text_size,s,ui->gold)||
           !label(r,font,(SDL_FRect){x+key_w+style->key_gap*s,box.y,SDL_max(0,widths[0]-key_w-style->key_gap*s),rh},row->name,ui->text_size,s,ink)){
            SDL_SetRenderClipRect(r,NULL);return false;
        }
        x+=widths[0];
        for(int col=1;col<columns;++col){
            char text[640];bool available=modes?row->modifiers_available:row->numbers_available;
            if(!available)snprintf(text,sizeof(text),"—");
            else if(modes){int values[]={row->level,row->cost_percent,row->fail_adjustment,row->damage_percent,row->radius_adjustment,row->duration_percent,row->energy_percent};
                snprintf(text,sizeof(text),col==1||col==5?"%+d":col==3?"%+d%%":"%d%%",values[col-1]);}
            else if(col==4)snprintf(text,sizeof(text),"%s",row->info[0]?row->info:"—");
            else snprintf(text,sizeof(text),col==3?"%d%%":"%d",col==1?row->required_level:col==2?row->cost:row->fail);
            if(!sv_ui_label_right(r,font,(SDL_FRect){x,box.y,widths[col],rh},text,ui->text_size,s,ink)){
                SDL_SetRenderClipRect(r,NULL);return false;
            }
            x+=widths[col];
        }
    }
    if(!SDL_SetRenderClipRect(r,NULL))return false;
    return true;
}
void sv_native_spells_invalidate(SvNativeSpells *n)
{ if(n){n->valid=false;n->drag=0;} }

static SvUiHelp spells_help(const SvSpellView *v,bool choosing_book,bool books)
{
    SvUiHelp h={.instruction="Choose an ability. Click a row or press its letter.",
        .bindings={{"↑↓ / Num 8·2","Move"},{"Enter","Use"},{"Esc","Cancel"}},.count=3};
    if(v->stage==SV_SPELL_TEXT){
        h.instruction=v->prompt;
        if(v->searching_name)h.instruction=v->flow==SV_SPELL_FLOW_SCHOOL?"Type a spell name.":
            v->flow==SV_SPELL_FLOW_MELEE||v->flow==SV_SPELL_FLOW_RANGED?"Type a technique name.":"Type a power name.";
        else if(v->flow==SV_SPELL_FLOW_BREATH_PREFERENCE)h.instruction="Type an element name.";
        else if(v->flow==SV_SPELL_FLOW_MIMIC&&v->step==1)h.instruction="Type an immunity name.";
        h.bindings[0]=(SvUiHelpBinding){"Enter","Select"};
        h.bindings[1]=(SvUiHelpBinding){"Esc",v->flow==SV_SPELL_FLOW_BREATH_PREFERENCE||
            (v->flow==SV_SPELL_FLOW_SCHOOL&&!v->searching_name)?"Back":"Cancel"};h.count=2;return h;
    }
    if(v->stage==SV_SPELL_CONFIRM){
        h.instruction=v->prompt;h.bindings[0]=(SvUiHelpBinding){"Y","Yes"};
        h.bindings[1]=(SvUiHelpBinding){"Enter / N","No"};return h;
    }
    if(choosing_book||books){
        h.instruction="Choose a book. Click a row or press its letter.";
        h.bindings[1]=(SvUiHelpBinding){"Enter","Open spells"};return h;
    }
    if(v->stage==SV_SPELL_ITEM||v->stage==SV_SPELL_READY){
        h.instruction=v->prompt[0]?v->prompt:"Complete the requested selection.";
        h.bindings[0]=(SvUiHelpBinding){"Esc","Cancel"};h.count=1;return h;
    }
    if(!v->list_visible){
        h.instruction="List hidden. Press Space to show it.";
        h.bindings[0]=(SvUiHelpBinding){"Space","Show list"};h.bindings[1]=(SvUiHelpBinding){"Esc","Cancel"};h.count=2;return h;
    }
    switch(v->flow){
    case SV_SPELL_FLOW_SCHOOL:case SV_SPELL_FLOW_BROWSE:
        h.instruction=v->browse?"Choose a spell. Click a row or press its letter to describe.":
            v->choose_only?"Choose a spell. Click a row or press its letter to select.":
            "Choose a spell. Click a row or press its letter to cast.";
        h.bindings[1]=(SvUiHelpBinding){"← / Num 4","Books"};
        h.bindings[2]=(SvUiHelpBinding){"Enter",v->browse?"Describe":v->choose_only?"Select":"Cast"};
        if(v->fixed_book){h.bindings[1]=h.bindings[2];h.count=2;}
        h.bindings[h.count++]=(SvUiHelpBinding){"Esc","Cancel"};break;
    case SV_SPELL_FLOW_MIMIC:
        h.instruction=v->step==1?"Choose an immunity. Click a row or press its letter.":
            "Choose a power. Click a row or press its letter.";
        if(!v->step)h.bindings[0].key="↑↓←→ / Num 8·2·4·6";
        h.bindings[1].action=v->step==1?"Set immunity":"Use";break;
    case SV_SPELL_FLOW_STANCE:
        h.instruction="Choose a stance. Click a row or press its letter.";h.bindings[1].action="Apply";
        h.bindings[2]=(SvUiHelpBinding){"−","Previous stance"};h.bindings[h.count++]=(SvUiHelpBinding){"Esc","Cancel"};break;
    case SV_SPELL_FLOW_MELEE:case SV_SPELL_FLOW_RANGED:
        h.instruction="Choose a technique. Click a row or press its letter.";break;
    case SV_SPELL_FLOW_BREATH_PREFERENCE:
        h.instruction="Choose an element. Click a row or press its letter.";h.bindings[1].action="Set element";break;
    case SV_SPELL_FLOW_RUNE:
        h.instruction=v->step==0?"Choose the first rune. Click a row or press its letter.":
            v->step==1?"Choose the second rune. Click a row or press its letter.":
            v->step==2?"Choose a mode. Click a row or press its letter.":"Choose a type. Click a row or press its letter.";
        h.bindings[1]=(SvUiHelpBinding){v->step==0?"Enter / → / Num 6":"Enter","Choose"};
        if(v->step){h.bindings[2]=(SvUiHelpBinding){v->step==1?"← / Num 4":"Backspace",v->step==1?"First rune":"Back"};
            h.bindings[h.count++]=(SvUiHelpBinding){"Esc","Cancel"};}break;
    case SV_SPELL_FLOW_LEGACY:case SV_SPELL_FLOW_GHOST:
        h.instruction="Choose a power. Click a row or press its letter.";
        h.bindings[2]=(SvUiHelpBinding){"Shift+letter","Alternate"};h.bindings[h.count++]=(SvUiHelpBinding){"Esc","Cancel"};break;
    default:break;
    }
    return h;
}

bool sv_native_spells_draw(SvNativeSpells *n,SvApp *app,SvAppView view,SDL_Renderer *r,SvFont *font,SvFont *serif,
    float scale,bool suspended,const SvSpellsUiConfig *ui)
{
    const SvSpellView *v=sv_app_spells_view(app);
    n->valid=false;n->control_count=0;
    if(!v||v->stage==SV_SPELL_CLOSED||v->stage==SV_SPELL_DIRECTION||!view.active)return true;
    bool choosing_book=sv_app_spells_choosing_book(app)&&
        (view.item_selector.phase==SV_ITEM_SELECT_PICK||view.item_selector.phase==SV_ITEM_SELECT_CLOSED);
    bool child=(v->stage==SV_SPELL_ITEM&&!choosing_book)||v->stage==SV_SPELL_READY;
    bool enabled=!suspended&&!child;
    if(n->generation!=v->generation||n->sequence!=v->sequence||n->flow!=v->flow||n->step!=v->step)
        *n=(SvNativeSpells){.generation=v->generation,.flow=v->flow,.step=v->step,.selected=-1,.focus=choosing_book?BOOKS:LIST};
    if(n->selected!=v->selected||n->book_slot!=v->book_slot)n->detail_scroll=0;
    n->choosing_book=sv_app_spells_choosing_book(app);
    n->book_slot=v->book_slot;
    if(n->stage!=v->stage)n->focus=v->stage==SV_SPELL_TEXT?FIELD:v->stage==SV_SPELL_CONFIRM?NO:choosing_book?BOOKS:LIST;
    n->selected=v->selected;n->revision=v->revision;n->sequence=v->sequence;n->stage=v->stage;n->scale=scale;
    n->row_count=v->row_count;for(int i=0;i<v->row_count&&i<SV_SPELL_ROWS;++i)n->row_ids[i]=v->rows[i].id;
    n->scroll_lines=ui->scroll_lines;n->track=n->thumb=n->detail_track=n->detail_thumb=(SDL_FRect){0};
    n->detail=n->editor=n->books=n->actions=(SDL_FRect){0};
    n->action_columns=n->power_columns=n->power_rows=0;
    memset(n->power_panes,0,sizeof(n->power_panes));
    const SvSpellSurfaceUi *surface=&ui->surfaces[kind(v->flow)];n->row_height=surface->row_height;
    bool school=v->flow==SV_SPELL_FLOW_SCHOOL||v->flow==SV_SPELL_FLOW_BROWSE;
    bool technique=v->flow==SV_SPELL_FLOW_MELEE||v->flow==SV_SPELL_FLOW_RANGED;
    bool mimic=v->flow==SV_SPELL_FLOW_MIMIC&&v->step==0&&v->row_count>=4;
    bool immunity=v->flow==SV_SPELL_FLOW_MIMIC&&v->step==1;
    SvSpellsUiConfig mimic_ui;
    if(mimic){
        int output_w=0,output_h=0;if(!SDL_GetRenderOutputSize(r,&output_w,&output_h))return false;
        bool small=output_h<ui->mimic_layout.compact_height*scale;
        mimic_ui=*ui;
        mimic_ui.text_size=small?ui->mimic_layout.compact_text_size:ui->mimic_layout.text_size;
        mimic_ui.small_size=small?ui->mimic_layout.compact_small_size:ui->mimic_layout.small_size;
        mimic_ui.title_size=small?ui->mimic_layout.compact_title_size:ui->mimic_layout.title_size;
        if(small){
            mimic_ui.header_height=ui->mimic_layout.compact_header_height;
            mimic_ui.hint_height=ui->mimic_layout.compact_hint_height;
            mimic_ui.prompt_height=ui->mimic_layout.compact_prompt_height;
            mimic_ui.inset=ui->mimic_layout.compact_inset;
            mimic_ui.table_height=ui->mimic_layout.compact_table_height;
            mimic_ui.mimic_layout.group_gap=ui->mimic_layout.compact_group_gap;
            mimic_ui.mimic_layout.action_row_height=ui->mimic_layout.compact_action_row_height;
        }
        mimic_ui.surfaces[SV_SPELL_UI_MIMIC].row_height=small?ui->mimic_layout.compact_row_height:surface->row_height;
        ui=&mimic_ui;surface=&ui->surfaces[SV_SPELL_UI_MIMIC];n->row_height=surface->row_height;
    }
    bool choice_only=immunity||v->flow==SV_SPELL_FLOW_BREATH_PREFERENCE;
    bool named=v->flow==SV_SPELL_FLOW_SCHOOL||v->flow==SV_SPELL_FLOW_MIMIC||technique||v->flow==SV_SPELL_FLOW_BREATH_PREFERENCE;
    int width=0,height=0;if(!SDL_GetRenderOutputSize(r,&width,&height))return false;
    bool compact=width<ui->compact_width*scale;
    float margin=ui->margin*scale,w=SDL_max(1,SDL_min((immunity?ui->immunity_width:surface->width)*scale,width-2*margin));
    if(mimic&&v->row_count-4<=ui->mimic_layout.single_rows)
        w=SDL_min(w,ui->mimic_layout.single_width*scale);
    float search=named?ui->prompt_height*scale:0;
    float bar=(ui->button_height+2*ui->inset)*scale;
    float chrome=(ui->header_height+ui->ability_help.height)*scale+search+bar+scale;
    float ratio=school&&compact?ui->school_compact_height_ratio:surface->height_ratio;
    float h=SDL_min((immunity?ui->immunity_height:surface->height)*scale,height*ratio);
    if(mimic){
        n->action_columns=2;
        n->power_columns=v->row_count-4<=ui->mimic_layout.single_rows?1:2;
        n->power_rows=(SDL_max(0,v->row_count-4)+n->power_columns-1)/n->power_columns;
        int ah=ui->mimic_layout.action_row_height;
        h=SDL_min(h,chrome+(2*ui->inset+2*ui->table_height+2*ah+
            ui->mimic_layout.group_gap+SDL_max(1,n->power_rows)*n->row_height)*scale);
    }else if(technique||choice_only||v->flow==SV_SPELL_FLOW_STANCE){
        h=SDL_min(h,chrome+(ui->table_height+SDL_max(1,v->row_count)*n->row_height)*scale);
    }
    h=SDL_max(1,SDL_min(h,height-2*margin));
    n->panel=(SDL_FRect){(width-w)/2,(height-h)/2,w,h};
    if(!child&&!sv_ui_fill(r,(SDL_FRect){0,0,width,height},ui->backdrop))return false;
    float head=ui->header_height*scale,hint=ui->ability_help.height*scale;
    if(!sv_ui_dialog_frame(r,n->panel,scale,head,&ui->frame))return false;
    bool limited=choosing_book&&(view.server_flags[1]&8);
    float close=ui->close_width*scale;
    SDL_FRect title={n->panel.x+ui->inset*scale,n->panel.y,n->panel.w-ui->inset*scale-close*(1+limited),head};
    char heading[sizeof(v->title)];snprintf(heading,sizeof(heading),"%s",v->title[0]?v->title:v->flow==SV_SPELL_FLOW_SCHOOL?"CAST A SPELL":v->flow==SV_SPELL_FLOW_BROWSE?"SPELLBOOK":"SPELLS AND ABILITIES");
    for(size_t i=0;heading[i];++i)if(heading[i]>='a'&&heading[i]<='z')heading[i]=(char)SDL_toupper(heading[i]);
    if(!label(r,font,title,heading,ui->title_size,scale,ui->title)||
       !button(n,r,font,CLOSE,(SDL_FRect){n->panel.x+w-close,n->panel.y,close,head},"X",enabled,ui))return false;
    if(limited&&!button(n,r,font,LIMIT,(SDL_FRect){n->panel.x+w-2*close,n->panel.y,close,head},"#",enabled,ui))return false;
    n->help=(SDL_FRect){n->panel.x+scale,n->panel.y+head,w-2*scale,hint};
    SvUiHelp help_content=spells_help(v,choosing_book,school&&n->focus==BOOKS);
    char notice[2*sizeof(v->notice)+1];visual(v->notice,notice,sizeof(notice));help_content.notice=notice;
    if(!sv_ui_help_draw(r,font,n->help,scale,&ui->ability_help,&help_content))return false;
    SDL_FRect band={n->panel.x+scale,n->help.y+hint,w-2*scale,search};
    if(named){
        if(!sv_ui_box(r,band,ui->background,ui->divider))return false;
        if(v->stage==SV_SPELL_TEXT){if(!editor_draw(n,v,r,font,band,enabled,ui))return false;}
        else{
            n->editor=inset(band,ui->gap*scale*.5f);SDL_Color ink;
            bool active=enabled&&(v->stage==SV_SPELL_LIST||choosing_book);
            control(n,NAME,n->editor,active);if(active)sv_cursor_text(r,n->editor);
            SDL_FPoint mouse=pointer(r);SDL_FRect text_box;
            if(!field_text_box(font,n->editor,ui->text_size,scale,ui->gap*scale,&text_box))return false;
            if(!sv_ui_control_draw(r,(SvUiControl){NAME,n->editor,active},&ui->field,
                SDL_PointInRectFloat(&mouse,&n->editor),n->focus==NAME,&ink)||
               !sv_ui_help_search_label(r,font,text_box,school?"Find a spell by name…":technique?"Find a technique by name…":
                    v->flow==SV_SPELL_FLOW_BREATH_PREFERENCE?"Find an element by name…":immunity?"Find an immunity by name…":"Find a power by name…",
                    scale,&ui->ability_help))return false;
        }
    }
    SDL_FRect body={n->panel.x+scale,band.y+search,w-2*scale,SDL_max(1,h-chrome)};
    n->action_bar=(SDL_FRect){body.x,body.y+body.h,body.w,bar};
    bool list_enabled=enabled&&v->stage==SV_SPELL_LIST;
    if(v->flow==SV_SPELL_FLOW_RUNE){
        if(!rune_draw(n,v,r,font,serif,body,list_enabled,ui))return false;
    }else if(mimic){
        if(!mimic_draw(n,app,v,r,font,body,list_enabled,ui))return false;
    }else if(technique||choice_only||v->flow==SV_SPELL_FLOW_STANCE){
        if(!list_draw(n,app,v,r,font,body,0,v->row_count,false,false,list_enabled,ui))return false;
    }else{
        SDL_FRect list=body,detail={0},book={0};
        if(school){float bw=body.w*ui->book_ratio;book=(SDL_FRect){body.x,body.y,bw,body.h};list.x+=bw;list.w-=bw;}
        if(school&&compact){
            float dh=body.h*ui->compact_detail_ratio;book.w=body.w*ui->compact_book_ratio;book.h=body.h-dh;
            list=(SDL_FRect){body.x+book.w,body.y,body.w-book.w,book.h};
            detail=(SDL_FRect){body.x,body.y+book.h,body.w,dh};
        }else if(compact){
            float dh=list.h*surface->detail_ratio;detail=(SDL_FRect){list.x,list.y+list.h-dh,list.w,dh};list.h-=dh;
        }else{
            float dw=list.w*surface->detail_ratio;detail=(SDL_FRect){list.x+list.w-dw,list.y,dw,list.h};list.w-=dw;
        }
        if(school&&!book_draw(n,app,v,r,font,book,enabled&&(v->stage==SV_SPELL_LIST||choosing_book),ui))return false;
        if(!list_draw(n,app,v,r,font,list,0,v->row_count,school,school,list_enabled,ui)||
           !detail_draw(n,v,r,font,serif,detail,enabled,ui))return false;
    }
    if(!sv_ui_box(r,n->action_bar,ui->background,ui->divider))return false;
    float gap=ui->gap*scale,bh=ui->button_height*scale,bw=SDL_min(ui->button_width*scale,(body.w-2*ui->inset*scale-2*gap)/3);
    SDL_FRect use={body.x+body.w-ui->inset*scale-bw,n->action_bar.y+ui->inset*scale,bw,bh};
    SDL_FRect find={use.x-bw-gap,use.y,bw,bh};
    bool text=v->stage==SV_SPELL_TEXT,confirm=v->stage==SV_SPELL_CONFIRM;
    const char *action=text||v->choose_only?"SELECT / Enter":v->browse?"DESCRIBE / Enter":school?"CAST / Enter":
        v->flow==SV_SPELL_FLOW_STANCE?"APPLY / Enter":immunity?"SET IMMUNITY":v->flow==SV_SPELL_FLOW_BREATH_PREFERENCE?"SET ELEMENT":"USE / Enter";
    if(confirm){
        if(!button(n,r,font,YES,find,"YES",enabled,ui)||!button(n,r,font,NO,use,"NO",enabled,ui))return false;
    }else{
        if(!button(n,r,font,USE,use,action,enabled&&(text||(list_enabled&&v->row_count>0)),ui))return false;
        if(v->flow==SV_SPELL_FLOW_RUNE&&v->step>0&&
           !button(n,r,font,BACK,(SDL_FRect){body.x+ui->inset*scale,use.y,bw,bh},"BACK / Backspace",list_enabled,ui))return false;
        if(text){if(!button(n,r,font,NO,find,"CANCEL / Esc",enabled,ui))return false;}
        else if(v->browse||v->flow==SV_SPELL_FLOW_LEGACY||v->flow==SV_SPELL_FLOW_GHOST){
            if(!button(n,r,font,DESCRIBE,find,v->browse?"SHARE / A-Z":"ALTERNATE / A-Z",list_enabled&&v->row_count>0,ui))return false;
        }
    }
    n->valid=enabled;return true;
}

static void select_row(SvApp *app,uint64_t generation,const SvSpellView *v,int row)
{
    if(row>=0&&row<v->row_count)(void)sv_app_spells_move(app,generation,row-v->selected);
}
static void book_move(SvNativeSpells *n,SvApp *app,uint64_t generation,const SvSpellView *v,int delta,bool first,bool last)
{
    int current=sv_app_spells_choosing_book(app)?n->book_selected:-1;
    if(!sv_app_spells_choosing_book(app))for(int i=0;i<n->book_count;++i)if(n->book_slots[i]==v->book_slot)current=i;
    if(!n->book_count||n->book_slots[0]<0)return;
    int next=first?0:last?n->book_count-1:SDL_clamp((current<0?0:current)+delta,0,n->book_count-1);
    if(sv_app_spells_choosing_book(app)){n->book_selected=next;return;}
    if(n->book_slots[next]!=v->book_slot)(void)sv_app_spells_book_pick(app,generation,n->book_slots[next]);
}
static SvResult activate(SvApp *app,uint64_t generation,const SvSpellView *v,int id)
{
    if(id>=RUNE_BACK&&id<RUNE_BACK+3){
        int target=id==RUNE_BACK?0:id==RUNE_BACK+1?2:3;
        while(sv_app_spells_view(app)->flow==SV_SPELL_FLOW_RUNE&&sv_app_spells_view(app)->step>target){
            SvResult result=sv_app_spells_key(app,generation,8);if(result!=SV_OK)return result;
        }
        return SV_OK;
    }
    if(id==BOOKS)return SV_OK;
    if(id==CLOSE)return sv_app_spells_key(app,generation,27);
    if(id==USE)return v->stage==SV_SPELL_TEXT?sv_app_spells_edit(app,generation,SV_EDIT_ACCEPT):sv_app_spells_pick(app,generation,v->selected,false);
    if(id==DESCRIBE)return sv_app_spells_pick(app,generation,v->selected,true);
    if(id==BACK)return sv_app_spells_key(app,generation,8);
    if(id==NAME)return v->stage==SV_SPELL_TEXT?SV_OK:sv_app_spells_key(app,generation,'@');
    if(id==LIMIT)return sv_app_spells_key(app,generation,'#');
    if(id==YES||id==NO){
        if(v->stage==SV_SPELL_TEXT)return sv_app_spells_edit(app,generation,id==YES?SV_EDIT_ACCEPT:SV_EDIT_CANCEL);
        return sv_app_spells_confirm(app,generation,id==YES);
    }
    return SV_WAITING;
}
bool sv_native_spells_event(SvNativeSpells *n,SvApp *app,SvAppView view,SDL_Renderer *r,
    const SDL_Event *event,bool suspended)
{
    const SvSpellView *v=sv_app_spells_view(app);
    bool choosing_book=sv_app_spells_choosing_book(app)&&
        (view.item_selector.phase==SV_ITEM_SELECT_PICK||view.item_selector.phase==SV_ITEM_SELECT_CLOSED);
    if(!v||v->stage==SV_SPELL_CLOSED||(v->stage==SV_SPELL_ITEM&&!choosing_book)||
       v->stage==SV_SPELL_DIRECTION||v->stage==SV_SPELL_READY||suspended)return false;
    bool mouse=event->type==SDL_EVENT_MOUSE_MOTION||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||
        event->type==SDL_EVENT_MOUSE_BUTTON_UP||event->type==SDL_EVENT_MOUSE_WHEEL;
    if(!n->valid||n->generation!=view.generation){n->drag=0;return mouse;}
    if(n->revision!=v->revision){
        n->drag=0;
        bool same=n->sequence==v->sequence&&n->flow==v->flow&&n->stage==v->stage&&n->step==v->step&&
            n->book_slot==v->book_slot&&n->row_count==v->row_count;
        for(int i=0;same&&i<v->row_count;++i)if(n->row_ids[i]!=v->rows[i].id)same=false;
        if(mouse&&!same)return true;
        if(!mouse&&(event->type!=SDL_EVENT_KEY_DOWN||(!choosing_book&&v->stage!=SV_SPELL_LIST)))return false;
    }
    bool school=v->flow==SV_SPELL_FLOW_SCHOOL||v->flow==SV_SPELL_FLOW_BROWSE;
    /* A C021 name/letter choice can finish before another frame is drawn.
     * Retire source focus once, without changing the displayed-frame identity. */
    if(n->choosing_book&&!choosing_book&&v->stage==SV_SPELL_LIST)n->focus=LIST;
    n->choosing_book=choosing_book;
    if(school&&(choosing_book||v->stage==SV_SPELL_LIST)&&n->focus==BOOKS&&
       (event->type==SDL_EVENT_KEY_DOWN||event->type==SDL_EVENT_TEXT_INPUT)){
        unsigned char letter=0;
        if(event->type==SDL_EVENT_KEY_DOWN&&!(event->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI))){
            SDL_Keycode key=event->key.key;
            bool upper=((event->key.mod&SDL_KMOD_SHIFT)!=0)^((event->key.mod&SDL_KMOD_CAPS)!=0);
            if(key>='a'&&key<='z')letter=(unsigned char)(key-(upper?32:0));
            else if(key==SDLK_SLASH&&!(event->key.mod&SDL_KMOD_SHIFT))letter='/';
        }else if(event->type==SDL_EVENT_TEXT_INPUT&&event->text.text&&event->text.text[0]&&!event->text.text[1])
            letter=(unsigned char)event->text.text[0];
        if(letter=='/'){
            if(event->type!=SDL_EVENT_KEY_DOWN||!event->key.repeat)n->book_equipment=!n->book_equipment;
            if(event->type==SDL_EVENT_KEY_DOWN)n->companion_text=letter;
            return true;
        }
        int index=letter>='a'&&letter<='z'?letter-'a':letter>='A'&&letter<='Z'?letter-'A':-1;
        int slot=index<0?-1:index+(n->book_equipment?SV_ITEM_EQUIPMENT:0);
        if(slot>=0){
            if(event->type==SDL_EVENT_KEY_DOWN)n->companion_text=letter;
            if(event->type!=SDL_EVENT_KEY_DOWN||!event->key.repeat){
                for(int i=0;i<n->book_count;++i)if(n->book_slots[i]==slot){
                    (void)sv_app_spells_book_pick(app,view.generation,slot);
                    if(sv_app_spells_view(app)->stage==SV_SPELL_LIST){n->focus=LIST;n->choosing_book=false;}
                    break;
                }
            }
            return true;
        }
    }
    if(event->type==SDL_EVENT_KEY_DOWN&&v->stage==SV_SPELL_TEXT&&event->key.key==SDLK_TAB){
        if(!event->key.repeat){
            bool back=(event->key.mod&SDL_KMOD_SHIFT)!=0;
            n->focus=back?(n->focus==FIELD?NO:n->focus==NO?USE:FIELD):
                (n->focus==FIELD?USE:n->focus==USE?NO:FIELD);
        }
        return true;
    }
    if(event->type==SDL_EVENT_KEY_DOWN&&v->stage==SV_SPELL_TEXT&&n->focus!=FIELD&&
       (event->key.key==SDLK_RETURN||event->key.key==SDLK_KP_ENTER)){
        if(!event->key.repeat)(void)activate(app,view.generation,v,n->focus);return true;
    }
    if(event->type==SDL_EVENT_KEY_DOWN&&v->stage!=SV_SPELL_TEXT){
        SDL_Keycode key=sv_menu_key(event->key.key);
        if(school&&key==SDLK_TAB){
            if(choosing_book){if(!event->key.repeat)n->focus=n->focus==BOOKS?NAME:n->focus==NAME?CLOSE:BOOKS;return true;}
            static const int stops[]={BOOKS,LIST,DETAIL,USE,DESCRIBE,NAME,CLOSE};int at=-1;
            for(size_t i=0;i<SDL_arraysize(stops);++i)if(stops[i]==n->focus)at=(int)i;
            if(!event->key.repeat){
                int delta=(event->key.mod&SDL_KMOD_SHIFT)?-1:1;
                for(size_t tries=0;tries<SDL_arraysize(stops);++tries){
                    at=(at+delta+(int)SDL_arraysize(stops))%(int)SDL_arraysize(stops);
                    int next=stops[at];
                    if(next==LIST||next==DETAIL||sv_ui_control_enabled(n->controls,n->control_count,next)){n->focus=next;break;}
                }
            }
            return true;
        }
        if(v->stage==SV_SPELL_CONFIRM&&(key==SDLK_LEFT||key==SDLK_RIGHT||key==SDLK_UP||key==SDLK_DOWN)){
            n->focus=key==SDLK_LEFT||key==SDLK_UP?YES:NO;return true;
        }
        if(key==SDLK_TAB||key==SDLK_LEFT||key==SDLK_RIGHT){
            if(school&&(key==SDLK_LEFT||key==SDLK_RIGHT)){
                if(choosing_book){n->focus=BOOKS;return true;}
                if(key==SDLK_LEFT&&!v->fixed_book){n->focus=BOOKS;n->book_equipment=v->book_slot>=SV_ITEM_EQUIPMENT;}
                else if(!choosing_book)n->focus=LIST;
            }else if(v->flow==SV_SPELL_FLOW_RUNE&&(key==SDLK_LEFT||key==SDLK_RIGHT)){
                if(key==SDLK_LEFT&&v->step==1)(void)sv_app_spells_key(app,view.generation,8);
                if(key==SDLK_RIGHT&&v->step==0&&!event->key.repeat)
                    (void)sv_app_spells_pick(app,view.generation,v->selected,false);
                n->focus=LIST;
            }else if(v->flow==SV_SPELL_FLOW_MIMIC&&v->step==0&&v->row_count>=4&&(key==SDLK_LEFT||key==SDLK_RIGHT)){
                int next=v->selected;
                int columns=SDL_max(1,n->power_columns),rows=SDL_max(1,n->power_rows);
                if(next<4){
                    int col=next/2;
                    if(key==SDLK_LEFT&&col>0)next-=2;
                    else if(key==SDLK_RIGHT&&col+1<SDL_max(1,n->action_columns))next+=2;
                }else{
                    int col=(next-4)/rows;
                    if(key==SDLK_LEFT&&col>0)next-=rows;
                    else if(key==SDLK_RIGHT&&col+1<columns)next=SDL_min(next+rows,v->row_count-1);
                }
                select_row(app,view.generation,v,next);n->focus=LIST;
            }else if(!event->key.repeat){
                if(key==SDLK_TAB)n->focus=sv_ui_control_step(n->controls,n->control_count,n->focus,(event->key.mod&SDL_KMOD_SHIFT)!=0);
                else n->focus=LIST;
            }
            return true;
        }
        if(key==SDLK_UP||key==SDLK_DOWN||key==SDLK_PAGEUP||key==SDLK_PAGEDOWN||key==SDLK_HOME||key==SDLK_END){
            if(school&&n->focus==BOOKS){
                int delta=key==SDLK_UP?-1:key==SDLK_DOWN?1:key==SDLK_PAGEUP?-n->scroll_lines:n->scroll_lines;
                book_move(n,app,view.generation,v,delta,key==SDLK_HOME,key==SDLK_END);
            }else if(n->focus==DETAIL){
                int delta=key==SDLK_UP?-n->row_height*n->scale:key==SDLK_DOWN?n->row_height*n->scale:
                    key==SDLK_PAGEUP?-(int)n->detail.h:key==SDLK_PAGEDOWN?(int)n->detail.h:0;
                n->detail_scroll=key==SDLK_HOME?0:key==SDLK_END?n->detail_max:
                    sv_ui_scroll_set(n->detail_scroll+delta,n->detail_max);
            }else{
                int begin=0,end=v->row_count;
                if(v->flow==SV_SPELL_FLOW_MIMIC&&v->step==0&&v->row_count>=4){if(v->selected<4){begin=v->selected/2*2;end=SDL_min(begin+2,4);}
                    else {int rows=SDL_max(1,n->power_rows);begin=4+(v->selected-4)/rows*rows;end=SDL_min(begin+rows,v->row_count);}}
                int page=SDL_max(1,(int)(n->list.h/SDL_max(1,n->row_height*n->scale)));
                int delta=key==SDLK_UP?-1:key==SDLK_DOWN?1:key==SDLK_PAGEUP?-page:key==SDLK_PAGEDOWN?page:0;
                int next=key==SDLK_HOME?begin:key==SDLK_END?end-1:SDL_clamp(v->selected+delta,begin,end-1);
                if(v->flow==SV_SPELL_FLOW_MIMIC&&v->step==0&&v->row_count>4){
                    int rows=SDL_max(1,n->power_rows);
                    if(key==SDLK_DOWN&&v->selected<4&&v->selected%2==1)
                        next=SDL_min(4+SDL_min(v->selected/2,SDL_max(1,n->power_columns)-1)*rows,v->row_count-1);
                    else if(key==SDLK_UP&&v->selected>=4&&(v->selected-4)%rows==0)
                        next=SDL_min((v->selected-4)/rows,1)*2+1;
                }
                select_row(app,view.generation,v,next);n->focus=LIST;
            }
            return true;
        }
        if(key==SDLK_RETURN||key==SDLK_KP_ENTER){
            if(!event->key.repeat){
                if(n->focus==BOOKS){
                    if(choosing_book&&n->book_selected>=0&&n->book_selected<n->book_count)
                        (void)sv_app_spells_book_pick(app,view.generation,n->book_slots[n->book_selected]);
                    n->focus=LIST;return true;}
                if(n->focus>=BOOK_ROW){int index=n->focus-BOOK_ROW;
                    if(index<n->book_count)(void)sv_app_spells_book_pick(app,view.generation,n->book_slots[index]);n->focus=LIST;return true;}
                if(n->focus>=ROW){(void)sv_app_spells_pick(app,view.generation,n->focus-ROW,false);return true;}
                int id=n->focus==LIST||n->focus==DETAIL?USE:n->focus;
                if(v->stage==SV_SPELL_CONFIRM)id=n->focus==YES?YES:NO;
                (void)activate(app,view.generation,v,id);
                if(id==NAME&&sv_app_spells_view(app)->stage==SV_SPELL_TEXT)n->focus=FIELD;
            }
            return true;
        }
    }
    if(!mouse)return false;
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(r));SDL_FPoint p={0};
    if(event->type==SDL_EVENT_MOUSE_WHEEL)p=(SDL_FPoint){event->wheel.mouse_x*density,event->wheel.mouse_y*density};
    else if(event->type==SDL_EVENT_MOUSE_MOTION)p=(SDL_FPoint){event->motion.x*density,event->motion.y*density};
    else p=(SDL_FPoint){event->button.x*density,event->button.y*density};
    if(event->type==SDL_EVENT_MOUSE_WHEEL){
        float direction=event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1:1;
        int delta=-(int)(event->wheel.y*direction*n->scroll_lines);
        if(SDL_PointInRectFloat(&p,&n->books)&&(v->flow==SV_SPELL_FLOW_SCHOOL||v->flow==SV_SPELL_FLOW_BROWSE)){
            book_move(n,app,view.generation,v,delta,false,false);n->focus=BOOKS;
        }else if(SDL_PointInRectFloat(&p,&n->detail))n->detail_scroll=sv_ui_scroll_set(n->detail_scroll+(int)(delta*n->row_height*n->scale),n->detail_max);
        else if(v->stage==SV_SPELL_LIST){
            int begin=0,end=v->row_count;
            if(v->flow==SV_SPELL_FLOW_MIMIC&&v->step==0&&v->row_count>4){if(SDL_PointInRectFloat(&p,&n->actions))end=4;else begin=4;}
            select_row(app,view.generation,v,SDL_clamp(v->selected+delta,begin,end-1));
        }
        return true;
    }
    if(event->type==SDL_EVENT_MOUSE_BUTTON_UP){n->drag=0;return true;}
    if(event->type==SDL_EVENT_MOUSE_MOTION){
        if(n->drag==DETAIL)n->detail_scroll=sv_ui_scroll_drag(n->detail_track,n->detail_thumb,p.y,n->grab,n->detail_max);
        else if(n->drag==LIST&&n->track.h>0){
            float amount=SDL_clamp((p.y-n->track.y-n->grab)/SDL_max(1,n->track.h-n->thumb.h),0.f,1.f);
            select_row(app,view.generation,v,(int)SDL_roundf(amount*SDL_max(0,v->row_count-1)));
        }
        return true;
    }
    if(event->button.button!=SDL_BUTTON_LEFT)return true;
    if(SDL_PointInRectFloat(&p,&n->detail_thumb)){n->drag=DETAIL;n->grab=p.y-n->detail_thumb.y;return true;}
    if(SDL_PointInRectFloat(&p,&n->thumb)){n->drag=LIST;n->grab=p.y-n->thumb.y;return true;}
    const SvUiControl *c=sv_ui_control_at(n->controls,n->control_count,p);
    if(c){
        n->focus=c->id;
        if(c->id>=BOOK_ROW){
            if(n->book_revision==sv_items_revision(sv_app_items(app))){
                int index=c->id-BOOK_ROW;if(index<n->book_count)(void)sv_app_spells_book_pick(app,view.generation,n->book_slots[index]);
            }
            n->focus=sv_app_spells_view(app)->stage==SV_SPELL_LIST?LIST:BOOKS;
            n->choosing_book=sv_app_spells_choosing_book(app);
        }else if(c->id>=ROW){
            int row=c->id-ROW;select_row(app,view.generation,v,row);n->focus=LIST;
            if(event->button.clicks>1)(void)sv_app_spells_pick(app,view.generation,row,false);
        }else if(c->id==NAME&&v->stage==SV_SPELL_TEXT)n->focus=FIELD;
        else if(c->id!=DETAIL&&c->id!=FIELD){
            (void)activate(app,view.generation,v,c->id);
            if(c->id==NAME&&sv_app_spells_view(app)->stage==SV_SPELL_TEXT)n->focus=FIELD;
        }
        return true;
    }
    if(!SDL_PointInRectFloat(&p,&n->panel))(void)sv_app_spells_key(app,view.generation,27);
    return true;
}
