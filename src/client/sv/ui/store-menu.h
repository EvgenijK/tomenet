#ifndef SV_UI_STORE_MENU_H
#define SV_UI_STORE_MENU_H
#include "app.h"
#include "../../../common/defines.h"

/* Shared by the two store pages and the standard item context menu. */
static inline bool store_key_free(const SvStore *st,int key)
{
    for (int i=0;i<SV_STORE_ACTIONS;++i)
        if (st->actions[i].action && st->actions[i].letter==key) return false;
    return !st->special;
}

static inline const char *store_sell_label(const SvStore *st)
{
    return st->store_num==STORE_MATHOM_HOUSE?"Donate":
        st->store_num==STORE_HOME || st->store_num==STORE_HOME_DUN?"Store item":"Sell";
}

static inline const char *store_buy_label(const SvAppView *v)
{
    int id=v->store->store_num;
    if (id==STORE_HOME || id==STORE_HOME_DUN) return "Take";
    if (id!=STORE_MATHOM_HOUSE) return "Buy";
    return !v->identity.available || v->identity.admin_dm || v->identity.admin_wiz?"Get":NULL;
}

static inline bool store_can_buy(const SvAppView *v,int index)
{
    return store_buy_label(v) && sv_store_actions(v->store).buy>=0 &&
        v->store->stock[index].price!=-3;
}

/* Non-BACT choices never collide with packet slots. */
enum { STOCK_PASTE=SV_STORE_ACTIONS, STOCK_INSPECT };

static inline SvResult store_stock_command(SvApp *app,const SvAppView *v,int index,int choice)
{
    SvResult result=choice<SV_STORE_ACTIONS?
        sv_app_store_action(app,v->generation,v->store_revision,choice):
        sv_app_store_key(app,v->generation,v->store_revision,choice==STOCK_PASTE?'c':'X');
    if (result!=SV_OK || sv_app_view(app).store_stage!=SV_STORE_STOCK) return result;
    return sv_app_store_choose(app,v->generation,v->store_revision,index);
}

#endif
