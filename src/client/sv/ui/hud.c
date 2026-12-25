#include "ui/hud.h"
#include "input/menu-key.h"
#include "ui/widget-settings-config.h"
#include "ui/cursor.h"
#include "ui/document.h"
#include "ui/frame.h"
#include "ui/raster-colour.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "ui/message-text.h"
#include "ui/hud-icons.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
static const SDL_Color ink={209,203,187,255}, muted={130,127,116,255};
static const SDL_Color green={73,212,67,255}, red={233,70,56,255}, gold={223,189,99,255};
static bool option(const SvSettingsOptions *o,const char *name)
{ int i=sv_settings_option_slot(name);return o&&i>=0&&o->values[i]; }
SvHudPreferences sv_hud_preferences(const SvSettingsConfig *c,const SvSettingsOptions *o)
{
    SvHudPreferences p={0};
    p.small=c&&!strcmp(c->layout,"small");p.ui_scale_percent=c?c->ui_scale_percent:100;
    p.widget_visibility=c?c->widget_visibility:SV_WIDGET_DEFAULT;
    if(p.ui_scale_percent<1)p.ui_scale_percent=100;
    const char *bars[]={"hp_bar","mp_bar","st_bar"};
    const char *huge[]={"hp_huge_bar","mp_huge_bar","st_huge_bar","sn_huge_bar","stun_huge_bar"};
    for(int i=0;i<3;++i)p.bar[i]=option(o,bars[i]);
    for(int i=0;i<5;++i)p.huge[i]=option(o,huge[i]);
    p.linear_stats=option(o,"linear_stats");p.solid=option(o,"solid_bars");p.graphics=option(o,"huge_bars_gfx");p.experience_bar=option(o,"exp_bar");
    p.depth_in_feet=option(o,"depth_in_feet");
    return p;
}
static void row(SvHudPresentation *p,const char *label,bool available,const char *fmt,...)
{
    if(p->row_count==SV_HUD_ROWS)return;
    SvHudRow *r=&p->rows[p->row_count++];
    *r=(SvHudRow){0};snprintf(r->label,sizeof(r->label),"%s",label);r->colour=available?ink:muted;
    if(!available){snprintf(r->value,sizeof(r->value),"Awaiting server");return;}
    va_list args;va_start(args,fmt);vsnprintf(r->value,sizeof(r->value),fmt,args);va_end(args);
}
static SDL_Color term_colour(unsigned attribute)
{
    static const SDL_Color palette[16]={{0,0,0,255},{240,240,232,255},{145,150,145,255},{230,144,65,255},
        {197,65,62,255},{69,160,89,255},{82,116,215,255},{159,119,75,255},{92,98,94,255},{245,245,245,255},
        {183,111,211,255},{235,209,92,255},{245,113,100,255},{135,223,131,255},{121,186,239,255},{207,174,120,255}};
    if(attribute==TERM_MULTI)return red;
    return palette[attribute<16?attribute:1];
}
static void colour_last(SvHudPresentation *p,SDL_Color c)
{ if(p->row_count)p->rows[p->row_count-1].colour=c; }
static void source_text(const char *source,char out[SV_STATUS_TEXT])
{
    SvMessage m={0};size_t n=0;while(n<sizeof(m.bytes)-1&&source[n])++n;
    memcpy(m.bytes,source,n);m.length=n;SvMessageText visual=sv_message_text(&m);
    memcpy(out,visual.text,visual.length+1);
}
SvHudLocation sv_hud_location(const SvHud *hud,bool depth_in_feet)
{
    SvHudLocation location={0};
    if(!hud||!sv_hud_has(hud,SV_HUD_DEPTH))return location;
    const SvHudDepth *depth=&hud->depth;
    location.available=true;
    location.next_floor=depth->location[0]=='*';
    location.sector_colour=term_colour(depth->sector_colour);
    location.depth_colour=term_colour(depth->colour);
    if(depth->x==127)snprintf(location.sector,sizeof(location.sector),"Sector (??, ?" "?)");
    else snprintf(location.sector,sizeof(location.sector),"Sector (%d, %d)",depth->x,depth->y);

    char primary[SV_STATUS_TEXT], name[SV_STATUS_TEXT], preposition[SV_STATUS_TEXT];
    source_text(depth->location,primary);
    source_text(depth->location_secondary,name);
    source_text(depth->preposition,preposition);
    if(depth_in_feet)snprintf(location.depth,sizeof(location.depth),"%lld ft",(long long)depth->z*50);
    else snprintf(location.depth,sizeof(location.depth),"Level %d",depth->z);

    const char *place=depth->town && primary[0] && !location.next_floor?primary:
        name[0]?name:location.next_floor?"":primary;
    if(depth->town)snprintf(location.name,sizeof(location.name),"%s",place);
    else if(place[0])
        snprintf(location.name,sizeof(location.name),"%s%s%s",preposition,preposition[0]?" ":"",place);
    return location;
}
static void formatted_last(SvHudPresentation *p,const char *source)
{
    if(!p->row_count)return;SvMessage m={0};
    while(m.length<sizeof(m.bytes)-1&&source[m.length]){m.bytes[m.length]=(unsigned char)source[m.length];++m.length;}
    SvMessageText visual=sv_message_text(&m);SvHudRow *r=&p->rows[p->row_count-1];
    memcpy(r->value,visual.text,visual.length+1);memcpy(r->colours,visual.colors,visual.length);r->formatted=true;
}
static void formatted_prefix(SvHudPresentation *p,const char *source)
{
    if(!p->row_count)return;SvHudRow *r=&p->rows[p->row_count-1];
    char value[SV_HUD_ROW_TEXT];memcpy(value,r->value,sizeof(value));
    formatted_last(p,source);size_t prefix=strlen(r->value);
    memset(r->colours+prefix,1,sizeof(r->colours)-prefix);memcpy(r->value,value,sizeof(value));
}
static const char *food_label(int v)
{ return v<PY_FOOD_FAINT?"Starved":v<PY_FOOD_WEAK?"Starved":v<PY_FOOD_ALERT?"Hungry":v<PY_FOOD_FULL?"Fed":v<PY_FOOD_MAX?"Full":"Gorged"; }
static const char *cut_label(int v)
{ return v>=CUT_MORTAL_WOUND?"Mortal wound":v>=200?"Deep gash":v>=100?"Severe cut":v>=50?"Nasty cut":v>=25?"Bad cut":v>=10?"Light cut":v?"Graze":"Clear"; }
static void prepare_status_formats(SvHudPresentation *p,const SvHud *h)
{
    /* The shared weapon slot follows prt_encumberment: easy > heavy > awkward.
     * Later writes win; the shooter slot independently gives heavy > awkward. */
    static const int slots[]={5,9,10,0,3,4,1,0,0,7,6,8,4,11,2};
    static const int order[]={7,3,8,6,14,4,12,5,0,10,9,11,1,2,13};
    for(int i=0;i<12;++i)p->encumbrance_slots[i]=-1;
    if(sv_hud_has(h,SV_HUD_ENCUMBRANCE))for(size_t i=0;i<SDL_arraysize(order);++i){int flag=order[i];if(h->encumbrance[flag])p->encumbrance_slots[slots[flag]]=flag;}
    /* /snbar is server-authoritative and skill gated. A nine-character star
     * bar discloses only its received segments, never a more precise numeric
     * ratio which the server may also send for the huge-bar representation. */
    char label[SV_STATUS_TEXT];source_text(h->sanity.label,label);p->sanity_bar_segments=-1;
    if(sv_hud_has(h,SV_HUD_SANITY)&&strlen(label)==9){int filled=0;bool valid=true,empty=false;
        for(int i=0;i<9;++i){if(label[i]=='-' )empty=true;else if(label[i]=='*'&&!empty)++filled;else valid=false;}
        if(valid)p->sanity_bar_segments=filled;
    }
    const SvHudExperience *e=&h->experience;
    if(e->maximum_level<e->maximum_player_level)SDL_snprintf(p->level_value,sizeof(p->level_value),"%d (%d)",e->level,e->maximum_player_level);
    else SDL_snprintf(p->level_value,sizeof(p->level_value),"%d",e->level);
    p->level_colour=term_colour(e->level<e->maximum_level?TERM_YELLOW:e->level<PY_MAX_PLAYER_LEVEL?TERM_L_GREEN:e->level<PY_MAX_LEVEL?TERM_L_UMBER:TERM_BLUE);
    p->experience_colour=term_colour(e->current<e->maximum?TERM_YELLOW:e->current<PY_MAX_EXP?TERM_L_GREEN:TERM_L_UMBER);
    double upper=e->advance,span=upper-e->previous;
    if(e->level>=PY_MAX_PLAYER_LEVEL||e->advance<=0||span<=0){upper=PY_MAX_EXP;span=upper-e->previous;}
    double current=(double)e->current+(e->fractional?.5:0);
    p->experience_fraction=span>0?SDL_clamp((current-e->previous)/span,0.,1.):current>=upper?1:0;
    /* No fractional bit is supplied for historical max XP. */
    p->experience_maximum_fraction=span>0?SDL_clamp(((double)e->maximum-e->previous)/span,0.,1.):e->maximum>=upper?1:0;
}
/* PKT_MP uses this signed sentinel for classes without a mana resource.
 * Keep it in the session model; only its presentation is nonnumeric. */
static bool resource_numeric(const SvHud *h,int field)
{
    return sv_hud_has(h,(SvHudField)field)&&
        (field!=SV_HUD_MANA||(h->mana.maximum!=-9999&&h->mana.current!=-9999));
}
static bool pointer_hit(const SvHudPresentation *p,float s,float x,float y,float w,float h)
{return p->pointer_known&&p->pointer_x>=x*s&&p->pointer_x<(x+w)*s&&p->pointer_y>=y*s&&p->pointer_y<(y+h)*s;}
static const char *activity_label(SvActivityDisplay activity)
{
    switch (activity) {
    case SV_ACTIVITY_SEARCHING: return "Searching";
    case SV_ACTIVITY_RESTING: return "Resting";
    case SV_ACTIVITY_PARALYZED: return "Paralyzed";
    case SV_ACTIVITY_STASIS: return "In Stasis";
    case SV_ACTIVITY_SUSPENDED: return "Suspended";
    case SV_ACTIVITY_CLEAR: return "Inactive";
    default: return NULL;
    }
}
static void prepare_rows(SvHudPresentation *p,const SvHud *h,SvActivityDisplay activity)
{
    p->row_count=0;
    const SvHudResource *v[]={&h->hp,&h->mana,&h->stamina};
    const char *labels[]={"Health","Mana","Stamina"};
    for(int i=0;i<3;++i){
        if(sv_hud_has(h,(SvHudField)i)&&!resource_numeric(h,i)){row(p,labels[i],true,"--");colour_last(p,muted);}
        else row(p,labels[i],sv_hud_has(h,(SvHudField)i),"%d / %d%s%s",v[i]->current,v[i]->maximum,v[i]->boosted?"  boosted":"",v[i]->bar?"  bar":"");
    }
    char safe[SV_STATUS_TEXT];source_text(h->sanity.label,safe);
    row(p,"Sanity",sv_hud_has(h,SV_HUD_SANITY),"%s",safe);if(sv_hud_has(h,SV_HUD_SANITY))formatted_last(p,h->sanity.label);if(sv_hud_has(h,SV_HUD_SANITY))colour_last(p,term_colour(h->sanity.attribute));
    if(sv_hud_has(h,SV_HUD_SANITY)&&!h->sanity.numeric_available)row(p,"Sanity values",true,"Not supplied by this server version");
    else row(p,"Sanity values",sv_hud_has(h,SV_HUD_SANITY),"%d / %d",h->sanity.current,h->sanity.maximum);
    if(sv_hud_has(h,SV_HUD_SANITY)&&!h->sanity.damage_available)row(p,"Sanity damage",true,"Not supplied by this server version");
    else row(p,"Sanity damage",sv_hud_has(h,SV_HUD_SANITY),"%d (colour %u)",h->sanity.damage,h->sanity.attribute);
    static const char *stats[]={"Strength","Intelligence","Wisdom","Dexterity","Constitution","Charisma"};
    for(int i=0;i<6;++i){const SvHudStat *s=&h->stats[i];row(p,stats[i],s->available,"%d / %d  base %d  index %d  temp %d%s",s->current,s->maximum,s->base,s->index,s->temporary,s->boosted?" boosted":"");if(s->available)colour_last(p,term_colour(s->current<s->maximum?TERM_YELLOW:s->boosted?TERM_L_BLUE:s->base<118?TERM_L_GREEN:TERM_L_UMBER));}
    row(p,"Armour",sv_hud_has(h,SV_HUD_ARMOUR),"%d %+d%s%s",h->armour.base,h->armour.bonus,h->armour.unknown?" unknown":"",h->armour.boosted?" boosted":"");if(sv_hud_has(h,SV_HUD_ARMOUR))colour_last(p,h->armour.unknown?muted:h->armour.boosted?term_colour(TERM_L_BLUE):green);
    source_text(h->demographics.body,safe);row(p,"Body",sv_hud_has(h,SV_HUD_DEMOGRAPHICS),"%s",safe);
    row(p,"Details",sv_hud_has(h,SV_HUD_DEMOGRAPHICS),"Age %d  Height %d  Weight %d  Social %d",h->demographics.age,h->demographics.height,h->demographics.weight,h->demographics.social_class);
    row(p,"Melee hit / damage",sv_hud_has(h,SV_HUD_COMBAT),"%+d / %+d",h->combat.melee_hit,h->combat.melee_damage);
    row(p,"Ranged hit / damage",sv_hud_has(h,SV_HUD_COMBAT),"%+d / %+d",h->combat.ranged_hit,h->combat.ranged_damage);
    row(p,"Other hit / damage",sv_hud_has(h,SV_HUD_COMBAT),"%+d / %+d",h->combat.hit,h->combat.damage);
    row(p,"Level",sv_hud_has(h,SV_HUD_EXPERIENCE),"%d  max %d  player max %d%s",h->experience.level,h->experience.maximum_level,h->experience.maximum_player_level,h->experience.fractional?" fractional":"");
    row(p,"Experience",sv_hud_has(h,SV_HUD_EXPERIENCE),"%d / %d",h->experience.current,h->experience.maximum);
    row(p,"Exp thresholds",sv_hud_has(h,SV_HUD_EXPERIENCE),"Previous %d  Next %d",h->experience.previous,h->experience.advance);
    row(p,"Gold / bank",sv_hud_has(h,SV_HUD_CURRENCY),"%d / %d",h->currency.carried,h->currency.bank);
    row(p,"Confusion",sv_hud_has(h,SV_HUD_CONFUSION),"%s (%d)",h->confusion?"Confused":"Clear",h->confusion);
    row(p,"Poison",sv_hud_has(h,SV_HUD_POISON),"%s (%d)",h->poison&2?"Diseased":h->poison?"Poisoned":"Clear",h->poison);if(sv_hud_has(h,SV_HUD_POISON)&&h->poison)colour_last(p,term_colour((h->poison&2)||!(h->poison&4)?TERM_ORANGE:TERM_YELLOW));
    row(p,"Study",sv_hud_has(h,SV_HUD_STUDY),"%d",h->study);
    source_text(h->blows.label,safe);
    const char *blows=safe[0]?safe:h->blows.value==255?"Wraith":
#ifdef IND_WRAITH_PROB
        h->blows.value==254?"PbTrav":
#endif
        "Blows / round";
    row(p,"Blows / wraith",sv_hud_has(h,SV_HUD_BLOWS),"%s  %u (colour %u)",blows,h->blows.value,h->blows.attribute);if(sv_hud_has(h,SV_HUD_BLOWS)&&safe[0])formatted_prefix(p,h->blows.label);if(sv_hud_has(h,SV_HUD_BLOWS))colour_last(p,term_colour(h->blows.attribute));
    row(p,"Food",sv_hud_has(h,SV_HUD_FOOD),"%s (%d)",food_label(h->food),h->food);if(sv_hud_has(h,SV_HUD_FOOD))colour_last(p,term_colour(h->food<PY_FOOD_FAINT?TERM_L_RED:h->food<PY_FOOD_WEAK?TERM_ORANGE:h->food<PY_FOOD_ALERT?TERM_YELLOW:h->food<PY_FOOD_MAX?TERM_L_GREEN:TERM_GREEN));
    row(p,"Fear",sv_hud_has(h,SV_HUD_FEAR),"%s (%d)",h->fear?"Afraid":"Clear",h->fear);
    row(p,"Speed",sv_hud_has(h,SV_HUD_SPEED),"%+d%s%s",h->speed,h->speed_boosted?" boosted":"",sv_hud_has(h,SV_HUD_DEPTH)&&h->depth.no_tele?"  No-Tele":"");if(sv_hud_has(h,SV_HUD_SPEED))colour_last(p,term_colour(sv_hud_has(h,SV_HUD_DEPTH)&&h->depth.no_tele?TERM_L_DARK:h->speed_boosted?TERM_L_BLUE:h->speed>0?TERM_L_GREEN:h->speed<0?TERM_L_UMBER:TERM_WHITE));
    row(p,"Cut",sv_hud_has(h,SV_HUD_CUT),"%s (%d)",cut_label(h->cut),h->cut);if(sv_hud_has(h,SV_HUD_CUT)&&h->cut)colour_last(p,term_colour(h->cut>=CUT_MORTAL_WOUND?TERM_L_RED:h->cut>=100?TERM_RED:h->cut>=25?TERM_ORANGE:TERM_YELLOW));
    row(p,"Blind / hallucination",sv_hud_has(h,SV_HUD_BLIND),"%s (%d)",(h->blind&2)&&h->blind!=2?"Blind + hallucinating":h->blind==2?"Hallucinating":h->blind?"Blind":"Clear",h->blind);
    row(p,"Stun",sv_hud_has(h,SV_HUD_STUN),"%s (%d)",h->stun>100?"Knocked out":h->stun>50?"Heavy stun":h->stun?"Stunned":"Clear",h->stun);if(sv_hud_has(h,SV_HUD_STUN)&&h->stun)colour_last(p,term_colour(h->stun>100?TERM_RED:TERM_ORANGE));
    row(p,"Tracked monster",sv_hud_has(h,SV_HUD_MONSTER),h->monster.attribute?"%u / 10 (colour %u)":"Not tracking",h->monster.health,h->monster.attribute);if(sv_hud_has(h,SV_HUD_MONSTER))colour_last(p,h->monster.attribute?term_colour(h->monster.attribute):muted);
    row(p,"AFK",sv_hud_has(h,SV_HUD_AFK),"%s (%d)",h->afk?"Away":"Present",h->afk);
    static const char *enc[]={"Armour burden","Awkward armour","Gloves / helm","Heavy weapon","Heavy shield","Heavy launcher","Icky weapon","Awkward weapon","Two-hand grip","Weight burden","Monk armour","Rogue armour","Awkward launcher","Heavy swim","Heavy tool"};
    for(int i=0;i<15;++i)row(p,enc[i],sv_hud_has(h,SV_HUD_ENCUMBRANCE),"%u",h->encumbrance[i]);
    source_text(h->extra,safe);row(p,"Extra status",sv_hud_has(h,SV_HUD_EXTRA),"%s",safe);if(sv_hud_has(h,SV_HUD_EXTRA))formatted_last(p,h->extra);
    row(p,"Martyr",sv_hud_has(h,SV_HUD_MARTYR),"%s (%d)",h->martyr?"Active":"Clear",h->martyr);
    row(p,"Idle",sv_hud_has(h,SV_HUD_IDLE),"%s (%d)",h->idle?"Idle":"Active",h->idle);
    const char *name = activity_label(activity);
    row(p,"Activity",name != NULL,"%s",name);
    row(p,"Indicators",sv_hud_has(h,SV_HUD_INDICATORS),"0x%08x",(unsigned)h->indicators);
    static const char *bits[]={"Fire resist","Cold resist","Electric resist","Acid resist","Poison resist","Divine resist","ESP","Melee brand","Regeneration","Dispersion","Charm","Reflect shield","Lightning shield","Counter shield","Fire shield","Ice shield","Plasma shield","Mystic shield","Protection evil","Thunderstorm","Critical force","Probability travel"};
    if(sv_hud_has(h,SV_HUD_INDICATORS)){
        bool shield=false;
        for(int i=0;i<22;++i)if(h->indicators&(UINT32_C(1)<<i)){
            if(i>=11&&i<=17){if(shield)continue;shield=true;}
#ifdef IND_WRAITH_PROB
            if(i==21)continue;
#endif
            row(p,"Active indicator",true,"%s",bits[i]);
        }
    }
}
/* Current prototype CONDITION_DEFINITIONS palette. Only conditions without a
 * wire attribute use this palette; sanity/blows retain server colour roles. */
static SDL_Color css_colour(unsigned rgb)
{ return (SDL_Color){rgb>>16,(rgb>>8)&255,rgb&255,255}; }
static void prepare_conditions(SvHudPresentation *p,const SvHud *h,SvActivityDisplay activity)
{
    static const SvHudField fields[]={SV_HUD_FOOD,SV_HUD_BLIND,SV_HUD_CONFUSION,SV_HUD_FEAR,SV_HUD_POISON,SV_HUD_IDLE,SV_HUD_CUT,SV_HUD_STUN};
    static const SvHudIcon icons[]={SV_HUD_ICON_STATUS_FOOD,SV_HUD_ICON_STATUS_ESP,SV_HUD_ICON_STATUS_CONFUSED,SV_HUD_ICON_STATUS_FEAR,SV_HUD_ICON_STATUS_POISON,SV_HUD_ICON_STATUS_PARALYSIS,SV_HUD_ICON_STATUS_WOUND,SV_HUD_ICON_STATUS_STUN};
    for(int i=0;i<SV_HUD_CONDITION_COUNT;++i)p->conditions[i]=(SvHudCondition){.available=i!=SV_HUD_CONDITION_ACTIVITY&&sv_hud_has(h,fields[i]),.colour={139,141,128,255},.icon=icons[i]};
    SvHudCondition *c=&p->conditions[SV_HUD_CONDITION_FOOD];
    if(c->available&&(h->food<PY_FOOD_ALERT||h->food>=PY_FOOD_FULL)){
        c->active=true;unsigned colour;
        if(h->food<PY_FOOD_FAINT){colour=0xef5445;c->severity=3;}
        else if(h->food<PY_FOOD_WEAK){colour=0xe27e34;c->severity=2;c->critical=true;}
        else if(h->food<PY_FOOD_ALERT)colour=0xd9bd43;
        else if(h->food<PY_FOOD_MAX)colour=0x64c95c;
        else{colour=0x319c4c;c->severity=2;}
        c->colour=css_colour(colour);
    }
    c=&p->conditions[SV_HUD_CONDITION_VISION];
    if(c->available&&h->blind){c->active=true;
        if(h->blind==2){c->icon=SV_HUD_ICON_STATUS_HALLU;c->colour=css_colour(0xe4c641);}
        else{c->icon=SV_HUD_ICON_STATUS_BLIND;c->severity=(h->blind&2)?3:2;c->critical=!(h->blind&2);c->colour=css_colour((h->blind&2)?0xee6246:0xe08137);}}
    c=&p->conditions[SV_HUD_CONDITION_CONFUSION];if(c->available&&h->confusion){c->active=true;c->critical=true;c->severity=2;c->colour=css_colour(0xdf8436);}
    c=&p->conditions[SV_HUD_CONDITION_FEAR];if(c->available&&h->fear){c->active=true;c->critical=true;c->severity=2;c->colour=css_colour(0xdf8436);}
    c=&p->conditions[SV_HUD_CONDITION_POISON];
    if(c->available&&h->poison){c->active=true;
        if(h->poison&2){c->icon=SV_HUD_ICON_STATUS_DISEASE;c->severity=3;c->colour=css_colour(0xee6946);}
        else if(h->poison&4)c->colour=css_colour(0xd5c140);
        else{c->severity=2;c->critical=true;c->colour=css_colour(0xe78035);}}
    c = &p->conditions[SV_HUD_CONDITION_ACTIVITY];
    c->available = activity_label(activity) != NULL;
    c->active = c->available && activity != SV_ACTIVITY_CLEAR;
    switch (activity) {
    case SV_ACTIVITY_SEARCHING:
        c->icon = SV_HUD_ICON_STATUS_SEARCH; c->colour = css_colour(0xd9d5c9); break;
    case SV_ACTIVITY_RESTING:
        c->icon = SV_HUD_ICON_STATUS_REST; c->colour = css_colour(0x8ba9c9); break;
    case SV_ACTIVITY_PARALYZED:
        c->severity = 2; c->critical = true; c->colour = css_colour(0xe44b3e); break;
    case SV_ACTIVITY_STASIS:
        c->severity = 3; c->colour = css_colour(0xda5145); break;
    case SV_ACTIVITY_SUSPENDED:
        c->severity = 3; c->colour = css_colour(0xbd6bdc); break;
    default: break;
    }
    c=&p->conditions[SV_HUD_CONDITION_CUT];
    if(c->available&&h->cut){c->active=true;unsigned colour;
        if(h->cut>=CUT_MORTAL_WOUND){colour=0xfa493e;c->severity=4;}
        else if(h->cut>=200){colour=0xe23632;c->severity=3;}
        else if(h->cut>=100){colour=0xdf4539;c->severity=3;}
        else if(h->cut>=50){colour=0xe36b37;c->severity=2;}
        else if(h->cut>=25){colour=0xdf8734;c->severity=2;}
        else if(h->cut>=10){colour=0xe1ba3d;c->severity=1;}
        else{colour=0xdec647;c->severity=1;}c->colour=css_colour(colour);}
    c=&p->conditions[SV_HUD_CONDITION_STUN];
    if(c->available&&activity==SV_ACTIVITY_STUNNED){c->active=true;
        if(h->stun>100){c->severity=4;c->colour=css_colour(0xe5483b);}
        else if(h->stun>50){c->severity=2;c->critical=true;c->colour=css_colour(0xe47731);}
        else{c->severity=1;c->colour=css_colour(0xe4a03a);}}
}
static SvSidebarLayout sidebar_layout(SDL_FRect panel, float scale, bool messages,
    bool inventory, bool equipment, int bags_height, bool character,
    const SvSidebarItemsUi *ui, const SvHudSidebarUi *geometry)
{
    SvSidebarLayout layout = {.panel = panel};
    bool bags = bags_height > 0;
    const bool visible[] = {messages, inventory, equipment, bags, character};
    SDL_FRect *areas[] = {&layout.messages, &layout.inventory, &layout.equipment,
        &layout.bags, &layout.character};
    int count = messages + inventory + equipment + bags + character;
    if (!count || panel.w <= 0 || panel.h <= 0 || scale <= 0) return layout;

    float inset = SDL_min(geometry->inset * scale, SDL_min(panel.w / 6, panel.h / (3 * (count + 1))));
    float available = panel.h - (count + 1) * inset;
    float minimum[] = {geometry->feed_minimum, 0, 0, 0, geometry->character_minimum};
    float wanted[] = {geometry->feed_minimum, 0, 0, bags_height,
        SDL_max((float)geometry->character_minimum, (panel.h - 2 * inset) * (geometry->character_share / 100.f) / scale)};
    /* The HUD-only diagnostic presents the message feed and Character. */
    if (ui) {
        int base = ui->header_height + 2, step = ui->row_height;
        minimum[1] = minimum[2] = base + ui->minimum_rows * step;
        minimum[3] = SDL_min(bags_height, minimum[1] + ui->bag_header_height);
        wanted[1] = base + SV_ITEM_PACK * step;
        wanted[2] = base + (SV_ITEM_TOTAL - SV_ITEM_EQUIPMENT) * step;
    }
    float min_total = 0, want_total = 0;
    for (size_t i = 0; i < SDL_arraysize(visible); ++i) {
        if (!visible[i]) continue;
        min_total += minimum[i] * scale;
        want_total += wanted[i] * scale;
    }
    float minimum_fit = min_total > 0 ? SDL_min(1.f, available / min_total) : 1.f;
    float extra_fit = want_total > min_total ?
        SDL_clamp((available - min_total) / (want_total - min_total), 0.f, 1.f) : 0.f;
    float y = panel.y + inset;
    for (size_t i = 0; i < SDL_arraysize(visible); ++i) {
        if (!visible[i]) continue;
        float height = (minimum[i] * minimum_fit + (wanted[i] - minimum[i]) * extra_fit) * scale;
        /* Any room left after the item lists reach their full height goes to the feed. */
        if (areas[i] == &layout.messages) height += SDL_max(0.f, available - want_total);
        *areas[i] = (SDL_FRect){panel.x + inset, y, panel.w - 2 * inset, height};
        y += height + inset;
    }
    return layout;
}

typedef struct {
    float sanity, resources, resource_pad, stamina_extra, effects, total;
} HudLeftMetrics;

static HudLeftMetrics left_metrics(SvHudPreferences p, const SvHudUi *ui, const SvHudDensityUi *density,
    bool expanded)
{
    const SvHudGroupsUi *groups=&ui->groups;
    const SvHudResourcesUi *resources=&ui->meters.resources;
    int ordinary=3-(expanded&&p.huge[0])-(expanded&&p.huge[1]);
    HudLeftMetrics m={
        .sanity=expanded&&p.huge[3]?groups->armor_only:groups->sanity,
        .resource_pad=expanded?resources->expanded_top:resources->top,
        .stamina_extra=p.huge[2]?resources->tall_stamina:0,
        .effects=density->effects_heading_height+3*density->tile_height+2*density->tile_gap+density->effects_bottom
    };
    m.resources=(ordinary-1)*groups->resource_step+resources->height+m.resource_pad+
        (expanded?resources->expanded_bottom:resources->bottom)+m.stamina_extra;
    m.total=density->top+groups->experience+groups->gold+groups->encumbrance+groups->ping+
        groups->stats+m.sanity+m.resources+groups->enemy+groups->speed+groups->blows+
        m.effects+(expanded?density->expanded_minimum:0)+ui->shortcuts.tray_height;
    return m;
}

static bool prepare_hud(SvHudPresentation *p,SvAppView view,SvHudPreferences preferences,
    int w,int h,float scale,uint64_t font_revision,const SvHudUi *ui,HudLeftMetrics left_metrics)
{
    if(!p||w<=0||h<=0||scale<=0)return false;
    bool generation=!p->valid||p->generation!=view.generation;
    bool status_changed=generation||p->revision!=view.hud.revision;
    if(generation){p->level_hover=p->level_hover_from=0;p->level_hover_target=false;p->level_hover_started=0;}
    if(generation){p->character_open=false;p->scroll=0;p->widget_scroll=0;p->pointer_known=false;p->character_page=SV_HUD_CHARACTER_PROFILE;p->summary_page=SV_HUD_CHARACTER_PROFILE;p->dump_notice=false;p->scroll_max=0;p->widget_scroll_max=0;SDL_zero(p->page_scroll);SDL_zero(p->page_widget_scroll);}
    if(status_changed||p->movement_revision!=view.movement.revision){
        prepare_rows(p,&view.hud,view.movement.display);
        prepare_status_formats(p,&view.hud);
        prepare_conditions(p,&view.hud,view.movement.display);
        p->revision=view.hud.revision;p->movement_revision=view.movement.revision;
    }
    if(status_changed||p->preferences.depth_in_feet!=preferences.depth_in_feet)
        p->location=sv_hud_location(&view.hud,preferences.depth_in_feet);
    const SvHudModeUi *mode=preferences.small?&ui->small:&ui->wide;
    if(!p->widths_selected) {
        p->initial_width_factor=SDL_clamp(w/scale/ui->reference_width,
            ui->width_min_percent/100.f,ui->width_max_percent/100.f);
        p->right_width=(int)SDL_roundf(ui->wide.right_width*p->initial_width_factor);
    }
    if(!p->widths_selected||p->preferences.small!=preferences.small)
        p->left_width=(int)SDL_roundf(mode->left_width*p->initial_width_factor);
    p->widths_selected=true;
    if(preferences.left_width>0)p->left_width=preferences.left_width;
    if(preferences.right_width>0)p->right_width=preferences.right_width;
    p->generation=view.generation;p->redraw_revision=view.redraw_revision;
    p->preferences=preferences;p->width=w;p->height=h;p->scale=scale*preferences.ui_scale_percent/100.f;p->font_revision=font_revision;p->valid=true;
    p->left_content_height=left_metrics.total;
    float margin=SDL_min(ui->map.inset_x*scale,(w-1)/2.f);
    float right=preferences.small?0:p->right_width*scale;
    float left=p->left_width*scale;
    float available=SDL_max(1.f,w-2*margin);
    float reserved=SDL_min(ui->map.minimum_width*scale,available/2);
    float fit=SDL_min(1.f,(available-reserved)/(left+right));
    p->left_extent=left*fit;
    p->right_extent=right*fit;
    p->left_scale=SDL_min(p->scale,p->left_extent/ui->minimum_left_content);
    if(mode->fit_height)
        p->left_scale=SDL_min(p->left_scale,SDL_max(1.f,h-mode->fit_bottom*scale)/p->left_content_height);
    return true;
}
bool sv_hud_prepare(SvHudPresentation *p,SvAppView view,SvHudPreferences prefs,
    int w,int h,float scale,uint64_t revision)
{
    const SvWidgetSettingsConfig *defaults=sv_widget_settings_config_builtin(NULL,0);
    if(!defaults||scale<=0)return false;
    const SvHudUi *ui=&defaults->hud;
    const SvHudDensityUi *density=w/scale<=ui->compact_below?&ui->compact:&ui->regular;
    bool expanded=!prefs.small&&(prefs.huge[0]||prefs.huge[1]||prefs.huge[3]);
    return prepare_hud(p,view,prefs,w,h,scale,revision,ui,left_metrics(prefs,ui,density,expanded));
}

static bool fill(SDL_Renderer *r,float s,float x,float y,float w,float h,SDL_Color c)
{ SDL_FRect b={x*s,y*s,w*s,h*s};return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderFillRect(r,&b); }
static bool font_text(SDL_Renderer *r,SvFont *f,float s,float x,float y,const char *str,SDL_Color c,float points,bool bold)
{
    if(!str||!*str)return true;
    if(SDL_RenderClipEnabled(r)){SDL_Rect clip;SDL_GetRenderClipRect(r,&clip);if(y*s>=clip.y+clip.h||(y+points*3)*s<clip.y)return true;}
    SDL_Surface *surface=sv_font_render_surface(f,str,points,s,c,bold);if(!surface)return false;
    SDL_Texture *texture=SDL_CreateTextureFromSurface(r,surface);
    SDL_FRect rect={x*s,y*s,(float)surface->w,(float)surface->h};SDL_DestroySurface(surface);
    if(!texture)return false;bool ok=SDL_RenderTexture(r,texture,NULL,&rect);SDL_DestroyTexture(texture);return ok;
}
static bool text(SDL_Renderer *r,SvFont *f,float s,float x,float y,const char *str,SDL_Color c,float points)
{ return font_text(r,f,s,x,y,str,c,points,false); }
/* Bar text has CSS text-shadow, whose blur radius is twice Gaussian sigma.
 * Keep this local to the XP/resource overlays; it is not a second font path. */
typedef struct {
    SvFont *font;uint64_t font_revision;float scale,points,blur;SDL_Color colour;
    char text[128];SDL_Texture *texture;int padding,width,height;
} HudOverlayText;
typedef struct {HudOverlayText entries[24];unsigned next;} HudOverlayCache;
static void SDLCALL overlay_cache_free(void *userdata,void *value)
{ (void)userdata;SDL_free(value); /* Renderer owns all cached textures. */ }
static bool blur_text_alpha(const float *source,float *temporary,float *blurred,int width,int height,float sigma)
{
    int radius=(int)SDL_ceilf(3*sigma);float *kernel=SDL_malloc((2*radius+1)*sizeof(*kernel));if(!kernel)return false;
    float sum=0;for(int i=-radius;i<=radius;++i){float v=SDL_expf(-.5f*i*i/(sigma*sigma));kernel[i+radius]=v;sum+=v;}
    for(int i=0;i<2*radius+1;++i)kernel[i]/=sum;
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){float value=0;for(int k=-radius;k<=radius;++k)if(x+k>=0&&x+k<width)value+=source[(size_t)y*width+x+k]*kernel[k+radius];temporary[(size_t)y*width+x]=value;}
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){float value=0;for(int k=-radius;k<=radius;++k)if(y+k>=0&&y+k<height)value+=temporary[(size_t)(y+k)*width+x]*kernel[k+radius];blurred[(size_t)y*width+x]=value;}
    SDL_free(kernel);return true;
}
static HudOverlayText *overlay_texture(SDL_Renderer *r,SvFont *font,uint64_t font_revision,float scale,float points,SDL_Color colour,float blur,const char *str)
{
    if(strlen(str)>=sizeof(((HudOverlayText*)0)->text))return NULL;
    SDL_PropertiesID properties=SDL_GetRendererProperties(r);const char *key="sv.hud.bar-overlay-text";
    HudOverlayCache *cache=SDL_GetPointerProperty(properties,key,NULL);
    if(!cache){cache=SDL_calloc(1,sizeof(*cache));if(!cache)return NULL;if(!SDL_SetPointerPropertyWithCleanup(properties,key,cache,overlay_cache_free,NULL))return NULL;}
    for(size_t i=0;i<SDL_arraysize(cache->entries);++i){HudOverlayText *entry=&cache->entries[i];if(entry->texture&&entry->font==font&&entry->font_revision==font_revision&&entry->scale==scale&&entry->points==points&&entry->blur==blur&&!SDL_memcmp(&entry->colour,&colour,sizeof(colour))&&!strcmp(entry->text,str))return entry;}
    SDL_Surface *rendered=sv_font_render_surface(font,str,points,scale,colour,false);if(!rendered)return NULL;
    SDL_Surface *foreground=SDL_ConvertSurface(rendered,SDL_PIXELFORMAT_RGBA32);SDL_DestroySurface(rendered);if(!foreground)return NULL;
    int padding=(int)SDL_ceilf(3*SDL_max(scale,blur*scale/2)+scale)+1;
    int width=foreground->w+2*padding,height=foreground->h+2*padding;size_t count=(size_t)width*height;
    float *source=SDL_calloc(count,sizeof(float)),*temporary=SDL_malloc(count*sizeof(float)),*blurred=SDL_malloc(count*sizeof(float)),*shadow=SDL_calloc(count,sizeof(float));
    SDL_Surface *surface=NULL;SDL_Texture *texture=NULL;
    if(!source||!temporary||!blurred||!shadow)goto done;
    for(int y=0;y<foreground->h;++y){const unsigned char *row=(const unsigned char*)foreground->pixels+y*foreground->pitch;for(int x=0;x<foreground->w;++x)source[(size_t)(y+padding)*width+x+padding]=row[x*4+3]/255.f;}
    /* Text-shadow layers independently sample the same foreground silhouette. */
    for(int pass=0;pass<2;++pass){float sigma=pass?blur*scale/2:scale,offset=pass?0:scale;
        if(!blur_text_alpha(source,temporary,blurred,width,height,sigma))goto done;
        for(int y=0;y<height;++y){float at=y-offset;int y0=(int)SDL_floorf(at);float t=at-y0;for(int x=0;x<width;++x){float a=y0>=0&&y0<height?blurred[(size_t)y0*width+x]*(1-t):0;if(y0+1>=0&&y0+1<height)a+=blurred[(size_t)(y0+1)*width+x]*t;size_t index=(size_t)y*width+x;shadow[index]+=a*(1-shadow[index]);}}
    }
    surface=SDL_CreateSurface(width,height,SDL_PIXELFORMAT_RGBA32);if(!surface)goto done;
    for(int y=0;y<height;++y){unsigned char *row=(unsigned char*)surface->pixels+y*surface->pitch;for(int x=0;x<width;++x){size_t index=(size_t)y*width+x;float a=source[index],out=a+shadow[index]*(1-a);const unsigned char *pixel=NULL;if(x>=padding&&x<padding+foreground->w&&y>=padding&&y<padding+foreground->h)pixel=(const unsigned char*)foreground->pixels+(y-padding)*foreground->pitch+(x-padding)*4;for(int c=0;c<3;++c)row[x*4+c]=pixel&&out>0?(Uint8)SDL_roundf(pixel[c]*a/out):0;row[x*4+3]=(Uint8)SDL_roundf(SDL_clamp(out,0,1)*255);}}
    texture=SDL_CreateTextureFromSurface(r,surface);if(texture&&!SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND)){SDL_DestroyTexture(texture);texture=NULL;}
done:
    SDL_DestroySurface(surface);SDL_DestroySurface(foreground);SDL_free(source);SDL_free(temporary);SDL_free(blurred);SDL_free(shadow);
    if(!texture)return NULL;
    HudOverlayText *entry=&cache->entries[cache->next++%SDL_arraysize(cache->entries)];if(entry->texture)SDL_DestroyTexture(entry->texture);
    *entry=(HudOverlayText){.font=font,.font_revision=font_revision,.scale=scale,.points=points,.blur=blur,.colour=colour,.texture=texture,.padding=padding,.width=width,.height=height};SDL_snprintf(entry->text,sizeof(entry->text),"%s",str);return entry;
}
static bool overlay_text(SDL_Renderer *r,SvFont *font,uint64_t font_revision,float scale,float x,float y,const char *str,SDL_Color colour,float points,float blur)
{
    if(!str||!*str)return true;HudOverlayText *entry=overlay_texture(r,font,font_revision,scale,points,colour,blur,str);if(!entry)return false;
    SDL_FRect target={x*scale-entry->padding,y*scale-entry->padding,entry->width,entry->height};return SDL_RenderTexture(r,entry->texture,NULL,&target);
}
static bool right_overlay_text(SDL_Renderer *r,SvFont *font,uint64_t font_revision,float scale,float right,float y,const char *str,SDL_Color colour,float points,float blur)
{
    int width,height;if(!sv_font_measure(font,str,points,scale,&width,&height,false))return false;return overlay_text(r,font,font_revision,scale,right-width/scale,y,str,colour,points,blur);
}
/* The prototype's forged surface is drawn natively: nested metal/brass rims,
 * blackened insets and enamel meters. These are presentation only. */
static bool rim(SDL_Renderer *r,float s,float x,float y,float w,float h,SDL_Color c)
{ SDL_FRect b={x*s,y*s,w*s,h*s};return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderRect(r,&b); }
static bool line(SDL_Renderer *r,float s,float x,float y,float x2,float y2,SDL_Color c)
{ return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderLine(r,x*s,y*s,x2*s,y2*s); }
static void SDLCALL raster_cache_free(void *userdata,void *value)
{ (void)userdata;SDL_free(value); /* SDL_Renderer owns and destroys the cached textures. */ }
static const struct {
    SvHudIcon icon;
    const char *key, *tooltip;
} hud_shortcuts[SV_HUD_SHORTCUT_COUNT] = {
    {SV_HUD_ICON_CHARACTER,"C",NULL},
    {SV_HUD_ICON_INVENTORY,"i","Inventory · i"},
    {SV_HUD_ICON_EQUIPMENT,"e","Equipment · e"},
    {SV_HUD_ICON_GAME_MENU,"Esc","Game Menu · Esc"},
    {SV_HUD_ICON_SKILLS,"G","Skills · G"},
    {SV_HUD_ICON_ABILITIES,"m","Abilities · m"}
};

bool sv_hud_shortcut_draw(SDL_Renderer *r, SvFont *font, SDL_FRect box, float scale,
    SvHudShortcut id, bool hover, const SvHudShortcutsUi *ui)
{
    bool character = id == SV_HUD_SHORTCUT_CHARACTER;
    const SvUiPaint *paint = !hover ? &ui->base : character ? &ui->character_hover : &ui->action_hover;
    float size = (character ? ui->character_icon_size : ui->icon_size)*scale;
    float offset = character ? ui->character_icon_offset_y*scale : 0;
    SDL_FRect icon = {box.x + (box.w-size)/2, box.y + (box.h-size+2*offset)/2, size, size};
    float inset = ui->inner_inset*scale;
    SDL_FRect inner = {box.x+inset,box.y+inset,box.w-2*inset,box.h-2*inset};
    if (!sv_ui_box(r,box,paint->background,paint->border) ||
        (!character && !sv_ui_outline(r,inner,hover ? ui->inner_hover : ui->inner)) ||
        !sv_hud_icon_draw(r,hud_shortcuts[id].icon,icon,paint->text)) return false;
    const char *key = hud_shortcuts[id].key;
    float right = box.x+box.w, bottom = box.y+box.h;
    if (character)
        return text(r,font,scale,right/scale-ui->character_key_right,bottom/scale-ui->character_key_bottom,
            key,ui->key,ui->key_size);
    float w = (key[1] ? ui->long_badge_width : ui->badge_width)*scale;
    float h = ui->badge_height*scale;
    SDL_FRect badge = {right-w-ui->badge_right*scale,
        bottom-(ui->badge_height+ui->badge_bottom)*scale,w,h};
    return sv_ui_fill(r,badge,ui->key_background) &&
        sv_ui_label(r,font,badge,key,ui->key_size,scale,ui->key,true);
}

bool sv_hud_shortcut_tooltip(SDL_Renderer *r, SvFont *font, SDL_FRect anchor, float scale,
    SvHudShortcut id, const SvHudShortcutTooltipUi *ui)
{
    const char *label = hud_shortcuts[id].tooltip;
    int w,h;
    if (!label || !sv_font_measure(font,label,ui->text_size,scale,&w,&h,false)) return false;
    SDL_FRect tip = {anchor.x,anchor.y-h-(2*ui->inset_y+ui->gap)*scale,
        w+2*ui->inset_x*scale,h+2*ui->inset_y*scale};
    if (ui->centered[id]) tip.x += (anchor.w-tip.w)/2;
    return sv_ui_box(r,tip,ui->paint.background,ui->paint.border) &&
        sv_ui_label(r,font,tip,label,ui->text_size,scale,ui->paint.text,true);
}

static bool status_tooltip(SDL_Renderer *r, SvFont *font, float scale, float left, float height, float y,
    const char *label, const SvHudStatusTooltipUi *ui, const SDL_Color rims[3])
{
    int w,h;
    if (!sv_font_measure(font,label,ui->text_size,scale,&w,&h,false)) return false;
    float x = left+ui->map_gap;
    y = SDL_min(y,height-(ui->height+ui->bottom));
    float width = w/scale+2*ui->inset_x;
    SDL_FRect bounds = {x*scale,y*scale,width*scale,ui->height*scale};
    return sv_ui_forged_frame(r,(SDL_FRect){x,y,width,ui->height},scale,rims) &&
        (!ui->paint.background.a ||
            fill(r,scale,x+4,y+4,width-8,ui->height-8,ui->paint.background)) &&
        (!ui->paint.border.a || sv_ui_outline(r,bounds,ui->paint.border)) &&
        text(r,font,scale,x+ui->inset_x,y+ui->text_top,label,ui->paint.text,ui->text_size);
}

static SvHudShortcutLayout shortcut_layout(const SvHudShortcutsUi *ui, float left, float height, float scale)
{
    float width=(left-2*ui->inset-2*ui->gap)/3;
    float x=(ui->inset+width+ui->gap)*scale;
    float y=(height-ui->bottom-ui->height)*scale;
    SDL_FRect buttons[SV_HUD_SHORTCUT_COUNT];
    for (size_t i = 0; i < SDL_arraysize(buttons); ++i) {
        SDL_Point cell = ui->positions[i];
        buttons[i] = (SDL_FRect){x+(cell.x-1)*(width+ui->gap)*scale,
            y+(cell.y-1)*(ui->height+ui->gap)*scale,width*scale,ui->height*scale};
    }
    return (SvHudShortcutLayout){buttons[SV_HUD_SHORTCUT_CHARACTER],buttons[SV_HUD_SHORTCUT_INVENTORY],
        buttons[SV_HUD_SHORTCUT_EQUIPMENT],buttons[SV_HUD_SHORTCUT_MENU],scale,
        buttons[SV_HUD_SHORTCUT_SKILLS],buttons[SV_HUD_SHORTCUT_ABILITIES]};
}

static bool inset_reflection(SDL_Renderer *r, float s, float x, float y, float w, float h)
{
    for (int i = 0; i < (int)SDL_ceilf(w*s); ++i) {
        float t = i/(w*s);
        SDL_Color shade = t < .24f ? (SDL_Color){190,201,195,(Uint8)(11*(1-t/.24f))} :
            t < .73f ? (SDL_Color){0,0,0,(Uint8)(59*(t-.24f)/.49f)} :
            (SDL_Color){0,0,0,(Uint8)(59*(1-(t-.73f)/.27f))};
        if (!sv_ui_fill(r,(SDL_FRect){x*s+i,y*s,1,h*s},shade)) return false;
    }
    return true;
}

static bool card(SDL_Renderer *r,float s,float x,float y,float w,float h,const SvHudChromeUi *chrome)
{
    if(w<=0||h<=0)return true;SDL_BlendMode previous;SDL_GetRenderDrawBlendMode(r,&previous);if(!SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))return false;
    bool ok=fill(r,s,x,y,w,h,chrome->card_fill)&&inset_reflection(r,s,x,y,w,h)&&
        line(r,s,x,y,x+w,y,chrome->card_top)&&line(r,s,x,y+h-1,x+w,y+h-1,chrome->card_shadow);
    SDL_SetRenderDrawBlendMode(r,previous);return ok&&line(r,s,x,y+h,x+w,y+h,chrome->card_rule);
}

static bool character_panel(SDL_Renderer *r, float s, SDL_FRect b, SDL_Color background)
{
    SDL_BlendMode previous;
    if (!SDL_GetRenderDrawBlendMode(r,&previous) || !SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))
        return false;
    bool ok = fill(r,s,b.x,b.y,b.w,b.h,background)&&inset_reflection(r,s,b.x,b.y,b.w,b.h);
    return SDL_SetRenderDrawBlendMode(r,previous) && ok;
}
bool sv_hud_widget_surface(SDL_Renderer *r,SDL_FRect area,float scale,const SvHudChromeUi *chrome)
{
    return r&&scale>0&&card(r,scale,area.x/scale,area.y/scale,area.w/scale,area.h/scale,chrome)&&
        rim(r,scale,area.x/scale,area.y/scale,area.w/scale,area.h/scale,chrome->widget_border);
}
static bool block_card(SDL_Renderer *r,float s,float x,float y,float w,float h,const SvHudChromeUi *chrome)
{
    if(!card(r,s,x,y,w,h,chrome))return false;
    /* .block::after: a 5px square rotated 45deg, right9px/bottom-3px. */
    float cx=x+w-11.5f,cy=y+h-.5f,radius=3.535534f;
    SDL_Vertex vertices[4]={{{cx*s,(cy-radius)*s},{.09f,.08f,.06f,1},{0,0}},{{(cx+radius)*s,cy*s},{.09f,.08f,.06f,1},{0,0}},{{cx*s,(cy+radius)*s},{.09f,.08f,.06f,1},{0,0}},{{(cx-radius)*s,cy*s},{.09f,.08f,.06f,1},{0,0}}};int indices[]={0,1,2,0,2,3};
    if(!SDL_RenderGeometry(r,NULL,vertices,4,indices,6))return false;
    SDL_FPoint points[5]={{cx*s,(cy-radius)*s},{(cx+radius)*s,cy*s},{cx*s,(cy+radius)*s},{(cx-radius)*s,cy*s},{cx*s,(cy-radius)*s}};
    SDL_Color corner=chrome->block_corner;
    return SDL_SetRenderDrawColor(r,corner.r,corner.g,corner.b,corner.a)&&SDL_RenderLines(r,points,5);
}
/* Gaussian convolution of the CSS square, in its rotated local axes. Using
 * distance to the nearest edge over-brightens the halo, especially at corners. */
static float level_square_blur(float u,float v,float half,float sigma)
{
    if(sigma<=0)return SDL_fabsf(u)<half&&SDL_fabsf(v)<half?1:0;
    float factor=1/(sigma*1.41421356f);
    return .25f*(erff((half-u)*factor)-erff((-half-u)*factor))*
        (erff((half-v)*factor)-erff((-half-v)*factor));
}
static SDL_Color level_over(SDL_Color base,SDL_Color ink,float coverage)
{
    float a=ink.a/255.f*SDL_clamp(coverage,0,1),b=base.a/255.f*(1-a),alpha=a+b;
    if(alpha<=0)return (SDL_Color){0};
    return (SDL_Color){(Uint8)((ink.r*a+base.r*b)/alpha),(Uint8)((ink.g*a+base.g*b)/alpha),
        (Uint8)((ink.b*a+base.b*b)/alpha),(Uint8)(alpha*255)};
}
static float level_hover_ease(float elapsed,const float curve[4])
{
    if(elapsed<=0||elapsed>=1)return SDL_clamp(elapsed,0,1);
    float low=0,high=1,t=.5f;
    for(int i=0;i<16;++i){t=(low+high)/2;float inv=1-t;
        float x=3*inv*inv*t*curve[0]+3*inv*t*t*curve[2]+t*t*t;
        if(x<elapsed)low=t;else high=t;}
    float inv=1-t;
    return 3*inv*inv*t*curve[1]+3*inv*t*t*curve[3]+t*t*t;
}
static bool level_badge(SDL_Renderer *r,float s,float cx,float cy,const SvHudExperienceUi *ui,float hover)
{
    float growth=1+(ui->hover.scale-1)*hover,radius=ui->badge_radius*growth;
    float half=radius*.70710678f,sigma=ui->hover.glow_radius*growth/2;
    int extent=(int)SDL_ceilf((radius+(hover>0?3*sigma:0))*s),pixels=extent*2;
    SDL_Surface *surface=SDL_CreateSurface(pixels,pixels,SDL_PIXELFORMAT_RGBA32);
    if(!surface)return false;
    SDL_Color light=colour_mix(ui->badge_light,ui->hover.light,hover),middle=colour_mix(ui->badge_middle,ui->hover.middle,hover);
    SDL_Color dark=colour_mix(ui->badge_dark,ui->hover.dark,hover);
    const SvUiColourStop stops[]={{0,light},{.54f+(ui->hover.midpoint-.54f)*hover,middle},{.56,dark},{1,dark}};
    for(int y=0;y<pixels;++y){
        unsigned char *pixel=(unsigned char*)surface->pixels+y*surface->pitch;
        for(int x=0;x<pixels;++x){
            float u=(x+.5f-extent)/s,v=(y+.5f-extent)/s;
            float ru=(u+v)*.70710678f,rv=(v-u)*.70710678f,edge=half-SDL_max(SDL_fabsf(ru),SDL_fabsf(rv));
            SDL_Color colour=ui->hover.glow;
            colour.a=(Uint8)(colour.a*hover*level_square_blur(ru,rv,half,sigma));
            colour=level_over(colour,ui->badge_outer,(edge+growth)*s+.5f);
            SDL_Color body=gradient(stops,SDL_arraysize(stops),SDL_sqrtf(u*u+v*v)/((half-growth)*1.41421356f));
            if(edge<growth)body=colour_mix(ui->badge_edge,ui->hover.edge,hover);
            else if(edge<3*growth)body=ui->badge_outer;
            else if(edge<4*growth)body=colour_mix(ui->badge_inner,ui->hover.inner,hover);
            else if(edge>=5*growth){
                float inner=half-5*growth;
                if(edge<6*growth)body=level_over(body,colour_mix(ui->badge_detail,ui->hover.detail,hover),1);
                else body=level_over(body,ui->hover.inner_glow,hover*(1-level_square_blur(ru,rv,inner,
                    ui->hover.inner_glow_radius*growth/2)));
            }
            colour=level_over(colour,body,edge*s+.5f);
            pixel[x*4]=colour.r;pixel[x*4+1]=colour.g;pixel[x*4+2]=colour.b;pixel[x*4+3]=colour.a;
        }
    }
    SDL_Texture *texture=SDL_CreateTextureFromSurface(r,surface);SDL_DestroySurface(surface);if(!texture)return false;SDL_FRect target={cx*s-extent,cy*s-extent,(float)pixels,(float)pixels};bool ok=SDL_RenderTexture(r,texture,NULL,&target);SDL_DestroyTexture(texture);return ok;
}
static bool level_text_glow(SDL_Renderer *r,SvFont *font,float s,float x,float y,const char *label,
    float points,const SvHudLevelHoverUi *ui,float hover)
{
    if(hover<=0||ui->text_glow_radius<=0)return true;
    SDL_Surface *glyph=sv_font_render_surface(font,label,points,s,(SDL_Color){255,255,255,255},true);
    if(!glyph)return false;
    SDL_Surface *rgba=SDL_ConvertSurface(glyph,SDL_PIXELFORMAT_RGBA32);SDL_DestroySurface(glyph);
    if(!rgba)return false;
    float sigma=ui->text_glow_radius*s/2;
    int padding=(int)SDL_ceilf(3*sigma),width=rgba->w+2*padding,height=rgba->h+2*padding;
    size_t count=(size_t)width*height;
    float *source=SDL_calloc(count,sizeof(float)),*temporary=SDL_malloc(count*sizeof(float)),*blurred=SDL_malloc(count*sizeof(float));
    SDL_Surface *surface=NULL;SDL_Texture *texture=NULL;bool ok=false;
    if(!source||!temporary||!blurred)goto done;
    for(int row=0;row<rgba->h;++row){const unsigned char *pixels=(const unsigned char*)rgba->pixels+row*rgba->pitch;
        for(int column=0;column<rgba->w;++column)source[(size_t)(row+padding)*width+column+padding]=pixels[column*4+3]/255.f;}
    if(!blur_text_alpha(source,temporary,blurred,width,height,sigma))goto done;
    surface=SDL_CreateSurface(width,height,SDL_PIXELFORMAT_RGBA32);if(!surface)goto done;
    for(int row=0;row<height;++row){unsigned char *pixels=(unsigned char*)surface->pixels+row*surface->pitch;
        for(int column=0;column<width;++column){pixels[column*4]=ui->text_glow.r;pixels[column*4+1]=ui->text_glow.g;
            pixels[column*4+2]=ui->text_glow.b;pixels[column*4+3]=(Uint8)SDL_clamp(
                blurred[(size_t)row*width+column]*ui->text_glow.a*hover,0,255);}}
    texture=SDL_CreateTextureFromSurface(r,surface);if(!texture)goto done;
    SDL_FRect target={x*s-padding,y*s-padding,width,height};
    ok=SDL_RenderTexture(r,texture,NULL,&target);
done:
    SDL_DestroyTexture(texture);SDL_DestroySurface(surface);SDL_DestroySurface(rgba);
    SDL_free(source);SDL_free(temporary);SDL_free(blurred);return ok;
}
static bool inactive_enemy(SDL_Renderer *r,float s,SDL_FRect box,const SvHudEnemyMeterUi *ui)
{
    float x=box.x,y=box.y,w=box.w,h=box.h;
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(r,&old);if(!SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))return false;
    bool ok=fill(r,s,x,y,w,h,ui->inactive_fill)&&rim(r,s,x-1,y-1,w+2,h+2,ui->inactive_outer)&&
        rim(r,s,x,y,w,h,ui->inactive_border)&&line(r,s,x+1,y+1,x+w-1,y+1,ui->inactive_rule);
    return SDL_SetRenderDrawBlendMode(r,old)&&ok;
}
static bool wide_badge(SDL_Renderer *r,float s,float x,float y,float w,float h,const SvHudExpandedMetersUi *ui)
{
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(r,&old);if(!SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))return false;bool ok=true;int rows=(int)SDL_ceilf(h*s);
    for(int i=0;ok&&i<rows;++i){SDL_Color c=colour_mix(ui->badge_top,ui->badge.background,(float)i/rows);SDL_FRect stripe={x*s,y*s+i,w*s,1};ok=SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderFillRect(r,&stripe);}
    ok=ok&&rim(r,s,x,y,w,h,ui->badge.border)&&rim(r,s,x+1,y+1,w-2,h-2,ui->badge_inner)&&
        line(r,s,x+2,y+1,x+w-2,y+1,ui->badge_rule);
    SDL_SetRenderDrawBlendMode(r,old);return ok;
}
static bool right_text(SDL_Renderer *r,SvFont *f,float s,float right,float y,const char *v,SDL_Color c,float points)
{ int w,h;if(!*v)return true;if(!sv_font_measure(f,v,points,s,&w,&h,false))return false;return text(r,f,s,right-w/s,y,v,c,points); }
static bool clipped_text(SDL_Renderer *r,SvFont *f,float s,float x,float y,float width,const char *v,SDL_Color c,float points)
{
    SDL_Rect old;bool enabled=SDL_RenderClipEnabled(r);if(enabled)SDL_GetRenderClipRect(r,&old);
    SDL_Rect b={(int)(x*s),(int)(y*s),(int)(width*s),(int)(30*s)};
    if(enabled){SDL_Rect result;if(!SDL_GetRectIntersection(&b,&old,&result))return true;b=result;}
    bool ok=SDL_SetRenderClipRect(r,&b)&&text(r,f,s,x,y,v,c,points);
    return SDL_SetRenderClipRect(r,enabled?&old:NULL)&&ok;
}
static bool draw_location(SDL_Renderer *r,SvFont *f,SDL_FRect row,float scale,
    const SvHudLocation *location,bool align_right,const SvHudLocationTextUi *ui)
{
    if(!location->available||row.w<1||row.h<1)return true;
    const float points=ui->size;
    enum { SECTOR, PLACE, DEPTH, MARKER, PART_COUNT };
    const char *parts[PART_COUNT]={location->sector,location->name,location->depth,location->next_floor?"*":""};
    SDL_Color colours[PART_COUNT]={location->sector_colour,location->depth_colour,
        location->depth_colour,term_colour(TERM_L_BLUE)};
    float widths[PART_COUNT]={0}, gaps[PART_COUNT]={0};
    int line_height=0;
    for(int i=0;i<PART_COUNT;++i){
        if(!parts[i][0])continue;
        int width,height;
        if(!sv_font_measure(f,parts[i],points,scale,&width,&height,false))return false;
        widths[i]=width;
        line_height=SDL_max(line_height,height);
    }
    if(line_height>row.h)return true;

    /* A long name can use the space left by the sector, depth and marker. */
    widths[DEPTH]=SDL_min(widths[DEPTH],row.w);
    float remaining=row.w-widths[DEPTH];
    const int priority[]={MARKER,SECTOR,PLACE};
    for(size_t i=0;i<SDL_arraysize(priority);++i){
        int part=priority[i];
        float gap=(part==MARKER?ui->marker_gap:ui->gap)*scale;
        widths[part]=SDL_min(widths[part],SDL_max(0,remaining-gap));
        if(widths[part]<1){widths[part]=0;continue;}
        gaps[part]=gap;
        remaining-=widths[part]+gap;
    }

    float x=row.x+(align_right?remaining:0);
    float y=row.y+(row.h-line_height)/2;
    for(int i=0;i<PART_COUNT;++i){
        if(widths[i]<=0)continue;
        if(i==MARKER)x+=gaps[i];
        if(!clipped_text(r,f,scale,x/scale,y/scale,widths[i]/scale,parts[i],colours[i],points))return false;
        x+=widths[i]+(i==MARKER?0:gaps[i]);
    }
    return true;
}
bool sv_hud_draw_map_location(SDL_Renderer *r,SvFont *f,SDL_FRect footer,float scale,
    const SvHudLocation *location,int inset,const SvHudLocationTextUi *ui)
{
    footer.x+=inset*scale;
    footer.w-=2*inset*scale;
    return draw_location(r,f,footer,scale,location,true,ui);
}
static bool enamel_meter(SDL_Renderer *r,float s,SDL_FRect box,double current,double maximum,bool solid,
    const SvHudEnamelFrameUi *frame,SDL_Color border,const SvHudEnamelUi *ui)
{
    float x=box.x,y=box.y,w=box.w,h=box.h;
    if(!rim(r,s,x-2,y-2,w+4,h+4,frame->outer_rim)||
       !rim(r,s,x-1,y-1,w+2,h+2,frame->middle_rim)||
       !fill(r,s,x,y,w,h,frame->paint.background))return false;
    float fraction=maximum>0?(float)(current/maximum):0;
    fraction=SDL_clamp(fraction,0,1);
    const SvHudMeterGradient *g=&ui->gradient;
    const SvUiColourStop stops[]={{0,g->start},{g->midpoint,g->middle},{1,g->end}};
    int rows=(int)SDL_ceilf((h-2)*s);
    for(int i=0;i<rows;++i){
        float t=rows>1?(float)i/(rows-1):0;
        SvUiRgb c=rgb(gradient(stops,SDL_arraysize(stops),t));
        if(t<ui->highlight_end)c=over(c,ui->highlight,1-t/ui->highlight_end);
        c=over(c,(SDL_Color){0,0,0,255},.3f*SDL_expf(-(1-t)*(1-t)*h*h/32.f));
        SDL_FRect band={(x+1)*s,(y+1)*s+i,(w-2)*fraction*s,1};
        if(!SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255)||!SDL_RenderFillRect(r,&band))return false;
    }
    if(!solid)for(int at=frame->segment_step;at<w*fraction;at+=frame->segment_step)
        if(!fill(r,s,x+at,y+1,1,h-2,frame->segment))return false;
    return rim(r,s,x,y,w,h,border)&&line(r,s,x+1,y+1,x+w-1,y+1,frame->top_rule);
}

static bool enemy_meter(SDL_Renderer *r,float s,SDL_FRect box,int health,const SvHudEnemyMeterUi *ui)
{
    return enamel_meter(r,s,box,health,10,true,&ui->frame,ui->frame.paint.border,&ui->enamel);
}
static bool icon(SDL_Renderer *r,float s,float x,float y,float size,SvHudIcon id,SDL_Color colour)
{
    bool attr=id<=SV_HUD_ICON_ATTR_CHARISMA,line_icon=id==SV_HUD_ICON_SANITY||id==SV_HUD_ICON_ARMOUR,enc=id>=SV_HUD_ICON_ENC_EASY_WIELD&&id<=SV_HUD_ICON_ENC_HEAVY_SWIM,metric=id==SV_HUD_ICON_STATUS_SPEED||id==SV_HUD_ICON_STATUS_BPR;
    if(attr||line_icon||enc||metric){
        SDL_Color glow=attr?(SDL_Color){194,150,65,41}:colour;
        if(enc)glow.a=(unsigned char)(colour.a*.44f);else if(metric)glow.a=(unsigned char)(colour.a*.35f);
        SvHudIconShadow shadows[]={{{0,0,0,255},s,0,s},{glow,(enc||metric?4:3)*s,0,0}};
        return sv_hud_icon_filter_draw(r,id,(SDL_FRect){x*s,y*s,size*s,size*s},colour,shadows,2);
    }
    return sv_hud_icon_draw(r,id,(SDL_FRect){x*s,y*s,size*s,size*s},colour);
}
static bool right_source_text(SDL_Renderer *r,SvFont *f,float s,float right,float y,float width,const char *source,SDL_Color base,float points)
{
    SvMessage m={0};while(m.length<sizeof(m.bytes)-1&&source[m.length]){m.bytes[m.length]=(unsigned char)source[m.length];++m.length;}SvMessageText visual=sv_message_text(&m);if(!visual.length)return true;
    int full_width,full_height;if(!sv_font_measure(f,visual.text,points,s,&full_width,&full_height,false))return false;float at=SDL_max(right-width,right-full_width/s);SDL_Rect old;bool enabled=SDL_RenderClipEnabled(r);if(enabled)SDL_GetRenderClipRect(r,&old);SDL_Rect clip={(int)((right-width)*s),(int)(y*s),(int)(width*s),(int)SDL_ceilf((full_height/s+2)*s)};if(enabled){SDL_Rect intersection;if(!SDL_GetRectIntersection(&old,&clip,&intersection))return true;clip=intersection;}if(!SDL_SetRenderClipRect(r,&clip))return false;
    bool ok=true;for(size_t a=0;ok&&a<visual.length;){size_t b=a+1;while(b<visual.length&&visual.colors[b]==visual.colors[a])++b;char part[SV_STATUS_TEXT];memcpy(part,visual.text+a,b-a);part[b-a]=0;SDL_Color c=visual.colors[a]==1?base:term_colour(visual.colors[a]);ok=text(r,f,s,at,y,part,c,points);int run_width,run_height;if(ok)ok=sv_font_measure(f,part,points,s,&run_width,&run_height,false);if(ok)at+=run_width/s;a=b;}
    SDL_SetRenderClipRect(r,enabled?&old:NULL);return ok;
}
SvHudCombatStatus sv_hud_combat_status(const SvHud *hud)
{
    SvHudCombatStatus out={0};
    if(!sv_hud_has(hud,SV_HUD_EXTRA))return out;
    SvMessage message={0};
    while(message.length<SV_STATUS_TEXT-1&&hud->extra[message.length]){
        message.bytes[message.length]=(unsigned char)hud->extra[message.length];++message.length;
    }
    SvMessageText visual=sv_message_text(&message);
    /* prt_extra_status sends fixed three-cell slots: stance, hand, FK, Pj.
     * Recognize only the first two slots; preserve all other server text. */
    bool stance=visual.length>=3&&visual.text[2]==' '&&
        (!memcmp(visual.text,"Bl",2)||!memcmp(visual.text,"Df",2)||!memcmp(visual.text,"Of",2));
    bool hand=visual.length>=6&&visual.text[5]==' '&&
        (!memcmp(visual.text+3,"DH",2)||!memcmp(visual.text+3,"MH",2));
    if(stance){memcpy(out.stance,visual.text,2);out.stance_colour=term_colour(visual.colors[0]);}
    if(hand){memcpy(out.hand,visual.text+3,2);out.hand_colour=term_colour(visual.colors[3]);}
    for(size_t i=0;i<visual.length;++i){
        if((stance&&i<3)||(hand&&i>=3&&i<6))continue;
        size_t at=out.remaining.length++;
        out.remaining.text[at]=visual.text[i];out.remaining.colors[at]=visual.colors[i];
    }
    while(out.remaining.length&&out.remaining.text[out.remaining.length-1]==' ')--out.remaining.length;
    out.remaining.text[out.remaining.length]=0;
    return out;
}
/* Remaining extra status uses the same byte/colour presentation as messages.
 * Wrap measured glyphs without dropping unfamiliar server text. */
typedef struct { SvMessageText visual; size_t starts[SV_STATUS_TEXT]; size_t count; } HudExtra;
static bool extra_layout(HudExtra *out,SvFont *font,float scale,float width,const SvHud *hud,
    const SvHudEffectsContentUi *ui)
{
    *out=(HudExtra){0};out->visual=sv_hud_combat_status(hud).remaining;if(!out->visual.length)return true;
    out->starts[out->count++]=0;size_t begin=0;
    for(size_t i=0;i<out->visual.length;++i){char part[SV_STATUS_TEXT];size_t size=i-begin+1;memcpy(part,out->visual.text+begin,size);part[size]=0;int w,h;
        if(!sv_font_measure(font,part,ui->extra_size,scale,&w,&h,false))return false;
        if(w>width*scale&&i>begin){out->starts[out->count++]=i;begin=i;}}
    return true;
}
static bool extra_draw(const HudExtra *extra,SDL_Renderer *r,SvFont *font,float scale,float x,float y,
    const SvHudEffectsContentUi *ui)
{
    for(size_t line=0;line<extra->count;++line){size_t end=line+1<extra->count?extra->starts[line+1]:extra->visual.length;float at=x;
        for(size_t a=extra->starts[line];a<end;){size_t b=a+1;while(b<end&&extra->visual.colors[b]==extra->visual.colors[a])++b;
            char part[SV_STATUS_TEXT];memcpy(part,extra->visual.text+a,b-a);part[b-a]=0;int w,h;
            if(!text(r,font,scale,at,y+line*ui->extra_step,part,term_colour(extra->visual.colors[a]),ui->extra_size)||
                !sv_font_measure(font,part,ui->extra_size,scale,&w,&h,false))return false;
            at+=w/scale;a=b;}}
    return true;
}
static bool character_pair(SDL_Renderer *r,SvFont *f,float s,float x,float y,float w,
    const char *label,const char *value,SDL_Color c,float points,const SvCharacterBodyUi *ui)
{
    if(SDL_RenderClipEnabled(r)){SDL_Rect clip;SDL_GetRenderClipRect(r,&clip);if(y*s>=clip.y+clip.h||(y+points*3)*s<clip.y)return true;}
    int vw,vh;if(!sv_font_measure(f,value,points,s,&vw,&vh,false))return false;
    float label_width=SDL_max(0,w-vw/s-ui->label_gap);
    if(label_width>0&&!clipped_text(r,f,s,x,y,label_width,label,ui->label,points))return false;
    if(vw/s>w-label_width-ui->value_gap){float offset=label_width+ui->value_gap;if(!clipped_text(r,f,s,x+offset,y,SDL_max(1,w-offset),value,c,points))return false;}
    else if(!right_text(r,f,s,x+w,y,value,c,points))return false;
    for(float at=0;at<w;at+=2)if(!fill(r,s,x+at,y+points*1.17f,1,1,ui->row_rule))return false;
    return true;
}
static bool tracked_text(SDL_Renderer *r,SvFont *f,float s,float x,float y,const char *label,SDL_Color colour,float points,float tracking)
{
    for(const char *a=label;*a;++a){char ch[2]={*a,0};int w,h;if(!text(r,f,s,x,y,ch,colour,points)||!sv_font_measure(f,ch,points,s,&w,&h,false))return false;x+=w/s+points*tracking;}return true;
}
static void integer(char *out,size_t n,int64_t v)
{
    char digits[32];snprintf(digits,sizeof(digits),"%lld",(long long)v);size_t len=strlen(digits),at=0;
    for(size_t i=0;i<len&&at+1<n;++i){out[at++]=digits[i];if(digits[i]!='-'&&i+1<len&&(len-i-1)%3==0&&at+1<n)out[at++]=',';}out[at]=0;
}
/* Both the right widget and Character primary use the HTML's overview columns,
 * combat groups and detail sections. The larger source values remain below. */
static void stat_number(char *out,size_t size,int value,bool linear)
{
    int bonus=value-18;
    if(value<=18)snprintf(out,size,"%d",value);
    else if(bonus>=220)snprintf(out,size,linear?"**":"18/***");
    else if(linear)snprintf(out,size,"%d.%d",18+bonus/10,bonus%10);
    else snprintf(out,size,bonus>=100?"18/%03d":"18/%02d",bonus);
}
static void stat_display_number(char *out,size_t size,int value,bool linear)
{ char number[24];stat_number(number,sizeof(number),value,linear);if(!linear&&value>18)snprintf(out,size,"18 / %s",number+3);else SDL_strlcpy(out,number,size); }
static SDL_FRect character_primary_bounds(const SvCharacterLayoutUi *ui, float width, float height,
    float left, bool resists)
{
    float available_width = width - left - 2 * ui->margin;
    float available_height = height - 2 * ui->margin;
    float panel_width = SDL_min(SDL_min((float)ui->maximum_width,width * ui->width_share),available_width);
    float base_height = SDL_min(SDL_max(height * ui->height_share,(float)ui->minimum_height),available_height);
    float panel_height = resists ? SDL_min(ui->resists_height,available_height) : base_height;
    return (SDL_FRect){SDL_max(left + ui->margin,(width - panel_width) / 2),
        SDL_min((height - base_height) / 2,height - ui->margin - panel_height),panel_width,panel_height};
}

static SvHudCharacterLayout character_layout(SDL_FRect panel, const SvCharacterUi *ui, bool primary)
{
    const SvCharacterDensityUi *density = primary ? &ui->primary : &ui->widget;
    const SvCharacterLayoutUi *g = &ui->layout;
    SvHudCharacterLayout out = {0};
    float h = density->header_height;
    if (panel.w <= 2 || panel.h < h + 2) return out;
    float x = panel.x + 1, y = panel.y + 1, w = panel.w - 2;
    out.panel = panel;
    out.header = (SDL_FRect){x,y,w,h};
    out.body = (SDL_FRect){x,y+h,w,SDL_max(1,panel.h-h-2)};
    float end = x + w;
    if (primary) {
        float close = SDL_min((float)g->close_width,w/4);
        float dump = SDL_min((float)g->dump_width,w/3);
        out.close = (SDL_FRect){end-close,y,close,h};
        out.dump = (SDL_FRect){end-close-dump,y,dump,h};
        float free = w-close-dump;
        float tab = w < g->compact_below ?
            SDL_max((float)g->compact_minimum,(free-g->title_reserve)/SV_HUD_CHARACTER_COUNT) : g->tab_width;
        tab = SDL_min(tab,free/SV_HUD_CHARACTER_COUNT);
        float start = out.dump.x - SV_HUD_CHARACTER_COUNT*tab;
        for (int i = 0; i < SV_HUD_CHARACTER_COUNT; ++i)
            out.tabs[i] = (SDL_FRect){start+i*tab,y,tab,h};
        float notice_width = SDL_min((float)ui->notice_width,panel.w);
        out.notice = (SDL_FRect){panel.x+panel.w-notice_width,
            SDL_max(0,panel.y-ui->notice_gap-ui->notice_height),notice_width,ui->notice_height};
    } else {
        float content = SDL_max(0,w-g->widget_end);
        float tab_scale = SDL_min(1.f,content/(g->summary_width+g->resists_width));
        float summary = g->summary_width*tab_scale, resists = g->resists_width*tab_scale;
        float start = x+content-summary-resists;
        out.tabs[SV_HUD_CHARACTER_PROFILE] = (SDL_FRect){start,y,summary,h};
        out.tabs[SV_HUD_CHARACTER_RESISTS] = (SDL_FRect){start+summary,y,resists,h};
    }
    out.title = (SDL_FRect){x,y,SDL_max(0,out.tabs[SV_HUD_CHARACTER_PROFILE].x-x),h};
    return out;
}

static void character_select(SvHudPresentation *p,SvHudCharacterPage page)
{
    if(page==p->character_page)return;
    p->page_scroll[p->character_page]=p->scroll;p->page_widget_scroll[p->character_page]=p->widget_scroll;
    p->character_page=page;if(page!=SV_HUD_CHARACTER_RESISTS)p->summary_page=page;
    p->scroll=p->page_scroll[page];p->widget_scroll=p->page_widget_scroll[page];p->scroll_max=0;p->widget_scroll_max=0;p->dump_notice=false;
}
static bool character_resists(SvHudPresentation *p,SDL_Renderer *r,SvFont *f,SDL_FRect body,
    bool primary,int *scroll,float em,const SvCharacterResistsUi *ui)
{
    float s=p->scale,x=body.x,y=body.y,width=body.w,height=body.h;
    float pad=em*ui->padding,row=em+ui->row_gap,start=y,at=start+pad;
    SDL_Rect clip={(int)(x*s),(int)(y*s),(int)(width*s),(int)(height*s)};if(!SDL_SetRenderClipRect(r,&clip))return false;
    bool ok=true;
#define DRAW(v) do { if(!(v)){ok=false;goto done;} }while(0)
    /* This source has no item/body flag matrix yet. Unknown is deliberately
     * different from '.', which the baseline uses to assert absence. */
    const char *legend[]={"+ resist / flag","* immunity / max","- susceptibility","1-9 bonus","1-9 penalty","E ESP","s slay / sustain","k kill","@ player / body","? unknown"};
    const SDL_Color colours[]={{242,241,231,255},{228,189,77,255},{217,59,52,255},{105,223,99,255},{255,103,91,255},{89,200,239,255},{240,221,67,255},{242,241,231,255},{208,209,202,255},{130,127,116,255}};
    int widths[10],heights[10];float total=0;for(int i=0;i<10;++i){DRAW(sv_font_measure(f,legend[i],em,s,&widths[i],&heights[i],false));total+=widths[i]/s;}
    float legend_gap=SDL_clamp((width-2*pad-total)/9,em*.35f,em*1.1f),lx=x+pad;
    float gap=em*ui->group_gap,labelw=em*2.4f+ui->label_extra;
    float inner=SDL_max(1,width-2*pad);
    float cw=(inner-3*gap)/4,cell=(cw-labelw)/15;
    int glyph_width,glyph_height;DRAW(sv_font_measure(f,"M",em,s,&glyph_width,&glyph_height,false));
    int columns=4;
    /* The primary reflows at the actual glyph size. The sidebar keeps its
     * dense grid unless its configured typography leaves no cell width. */
    if ((primary && cell<glyph_width/s+ui->cell_gap) || cell<=0) {
        float minimum=labelw+15*SDL_max(ui->cell_minimum,glyph_width/s+ui->cell_gap);
        columns=inner>=2*minimum+gap?2:1;
        cw=(inner-(columns-1)*gap)/columns;
        labelw=SDL_min(labelw,cw/2);
        cell=(cw-labelw)/15;
    }
    int group_rows=(4+columns-1)/columns;float group_height=em*1.55f+20*row+ui->footer_height,group_gap=em;
    float legend_height=em*2.05f;
    for(int i=0;i<10;++i){if(lx+widths[i]/s>x+width-pad+.1f){lx=x+pad;legend_height+=em*1.45f;}lx+=widths[i]/s+legend_gap;}
    float content_height=2*pad+legend_height+group_rows*group_height+(group_rows-1)*group_gap;
    int maximum=SDL_max(0,(int)SDL_ceilf(content_height-height));*scroll=SDL_clamp(*scroll,0,maximum);
    if(primary)p->scroll_max=maximum;else p->widget_scroll_max=maximum;
    start=y-*scroll;at=start+pad;lx=x+pad;
    for(int i=0;i<10;++i){if(lx+widths[i]/s>x+width-pad+.1f){lx=x+pad;at+=em*1.45f;}const char *space=SDL_strchr(legend[i],' ');size_t prefix=space?(size_t)(space-legend[i]):1;char mark[8];SDL_memcpy(mark,legend[i],prefix);mark[prefix]=0;int mw,mh;DRAW(text(r,f,s,lx,at,mark,colours[i],em));DRAW(sv_font_measure(f,mark,em,s,&mw,&mh,false));DRAW(text(r,f,s,lx+mw/s,at,legend[i]+prefix,ui->legend_text,em));lx+=widths[i]/s+legend_gap;}
    at+=em*2.05f;
    const char *titles[]={"RESISTANCES","ABILITIES","BONUSES","SLAYS / BRANDS"};
    const char *labels[4][19]={{"Fire","Cold","Elec","Acid","Pois","Blnd","Lite","Dark","Soun","Shrd","Nexu","Neth","Conf","Chao","Dise","Watr","Time","Mana","Mind"},{"Fear","Para","HLif","Tele","FFal","Lvtn","Clmb","SInv","Invs","Refl","Wrth","RgHP","RgMP","Food","Vamp","AuID","AMSh","AMFi","Aggr"},{"Spd","Slth","Srch","Infr","Lite","Tunn","Blow","Crit","Shot","Mght","MxHP","MxMP","Luck","STR","INT","WIS","DEX","CON","CHR"},{"Spid","Anim","Orcs","Trol","Gian","Drgn","Demn","Undd","Evil","Dgri","Good","Nonl","Uniq","Fire","Cold","Elec","Acid","Pois","Vorp"}};
    const int slots[]={0,1,2,2,3,4,5,6,7,8,9,10,11,12,13};
    for(int group=0;group<4;++group){float cx=x+pad+(group%columns)*(cw+gap),gy=at+(group/columns)*(group_height+group_gap);DRAW(text(r,f,s,cx,gy,titles[group],ui->heading,em));float top=gy+em*1.55f;
        DRAW(fill(r,s,cx,top,cw,row,ui->background));DRAW(text(r,f,s,cx,top,"Flag",ui->label,em));
        for(int col=0;col<15;++col){char key[2]={(char)(col==14?'@':'a'+col),0};DRAW(text(r,f,s,cx+labelw+col*cell,top,key,ui->column_label,em));}
        for(int j=0;j<19;++j){float yy=top+(j+1)*row;DRAW(text(r,f,s,cx,yy,labels[group][j],ui->label,em));for(int col=0;col<15;++col)DRAW(text(r,f,s,cx+labelw+col*cell,yy,"?",ui->unknown,em));}
        float foot=top+20*row;DRAW(fill(r,s,cx,foot,cw,ui->footer_height,ui->background));DRAW(line(r,s,cx,foot,cx+cw,foot,ui->rule));DRAW(line(r,s,cx+labelw-1,top,cx+labelw-1,foot+ui->footer_height,ui->divider));
        for(int col=0;col<15;++col){float iw=SDL_max(0,SDL_min(ui->icon_width,cell)),ix=cx+labelw+col*cell+(cell-iw)/2;DRAW(sv_hud_icon_shadow_draw(r,(SvHudIcon)(SV_HUD_ICON_SOURCE_WEAPON+slots[col]),(SDL_FRect){ix*s,(foot+ui->icon_top)*s,iw*s,ui->icon_height*s},ui->icon,2*s,0,0));DRAW(sv_hud_icon_draw(r,(SvHudIcon)(SV_HUD_ICON_SOURCE_WEAPON+slots[col]),(SDL_FRect){ix*s,(foot+ui->icon_top)*s,iw*s,ui->icon_height*s},ui->icon));}
    }
done:SDL_SetRenderClipRect(r,NULL);return ok;
#undef DRAW
}
static bool character_content(SvHudPresentation *p,SDL_Renderer *r,SvFont *f,SvAppView view,SDL_FRect body,
    bool primary,int *scroll,const SvCharacterUi *config,const SvHudLocationTextUi *location)
{
    float s=p->scale,x=body.x,y=body.y,width=body.w,height=body.h;
    const SvHud *h=&view.hud;
    const SvCharacterBodyUi *ui=&config->body;
    float em=primary?config->primary.body_size:config->widget.body_size;
    if(p->character_page==SV_HUD_CHARACTER_RESISTS)return character_resists(p,r,f,body,primary,scroll,em,&config->resists);
    SDL_Rect clip={(int)(x*s),(int)(y*s),(int)(width*s),(int)(height*s)};
    if(!SDL_SetRenderClipRect(r,&clip))return false;
    float start=y-*scroll,step=em*ui->row_step,padding=em*ui->padding,at=start+em*ui->top,gap=em*1.3f;char val[SV_HUD_ROW_TEXT];
#define DRAW(expression) do{if(!(expression))goto failed;}while(0)
    float inner = SDL_max(0,width-2*padding-ui->column_gap);
    float left_col=inner*ui->columns_ratio/(1+ui->columns_ratio),right_col=inner/(1+ui->columns_ratio);
    float right=x+padding+left_col+ui->column_gap,overview_top=at;
    DRAW(text(r,f,s,x+padding,at,view.identity.name_available&&view.identity.name[0]?view.identity.name:"Character",ui->name,em*1.25f));
    DRAW(text(r,f,s,x+padding,at+em*1.73f,"Level",ui->label,em));DRAW(text(r,f,s,x+padding+em*3.6f,at+em*1.73f,sv_hud_has(h,SV_HUD_EXPERIENCE)?p->level_value:"--",p->level_colour,em));
    at+=em*3.45f;
    source_text(h->demographics.body,val);DRAW(character_pair(r,f,s,x+padding,at,left_col,"Body",sv_hud_has(h,SV_HUD_DEMOGRAPHICS)?val:"--",ui->name,em,ui));
    /* Fields outside the status core keep their place but do not acquire
     * invented prototype values. The full Character capability owns them. */
    DRAW(character_pair(r,f,s,x+padding,at+step,left_col,"Trait","--",ui->unavailable,em,ui));
    const char *progress_labels[]={"Experience","Max Exp","Exp to Adv."};
    int64_t progress_values[]={h->experience.current,h->experience.maximum,(int64_t)h->experience.advance-h->experience.current};if(progress_values[2]<0)progress_values[2]=0;
    for(int i=0;i<3;++i){integer(val,sizeof(val),progress_values[i]);DRAW(character_pair(r,f,s,x+padding,at+(i+2)*step,left_col,progress_labels[i],sv_hud_has(h,SV_HUD_EXPERIENCE)?val:"--",(SDL_Color){0,255,0,255},em,ui));}
    DRAW(character_pair(r,f,s,x+padding,at+5*step,left_col,"Mode","--",ui->unavailable,em,ui));
    DRAW(character_pair(r,f,s,x+padding,at+6*step+em*1.08f,left_col,"Status","--",ui->unavailable,em,ui));
    integer(val,sizeof(val),h->currency.carried);DRAW(character_pair(r,f,s,x+padding,at+7*step+em*1.08f,left_col,"Gold",sv_hud_has(h,SV_HUD_CURRENCY)?val:"--",(SDL_Color){0,255,0,255},em,ui));
    const char *resource_names[]={"HP","MP","Stamina"};const SvHudResource *resources[]={&h->hp,&h->mana,&h->stamina};
    for(int i=0;i<3;++i){bool numeric=resource_numeric(h,i);snprintf(val,sizeof(val),"%d / %d",resources[i]->current,resources[i]->maximum);DRAW(character_pair(r,f,s,right,overview_top+(i==2?3:i)*step,right_col,resource_names[i],numeric?val:"--",!numeric?ui->unavailable:resources[i]->current>=resources[i]->maximum?(SDL_Color){0,255,0,255}:resources[i]->current>resources[i]->maximum/10?gold:red,em,ui));}
    DRAW(character_pair(r,f,s,right,overview_top+2*step,right_col,"Sanity",p->rows[3].value,p->rows[3].colour,em,ui));
    DRAW(line(r,s,right,overview_top+4*step+em*.35f,right+right_col,overview_top+4*step+em*.35f,ui->divider));
    static const char *stat_names[]={"STR","INT","WIS","DEX","CON","CHR"};
    for(int i=0;i<6;++i){stat_display_number(val,sizeof(val),h->stats[i].current,p->preferences.linear_stats);DRAW(character_pair(r,f,s,right,overview_top+em*6.15f+i*step,right_col,stat_names[i],h->stats[i].available?val:"--",p->rows[6+i].colour,em,ui));}
    float overview_height=em*(3.45f+1.08f+1.f)+8*step;DRAW(line(r,s,right-ui->column_gap/2.f,overview_top,right-ui->column_gap/2.f,overview_top+overview_height-em*.8f,ui->column_divider));at=overview_top+overview_height;
    DRAW(line(r,s,x,at,x+width,at,ui->rule));at+=em*ui->section_gap;
    const char *groups[]={"MELEE","RANGED","OTHER"};float group_gap=em*ui->combat_gap,cw=SDL_max(0,width-2*padding-2*group_gap)/3;
    for(int i=0;i<3;++i){float cx=x+padding+i*(cw+group_gap);DRAW(tracked_text(r,f,s,cx,at,groups[i],ui->section,em*.9f,.06f));DRAW(line(r,s,cx,at+em*1.26f,cx+cw,at+em*1.26f,ui->divider));
        for(int j=0;j<6;++j){const char *label="",*value="--";SDL_Color colour=ui->unavailable;
            if(i<2){static const char *labels[2][6]={{"Fighting","Hit","Damage","Blows / Round","","Total AC"},{"Bows / Throw","Hit","Damage","Shots / Round","","Infra-Vision"}};label=labels[i][j];
                if(j==1||j==2){snprintf(val,sizeof(val),"%+d",i==0?(j==1?h->combat.melee_hit:h->combat.melee_damage):(j==1?h->combat.ranged_hit:h->combat.ranged_damage));if(sv_hud_has(h,SV_HUD_COMBAT)){value=val;colour=(SDL_Color){0,255,0,255};}}
                else if(i==0&&j==3&&sv_hud_has(h,SV_HUD_BLOWS)){source_text(h->blows.label,val);if(h->blows.value<254)SDL_snprintf(val,sizeof(val),"%u",h->blows.value);else if(!*val)SDL_snprintf(val,sizeof(val),"%s",h->blows.value==255?"Wraith":"PbTrav");value=val;colour=term_colour(h->blows.attribute);}
                else if(i==0&&j==5&&sv_hud_has(h,SV_HUD_ARMOUR)){snprintf(val,sizeof(val),"%d %+d%s",h->armour.base,h->armour.bonus,h->armour.unknown?" ?":"");if(!h->armour.bonus)snprintf(val,sizeof(val),"%d%s",h->armour.base,h->armour.unknown?" ?":"");value=val;colour=p->rows[12].colour;}}
            else {static const char *labels[]={"Stealth","Disarming","Perception","Magic Device","Saving Throw","Searching"};label=labels[j];}
            if(*label)DRAW(character_pair(r,f,s,cx,at+em*1.57f+j*step,cw,label,value,colour,em,ui));}
    }
    at+=em*1.57f+6*step+em*.8f;DRAW(line(r,s,x,at,x+width,at,ui->rule));
    if(primary){
        at+=em*ui->section_gap;
        if(p->character_page==SV_HUD_CHARACTER_PROFILE){
            DRAW(tracked_text(r,f,s,x+padding,at,"CHARACTER BACKGROUND",ui->section,em,.07f));
            DRAW(text(r,f,s,x+padding,at+em*1.75f,"--",ui->unavailable,em));at+=em*8.2f;
        }else{
            DRAW(tracked_text(r,f,s,x+padding,at,"DETAILS",ui->section,em,.07f));at+=em*1.7f;
            const char *names[]={"Sex","Age","Height","Weight","Social Class"};int values[]={0,h->demographics.age,h->demographics.height,h->demographics.weight,h->demographics.social_class};
            int cols=SDL_clamp((int)((width-2*padding+gap)/(ui->detail_minimum+gap)),1,5);float dw=(width-2*padding-gap*(cols-1))/cols;
            for(int j=0;j<5;++j){SDL_snprintf(val,sizeof(val),"%d",values[j]);DRAW(character_pair(r,f,s,x+padding+(j%cols)*(dw+gap),at+(j/cols)*step,dw,names[j],j&&sv_hud_has(h,SV_HUD_DEMOGRAPHICS)?val:"--",ui->name,em,ui));}
            at+=((5+cols-1)/cols)*step+em*.8f;
        }
        DRAW(line(r,s,x,at,x+width,at,ui->rule));
    }
    at+=em*.7f;
    if(p->location.available)DRAW(draw_location(r,f,(SDL_FRect){(x+padding)*s,at*s,(width-2*padding)*s,
        ui->location_height*s},s,&p->location,false,location));
    else DRAW(text(r,f,s,x+padding,at,"--",ui->location_missing,em));
    at+=em*2.0f;
    {int maximum=(int)(at-start-height+ui->bottom);if(maximum<0)maximum=0;if(*scroll>maximum)*scroll=maximum;if(primary)p->scroll_max=maximum;else p->widget_scroll_max=maximum;}
    return SDL_SetRenderClipRect(r,NULL);
failed:SDL_SetRenderClipRect(r,NULL);return false;
#undef DRAW
}
static bool coin(SDL_Renderer *r,float s,float x,float y,int size)
{
    /* .gold-icon: 21px circular brass radial gradient, not a generic glyph. */
    static const SvUiColourStop stops[]={{0,{255,241,132,255}},{.32,{216,163,31,255}},{.72,{104,65,7,255}},{1,{104,65,7,255}}};
    int pixels=(int)SDL_ceilf(size*s);SDL_Surface *surface=SDL_CreateSurface(pixels,pixels,SDL_PIXELFORMAT_RGBA32);if(!surface)return false;
    for(int yy=0;yy<pixels;++yy){unsigned char *p=(unsigned char*)surface->pixels+surface->pitch*yy;for(int xx=0;xx<pixels;++xx){float u=(xx+.5f)/pixels,v=(yy+.5f)/pixels,d=SDL_sqrtf((u-.5f)*(u-.5f)+(v-.5f)*(v-.5f));SDL_Color c=gradient(stops,4,SDL_sqrtf((u-.35f)*(u-.35f)+(v-.30f)*(v-.30f))/.9f);if(d>.5f)c.a=0;else if(d>.455f)c=(SDL_Color){208,157,35,255};p[xx*4]=c.r;p[xx*4+1]=c.g;p[xx*4+2]=c.b;p[xx*4+3]=c.a;}}
    SDL_Texture *texture=SDL_CreateTextureFromSurface(r,surface);SDL_DestroySurface(surface);if(!texture)return false;SDL_FRect target={x*s,y*s,size*s,size*s};bool ok=SDL_RenderTexture(r,texture,NULL,&target);SDL_DestroyTexture(texture);return ok;
}
typedef struct {int width,height,phase,severity;float scale;Uint32 colour;bool active,critical;SDL_Texture *texture;} HudTileRaster;
typedef struct {HudTileRaster raster[96];unsigned next;} HudTileCache;
static bool status_tile(SDL_Renderer *r,float s,float x,float y,float w,float h,SDL_Color colour,bool active,int severity,bool critical,int frame_phase)
{
    const char *key="sv.hud.status-tile-raster-cache";SDL_PropertiesID properties=SDL_GetRendererProperties(r);HudTileCache *cache=SDL_GetPointerProperty(properties,key,NULL);
    if(!cache){cache=SDL_calloc(1,sizeof(*cache));if(!cache)return false;if(!SDL_SetPointerPropertyWithCleanup(properties,key,cache,raster_cache_free,NULL))return false;}
    critical=active&&critical;int phase=critical?frame_phase:0;float pulse=phase/15.f;pulse=pulse*pulse*(3-2*pulse);
    int padding=critical?12:4,pw=(int)SDL_ceilf((w+2*padding)*s),ph=(int)SDL_ceilf((h+2*padding)*s);Uint32 code=((Uint32)colour.r<<24)|((Uint32)colour.g<<16)|((Uint32)colour.b<<8)|colour.a;SDL_Texture *texture=NULL;
    for(size_t i=0;i<SDL_arraysize(cache->raster);++i){HudTileRaster *item=&cache->raster[i];if(item->texture&&item->width==pw&&item->height==ph&&item->phase==phase&&item->severity==severity&&item->scale==s&&item->colour==code&&item->active==active&&item->critical==critical){texture=item->texture;break;}}
    if(!texture){SDL_Surface *surface=SDL_CreateSurface(pw,ph,SDL_PIXELFORMAT_RGBA32);if(!surface)return false;
        float opacity=1; /* Whole-tile CSS opacity is applied after group composition. */
        for(int row=0;row<ph;++row){unsigned char *pixel=(unsigned char*)surface->pixels+row*surface->pitch;for(int column=0;column<pw;++column){float u=(column+.5f)/s-padding,v=(row+.5f)/s-padding,qx=SDL_fabsf(u-w/2)-(w/2-2),qy=SDL_fabsf(v-h/2)-(h/2-2);float distance=SDL_sqrtf(SDL_max(qx,0)*SDL_max(qx,0)+SDL_max(qy,0)*SDL_max(qy,0))+SDL_min(SDL_max(qx,qy),0)-2;
            SvUiRgb c={0,0,0};float alpha=0;
            if(distance<=0){alpha=opacity;
                if(critical)c=rgb((SDL_Color){16,11,9,255});else c=rgb(colour_mix(active?(SDL_Color){25,28,24,255}:(SDL_Color){18,21,18,255},active?(SDL_Color){7,9,7,255}:(SDL_Color){5,7,5,255},v/h));
                float dx=u-w*.5f,dy=v-h*.35f,radius=SDL_sqrtf((w*.5f)*(w*.5f)+(h*.65f)*(h*.65f)),radial=SDL_sqrtf(dx*dx+dy*dy)/radius,end=critical?.70f:.68f;
                if(active&&radial<end){SDL_Color tint=colour;tint.a=255;c=over(c,tint,(critical?.28f:.17f)*(1-radial/end));}
                if(critical){float diagonal=css_angle(u,v,w,h,135);float stripe=diagonal<.44f?0:diagonal<.45f?(diagonal-.44f)/.01f:diagonal<.49f?1:diagonal<.50f?(1-(diagonal-.49f)/.01f):0;c=over(c,(SDL_Color){0,0,0,133},stripe);}
                if(distance> -1){SDL_Color edge=active?colour_mix(colour,(SDL_Color){36,40,32,255},.64f):(SDL_Color){66,71,64,255};if(critical){edge=colour_mix(colour,(SDL_Color){255,255,255,255},.12f*pulse);alpha=opacity*(.74f+.26f*pulse);}c=rgb(edge);}
                else if(distance> -2)c=rgb(critical?colour_mix((SDL_Color){23,8,6,255},(SDL_Color){37,10,7,255},pulse):(SDL_Color){8,10,8,255});
                else if(v<2)c=over(c,(SDL_Color){255,255,255,18},1);
            }else if(active){float blur=critical?(severity>=4?11:7):3,near=SDL_expf(-distance*distance/(2*blur*blur));alpha=(critical?.42f+.33f*pulse:.23f)*near*opacity;c=rgb(colour);}
            if(critical){float gray=c.r*.2126f+c.g*.7152f+c.b*.0722f,saturation=.92f+.22f*pulse,brightness=.92f+((severity>=4?1.3f:1.2f)-.92f)*pulse;c=(SvUiRgb){(gray+(c.r-gray)*saturation)*brightness,(gray+(c.g-gray)*saturation)*brightness,(gray+(c.b-gray)*saturation)*brightness};}
            if(!active){float gray=c.r*.2126f+c.g*.7152f+c.b*.0722f;c=(SvUiRgb){gray*.9664f+c.r*.0336f,gray*.9664f+c.g*.0336f,gray*.9664f+c.b*.0336f};}
            pixel[column*4]=SDL_clamp(c.r,0,255);pixel[column*4+1]=SDL_clamp(c.g,0,255);pixel[column*4+2]=SDL_clamp(c.b,0,255);pixel[column*4+3]=SDL_clamp(alpha*255,0,255);
        }}
        texture=SDL_CreateTextureFromSurface(r,surface);SDL_DestroySurface(surface);if(!texture)return false;SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
        HudTileRaster *slot=&cache->raster[cache->next++%SDL_arraysize(cache->raster)];if(slot->texture)SDL_DestroyTexture(slot->texture);*slot=(HudTileRaster){pw,ph,phase,severity,s,code,active,critical,texture};
    }
    SDL_FRect target={(x-padding)*s,(y-padding)*s,(float)pw,(float)ph};return SDL_RenderTexture(r,texture,NULL,&target);
}
static SDL_Color critical_tint(SDL_Color colour,int severity,int phase)
{
    float pulse=phase/15.f;pulse=pulse*pulse*(3-2*pulse);float brightness=.92f+((severity>=4?1.3f:1.2f)-.92f)*pulse,saturation=.92f+.22f*pulse,gray=colour.r*.2126f+colour.g*.7152f+colour.b*.0722f;
    return (SDL_Color){SDL_clamp((gray+(colour.r-gray)*saturation)*brightness,0,255),SDL_clamp((gray+(colour.g-gray)*saturation)*brightness,0,255),SDL_clamp((gray+(colour.b-gray)*saturation)*brightness,0,255),colour.a};
}
static bool shield_mark(SDL_Renderer *r,float s,float x,float y,int type,SDL_Color c)
{
    /* The source's Unicode shield marks are geometry here, so the selected
     * encoded PCF font never substitutes an unsupported '?' glyph. */
    if(type==0){const float a[][2]={{7,0},{3,1},{1,4},{1,8},{4,10},{8,10},{10,7}};for(size_t i=1;i<SDL_arraysize(a);++i)if(!line(r,s,x+a[i-1][0],y+a[i-1][1],x+a[i][0],y+a[i][1],c))return false;return line(r,s,x+7,y,x+7,y+4,c)&&line(r,s,x+7,y,x+3,y,c);}
    if(type==1)return icon(r,s,x-1,y-1,13,SV_HUD_ICON_STATUS_ELEC,c);
    if(type==2)return line(r,s,x+2,y+2,x+9,y+9,c)&&line(r,s,x+9,y+2,x+2,y+9,c);
    if(type==3)return line(r,s,x,y+6,x+3,y+3,c)&&line(r,s,x+3,y+3,x+7,y+8,c)&&line(r,s,x+7,y+8,x+11,y+5,c);
    if(type==4)return line(r,s,x+5,y,x+5,y+11,c)&&line(r,s,x,y+5,x+11,y+5,c)&&line(r,s,x+1,y+1,x+10,y+10,c)&&line(r,s,x+10,y+1,x+1,y+10,c);
    if(type==5)return line(r,s,x+5,y,x+7,y+4,c)&&line(r,s,x+7,y+4,x+11,y+5,c)&&line(r,s,x+11,y+5,x+7,y+7,c)&&line(r,s,x+7,y+7,x+5,y+11,c)&&line(r,s,x+5,y+11,x+4,y+7,c)&&line(r,s,x+4,y+7,x,y+5,c)&&line(r,s,x,y+5,x+4,y+4,c)&&line(r,s,x+4,y+4,x+5,y,c);
    return line(r,s,x+5,y,x+11,y+5,c)&&line(r,s,x+11,y+5,x+5,y+11,c)&&line(r,s,x+5,y+11,x,y+5,c)&&line(r,s,x,y+5,x+5,y,c);
}
/* CSS opacity belongs to the composed tile, not independently to its
 * background and SVG. A renderer-owned scratch target flattens the group once. */
typedef struct {SDL_Texture *texture;int width,height;} HudTileGroup;
static bool condition_tile(SDL_Renderer *r,float s,float x,float y,float w,float h,SDL_Color colour,bool active,int severity,bool critical,int phase,SvHudIcon glyph,float icon_size,int shield,bool compact)
{
    SDL_PropertiesID properties=SDL_GetRendererProperties(r);const char *key="sv.hud.tile-group-target";
    HudTileGroup *group=SDL_GetPointerProperty(properties,key,NULL);
    if(!group){group=SDL_calloc(1,sizeof(*group));if(!group)return false;if(!SDL_SetPointerPropertyWithCleanup(properties,key,group,raster_cache_free,NULL))return false;}
    critical=active&&critical;int padding=critical?12:4;
    float origin_x=SDL_floorf((x-padding)*s),origin_y=SDL_floorf((y-padding)*s);
    int width=(int)SDL_ceilf((x+w+padding)*s-origin_x),height=(int)SDL_ceilf((y+h+padding)*s-origin_y);
    if(!group->texture||group->width<width||group->height<height){
        int wanted_w=SDL_max(width,group->width),wanted_h=SDL_max(height,group->height);
        SDL_Texture *texture=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,wanted_w,wanted_h);
        if(!texture)return false;
        if(!SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND_PREMULTIPLIED)){SDL_DestroyTexture(texture);return false;}
        if(group->texture)SDL_DestroyTexture(group->texture);group->texture=texture;group->width=wanted_w;group->height=wanted_h;
    }
    SDL_Texture *previous=SDL_GetRenderTarget(r);SDL_Rect viewport,clip;bool clipped=SDL_RenderClipEnabled(r),viewport_set=SDL_RenderViewportSet(r);SDL_BlendMode blend;
    if(!SDL_GetRenderViewport(r,&viewport)||!SDL_GetRenderClipRect(r,&clip)||!SDL_GetRenderDrawBlendMode(r,&blend))return false;
    bool ok=SDL_SetRenderTarget(r,group->texture)&&SDL_SetRenderViewport(r,NULL)&&SDL_SetRenderClipRect(r,NULL)&&SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND)&&SDL_SetRenderDrawColor(r,0,0,0,0)&&SDL_RenderClear(r);
    float tx=x-origin_x/s,ty=y-origin_y/s;
    if(ok)ok=status_tile(r,s,tx,ty,w,h,colour,active,severity,critical,phase);
    if(!active){float gray=.2126f*colour.r+.7152f*colour.g+.0722f*colour.b;colour=(SDL_Color){gray*.9664f+colour.r*.0336f,gray*.9664f+colour.g*.0336f,gray*.9664f+colour.b*.0336f,255};}
    else if(critical)colour=critical_tint(colour,severity,phase);
    if(ok)ok=icon(r,s,tx+(w-icon_size)/2,ty+(h-icon_size)/2,icon_size,glyph,colour);
    if(ok&&shield>=0){float mark_scale=s*(compact?.72f:1);ok=shield_mark(r,mark_scale,tx*s/mark_scale+(w*s/mark_scale-11)/2,ty*s/mark_scale+(h*s/mark_scale-11)/2,shield,colour);}
    /* Preserve automatic viewport semantics: restoring its old rectangle as an
     * explicit viewport freezes the window size across subsequent resizes. */
    bool restored=SDL_SetRenderTarget(r,previous)&&SDL_SetRenderViewport(r,viewport_set?&viewport:NULL)&&SDL_SetRenderClipRect(r,clipped?&clip:NULL)&&SDL_SetRenderDrawBlendMode(r,blend);
    if(!ok||!restored)return false;
    float pulse=phase/15.f;pulse=pulse*pulse*(3-2*pulse);float dim=severity>=4?.72f:.78f;
    Uint8 opacity=(Uint8)(255*(!active?.25f:critical?dim+(1-dim)*pulse:1));
    /* Render targets contain premultiplied RGB: modulate both RGB and alpha. */
    SDL_FRect source={0,0,width,height},target={origin_x,origin_y,width,height};
    return SDL_SetTextureColorMod(group->texture,opacity,opacity,opacity)&&SDL_SetTextureAlphaMod(group->texture,opacity)&&SDL_RenderTexture(r,group->texture,&source,&target);
}
static bool wide_ground(SDL_Renderer *r,float s,float x,float y,float w,float h,const SvHudMeterGradient *g)
{
    const SvUiColourStop stops[]={{0,g->start},{g->midpoint,g->middle},{1,g->end}};
    int cols=(int)SDL_ceilf(w*s);
    for(int i=0;i<cols;++i){
        SDL_Color c=gradient(stops,SDL_arraysize(stops),(float)i/cols);
        SDL_FRect band={x*s+i,y*s,1,h*s};
        if(!SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)||!SDL_RenderFillRect(r,&band))return false;
    }
    return true;
}
static bool wide_reflection(SDL_Renderer *r,float s,float x,float y,float w,float h)
{
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(r,&old);if(!SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))return false;bool ok=true;
    int cols=(int)SDL_ceilf(w*s);for(int i=0;ok&&i<cols;++i){float t=(float)i/cols;SDL_Color c=t<.22f?(SDL_Color){213,236,255,(unsigned char)(77*(1-t/.22f))}:t>.76f?(SDL_Color){0,0,0,(unsigned char)(46*(t-.76f)/.24f)}:(SDL_Color){0,0,0,0};SDL_FRect band={x*s+i,y*s,1,h*s};ok=SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderFillRect(r,&band);}SDL_SetRenderDrawBlendMode(r,old);return ok;
}
static bool xp_drained(SDL_Renderer *r,float s,float x,float y,float w,float h,const SvHudEnamelUi *ui)
{
    const SvHudMeterGradient *g=&ui->gradient;
    const SvUiColourStop stops[]={{0,g->start},{g->midpoint,g->middle},{1,g->end}};
    int rows=(int)SDL_ceilf(h*s);
    for(int row=0;row<rows;++row){float t=rows>1?(float)row/(rows-1):0;SvUiRgb c=rgb(gradient(stops,3,t));if(t<ui->highlight_end)c=over(c,ui->highlight,1-t/ui->highlight_end);c=over(c,(SDL_Color){0,0,0,77},SDL_expf(-(1-t)*(1-t)*h*h/32));float jag=t<.21f?3-2*t/.21f:t<.43f?1+2*(t-.21f)/.22f:t<.61f?3-3*(t-.43f)/.18f:t<.79f?3*(t-.61f)/.18f:3-2*(t-.79f)/.21f;SDL_FRect band={(x+jag)*s,y*s+row,SDL_max(0,(w-jag)*s),1};if(!SDL_SetRenderDrawColor(r,c.r,c.g,c.b,245)||!SDL_RenderFillRect(r,&band))return false;}
    return true;
}
/* Match overview: composite a dim layer over the freshly drawn live scene.
 * No framebuffer readback/cache: weather and colour effects keep every frame. */
static bool modal_backdrop(SDL_Renderer *r,int width,int height,SDL_Color colour)
{
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(r,&old);
    if(!SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))return false;
    bool ok=sv_ui_fill(r,(SDL_FRect){0,0,width,height},colour);
    return SDL_SetRenderDrawBlendMode(r,old)&&ok;
}
static SDL_FRect character_pixels(SDL_FRect box, float s)
{
    return (SDL_FRect){box.x*s,box.y*s,box.w*s,box.h*s};
}

static bool character_hover(const SvHudPresentation *p, SDL_FRect box, bool enabled)
{
    return enabled && pointer_hit(p,p->scale,box.x,box.y,box.w,box.h);
}

static bool character_fill(SDL_Renderer *r, float s, SDL_FRect box, SDL_Color colour)
{
    if (!colour.a || box.w <= 0 || box.h <= 0) return true;
    SDL_BlendMode previous;
    if (!SDL_GetRenderDrawBlendMode(r,&previous) || !SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))
        return false;
    bool ok = sv_ui_fill(r,character_pixels(box,s),colour);
    return SDL_SetRenderDrawBlendMode(r,previous) && ok;
}

static bool character_tab(const SvHudPresentation *p, SDL_Renderer *r, SvFont *font, SDL_FRect box,
    const char *label, const SvCharacterUi *ui, const SvCharacterDensityUi *density,
    bool selected, bool enabled)
{
    float s = p->scale;
    const SvUiPaint *normal = sv_ui_control_paint(&ui->tab,enabled,false,false);
    bool hovered = character_hover(p,box,enabled);
    const SvUiPaint *paint = sv_ui_control_paint(&ui->tab,enabled,hovered,false);
    float rule = box.y+box.h-density->underline_inset;
    if (!character_fill(r,s,box,normal->background) ||
        !line(r,s,box.x,box.y,box.x,box.y+box.h,paint->border)) return false;
    if (selected) {
        const SvUiPaint *selection = sv_ui_control_paint(&density->selected_tab,enabled,hovered,false);
        if (!character_fill(r,s,box,selection->background) ||
            !line(r,s,box.x,rule,box.x+box.w,rule,selection->border)) return false;
        normal = selection;
    }
    if (hovered) {
        SDL_FRect highlight = box;
        highlight.h -= density->underline_inset;
        if (!character_fill(r,s,highlight,paint->background)) return false;
    }
    return sv_ui_label(r,font,character_pixels(box,s),label,density->tab_size,s,
        (selected ? normal : paint)->text,true);
}

static bool character_head(SvHudPresentation *p, SDL_Renderer *r, SvFont *font,
    const SvHudCharacterLayout *layout, const SvCharacterUi *ui, bool primary, bool enabled)
{
    const SvCharacterDensityUi *density = primary ? &ui->primary : &ui->widget;
    float s = p->scale;
    SDL_FRect header = layout->header;
    if (!sv_ui_fill(r,character_pixels(header,s),ui->header.background)) return false;
    SDL_BlendMode previous;
    if (!SDL_GetRenderDrawBlendMode(r,&previous) || !SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))
        return false;
    bool ok = true;
    for (int j = 0; ok && j < (int)header.h; ++j) {
        SDL_Color glow = ui->header_glow;
        glow.a = (Uint8)(glow.a*SDL_max(0,1-j/(header.h*.7f)));
        ok = fill(r,s,header.x,header.y+j,header.w,1,glow);
    }
    if (!SDL_SetRenderDrawBlendMode(r,previous) || !ok ||
        !line(r,s,header.x,header.y+header.h-1,header.x+header.w,header.y+header.h-1,ui->header.border))
        return false;
    SDL_FRect title = layout->title;
    const SvUiPaint *title_paint = sv_ui_control_paint(&ui->widget_title,enabled,
        character_hover(p,title,enabled),false);
    if (title.w > ui->layout.title_inset) {
        SDL_Rect clip = {(int)SDL_floorf(title.x*s),(int)SDL_floorf(title.y*s),
            (int)SDL_ceilf(title.w*s),(int)SDL_ceilf(title.h*s)};
        if (!SDL_SetRenderClipRect(r,&clip)) return false;
        ok = tracked_text(r,font,s,title.x+ui->layout.title_inset,title.y+density->title_top,
            "CHARACTER",primary ? ui->header.text : title_paint->text,density->title_size,.09f);
        if (!SDL_SetRenderClipRect(r,NULL) || !ok) return false;
    }
    title.h -= 1;
    if (!primary && !character_fill(r,s,title,title_paint->background)) return false;
    const char *labels[] = {primary ? "PROFILE" : "PROFILE / SKILLS","SKILLS","RESISTS"};
    for (int i = 0; i < SV_HUD_CHARACTER_COUNT; ++i) {
        SDL_FRect tab = layout->tabs[i];
        if (tab.w <= 0) continue;
        bool selected = primary ? i == (int)p->character_page :
            (i == SV_HUD_CHARACTER_RESISTS) == (p->character_page == SV_HUD_CHARACTER_RESISTS);
        if (!character_tab(p,r,font,tab,labels[i],ui,density,selected,enabled)) return false;
    }
    if (!primary) return true;
    SDL_FRect dump = layout->dump, close = layout->close;
    const SvUiPaint *dump_paint = sv_ui_control_paint(&ui->dump,false,false,false);
    float dump_inset = SDL_min((float)ui->layout.title_inset+4,dump.w/2);
    SDL_FRect dump_label = {dump.x+dump_inset,dump.y+SDL_max(0,(dump.h-density->tab_size)/2+.5f),
        dump.w-dump_inset,dump.h};
    const SvUiPaint *close_paint = sv_ui_control_paint(&ui->close,enabled,character_hover(p,close,enabled),false);
    float cx = close.x+close.w/2, cy = close.y+close.h/2;
    float mark = SDL_min(4.f,close.w/2);
    return character_fill(r,s,dump,dump_paint->background) &&
        line(r,s,dump.x,dump.y,dump.x,dump.y+dump.h,dump_paint->border) &&
        sv_ui_label_top(r,font,character_pixels(dump_label,s),"DUMP",density->tab_size,s,dump_paint->text) &&
        line(r,s,close.x,close.y,close.x,close.y+close.h,close_paint->border) &&
        character_fill(r,s,(SDL_FRect){close.x+1,close.y+1,close.w-2,close.h-2},close_paint->background) &&
        line(r,s,cx-mark,cy-mark,cx+mark,cy+mark,close_paint->text) &&
        line(r,s,cx+mark,cy-mark,cx-mark,cy+mark,close_paint->text);
}

static void character_cursor(SDL_Renderer *r, const SvHudCharacterLayout *layout, float s, bool primary)
{
    if (!layout->panel.w) return;
    for (int i = 0; i < SV_HUD_CHARACTER_COUNT; ++i)
        if (layout->tabs[i].w > 0) sv_cursor_interactive(r,character_pixels(layout->tabs[i],s));
    if (primary) {
        sv_cursor_interactive(r,character_pixels(layout->close,s));
        sv_cursor_unavailable(r,character_pixels(layout->dump,s));
    } else {
        sv_cursor_interactive(r,character_pixels(layout->title,s));
    }
}

typedef struct {size_t begin[160],end[160],count;} RequestLines;
static RequestLines request_lines(const unsigned char *value,size_t length,size_t columns)
{
    RequestLines lines={0};if(!columns)columns=1;
    for(size_t begin=0;begin<length&&lines.count<SDL_arraysize(lines.begin);){
        size_t end=SDL_min(length,begin+columns),next;
        for(size_t i=begin;i<end;++i)if(value[i]=='\n'||value[i]=='\r'){end=i;break;}
        next=end;
        if(end<length&&value[end]!='\n'&&value[end]!='\r'){
            size_t space=end;while(space>begin&&value[space]!=' ')--space;
            if(space>begin)end=next=space;
        }
        lines.begin[lines.count]=begin;lines.end[lines.count++]=end;
        while(next<length&&(value[next]==' '||value[next]=='\n'||value[next]=='\r'))++next;
        begin=next>begin?next:begin+1;
    }
    return lines;
}
/* Request fields contain encoded game bytes. Render glyph IDs directly, as
 * the message/history surfaces do, rather than interpreting them as UTF-8. */
static bool request_glyphs(SDL_Renderer *r,SvFont *font,const unsigned char *value,
    const unsigned char *colours,size_t length,float x,float y,int cw,int ch,SDL_Color base)
{
    if(!length)return true;
    SDL_Surface *row=SDL_CreateSurface((int)length*cw,ch,SDL_PIXELFORMAT_RGBA32);if(!row)return false;
    bool ok=SDL_ClearSurface(row,0,0,0,0);
    for(size_t i=0;ok&&i<length;++i){
        SDL_Color colour=colours&&colours[i]!=1?term_colour(colours[i]):base;
        SDL_Surface *glyph=sv_font_render_glyph(font,value[i],cw,ch,colour,NULL);
        SDL_Rect dest={(int)i*cw,0,cw,ch};
        ok=glyph&&SDL_BlitSurface(glyph,NULL,row,&dest);SDL_DestroySurface(glyph);
    }
    SDL_Texture *texture=ok?SDL_CreateTextureFromSurface(r,row):NULL;SDL_DestroySurface(row);
    SDL_FRect dest={x,y,(float)length*cw,ch};
    ok=texture&&SDL_RenderTexture(r,texture,NULL,&dest);SDL_DestroyTexture(texture);return ok;
}
static size_t request_prompt(const unsigned char *raw,unsigned char *glyph,unsigned char *colours)
{
    unsigned char colour=1,first=1,previous=1;bool initial=true;size_t count=0;
    const char *palette="dwsorgbuDWvyRGBU";
    for(size_t i=0;i<SV_REQUEST_BYTES&&raw[i];++i){unsigned char c=raw[i];
        if(c>=252&&c<=254)continue;
        if(c==255){if(++i==SV_REQUEST_BYTES||!(c=raw[i]))break;
            if(c==255)c='{';
            else if(c=='-'){previous=colour;colour=first;continue;}
            else if(c=='.'){unsigned char swap=colour;colour=previous;previous=swap;continue;}
            else if(c=='%')continue;
            else {const char *found=strchr(palette,c);if(found){previous=colour;colour=(unsigned char)(found-palette);if(initial)first=colour;continue;}}}
        initial=false;glyph[count]=c;colours[count++]=colour;
    }return count;
}
static bool request_button(SvHudPresentation *p,SDL_Renderer *r,SvFont *font,
    SDL_FRect box,const char *label,bool primary,bool enabled,float s,const SvGameplayDialogsUi *ui)
{
    bool hover=enabled&&p->pointer_known&&p->pointer_x>=box.x&&p->pointer_x<box.x+box.w&&
        p->pointer_y>=box.y&&p->pointer_y<box.y+box.h;
    SDL_Color ink;
    const SvUiStyle *style=primary?&ui->request.primary:&ui->request.button;
    return sv_ui_control_draw(r,(SvUiControl){.bounds=box,.enabled=enabled},style,hover,false,&ink)&&
        sv_ui_label(r,font,box,label,ui->button_size,s,ink,true);
}
const char *sv_hud_direction_topline(SvDirectionView direction)
{
    if(!direction.active)return NULL;
    switch(direction.combat) {
    case SV_COMBAT_FIRE:return "Fire: direction / Num | * Target | - Current | + Current/manual | Esc Cancel";
    case SV_COMBAT_THROW:return "Throw: direction / Num | * Target | - Current | + Current/manual | Esc Cancel";
    case SV_COMBAT_STEAL:return "Steal in which direction?  Arrows / Num  Esc Cancel";
    case SV_COMBAT_SPIKE:return "Spike a door in which direction?  Arrows / Num  Esc Cancel";
    default:break;
    }
    switch(direction.command) {
    case SV_DIRECTIONAL_TUNNEL:return "Dig in which direction?  * Target  Esc Cancel";
    case SV_DIRECTIONAL_OPEN:return "Open in which direction?  * Target  Esc Cancel";
    case SV_DIRECTIONAL_CLOSE:return "Close in which direction?  * Target  Esc Cancel";
    case SV_DIRECTIONAL_BASH:return "Bash in which direction?  * Target  Esc Cancel";
    case SV_DIRECTIONAL_DISARM:return "Disarm in which direction?  * Target  Esc Cancel";
    default:return "Direction?  * Target  - Current  + Target/retry  Esc Cancel";
    }
}
static bool request_child(SvHudPresentation *p,SDL_Renderer *r,SvFont *font,
    SvAppView view,float ui_scale,int width,int height,const SvGameplayDialogsUi *dialogs)
{
    const SvServerDialogUi *ui=&dialogs->request;
    SvServerRequest q=view.request;SvServerRequestDraft draft=view.request_draft;
    bool amount=q.kind==SV_REQUEST_AMOUNT;
    unsigned char prompt[SV_REQUEST_BYTES],colours[SV_REQUEST_BYTES];
    size_t length=request_prompt(q.prompt,prompt,colours);
    char hint[160];
    if(q.kind==SV_REQUEST_AMOUNT){
        if(q.maximum<0)SDL_strlcpy(hint,"Amount: 0 or more. Letters: all; k/M/G factors. Esc: send 0.",sizeof(hint));
        else snprintf(hint,sizeof(hint),"Amount: 0 to %d. Letters: all; k/M/G factors. Esc: send 0.",q.maximum);
    }else if(q.kind==SV_REQUEST_NUMBER)
        snprintf(hint,sizeof(hint),"Number: %d to %d. Initial: %d. Esc: send 0.",q.minimum,q.maximum,q.initial);
    else if(q.kind==SV_REQUEST_STRING)SDL_strlcpy(hint,"Up to 79 game-text bytes. Enter: send; Esc: cancel.",sizeof(hint));
    else if(q.kind==SV_REQUEST_CONFIRM)SDL_strlcpy(hint,q.default_choice==1?
        "Default YES: Enter / Esc / other keys mean Yes; N means No.":q.default_choice?
        "Default NO: Enter / Esc / other keys mean No; Y means Yes.":
        "Choose Y or N. Enter and Esc keep this request open.",sizeof(hint));
    else SDL_strlcpy(hint,q.kind==SV_REQUEST_KEY?"Press a key to answer. Esc: cancel.":"Esc: decline this request.",sizeof(hint));
    SvFontMetrics metrics;if(!sv_font_metrics(font,&metrics))return false;
    float s=SDL_min(ui_scale,SDL_min(width/400.f,height/360.f)),bw=0,bh=0,pad=0,line_height=0,small_line=0;
    int header=amount?ui->amount_header:ui->standard_header;
    int footer=(draft.editable?ui->footer_gap:ui->read_only_footer_gap)+ui->button_height+ui->button_bottom;
    int cw=1,ch=1,sw=1,sh=1;RequestLines question={0},rules={0},feedback={0};
    for(int pass=0;pass<4;++pass){
        pad=(amount?ui->amount_inset:ui->standard_inset)*s;
        bw=SDL_min((amount?ui->amount_width:ui->standard_width)*s,width-2*ui->margin*s);
        cw=SDL_max(1,(int)SDL_roundf(metrics.width*s*ui->prompt_size/18));
        ch=SDL_max(1,(int)SDL_roundf(metrics.height*s*ui->prompt_size/18));
        sw=SDL_max(1,(int)SDL_roundf(metrics.width*s*ui->hint_size/18));
        sh=SDL_max(1,(int)SDL_roundf(metrics.height*s*ui->hint_size/18));
        line_height=ch+ui->prompt_row_gap*s;small_line=sh+ui->hint_row_gap*s;
        question=request_lines(prompt,length,(size_t)SDL_max(1,(int)((bw-2*pad)/cw)));
        rules=request_lines((const unsigned char*)hint,strlen(hint),(size_t)SDL_max(1,(int)((bw-2*pad)/sw)));
        feedback=request_lines((const unsigned char*)draft.hint,strlen(draft.hint),(size_t)SDL_max(1,(int)((bw-2*pad)/sw)));
        float editor=draft.editable?ch+(ui->editor_gap+2*ui->editor_inset+ui->editor_after)*s:ui->hint_gap*s;
        bh=(ui->prompt_top+footer)*s+SDL_max(1,question.count)*line_height+editor+
            rules.count*small_line+(feedback.count?feedback.count*small_line+ui->feedback_gap*s:0);
        if(bh<=height-2*ui->margin*s||pass==3)break;
        s*=SDL_max(.1f,(height-2*ui->margin*s)/bh);
    }
    SDL_FRect box={(width-bw)/2,(height-bh)/2,bw,bh};SvHudRequestLayout previous=p->request;
    SvHudRequestLayout layout={.generation=view.generation,.sequence=q.sequence,
        .valid=true,.editable=draft.editable,.confirm=q.kind==SV_REQUEST_CONFIRM,
        .window=box,.cell_width=cw,.cell_height=ch};
    bool same=previous.valid&&previous.generation==layout.generation&&previous.sequence==layout.sequence&&
        previous.window.x==box.x&&previous.window.y==box.y&&previous.window.w==box.w&&previous.window.h==box.h;
    layout.entered_ns=same?previous.entered_ns:SDL_GetTicksNS();
    if(!(amount?sv_ui_dialog_frame(r,box,s,header*s,&dialogs->frame):
        sv_ui_surface_with_rim(r,box,s,dialogs->frame.rims)&&
        sv_ui_fill(r,(SDL_FRect){box.x+s,box.y+s,box.w-2*s,(header-1)*s},ui->flat_header)&&
        line(r,1,box.x+2*s,box.y+header*s,box.x+box.w-2*s,box.y+header*s,ui->flat_rule))||
       !text(r,font,s,(box.x+pad)/s,box.y/s+ui->title_top,amount?"QUANTITY":"SERVER REQUEST",ui->title,ui->title_size))return false;
    float y=box.y+ui->prompt_top*s;
    for(size_t i=0;i<question.count;++i){size_t begin=question.begin[i];
        if(!request_glyphs(r,font,prompt+begin,colours+begin,question.end[i]-begin,box.x+pad,y,cw,ch,ui->field.text))return false;
        y+=line_height;
    }
    if(!question.count)y+=line_height;
    bool enabled=view.active&&!view.paused;
    if(draft.editable){
        float inset=ui->editor_inset*s;
        layout.editor=(SDL_FRect){box.x+pad,y+ui->editor_gap*s,box.w-2*pad,ch+2*inset};
        SDL_FRect b=layout.editor;size_t columns=(size_t)SDL_max(1,(int)((b.w-2*inset)/cw));
        layout.editor_text_x=b.x+inset;
        size_t cursor=SDL_min(draft.cursor,draft.length),anchor=SDL_min(draft.anchor,draft.length);
        size_t first=cursor>=columns?cursor-columns+1:0;layout.first=first;
        size_t end=SDL_min(draft.length,first+columns),a=SDL_min(cursor,anchor),z=SDL_max(cursor,anchor);
        if(!sv_ui_box(r,b,ui->field.background,enabled?ui->field.border:ui->inactive_border))return false;
        if(z>a&&z>first&&a<end){size_t begin=SDL_max(first,a),finish=SDL_min(end,z);
            if(!sv_ui_fill(r,(SDL_FRect){layout.editor_text_x+(begin-first)*cw,b.y+inset,(finish-begin)*cw,ch},ui->selection))return false;}
        if(!request_glyphs(r,font,(const unsigned char*)draft.text+first,NULL,end-first,layout.editor_text_x,b.y+inset,cw,ch,ui->field.text))return false;
        if(enabled){
            sv_cursor_text(r,b);
            float caret=ui->caret_inset*s;
            if(!sv_ui_fill(r,(SDL_FRect){layout.editor_text_x+(cursor-first)*cw,b.y+inset-caret,
                SDL_max(1,s),ch+2*caret},ui->field.border))return false;
        }
        y=b.y+b.h+ui->editor_after*s;
    }else y+=ui->hint_gap*s;
    for(size_t i=0;i<rules.count;++i){
        size_t begin=rules.begin[i],length=rules.end[i]-begin;
        if(!request_glyphs(r,font,(const unsigned char*)hint+begin,NULL,length,
            box.x+pad,y,sw,sh,ui->hint))return false;
        y+=small_line;
    }
    if(feedback.count)y+=ui->feedback_gap*s;
    for(size_t i=0;i<feedback.count;++i){size_t begin=feedback.begin[i];
        if(!request_glyphs(r,font,(const unsigned char*)draft.hint+begin,NULL,feedback.end[i]-begin,box.x+pad,y,sw,sh,ui->title))return false;y+=small_line;}
    float gap=ui->button_gap*s,button_height=ui->button_height*s;
    float button_width=SDL_min((amount?ui->amount_button_width:ui->button_width)*s,(box.w-2*pad-gap)/2);
    float button_y=box.y+box.h-(ui->button_bottom+ui->button_height)*s;
    layout.cancel=(SDL_FRect){box.x+box.w-pad-button_width,button_y,button_width,button_height};
    if(draft.editable||layout.confirm){
        layout.accept=layout.cancel;layout.accept.x-=button_width+gap;
        if(!request_button(p,r,font,layout.accept,layout.confirm?"Yes":"Send",!layout.confirm||q.default_choice==1,enabled,s,dialogs)||
           !request_button(p,r,font,layout.cancel,layout.confirm?"No":q.kind==SV_REQUEST_STRING?"Cancel":"Cancel (0)",layout.confirm&&q.default_choice&&q.default_choice!=1,enabled,s,dialogs))return false;
    }else if(!request_button(p,r,font,layout.cancel,"Cancel",false,enabled,s,dialogs))return false;
    p->request=layout;return true;
}
static bool draw_store(SDL_Renderer *r, SvFont *font, SDL_FRect box, float scale,
    const SvTemporarySurfaces *surface, const SvStoreUi *ui)
{
    if (box.w <= 2*scale || box.h <= 2*scale) return true;
    SDL_BlendMode blend;
    if (!SDL_GetRenderDrawBlendMode(r,&blend) || !SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND))
        return false;
    float header = SDL_min(ui->header_height*scale, box.h-scale);
    bool ok = sv_ui_dialog_frame(r,box,scale,header,&ui->frame);
    if (!SDL_SetRenderDrawBlendMode(r,blend) || !ok) return false;

    char details[SV_STATUS_TEXT];
    source_text(surface->store_text,details);
    const char *hint = surface->sell_pending ? "Sale is not confirmed. Esc or N: decline." :
        "Store actions are not available yet. Esc: leave store.";
    float x = box.x/scale + ui->text_inset;
    float y = box.y/scale;
    float width = box.w/scale - ui->text_inset - ui->text_right_inset;
    if (width <= 0) return true;
    return clipped_text(r,font,scale,x,y+ui->title_top,width,"STORE",ui->title_text,ui->title_size) &&
        clipped_text(r,font,scale,x,y+ui->details_top,width,details,ui->details_text,ui->details_size) &&
        clipped_text(r,font,scale,x,y+ui->hint_top,width,hint,ui->hint_text,ui->hint_size);
}

static bool draw_experience_meter(SDL_Renderer *r,SvFont *font,uint64_t font_revision,float s,SDL_FRect row,
    const SvHud *hud,SvHudPresentation *p,SvHudPreferences prefs,bool interactive,const SvHudMetersUi *meters)
{
    const SvHudExperienceUi *ui=&meters->experience;
    const SvHudExperience *xp=&hud->experience;
    bool available=sv_hud_has(hud,SV_HUD_EXPERIENCE);

    SDL_FRect bar={row.x+ui->bar_inset,row.y+ui->bar_top,row.w-ui->bar_inset,ui->height};
    bool near_level=p->experience_fraction>=.9;
    const SvHudEnamelUi *enamel=near_level?&ui->near_level:&ui->normal;
    SDL_Color border=near_level?ui->near_level_border:ui->border;
    if(!enamel_meter(r,s,bar,prefs.experience_bar?p->experience_fraction:0,1,prefs.solid,
        &meters->enamel,border,enamel))return false;
    if(prefs.experience_bar&&xp->maximum>xp->current){
        float begin=(float)p->experience_fraction,end=(float)p->experience_maximum_fraction;
        if(end>begin&&!xp_drained(r,s,bar.x+bar.w*begin,bar.y+1,bar.w*(end-begin),bar.h-2,&ui->drained))
            return false;
    }

    char value[SV_HUD_ROW_TEXT], next[32];
    SDL_snprintf(value,sizeof(value),"%d",xp->level);
    const char *level=available?value:"--";
    int tw,th;
    float center=bar.y+bar.h/2;
    p->level_badge=(SDL_FRect){(bar.x-ui->badge_radius)*s,(center-ui->badge_radius)*s,
        2*ui->badge_radius*s,2*ui->badge_radius*s};
    SDL_FPoint pointer={p->pointer_x,p->pointer_y};
    bool hovered=interactive&&p->pointer_known&&SDL_PointInRectFloat(&pointer,&p->level_badge);
    uint64_t ticks=SDL_GetTicks();
    if(hovered!=p->level_hover_target){p->level_hover_target=hovered;p->level_hover_from=p->level_hover;p->level_hover_started=ticks;}
    float elapsed=ui->hover.duration?SDL_min(1,(ticks-p->level_hover_started)/(float)ui->hover.duration):1;
    float eased=level_hover_ease(elapsed,ui->hover.easing);
    p->level_hover=p->level_hover_from+((hovered?1.f:0.f)-p->level_hover_from)*eased;
    float points=ui->level_size*(1+(ui->hover.scale-1)*p->level_hover);
    if(!level_badge(r,s,bar.x,center,ui,p->level_hover)||
       !sv_font_measure(font,level,points,s,&tw,&th,true)||
       !level_text_glow(r,font,s,bar.x-tw/s/2,center-th/s/2,level,points,&ui->hover,p->level_hover)||
       !font_text(r,font,s,bar.x-tw/s/2,center-th/s/2,level,colour_mix(p->level_colour,ui->hover.text,p->level_hover),points,true))return false;
    if(available&&xp->maximum_level<xp->maximum_player_level){
        SDL_snprintf(value,sizeof(value),"(%d)",xp->maximum_player_level);
        if(!clipped_text(r,font,s,row.x+ui->cap_left,bar.y+ui->cap_top,SDL_max(0,row.w-ui->cap_reserve),
            value,ui->cap_text,ui->cap_size))return false;
    }
    integer(value,sizeof(value),xp->current);
    integer(next,sizeof(next),xp->advance);
    size_t n=strlen(value);
    SDL_snprintf(value+n,sizeof(value)-n," / %s",next);
    return right_overlay_text(r,font,font_revision,s,row.x+row.w-ui->value_right,bar.y+ui->value_top,
        available?value:"Awaiting server",xp->current<xp->maximum?p->experience_colour:ui->value_text,
        ui->value_size,ui->value_shadow);
}

static bool draw_ping_meter(SDL_Renderer *r,SvFont *font,uint64_t font_revision,float s,SDL_FRect row,
    const SvPingTelemetry *ping,const SvHudPingUi *ui,SDL_Color label_colour)
{
    SDL_FRect bar={row.x+ui->label_width,row.y+ui->bar_top,row.w-ui->label_width,ui->height};
    if(!text(r,font,s,row.x,row.y+ui->label_top,"PING",label_colour,ui->label_size)||
       !fill(r,s,bar.x,bar.y,bar.w,bar.h,ui->paint.background)||
       !rim(r,s,bar.x-1,bar.y-1,bar.w+2,bar.h+2,ui->outer_rim)||
       !rim(r,s,bar.x,bar.y,bar.w,bar.h,ui->paint.border))return false;
    char value[SV_HUD_ROW_TEXT]="--";
    if(ping->average_count>0&&ping->latest_ms>=0){
        int ms=ping->latest_ms, low=ms/100*100;
        SDL_Color tint=ms<100?ui->good:ms<200?ui->fair:ms<400?ui->slow:ui->poor;
        float fraction=SDL_clamp((low+100)/1000.f,0,1);
        if(!fill(r,s,bar.x+1,bar.y+1,(bar.w-2)*fraction,bar.h-2,tint))return false;
        SDL_snprintf(value,sizeof(value),"%d-%d ms",low,low+100);
    }
    return right_overlay_text(r,font,font_revision,s,row.x+row.w-ui->value_inset,row.y+ui->value_top,
        value,ui->paint.text,ui->value_size,ui->shadow);
}

static bool draw_resource_meters(SDL_Renderer *r,SvFont *font,uint64_t font_revision,float s,SDL_FRect box,
    const SvHud *hud,SvHudPreferences prefs,bool expanded,HudLeftMetrics metrics,const SvHudUi *ui)
{
    const SvHudResourcesUi *layout=&ui->meters.resources;
    const SvHudEnamelFrameUi *frame=&ui->meters.enamel;
    const SvHudResource *resources[]={&hud->hp,&hud->mana,&hud->stamina};
    const SvHudEnamelUi *fills[]={&layout->health,&layout->mana,&layout->stamina};
    const char *names[]={"Health","Mana","Stamina"};
    float y=box.y+metrics.resource_pad;
    for(int i=0;i<3;++i){
        if(expanded&&i<2&&prefs.huge[i])continue;
        const SvHudResource *resource=resources[i];
        bool available=resource_numeric(hud,i),show_fill=prefs.bar[i]||resource->bar||prefs.huge[i];
        float height=layout->height+(i==2?metrics.stamina_extra:0);
        char value[SV_HUD_ROW_TEXT];
        SDL_snprintf(value,sizeof(value),"%d / %d%s",resource->current,resource->maximum,resource->boosted?" +":"");
        if(!enamel_meter(r,s,(SDL_FRect){box.x,y,box.w,height},available&&show_fill?resource->current:0,
              resource->maximum,prefs.solid,frame,frame->paint.border,fills[i])||
           !overlay_text(r,font,font_revision,s,box.x+layout->label_inset,y+(height-layout->label_line_height)/2,
              names[i],frame->paint.text,layout->label_size,layout->shadow)||
           !right_overlay_text(r,font,font_revision,s,box.x+box.w-layout->value_inset,y+(height-layout->value_line_height)/2,
              available?value:"--",available?frame->paint.text:layout->unavailable,layout->value_size,layout->shadow))
            return false;
        y+=ui->groups.resource_step;
    }
    return true;
}

static bool draw_expanded_meters(SDL_Renderer *r,SvFont *font,float s,SDL_FRect box,
    const SvHud *hud,SvHudPreferences prefs,const SvHudMetersUi *meters)
{
    const SvHudExpandedMetersUi *ui=&meters->expanded;
    static const SvHudMeterGradient sanity_ground={{50,16,8,255},{101,30,13,255},{41,11,5,255},.48f};
    static const SvHudMeterGradient sanity_fill={{125,240,68,255},{55,197,35,255},{19,141,22,255},.54f};
    const SvHudMeterGradient *grounds[]={&ui->health_background,&ui->mana_background,&sanity_ground};
    const SvHudMeterGradient *fills[]={&ui->health_fill,&ui->mana_fill,&sanity_fill};
    const int options[]={1,3,0};
    const SvHudResource *resources[]={&hud->hp,&hud->mana};
    int count=prefs.huge[0]+prefs.huge[1]+prefs.huge[3];
    float y=box.y,h=box.h,w=(box.w-ui->column_gap*(count-1))/count;
    int column=0;
    for(size_t i=0;i<SDL_arraysize(options);++i){
        int k=options[i];
        if(!prefs.huge[k])continue;
        float x=box.x+column++*(w+ui->column_gap);
        int current=k==3?hud->sanity.current:resources[k]->current;
        int maximum=k==3?hud->sanity.maximum:resources[k]->maximum;
        int role=k==3?2:k;
        if(!wide_ground(r,s,x,y,w,h,grounds[role])||
           !rim(r,s,x-2,y-2,w+4,h+4,ui->outer_rim)||
           !rim(r,s,x-1,y-1,w+2,h+2,ui->middle_rim)||
           !rim(r,s,x,y,w,h,ui->border))return false;
        bool available=k==3?sv_hud_has(hud,SV_HUD_SANITY)&&hud->sanity.numeric_available:resource_numeric(hud,k);
        if(available){
            float fraction=maximum>0?(float)current/maximum:0;
            fraction=SDL_clamp(fraction,0,1);
            const SvHudMeterGradient *g=fills[role];
            const SvUiColourStop stops[]={{0,g->start},{g->midpoint,g->middle},{1,g->end}};
            int rows=(int)SDL_ceilf((h-2)*fraction*s);
            for(int band=0;band<rows;++band){
                float t=rows>1?(float)band/(rows-1):0;
                SDL_Color tint=gradient(stops,SDL_arraysize(stops),t);
                SDL_FRect stripe={(x+1)*s,(y+h-1)*s-rows+band,(w-2)*s,1};
                if(!SDL_SetRenderDrawColor(r,tint.r,tint.g,tint.b,255)||!SDL_RenderFillRect(r,&stripe))
                    return false;
            }
            if(!wide_reflection(r,s,x+1,y+h-1-(h-2)*fraction,w-2,(h-2)*fraction))return false;
            if(!prefs.solid&&maximum>100)for(int tick=100;tick<maximum;tick+=100){
                float tick_y=y+h-(float)tick/maximum*h;
                if(!line(r,s,x+ui->tick_inset,tick_y,x+w-ui->tick_inset,tick_y,ui->tick))return false;
            }
        }
        float badge_width=SDL_min(ui->badge_width,w-2*ui->badge_inset);
        float bx=x+(w-badge_width)/2,by=y+(h-ui->badge_height)/2;
        if(!wide_badge(r,s,bx,by,badge_width,ui->badge_height,ui))return false;
        char value[SV_HUD_ROW_TEXT], number[32];
        int tw,th;
        integer(value,sizeof(value),current);
        if(!sv_font_measure(font,available?value:"--",ui->value_size,s,&tw,&th,false)||
           !text(r,font,s,x+(w-tw/s)/2,by+ui->value_top,available?value:"--",
                 available?ui->badge.text:meters->resources.unavailable,ui->value_size))return false;
        integer(number,sizeof(number),maximum);
        SDL_snprintf(value,sizeof(value),"/ %s",number);
        if(!sv_font_measure(font,available?value:"",ui->maximum_size,s,&tw,&th,false)||
           !text(r,font,s,x+(w-tw/s)/2,by+ui->maximum_top,available?value:"",ui->maximum_text,ui->maximum_size))
            return false;
        if(prefs.graphics&&!rim(r,s,x-2,y-2,w+4,h+4,ui->graphics_border))return false;
    }
    return true;
}

static bool detail_caption(SDL_Renderer *r,SvFont *font,float s,float x,float y,
    const SvHudDetailRowUi *ui,SvHudIcon glyph,SDL_Color icon_colour,const char *label,SDL_Color label_colour)
{
    bool ok = glyph == SV_HUD_ICON_COUNT ? coin(r,s,x,y+ui->icon_top,ui->icon_size) :
        icon(r,s,x,y+ui->icon_top,ui->icon_size,glyph,icon_colour);
    return ok&&text(r,font,s,x+ui->label_left,y+ui->label_top,label,label_colour,ui->label_size);
}

static bool detail_value(SDL_Renderer *r,SvFont *font,float s,float right,float y,
    const SvHudDetailRowUi *ui,const char *value,SDL_Color colour)
{
    return right_text(r,font,s,right,y+ui->value_top,value,colour,ui->value_size);
}

static bool draw_encumbrance(SDL_Renderer *r,SvFont *font,float s,float pad,float left,float y,bool compact,
    const SvHud *hud,const SvHudPresentation *p,const SvHudEncumbranceStripUi *ui,
    const SvHudStatusTooltipUi *tip,char *tooltip,size_t tooltip_size,float *tooltip_y)
{
    static const SvHudIcon icons[]={SV_HUD_ICON_ENC_CUMBER_ARMOR,SV_HUD_ICON_ENC_AWKWARD_ARMOR,SV_HUD_ICON_ENC_CUMBER_GLOVE,SV_HUD_ICON_ENC_HEAVY_WIELD,SV_HUD_ICON_ENC_HEAVY_SHIELD,SV_HUD_ICON_ENC_HEAVY_SHOOT,SV_HUD_ICON_ENC_ICKY_WIELD,SV_HUD_ICON_ENC_AWKWARD_WIELD,SV_HUD_ICON_ENC_EASY_WIELD,SV_HUD_ICON_ENC_CUMBER_WEIGHT,SV_HUD_ICON_ENC_MONK_HEAVYARMOR,SV_HUD_ICON_ENC_ROGUE_HEAVYARMOR,SV_HUD_ICON_ENC_AWKWARD_SHOOT,SV_HUD_ICON_ENC_HEAVY_SWIM,SV_HUD_ICON_ENC_HEAVY_TOOL};
    static const SDL_Color colours[]={{167,119,69,255},{166,107,224,255},{174,107,226,255},{227,72,61,255},{227,72,61,255},{227,72,61,255},{223,133,45,255},{225,197,63,255},{84,216,77,255},{239,106,88,255},{225,197,63,255},{67,132,217,255},{225,197,63,255},{85,191,230,255},{227,72,61,255}};
    static const char *labels[]={"Armour burden","Mana-heavy armour","Casting gloves / helm","Heavy weapon","Heavy shield","Heavy shooter","Unsuitable weapon","Awkward weapon","Two-handed bonus","Overloaded pack","Monk armour","Rogue armour","Awkward shooter","Heavy swimming","Heavy tool"};
    float x=pad+(compact?ui->compact_inset:ui->regular_inset);
    float width=left-2*x,top=y+ui->top,height=ui->height,slot=width/SDL_arraysize(p->encumbrance_slots);
    float icon_size=compact?ui->compact_icon:ui->regular_icon;
    if(width<=0)return true;
    if(!fill(r,s,x,top,width,height,ui->paint.background)||!rim(r,s,x,top,width,height,ui->paint.border))
        return false;
    bool active=false,known=sv_hud_has(hud,SV_HUD_ENCUMBRANCE);
    for(size_t i=0;i<SDL_arraysize(p->encumbrance_slots);++i){
        float sx=x+i*slot;
        if(i&&!line(r,s,sx,top+ui->divider_inset,sx,top+height-ui->divider_inset,ui->divider))return false;
        int j=p->encumbrance_slots[i];
        if(j>=0){
            active=true;
            if(!icon(r,s,sx+(slot-icon_size)/2,top+ui->icon_top,icon_size,icons[j],colours[j]))return false;
        }
        if(p->pointer_known&&p->pointer_x>=sx*s&&p->pointer_x<(x+(i+1)*slot)*s&&
           p->pointer_y>=top*s&&p->pointer_y<(top+height)*s){
            snprintf(tooltip,tooltip_size,"%s",!known?"Encumbrance: awaiting server":j<0?"No encumbrance":labels[j]);
            *tooltip_y=top+height+tip->encumbrance_gap;
        }
    }
    return active||text(r,font,s,x+width*ui->text_offset,top+ui->text_top,
        known?"No encumbrance":"Awaiting server",ui->paint.text,ui->text_size);
}

static bool draw_sanity(SDL_Renderer *r,SvFont *font,float s,float x,float y,float right,float width,
    const SvHud *hud,const SvHudPresentation *p,const SvHudDetailsUi *ui,SDL_Color label)
{
    const SvHudDetailRowUi *row=&ui->sanity;
    const SvHudSanityMeterUi *meter=&ui->sanity_meter;
    if(!detail_caption(r,font,s,x,y,row,SV_HUD_ICON_SANITY,(SDL_Color){177,116,228,255},"Sanity",label))return false;
    if(!sv_hud_has(hud,SV_HUD_SANITY))return detail_value(r,font,s,right,y,row,"--",muted);
    if(p->sanity_bar_segments<0)return right_source_text(r,font,s,right,y+row->value_top,
        width-meter->reserve,hud->sanity.label,p->rows[3].colour,row->value_size);
    float w=SDL_min(meter->width,width-meter->reserve),mx=right-w,my=y+meter->top,h=meter->height;
    if(w<=2)return true;
    return rim(r,s,mx-1,my-1,w+2,h+2,meter->outer_rim)&&fill(r,s,mx,my,w,h,meter->background)&&
        fill(r,s,mx+1,my+1,(w-2)*p->sanity_bar_segments/9.f,h-2,p->rows[3].colour)&&
        rim(r,s,mx,my,w,h,meter->border);
}

bool sv_hud_draw_scene_layered(SvHudPresentation *p,SDL_Renderer *r,SvFont *font,SvAppView view,
    SvHudPreferences prefs,float display_scale,uint64_t font_revision,SvHudBackground background,void *context,
    SvHudForeground foreground,void *foreground_context,const SvWidgetSettingsConfig *config)
{
    int w,h;
    if(display_scale<=0||!SDL_GetCurrentRenderOutputSize(r,&w,&h))return false;
    const SvHudUi *ui=&config->hud;
    const SvCharacterUi *character_ui=&config->character;
    const SvHudChromeUi *chrome=&ui->chrome;
    const SvHudModeUi *mode=prefs.small?&ui->small:&ui->wide;
    const SvHudGroupsUi *groups=&ui->groups;
    const SvHudDetailsUi *details=&ui->details;
    const SvHudEffectsContentUi *effects=&details->effects;
    const SvHudShortcutsUi *shortcuts=&ui->shortcuts;
    const SvHudStatusTooltipUi *status_tip=&ui->status_tooltip;
    const SvGameplayDialogsUi *dialogs=&config->dialogs;
    const SvServerDocumentsUi *documents=&config->documents;
    const SvStoreUi *store=&config->store;
    bool compact=w/display_scale<=ui->compact_below,expanded=!prefs.small&&(prefs.huge[0]||prefs.huge[1]||prefs.huge[3]);
    const SvHudDensityUi *density=compact?&ui->compact:&ui->regular;
    HudLeftMetrics metrics=left_metrics(prefs,ui,density,expanded);
    if(!prepare_hud(p,view,prefs,w,h,display_scale,font_revision,ui,metrics))return false;
    bool controls_available=!prefs.controls_blocked&&view.active&&view.context==SV_CONTEXT_GAME&&!view.request.pending&&!view.paused&&!view.quantity_active&&!view.temporary.store_open&&!view.temporary.document_open&&!view.map_interaction.overview&&!view.map_interaction.locate;
    float primary_scale=p->scale,s=p->left_scale;
    HudExtra extra;float extra_height=0;
    /* Fitting uses the actual footer at this font/width. Expanded resources
     * also retain space for their numeric badges and bottom shortcuts. A
     * second pass only widens the logical panel, so it cannot add rows. */
    for(int pass=0;pass<2;++pass){
        float panel=p->left_extent/s,edge=density->inset+density->effects_inset;
        if(!extra_layout(&extra,font,s,SDL_max(1,panel-2*edge),&view.hud,effects))return false;
        extra_height=extra.count?effects->extra_padding+effects->extra_step*extra.count:0;
        p->left_content_height=metrics.total+extra_height;
        if(mode->fit_height||expanded)s=SDL_min(s,SDL_max(1.f,h-mode->fit_bottom*display_scale)/p->left_content_height);
    }
    p->left_scale=s;
    p->scale=s;
    float lw=w/s,lh=h/s,left=p->left_extent/s,pad=density->inset,top=density->top;
    float x=pad+groups->content_inset,width=left-2*x;
    if(!SDL_SetRenderDrawColor(r,chrome->clear.r,chrome->clear.g,chrome->clear.b,chrome->clear.a)||
       !SDL_RenderClear(r))return false;
    p->sidebar=(SvSidebarLayout){0};
    p->shortcuts=(SvHudShortcutLayout){0};
    p->combat_badges[0]=p->combat_badges[1]=(SDL_FRect){0};
    p->status_tooltip_visible=false;
    p->level_badge=(SDL_FRect){0};
    p->messages=p->widget=(SDL_FRect){0};
    p->character_primary=p->character_widget=(SvHudCharacterLayout){0};
    if(!view.active)return text(r,font,s,30,30,"Awaiting active session",muted,16);
    if(background) {
        float mx=SDL_min(ui->map.inset_x*display_scale,(w-1)/2.f);
        float my=SDL_min(ui->map.inset_y*display_scale,(h-1)/2.f);
        float map_left=p->left_extent+mx,map_right=w-p->right_extent-mx;
        SDL_FRect area={map_left,my,SDL_max(1.f,map_right-map_left),SDL_max(1.f,h-2*my)};
        if(prefs.small){
            float gap=SDL_min(mode->feed_gap*display_scale,area.h-1);
            float band=SDL_min(mode->feed_height*primary_scale,area.h-gap-1);
            p->messages=(SDL_FRect){area.x,area.y,area.w,band};
            area.y+=band+gap;
            area.h-=band+gap;
        }
        if(!background(context,area))return false;
    }
    const SvHud *v=&view.hud;char val[SV_HUD_ROW_TEXT],tooltip[160]={0};int tw,th;float tooltip_y=0;
#define DRAW(expression) do{if(!(expression))return false;}while(0)
    DRAW(sv_ui_forged_frame(r,(SDL_FRect){0,0,left,lh},s,chrome->panel_rim));
    DRAW(line(r,s,left-2,0,left-2,lh,chrome->left_edge));
    DRAW(line(r,s,left-4,0,left-4,lh,chrome->left_inner_edge));
    float at=top;DRAW(block_card(r,s,pad,at,left-2*pad,groups->experience,chrome));
    /* The level glow extends into Gold: draw both card backgrounds first. */
    DRAW(block_card(r,s,pad,at+groups->experience,left-2*pad,groups->gold,chrome));
    DRAW(draw_experience_meter(r,font,font_revision,s,(SDL_FRect){x,at,width,groups->experience},
        v,p,prefs,controls_available&&!p->character_open,&ui->meters));
    at+=groups->experience;
    DRAW(detail_caption(r,font,s,x,at,&details->gold,SV_HUD_ICON_COUNT,details->gold_text,"GOLD",chrome->detail_label));
    integer(val,sizeof(val),v->currency.carried);
    DRAW(detail_value(r,font,s,left-x,at,&details->gold,sv_hud_has(v,SV_HUD_CURRENCY)?val:"--",details->gold_text));
    at+=groups->gold;
    DRAW(block_card(r,s,pad,at,left-2*pad,groups->encumbrance,chrome));
    DRAW(draw_encumbrance(r,font,s,pad,left,at,compact,v,p,&details->encumbrance,
        status_tip,tooltip,sizeof(tooltip),&tooltip_y));
    at+=groups->encumbrance;
    DRAW(block_card(r,s,pad,at,left-2*pad,groups->ping,chrome));
    DRAW(draw_ping_meter(r,font,font_revision,s,(SDL_FRect){x,at,width,groups->ping},
        &view.ping,&ui->meters.ping,chrome->detail_label));
    at+=groups->ping;
    DRAW(block_card(r,s,pad,at,left-2*pad,groups->stats,chrome));
    static const char *stats[]={"Strength","Intelligence","Wisdom","Dexterity","Constitution","Charisma"};
    static const SDL_Color stat_colours[]={{207,158,81,255},{210,189,121,255},{185,154,233,255},{159,188,120,255},{174,185,182,255},{225,188,78,255}};
    for(size_t i=0;i<SDL_arraysize(stats);++i){
        float y=at+i*groups->stat_step;
        DRAW(detail_caption(r,font,s,x,y,&details->attribute,(SvHudIcon)(SV_HUD_ICON_ATTR_STRENGTH+i),
            stat_colours[i],stats[i],chrome->label));
        stat_display_number(val,sizeof(val),v->stats[i].current,prefs.linear_stats);
        DRAW(detail_value(r,font,s,left-x,y,&details->attribute,v->stats[i].available?val:"--",p->rows[6+i].colour));
    }
    at+=groups->stats;
    bool wide_sanity=expanded&&prefs.huge[3];
    float sanity_height=metrics.sanity-(wide_sanity?details->armour_only_frame_inset:0);
    DRAW(block_card(r,s,pad,at,left-2*pad,sanity_height,chrome));
    if(!wide_sanity)DRAW(draw_sanity(r,font,s,x,at,left-x,width,v,p,details,chrome->label));
    float armour_y=at+(wide_sanity?details->armour_only_top:details->armour_top);
    DRAW(detail_caption(r,font,s,x,armour_y,&details->armour,SV_HUD_ICON_ARMOUR,
        (SDL_Color){184,194,189,255},"Armor",chrome->label));
    snprintf(val,sizeof(val),"%d%s",v->armour.base+v->armour.bonus,v->armour.unknown?" ?":"");
    DRAW(detail_value(r,font,s,left-x,armour_y,&details->armour,sv_hud_has(v,SV_HUD_ARMOUR)?val:"--",
        p->rows[12].colour));
    at+=metrics.sanity;
    DRAW(block_card(r,s,pad,at,left-2*pad,metrics.resources,chrome));
    DRAW(draw_resource_meters(r,font,font_revision,s,(SDL_FRect){x,at,width,metrics.resources},
        v,prefs,expanded,metrics,ui));
    at+=metrics.resources;
    DRAW(block_card(r,s,pad,at,left-2*pad,groups->enemy,chrome));
    const SvHudEnemyMeterUi *enemy_ui=&details->enemy_meter;
    SDL_FRect enemy={pad+enemy_ui->inset,at+enemy_ui->top,left-2*pad-2*enemy_ui->inset,enemy_ui->height};
    bool tracking=sv_hud_has(v,SV_HUD_MONSTER)&&v->monster.attribute;
    if(tracking)DRAW(enemy_meter(r,s,enemy,v->monster.health,enemy_ui));
    else DRAW(inactive_enemy(r,s,enemy,enemy_ui));
    at+=groups->enemy;
    DRAW(block_card(r,s,pad,at,left-2*pad,groups->speed,chrome));
    bool no_tele=sv_hud_has(v,SV_HUD_DEPTH)&&v->depth.no_tele;
    SDL_Color speed_colour=term_colour(no_tele?TERM_L_DARK:v->speed_boosted?TERM_L_BLUE:
        v->speed>0?TERM_L_GREEN:v->speed<0?TERM_L_UMBER:TERM_WHITE);
    DRAW(detail_caption(r,font,s,x,at,&details->action,SV_HUD_ICON_STATUS_SPEED,speed_colour,"Speed",chrome->secondary_label));
    snprintf(val,sizeof(val),"%s %+d%s%s",v->speed>0?"Fast":v->speed<0?"Slow":"Normal",v->speed,
        v->speed_boosted?" +":"",no_tele?" No-Tele":"");
    DRAW(detail_value(r,font,s,left-x,at,&details->action,sv_hud_has(v,SV_HUD_SPEED)?val:"--",speed_colour));
    at+=groups->speed;
    DRAW(block_card(r,s,pad,at,left-2*pad,groups->blows,chrome));
    SDL_Color blows_colour=term_colour(v->blows.attribute);
    const SvHudCombatBadgesUi *badges=&details->combat_badges;
    SvHudCombatStatus combat=sv_hud_combat_status(v);
    const char *badge_labels[]={combat.stance,combat.hand};
    const SDL_Color badge_colours[]={combat.stance_colour,combat.hand_colour};
    int badge_count=!!combat.stance[0]+!!combat.hand[0];
    float badges_width=badge_count?badge_count*badges->width+(badge_count-1)*badges->gap:0;
    float value_right=left-x-(badge_count?badges_width+badges->value_gap:0);
    float badge_x=left-x-badges_width;
    for(size_t i=0;i<SDL_arraysize(badge_labels);++i){
        if(!badge_labels[i][0])continue;
        SDL_FRect box={badge_x*s,(at+(groups->blows-badges->height)/2.f)*s,badges->width*s,badges->height*s};
        p->combat_badges[i]=box;
        bool enabled=controls_available&&!p->character_open;
        SDL_FPoint pointer={p->pointer_x,p->pointer_y};
        bool hover=enabled&&p->pointer_known&&SDL_PointInRectFloat(&pointer,&box);
        SvUiStyle style=badges->style;
        style.normal.border=colour_mix(badge_colours[i],style.normal.border,.45f);
        SDL_Color badge_ink;
        DRAW(sv_ui_control_draw(r,(SvUiControl){.bounds=box,.enabled=enabled},&style,hover,false,&badge_ink));
        DRAW(sv_ui_label(r,font,box,badge_labels[i],badges->size,s,badge_colours[i],true));
        badge_x+=badges->width+badges->gap;
    }
    source_text(v->blows.label,val);
    if(!*val){
        if(v->blows.value==255)snprintf(val,sizeof(val),"Wraith");
#ifdef IND_WRAITH_PROB
        else if(v->blows.value==254)snprintf(val,sizeof(val),"PbTrav");
#endif
        else snprintf(val,sizeof(val),"%u BpR",v->blows.value);
    }
    if(!sv_hud_has(v,SV_HUD_BLOWS))SDL_strlcpy(val,"--",sizeof(val));
    DRAW(sv_font_measure(font,val,details->action.value_size,s,&tw,&th,false));
    /* Reserve space for the icon; let the caption yield to the full value. */
    float value_reserve=details->action.label_left;
    float value_width=SDL_min(tw/s,SDL_max(1,value_right-x-value_reserve));
    DRAW(icon(r,s,x,at+details->action.icon_top,details->action.icon_size,SV_HUD_ICON_STATUS_BPR,blows_colour));
    DRAW(clipped_text(r,font,s,x+details->action.label_left,at+details->action.label_top,
        SDL_max(0,value_right-value_width-badges->gap-x-details->action.label_left),
        "Blows / Round",chrome->secondary_label,badges->label_size));
    if(sv_hud_has(v,SV_HUD_BLOWS)&&v->blows.label[0])
        DRAW(right_source_text(r,font,s,value_right,at+details->action.value_top,value_width,
            v->blows.label,blows_colour,details->action.value_size));
    else DRAW(right_source_text(r,font,s,value_right,at+details->action.value_top,value_width,
        val,blows_colour,details->action.value_size));
    at+=groups->blows;
    float tile_height=density->tile_height,tile_gap=density->tile_gap,effects_pad=density->effects_inset;
    DRAW(block_card(r,s,pad,at,left-2*pad,metrics.effects+extra_height,chrome));
    DRAW(text(r,font,s,pad+effects_pad,at+density->effects_title_top,"STATUS EFFECTS",chrome->heading,density->effects_title_size));
    DRAW(sv_font_measure(font,"STATUS EFFECTS",density->effects_title_size,s,&tw,&th,false));
    bool afk=sv_hud_has(v,SV_HUD_AFK)&&v->afk;float afk_width=0;
    if(afk){
        int aw,ah;
        DRAW(sv_font_measure(font,"AFK",effects->afk_size,s,&aw,&ah,false));
        afk_width=aw/s+effects->heading_gap;
        DRAW(right_text(r,font,s,left-pad-effects_pad,at+density->effects_title_top,"AFK",effects->afk,effects->afk_size));
    }
    float rule_x=pad+effects_pad+tw/s+effects->heading_gap,rule_w=SDL_max(0,left-pad-effects_pad-rule_x-afk_width);
    SDL_BlendMode rule_blend;SDL_GetRenderDrawBlendMode(r,&rule_blend);DRAW(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND));
    for(int i=0;i<(int)rule_w;++i){
        SDL_Color color=chrome->effects_rule;color.a=(Uint8)(color.a*(1-i/rule_w));
        DRAW(fill(r,s,rule_x+i,at+density->effects_rule_top,1,1,color));
    }
    DRAW(SDL_SetRenderDrawBlendMode(r,rule_blend));at+=density->effects_heading_height;
    const unsigned indicator_bits[]={0,1,2,3,4,5,6,7,8,9,10,19,18,20};
    const SDL_Color indicator_colours[]={{229,75,55,255},{231,237,240,255},{77,131,237,255},{154,161,156,255},{66,200,117,255},{185,109,225,255},{228,224,213,255},{231,197,75,255},{85,217,112,255},{150,159,155,255},{98,187,223,255},{81,135,232,255},{114,216,97,255},{223,135,47,255}};
    const SvHudIcon indicator_icons[]={SV_HUD_ICON_STATUS_FIRE,SV_HUD_ICON_STATUS_COLD,SV_HUD_ICON_STATUS_ELEC,SV_HUD_ICON_STATUS_ACID,SV_HUD_ICON_STATUS_POISON,SV_HUD_ICON_STATUS_MANA,SV_HUD_ICON_STATUS_ESP,SV_HUD_ICON_STATUS_BRAND,SV_HUD_ICON_STATUS_REGEN,SV_HUD_ICON_STATUS_DISPERSION,SV_HUD_ICON_STATUS_CHARM,SV_HUD_ICON_STATUS_THUNDER,SV_HUD_ICON_STATUS_PFE,SV_HUD_ICON_STATUS_CRIT,SV_HUD_ICON_STATUS_MUSHROOM,SV_HUD_ICON_STATUS_SHIELD,SV_HUD_ICON_STATUS_FOOD,SV_HUD_ICON_STATUS_ESP,SV_HUD_ICON_STATUS_CONFUSED,SV_HUD_ICON_STATUS_FEAR,SV_HUD_ICON_STATUS_POISON,SV_HUD_ICON_STATUS_REST,SV_HUD_ICON_STATUS_WOUND,SV_HUD_ICON_STATUS_STUN};
    static const char *tile_names[]={"Resist Fire","Resist Cold","Resist Electricity","Resist Acid","Resist Poison","Divine / Mana Resistance","Temporary ESP","Melee Brand","Regeneration","Dispersion","Charm","Thunderstorm","Protection from Evil","Critical Force","Mycorrhiza: unavailable","Reactive Shield","Food","Vision","Confusion","Fear","Poison / Disease","Activity","Wounds","Stun"};
    float tile_x=pad+effects_pad,tile_width=(left-2*tile_x-7*tile_gap)/8;
    float cycle=(SDL_GetTicks()%2500)/1250.f;if(cycle>1)cycle=2-cycle;int frame_phase=(int)(cycle*15);
    for(int i=0;i<24;++i){bool active=false,critical=false;SDL_Color colour=muted;SvHudIcon glyph=indicator_icons[i];int severity=0;
        if(i<14){active=sv_hud_has(v,SV_HUD_INDICATORS)&&(v->indicators&(UINT32_C(1)<<indicator_bits[i]));colour=indicator_colours[i];}
        else if(i==14){active=false;colour=(SDL_Color){105,189,102,255};}
        else if(i==15){active=sv_hud_has(v,SV_HUD_INDICATORS)&&(v->indicators&UINT32_C(0x3f800));colour=(SDL_Color){139,141,128,255};static const SDL_Color shields[]={{231,237,240,255},{95,145,237,255},{167,119,69,255},{228,75,55,255},{231,237,240,255},{238,114,95,255},{177,110,224,255}};for(int j=0;j<7;++j)if(v->indicators&(UINT32_C(1)<<(11+j))){colour=shields[j];break;}}
        else {const SvHudCondition *condition=&p->conditions[i-16];active=condition->active;colour=condition->colour;glyph=condition->icon;severity=condition->severity;critical=condition->critical;}
        float xx=tile_x+(i%8)*(tile_width+tile_gap),yy=at+(i/8)*(tile_height+tile_gap);
        float icon_size=compact?effects->compact_icon:effects->regular_icon;
        int shield=-1;if(i==15&&active){shield=0;while(shield<6&&!(v->indicators&(UINT32_C(1)<<(11+shield))))++shield;}
        DRAW(condition_tile(r,s,xx,yy,tile_width,tile_height,colour,active,severity,critical||severity>=3,
            frame_phase,glyph,icon_size,shield,compact));
        if(pointer_hit(p,s,xx,yy,tile_width,tile_height)){
            bool known=i<14||i==15?sv_hud_has(v,SV_HUD_INDICATORS):i==14?false:p->conditions[i-16].available;
            const char *state=!known?"awaiting server":active?"active":"inactive";
            if(i==16+SV_HUD_CONDITION_ACTIVITY && known)state=activity_label(view.movement.display);
            if(i==16+SV_HUD_CONDITION_STUN && active)
                state=v->stun>100?"Knocked out":v->stun>50?"Heavy stun":"Stunned";
            snprintf(tooltip,sizeof(tooltip),i==14?"%s":"%s: %s",tile_names[i],state);
            tooltip_y=yy+tile_height+status_tip->effect_gap;
        }}
    at+=3*tile_height+2*tile_gap+effects_pad;
    if(extra.count){
        DRAW(line(r,s,tile_x,at+effects->extra_rule_top,left-tile_x,at+effects->extra_rule_top,effects->extra_rule));
        DRAW(extra_draw(&extra,r,font,s,tile_x,at+effects->extra_top,effects));
        at+=extra_height;
    }
    if(expanded){
        const SvHudExpandedMetersUi *expanded_ui=&ui->meters.expanded;
        float y=at+expanded_ui->top;
        float height=SDL_max(1,lh-y-shortcuts->tray_height-expanded_ui->bottom);
        DRAW(draw_expanded_meters(r,font,s,(SDL_FRect){x,y,width,height},v,prefs,&ui->meters));
    }
    if(prefs.huge[4]&&p->conditions[SV_HUD_CONDITION_STUN].active)
        DRAW(rim(r,s,5,5,left-10,lh-10,v->stun>100?red:gold));
    DRAW(card(r,s,shortcuts->tray_inset,lh-shortcuts->tray_height-shortcuts->tray_inset,
        left-2*shortcuts->tray_inset,shortcuts->tray_height,chrome));
    p->shortcuts=shortcut_layout(shortcuts,left,lh,s);
    SDL_FPoint pointer={p->pointer_x,p->pointer_y};
    bool shortcut_hover=controls_available&&!p->character_open&&p->pointer_known&&
        SDL_PointInRectFloat(&pointer,&p->shortcuts.character);
    DRAW(sv_hud_shortcut_draw(r,font,p->shortcuts.character,s,SV_HUD_SHORTCUT_CHARACTER,shortcut_hover,shortcuts));
    if(tooltip[0]&&!p->character_open){
        DRAW(status_tooltip(r,font,s,left,lh,tooltip_y,tooltip,status_tip,dialogs->frame.rims));
        p->status_tooltip_visible=true;
    }
    float well=ui->map.well_inset;
    DRAW(rim(r,s,left+well,well,SDL_max(1.f,lw-left-2*well-1),SDL_max(1.f,lh-2*well),chrome->map_well));
    if(!prefs.small) {
        float right_width=p->right_extent, right_x=w-right_width;
        p->sidebar=sidebar_layout((SDL_FRect){right_x,0,right_width,h},primary_scale,
            prefs.widget_visibility&(1u<<SV_WIDGET_MESSAGES),
            prefs.widget_visibility&(1u<<SV_WIDGET_INVENTORY),
            prefs.widget_visibility&(1u<<SV_WIDGET_EQUIPMENT),
            prefs.widget_visibility&(1u<<SV_WIDGET_BAGS)?prefs.bags_height:0,
            prefs.widget_visibility&(1u<<SV_WIDGET_CHARACTER),&config->item_widgets,&ui->sidebar);
        p->messages=p->sidebar.messages;
        p->widget=p->sidebar.character;
        DRAW(sv_ui_forged_frame(r,(SDL_FRect){right_x/s,0,right_width/s,lh},s,chrome->panel_rim));
        if (p->widget.w > 0 && p->widget.h > 0) {
            SDL_FRect widget = p->widget;
            SDL_FRect logical = {widget.x/primary_scale,widget.y/primary_scale,
                widget.w/primary_scale,widget.h/primary_scale};
            DRAW(sv_hud_widget_surface(r,widget,primary_scale,chrome));
            p->character_widget = character_layout(logical,character_ui,false);
            if (p->character_widget.panel.w > 0) {
                p->scale = primary_scale;
                DRAW(character_head(p,r,font,&p->character_widget,character_ui,false,
                    controls_available&&!p->character_open));
                DRAW(character_content(p,r,font,view,p->character_widget.body,false,&p->widget_scroll,
                    character_ui,&details->location));
            }
        }
    }
    left=left*s/primary_scale;s=primary_scale;p->scale=s;lw=w/s;lh=h/s;
    /* Permanent feeds belong to the live scene below Character's backdrop. */
    if(foreground)DRAW(foreground(foreground_context,view));
    if (p->character_open && !view.target_interaction.active && !view.request.pending && !view.paused &&
        !view.quantity_active && !view.temporary.store_open && !view.temporary.document_open) {
        SDL_FRect bounds = character_primary_bounds(&character_ui->layout,lw,lh,left,
            p->character_page==SV_HUD_CHARACTER_RESISTS);
        p->character_primary = character_layout(bounds,character_ui,true);
        const SvHudCharacterLayout *layout = &p->character_primary;
        if (layout->panel.w > 0) {
            DRAW(modal_backdrop(r,w,h,character_ui->backdrop));
            DRAW(sv_ui_forged_frame(r,bounds,s,character_ui->rims));
            DRAW(character_panel(r,s,layout->body,character_ui->body_fill));
            DRAW(character_head(p,r,font,layout,character_ui,true,controls_available));
            DRAW(character_content(p,r,font,view,layout->body,true,&p->scroll,character_ui,&details->location));
            if (p->dump_notice) {
                SDL_FRect notice = layout->notice;
                DRAW(sv_ui_forged_frame(r,notice,s,dialogs->frame.rims));
                DRAW(character_fill(r,s,notice,character_ui->notice.background));
                if (character_ui->notice.border.a)
                    DRAW(sv_ui_outline(r,character_pixels(notice,s),character_ui->notice.border));
                DRAW(clipped_text(r,font,s,notice.x+character_ui->notice_inset,
                    notice.y+character_ui->notice_top,SDL_max(1,notice.w-2*character_ui->notice_inset),
                    "DUMP unavailable: character export is not implemented",
                    character_ui->notice.text,character_ui->notice_size));
            }
        }
    }
    /* An open overview already dimmed this same live scene. Suspended
     * Character is not drawn behind a server-owned dialog. */
    if(!view.map_interaction.overview&&(view.request.pending||view.temporary.store_open||view.temporary.document_open))
        DRAW(modal_backdrop(r,w,h,view.request.pending?dialogs->request.backdrop:
            view.temporary.store_open?store->backdrop:documents->backdrop));
    p->store=(SDL_FRect){0};
    if(view.temporary.store_open){
        float scale=s;
        if(store->width){
            float margin=2*store->margin;
            scale=SDL_min(s,SDL_min(w/(store->width+margin),h/(store->height+margin)));
            float bw=store->width*scale,bh=store->height*scale;
            p->store=(SDL_FRect){(w-bw)/2,(h-bh)/2,bw,bh};
        }else{
            float x=left+store->left_margin;
            float y=SDL_min(store->top,SDL_max(0,lh-store->height));
            p->store=(SDL_FRect){x*s,y*s,SDL_max(0,lw-x-store->right_margin)*s,SDL_min(lh,store->height)*s};
        }
        DRAW(draw_store(r,font,p->store,scale,&view.temporary,store));
    }
    if(view.document) {
        float safe_margin=documents->safe_margin*display_scale;
        float safe_left=sv_document_dismiss_on_press(view.document)?safe_margin:left*s+safe_margin;
        SDL_FRect safe={safe_left,safe_margin,w-safe_left-safe_margin,h-2*safe_margin};
        DRAW(sv_document_draw(&p->document,r,font,font_revision,view,safe,primary_scale,documents,&dialogs->frame));
    }else p->document.valid=false;
    if(view.request.pending)DRAW(request_child(p,r,font,view,primary_scale,w,h,dialogs));
    else p->request.valid=false;
    if (controls_available) {
        if (p->character_open) {
            character_cursor(r,&p->character_primary,p->scale,true);
        } else {
            sv_cursor_interactive(r,p->shortcuts.character);
            sv_cursor_interactive(r,p->level_badge);
            for(size_t i=0;i<SDL_arraysize(p->combat_badges);++i)
                if(p->combat_badges[i].w>0)sv_cursor_interactive(r,p->combat_badges[i]);
            character_cursor(r,&p->character_widget,p->scale,false);
        }
    }
#undef DRAW
    return true;
}
bool sv_hud_draw_scene(SvHudPresentation *p,SDL_Renderer *r,SvFont *font,SvAppView view,SvHudPreferences prefs,float scale,uint64_t revision,SvHudBackground background,void *context)
{
    prefs.widget_visibility=(1u<<SV_WIDGET_MESSAGES)|(1u<<SV_WIDGET_CHARACTER);
    const SvWidgetSettingsConfig *defaults=sv_widget_settings_config_builtin(NULL,0);
    return defaults&&sv_hud_draw_scene_layered(p,r,font,view,prefs,scale,revision,background,context,
        NULL,NULL,defaults);
}
bool sv_hud_draw(SvHudPresentation *p,SDL_Renderer *r,SvFont *font,SvAppView view,SvHudPreferences prefs,float scale,uint64_t revision)
{ return sv_hud_draw_scene(p,r,font,view,prefs,scale,revision,NULL,NULL); }
static bool request_hit(SDL_FRect b,float x,float y)
{return b.w>0&&b.h>0&&x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h;}
bool sv_hud_request_event(SvHudPresentation *p,SvApp *app,SDL_Renderer *renderer,
    const SDL_Event *event,SvResult *result)
{
    if(result)*result=SV_WAITING;
    if(!p||!app||!event||!renderer)return false;
    SvAppView view=sv_app_view(app);
    if(event->type==SDL_EVENT_WINDOW_RESIZED||event->type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED){p->request.valid=false;return false;}
    if(event->type==SDL_EVENT_WINDOW_FOCUS_LOST||event->type==SDL_EVENT_WINDOW_MOUSE_LEAVE){
        p->pointer_known=false;
        return false;
    }
    bool pointer=event->type==SDL_EVENT_MOUSE_MOTION||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||
        event->type==SDL_EVENT_MOUSE_BUTTON_UP||event->type==SDL_EVENT_MOUSE_WHEEL;
    if(!view.request.pending||!pointer)return false;
    /* A pending server child owns pointer gestures even before its first draw
     * and while paused; none can activate controls on a suspended parent. */
    SvHudRequestLayout *layout=&p->request;
    if(view.paused||!layout->valid||
       layout->generation!=view.generation||layout->sequence!=view.request.sequence||
       (event->common.timestamp&&event->common.timestamp<layout->entered_ns))return true;
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(renderer));
    if(event->type==SDL_EVENT_MOUSE_MOTION){p->pointer_known=true;p->pointer_x=event->motion.x*density;p->pointer_y=event->motion.y*density;return true;}
    if(event->type!=SDL_EVENT_MOUSE_BUTTON_DOWN)return true;
    float x=event->button.x*density,y=event->button.y*density;p->pointer_known=true;p->pointer_x=x;p->pointer_y=y;
    SvResult r=SV_WAITING;
    if(!request_hit(layout->window,x,y))r=sv_app_key(app,view.generation,view.request.sequence,
        layout->confirm?'n':27);
    else if(event->button.button!=SDL_BUTTON_LEFT)return true;
    else if(request_hit(layout->accept,x,y))r=layout->confirm?
        sv_app_key(app,view.generation,view.request.sequence,'y'):
        sv_app_request_edit(app,view.generation,view.request.sequence,SV_EDIT_ACCEPT);
    else if(request_hit(layout->cancel,x,y))r=layout->confirm?
        sv_app_key(app,view.generation,view.request.sequence,'n'):
        sv_app_key(app,view.generation,view.request.sequence,27);
    else if(layout->editable&&request_hit(layout->editor,x,y)){
        size_t at=layout->first+(size_t)SDL_max(0,(int)SDL_floorf((x-layout->editor_text_x)/layout->cell_width+.5f));
        at=SDL_min(at,view.request_draft.length);
        r=sv_app_request_edit(app,view.generation,view.request.sequence,SV_EDIT_HOME);
        for(size_t i=0;r==SV_OK&&i<at;++i)r=sv_app_request_edit(app,view.generation,view.request.sequence,SV_EDIT_RIGHT);
    }
    if(result)*result=r;
    return true;
}
bool sv_hud_action_event(SvHudPresentation *p,SvApp *app,SDL_Renderer *renderer,
    const SDL_Event *event,SvResult *result)
{
    if(!p||!app||!event||event->type!=SDL_EVENT_MOUSE_BUTTON_DOWN||event->button.button!=SDL_BUTTON_LEFT)return false;
    SvAppView view=sv_app_view(app);
    if(!p->valid||p->generation!=view.generation||p->revision!=view.hud.revision||p->character_open||
       p->preferences.controls_blocked||!view.active||view.context!=SV_CONTEXT_GAME||view.request.pending||view.combat_pending||
       view.paused||view.quantity_active||view.temporary.store_open||view.temporary.document_open||
       view.map_interaction.overview||view.map_interaction.locate)return false;
    SDL_Window *window=renderer?SDL_GetRenderWindow(renderer):SDL_GetWindowFromID(event->button.windowID);
    float density=window?SDL_GetWindowPixelDensity(window):1;
    float x=event->button.x*density,y=event->button.y*density;
    if(request_hit(p->level_badge,x,y)){
        SvResult r=sv_app_skills_open(app,view.generation,false);
        if(result)*result=r;
        return true;
    }
    SvHudCombatStatus combat=sv_hud_combat_status(&view.hud);
    for(size_t i=0;i<SDL_arraysize(p->combat_badges);++i){
        if(!(i?combat.hand[0]:combat.stance[0])||!request_hit(p->combat_badges[i],x,y))continue;
        SvResult r=sv_app_use_ability(app,view.generation,i?MKEY_DUAL_MODE:MKEY_STANCE);
        if(result)*result=r;
        return true;
    }
    return false;
}
bool sv_hud_event(SvHudPresentation *p,SvAppView view,const SDL_Event *event)
{
    if(!p)return false;
    if(event->type==SDL_EVENT_WINDOW_MOUSE_LEAVE||event->type==SDL_EVENT_WINDOW_FOCUS_LOST){p->pointer_known=false;return false;}
    if(!p||!p->valid||p->generation!=view.generation||!view.active)return false;
    if(view.context!=SV_CONTEXT_GAME||view.request.pending||view.paused||view.quantity_active||view.temporary.store_open||view.temporary.document_open)return false;
    if(event->type==SDL_EVENT_MOUSE_MOTION){SDL_Window *window=SDL_GetWindowFromID(event->motion.windowID);float density=window?SDL_GetWindowPixelDensity(window):1;p->pointer_known=true;p->pointer_x=event->motion.x*density;p->pointer_y=event->motion.y*density;return p->character_open;}
    if(event->type==SDL_EVENT_KEY_DOWN){
        SDL_Keycode key=sv_menu_key(event->key.key);
        if(p->character_open&&(key==SDLK_PAGEDOWN||key==SDLK_PAGEUP||key==SDLK_DOWN||key==SDLK_UP)){
            int delta=key==SDLK_PAGEDOWN?320:key==SDLK_PAGEUP?-320:key==SDLK_DOWN?24:-24;
            p->scroll=SDL_clamp(p->scroll+delta,0,p->scroll_max);return true;}
        if(event->key.repeat)return p->character_open;
        if(event->key.key==SDLK_C&&(event->key.mod&SDL_KMOD_SHIFT)&&!(event->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI))){p->character_open=true;return true;}
        if(p->character_open&&event->key.key==SDLK_ESCAPE){p->character_open=false;p->dump_notice=false;return true;}
        if(p->character_open&&event->key.key==SDLK_H&&!(event->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI))){character_select(p,(SvHudCharacterPage)((p->character_page+1)%SV_HUD_CHARACTER_COUNT));return true;}
    }
    if(event->type==SDL_EVENT_MOUSE_WHEEL&&p->character_open){p->scroll=SDL_clamp(p->scroll-(int)(event->wheel.y*48),0,p->scroll_max);return true;}
    if(event->type==SDL_EVENT_MOUSE_WHEEL) {
        SDL_Window *window=SDL_GetWindowFromID(event->wheel.windowID);
        float density=window?SDL_GetWindowPixelDensity(window):1;
        SDL_FPoint point=window?(SDL_FPoint){event->wheel.mouse_x*density,event->wheel.mouse_y*density}:
            (SDL_FPoint){p->pointer_x,p->pointer_y};
        if((window||p->pointer_known)&&request_hit(p->widget,point.x,point.y)) {
            p->widget_scroll=SDL_clamp(p->widget_scroll-(int)(event->wheel.y*36),0,p->widget_scroll_max);
            return true;
        }
    }
    if (event->type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
        SDL_Window *window = SDL_GetWindowFromID(event->button.windowID);
        float density = window ? SDL_GetWindowPixelDensity(window) : 1;
        float x = event->button.x*density, y = event->button.y*density;
        SDL_FPoint point = {x/p->scale,y/p->scale};
        const SvHudCharacterLayout *layout = p->character_open ? &p->character_primary : &p->character_widget;
        if (p->character_open && layout->panel.w > 0 && !SDL_PointInRectFloat(&point,&layout->panel)) {
            p->character_open=false;
            p->dump_notice=false;
            return true;
        }
        if (event->button.button!=SDL_BUTTON_LEFT) return p->character_open;
        for (int i = 0; i < SV_HUD_CHARACTER_COUNT; ++i) {
            if (SDL_PointInRectFloat(&point,&layout->tabs[i])) {
                character_select(p,!p->character_open && i==SV_HUD_CHARACTER_PROFILE ?
                    p->summary_page : (SvHudCharacterPage)i);
                return true;
            }
        }
        if (p->character_open) {
            if (SDL_PointInRectFloat(&point,&layout->close)) {
                p->character_open=false;
                p->dump_notice=false;
                return true;
            }
            if (SDL_PointInRectFloat(&point,&layout->dump)) {
                p->dump_notice=true;
                return true;
            }
        } else if (request_hit(p->shortcuts.character,x,y) || SDL_PointInRectFloat(&point,&layout->title)) {
            p->character_open=true;
            return true;
        }
    }
    /* A primary owns ordinary input; no UI click becomes a game command. */
    return p->character_open&&(event->type==SDL_EVENT_KEY_DOWN||event->type==SDL_EVENT_TEXT_INPUT||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||event->type==SDL_EVENT_MOUSE_BUTTON_UP);
}
