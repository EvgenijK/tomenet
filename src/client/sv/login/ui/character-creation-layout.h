#ifndef SV_UI_CHARACTER_CREATION_LAYOUT_H
#define SV_UI_CHARACTER_CREATION_LAYOUT_H

#include "login/ui/login-layout.h"
#include "login/ui/character-creation-config.h"
#include "login/creation/birth-interaction.h"

static inline SvLoginLayout sv_creation_shell_layout(const SvLoginShellUi *shell,
    const SvCreationLayoutUi *ui,float width,float height)
{
    /* Creation has no compact realm-link footer. */
    return sv_login_shell_layout(shell,width,height,SDL_min(width-2*ui->outer_inset,ui->max_width),false);
}
/* Character rows retain server order. first is a presentation scroll offset. */
static const char sv_name_intro_text[]="Name your new adventurer. Leave the field blank and choose Random for inspiration.";
static inline unsigned sv_name_intro_lines(float width,int size)
{
    unsigned columns=(unsigned)(width/(size*.61f));if(!columns)columns=1;
    size_t at=0,length=sizeof(sv_name_intro_text)-1;unsigned lines=0;
    while(at<length) {
        size_t count=length-at;if(count>columns)count=columns;
        if(at+count<length) {size_t split=count;while(split && sv_name_intro_text[at+split]!=' ')--split;if(split)count=split;}
        at+=count;while(sv_name_intro_text[at]==' ')++at;++lines;
    }
    return lines;
}
static inline SvCharacterLayout sv_character_name_layout(const SvCreationLayoutUi *ui,
    SvLoginLayout shell,float text_inset)
{
    SvCharacterLayout c = {.name_text_inset=text_inset};
    SvLoginRect p = shell.panel;
    bool short_height = shell.short_height;
    float side = shell.compact ? ui->compact_summary_width : ui->summary_width;
    float stage = p.x + side + ui->inset + ui->stage_gap + (shell.compact ? -1 : 3);
    float stage_width = p.x+p.w-ui->inset-2-stage;
    unsigned intro_lines = sv_name_intro_lines(stage_width,ui->intro_size);
    float intro_step = ui->intro_size*(short_height?1.35f:1.5f);
    float name_top = ui->summary_top+(short_height?75.25f:94.1f)+(intro_lines-1)*intro_step;
    float name_width = SDL_min(ui->name_width,stage_width-ui->random_gap-ui->random_width);
    c.summary = (SvLoginRect){p.x+ui->inset,p.y+ui->summary_top,side,p.h-ui->summary_top-ui->footer_height-19};
    c.name = (SvLoginRect){stage,p.y+name_top,name_width,ui->name_height};
    c.random = (SvLoginRect){c.name.x+c.name.w+ui->random_gap,c.name.y,ui->random_width,ui->name_height};
    c.footer = (SvLoginRect){p.x,p.y+p.h-ui->footer_height,p.w,ui->footer_height};
    float y=p.y+p.h-ui->button_height-ui->button_bottom;
    c.back = (SvLoginRect){p.x+ui->inset,y,ui->back_width,ui->button_height};
    c.enter = (SvLoginRect){p.x+p.w-ui->inset-ui->continue_width,y,ui->continue_width,ui->button_height};
    c.hint = (SvLoginRect){c.back.x+c.back.w+20,y+9,c.enter.x-c.back.x-c.back.w-30,16};
    return c;
}
/* Birth presentation: summary left, independent choices/detail viewports.
 * The interaction owns IDs and ordering; these rectangles own only geometry. */
typedef struct {
    SvLoginRect panel, summary, heading, choices, detail, footer, guidance;
    SvLoginRect back, quit, random, dna, automatic, guide, confirm;
    SvLoginRect warning, warning_cancel, warning_confirm;
    unsigned columns, rows;
    float row_height, choice_gap;
} SvBirthLayout;
static const char *const sv_class_guidance_prefix[]={
    "Close-combat classes (especially warrior) are recommended for beginners.",
    "Ranged-combat classes are harder for beginners:","Not recommended for beginners:"};
static const char *const sv_class_guidance_suffix[]={""," Archer and Ranger."," Istar, Priest, Adventurer, Shaman, Runemaster."};
static inline float sv_class_guidance_height(float width,int size)
{
    unsigned columns=(unsigned)((width-26)/(size*.61f));if(!columns)columns=1;
    unsigned lines=0;
    for(unsigned i=0;i<3;++i) {
        char text[160];size_t used=0;
        const char *parts[]={sv_class_guidance_prefix[i],sv_class_guidance_suffix[i]};
        for(unsigned part=0;part<2;++part)for(size_t n=0;parts[part][n] && used+1<sizeof(text);++n)text[used++]=parts[part][n];
        text[used]=0;size_t at=0;
        while(at<used) {
            size_t count=used-at;if(count>columns)count=columns;
            if(at+count<used){size_t split=count;while(split && text[at+split]!=' ')--split;if(split)count=split;}
            at+=count;while(text[at]==' ')++at;++lines;
        }
    }
    return 22+lines*size*1.5f+10;
}
static const char sv_birth_trait_intro[]="Some races have a lineage or spiritual path; others continue without one.";
static const char sv_birth_sex_intro[]="This choice identifies the character and does not restrict classes or races.";
static const char sv_birth_body_intro[]="A body modification changes important equipment and movement rules.";
static const char sv_birth_mode_intro[]="Game mode determines lives, social restrictions and victory rules.";
static const char sv_birth_normal_copy[]="Use the normal body and equipment slots of the selected race.";
static const char sv_birth_bat_copy[]="Faster and vampiric, but unable to wear some equipment. Not recommended for shapeshifters or Archers.";
static inline unsigned sv_birth_card_lines(const char *text,unsigned columns)
{
    unsigned lines=0;size_t at=0;if(!columns)columns=1;
    while(text[at]) {
        size_t count=strlen(text+at);if(count>columns)count=columns;
        if(text[at+count]) {size_t split=count;while(split && text[at+split]!=' ')--split;if(split)count=split;}
        at+=count;while(text[at]==' ')++at;++lines;
    }
    return lines;
}
static inline SvBirthLayout sv_birth_layout(const SvLoginShellUi *login_shell,
    const SvCreationLayoutUi *ui,float width,float height,SvBirthOwner owner)
{
    SvLoginLayout shell=sv_creation_shell_layout(login_shell,ui,width,height);
    SvBirthLayout b={.panel=shell.panel,.choice_gap=ui->option_gap};
    SvLoginRect p=b.panel;
    float side=shell.compact?ui->compact_summary_width:ui->summary_width;
    float footer_height=shell.compact?ui->compact_footer_height:ui->footer_height;
    b.footer=(SvLoginRect){p.x,p.y+p.h-footer_height,p.w,footer_height};
    b.summary=(SvLoginRect){p.x+ui->inset,p.y+ui->summary_top,side,b.footer.y-p.y-ui->summary_top-19};
    float x=b.summary.x+side+ui->stage_gap,w=p.x+p.w-x-ui->inset-2;
    float stage=p.y+ui->summary_top;
    b.heading=(SvLoginRect){x,stage+4,w,57};
    float available=p.h-ui->summary_top-ui->footer_height-104;
    bool cards=owner==SV_BIRTH_SEX || owner==SV_BIRTH_BODY || owner==SV_BIRTH_MODE;
    bool detail=owner>=SV_BIRTH_CLASS && owner<=SV_BIRTH_STATS && owner!=SV_BIRTH_BODY;
    float list_height=detail?(available-ui->detail_gap)*(ui->list_share/100.f):available;
    b.choices=(SvLoginRect){x,stage+64,w,list_height};
    b.detail=(SvLoginRect){x,b.choices.y+list_height+ui->detail_gap,w,0};
    b.columns=owner==SV_BIRTH_STATS || (shell.compact && (owner==SV_BIRTH_RACE || owner==SV_BIRTH_TRAIT))?1:
        cards?2:owner==SV_BIRTH_CLASS?(width>1600?4:2):(w>800?3:2);
    b.row_height=ui->option_row_height;
    if(owner==SV_BIRTH_CLASS) {
        b.guidance=(SvLoginRect){x,stage+42,w,sv_class_guidance_height(w,ui->intro_size)};
        b.choices.y=b.guidance.y+b.guidance.h+ui->detail_gap;
    } else if(owner==SV_BIRTH_RACE || owner==SV_BIRTH_TRAIT) {
        unsigned trait_lines=sv_birth_card_lines(sv_birth_trait_intro,(unsigned)(w/(ui->intro_size*.61f)));
        b.choices.y=stage+(owner==SV_BIRTH_RACE?42:72+(trait_lines-1)*ui->intro_size*1.5f);
    } else if(cards) {
        b.heading.x+=3;b.heading.w-=3;
        b.choices.x+=3;b.choices.w+=5;w-=3;
        unsigned columns=(unsigned)(w/(ui->intro_size*.61f));
        unsigned lines=sv_birth_card_lines(owner==SV_BIRTH_SEX?sv_birth_sex_intro:owner==SV_BIRTH_BODY?sv_birth_body_intro:sv_birth_mode_intro,columns);
        b.choices.y=b.heading.y+33+lines*ui->intro_size*1.5f+18;
        b.choices.h=b.footer.y-20-b.choices.y;
        /* The shared grid row grows to fit the longer description. */
        unsigned copy_columns=(unsigned)((w/2-32)/(13.5f*.61f));
        unsigned copy_lines=owner==SV_BIRTH_SEX?1:
            sv_birth_card_lines(owner==SV_BIRTH_BODY?sv_birth_bat_copy:"Special player-versus-player rules replace normal victory.",copy_columns);
        float card_height=20+16.8f+4+copy_lines*18.225f;
        b.row_height=SDL_max(card_height,ui->card_min_height)+ui->option_gap;
    } else if(owner==SV_BIRTH_STATS) {
        b.choices.y=stage+124;
        b.row_height=ui->stats_row_height;
        b.choice_gap=0;
    } else {
        b.heading.y=stage+7;
    }
    if(detail) {
        /* Long guidance still leaves room for a selectable row in a short window. */
        b.detail.y=SDL_max(b.detail.y,b.choices.y+b.row_height+ui->detail_gap);
        b.choices.h=b.detail.y-b.choices.y-ui->detail_gap;
        b.detail.h=SDL_max(0,b.footer.y-20-b.detail.y);
    }
    b.rows=b.choices.h>0?(unsigned)(b.choices.h/b.row_height):1;
    if(!b.rows)b.rows=1;
    float y=p.y+p.h-ui->button_height-ui->button_bottom;
    b.back=(SvLoginRect){p.x+ui->inset-1,y,ui->back_width,ui->button_height};
    float confirm_width=owner==SV_BIRTH_MODE?ui->create_width:ui->continue_width;
    b.confirm=(SvLoginRect){p.x+p.w-ui->inset-confirm_width,y,confirm_width,ui->button_height};
    b.warning=(SvLoginRect){p.x+(p.w-ui->notice_width)/2,p.y+(p.h-ui->notice_height)/2,ui->notice_width,ui->notice_height};
    float warning_y=b.warning.y+b.warning.h-ui->button_height-ui->notice_inset;
    b.warning_cancel=(SvLoginRect){b.warning.x+ui->notice_inset,warning_y,ui->notice_button_width,ui->button_height};
    b.warning_confirm=(SvLoginRect){b.warning.x+b.warning.w-ui->notice_inset-2-ui->notice_button_width,
        warning_y,ui->notice_button_width,ui->button_height};
    return b;
}
static inline SvLoginRect sv_birth_choice_rect(SvBirthLayout b,unsigned position,unsigned first)
{
    unsigned offset=position-first;
    float cell=b.choices.w/b.columns;
    return (SvLoginRect){b.choices.x+(offset%b.columns)*cell,
        b.choices.y+(offset/b.columns)*b.row_height,cell-b.choice_gap,b.row_height-b.choice_gap};
}
/* Columns and +/- hit boxes share the reference table geometry. */
static inline const SvCreationStatsDensityUi *sv_birth_stat_density(const SvCreationStatsLayoutUi *ui, float width)
{
    return width < ui->compact_max_width ? &ui->compact : &ui->regular;
}

static inline SvLoginRect sv_birth_stat_cell(const SvCreationStatsLayoutUi *ui,SvLoginRect row,unsigned column)
{
    const SvCreationStatsDensityUi *density=sv_birth_stat_density(ui,row.w);
    float gap=density->gap;
    float widths[8]={0,density->base_width,density->adjustment_width,density->adjustment_width,
        density->separator_width,density->current_width,density->buttons_width,0};
    float flex=SDL_max(0,row.w-2*ui->inset-gap*7);
    for(unsigned i=1;i<7;++i)flex-=widths[i];
    flex=SDL_max(0,flex);
    widths[0]=flex/1.9f;widths[7]=flex-widths[0];
    float x=row.x+ui->inset;for(unsigned i=0;i<column;++i)x+=widths[i]+gap;
    return (SvLoginRect){x,row.y,widths[column],row.h};
}
static inline SvLoginRect sv_birth_stat_button(const SvCreationLayoutUi *ui,SvLoginRect row,bool plus)
{
    SvLoginRect cell=sv_birth_stat_cell(&ui->stats_table,row,6);
    float size=ui->stat_button_size,gap=ui->stat_button_gap;
    float x=cell.x+(cell.w-2*size-gap)/2;
    if(plus)x+=size+gap;
    return (SvLoginRect){x,row.y+(row.h-size)/2,size,size};
}

#endif
