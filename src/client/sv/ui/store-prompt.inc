static bool amount_step(Canvas *c,SDL_FRect box,int id,const char *label,bool enabled)
{
    const SvGameplayDialogsUi *ui=&c->theme->dialogs;
    SvUiControl step=control(c,id,box,enabled);
    SDL_Color ink;
    if (step.enabled) sv_cursor_interactive(c->renderer,box);
    return sv_ui_control_draw(c->renderer,step,&ui->amount_button,
        step.enabled && SDL_PointInRectFloat(&c->mouse,&box),false,&ink) &&
        sv_ui_label(c->renderer,c->font,box,label,ui->button_size,c->scale,ink,true);
}

/* Only the current request is authoritative. A server offer does not carry
 * an item id, so never associate it with the most recently highlighted row. */
static bool prompt(Canvas *c,const SvAppView *v,SDL_FRect screen)
{
    const SvGameplayDialogsUi *d=&c->theme->dialogs;
    const SvStoreInput *in=v->store_input;
    const SvStore *st=v->store;
    bool quantity=in->stage==SV_STORE_QUANTITY;
    bool home=st->store_num==STORE_HOME || st->store_num==STORE_HOME_DUN;
    bool donate=in->stage==SV_STORE_DONATE ||
        (in->stage==SV_STORE_OFFER && st->store_num==STORE_MATHOM_HOUSE);
    bool deposit=quantity && in->flow==SV_STORE_FLOW_DEPOSIT;
    const SvStoreItem *row=quantity && in->stock_revision && in->index>=0 && in->index<st->stock_num?
        &st->stock[in->index]:NULL;
    const SvItem *item=quantity && in->item_slot>=0?sv_items_find(sv_app_items(c->app),in->item_slot):NULL;
    bool buy=row && !home && in->flow==SV_STORE_FLOW_BUY && row->price>=0 && row->tval!=TV_GOLD;
    const char *title=donate?"DONATE TO THE MUSEUM":!quantity?"SALE OFFER":
        deposit?"DEPOSIT GOLD":buy?"BUY ITEMS":home?(row?"TAKE FROM STORAGE":"STORE ITEMS"):
        in->flow==SV_STORE_FLOW_SELL?"SELL ITEMS":"AMOUNT";
    const char *accept=donate?"Donate":!quantity?"Accept":deposit?"Deposit":
        buy?"Buy":home?(row?"Take":"Store"):"Confirm";
    SvMessageText name=display(item?item->name:row?row->name:"");
    SvMessageText question=display(in->prompt);
    int32_t amount=quantity?sv_quantity_preview(&in->quantity):0;
    int32_t limit=quantity?sv_store_amount_limit(v):0;
    long long delta=buy?-(long long)row->price*amount:deposit?-(long long)amount:st->offer;
    char summary[112]="";
    if (donate) strcpy(summary,"Donations are permanent.");
    else if (buy || deposit || (!quantity && st->offer>=0)) {
        long long after=v->hud.currency.carried+delta;
        if (after<0) snprintf(summary,sizeof(summary),"Need %lld Au more",-after);
        else if (buy) snprintf(summary,sizeof(summary),"Total  %lld Au     Gold after purchase  %lld Au",-delta,after);
        else snprintf(summary,sizeof(summary),"Gold if accepted  %lld Au",after);
    }

    /* Use the same centred frame, close control, footer and buttons as
     * inventory dialogs. Only the stepper and price breakdown need extra room. */
    const SvItemDialogLayoutUi *variant=quantity?&d->quantity:&d->confirm;
    float s=c->scale, gap=d->button_gap*s, line=d->confirm_line_height*s;
    float field=d->field_height*s, inset=d->body_inset*s;
    float extra=quantity?2*(field+gap)+(d->button_width*s+gap):0;
    float width=SDL_min(screen.w-2*variant->horizontal_margin*s,variant->width*s+extra);
    SDL_FRect box={.w=width-2*inset,.h=line};
    c->layout->count=0;
    c->layout->body=(SDL_FRect){0};
    if (box.w<=0) return true;
    int lines,questions;
    name_lines(c,&name,d->title,box,d->body_size,line,&lines);
    name_lines(c,&question,quantity?d->amount_prompt:d->prompt,box,d->body_size,line,&questions);
    float top=(variant->header_height+d->confirm_top)*s;
    float height=top+(lines+questions)*line+
        (d->confirm_hint_gap+d->confirm_hint_height+d->confirm_bottom+variant->footer_height)*s;
    if (quantity) height+=field+gap;
    if (*summary) height+=line+gap;
    SvItemDialogSpec spec={.title=title,.accept=accept,.width=width,.height=height,
        .quantity=quantity,.danger=donate};
    SDL_Renderer *r=c->renderer;
    SvNativeItemSelector dialog={0};
    if (!sv_item_dialog_draw(&dialog,r,c->font,s,screen.w,screen.h,d,spec)) return false;
    if (!dialog.valid) return true;
    c->layout->bounds=dialog.panel;
    control(c,27,dialog.close,true);
    control(c,27,dialog.no,true);
    control(c,quantity?13:'y',dialog.yes,true);
    box.x=dialog.panel.x+inset;
    box.y=dialog.panel.y+top;
    if (!name_lines(c,&name,d->title,box,d->body_size,line,NULL)) return false;
    box.y+=lines*line;
    if (!name_lines(c,&question,quantity?d->amount_prompt:d->prompt,box,d->body_size,line,NULL)) return false;
    box.y+=questions*line;
    if (quantity) {
        const SvTextField *q=&in->quantity.field;
        box.y+=gap;
        SDL_FRect step={box.x,box.y,field,field};
        SDL_FRect input={box.x+field+gap,box.y,box.w-2*(field+gap),field};
        if (!amount_step(c,step,SV_STORE_LESS,"-",amount>1)) return false;
        if (limit>1 && limit!=INT32_MAX) {
            step.w=d->button_width*s;
            step.x=box.x+box.w-step.w;
            if (!amount_step(c,step,SV_STORE_ALL,"All",amount!=limit)) return false;
            input.w-=step.w+gap;
        }
        step.x=input.x+input.w+gap;
        step.w=field;
        if (!amount_step(c,step,SV_STORE_MORE,"+",amount<limit) ||
            !sv_ui_box(r,input,d->amount_field.background,d->amount_field.border) ||
            !sv_item_editor_draw(r,c->font,input,q->bytes,q->length,q->cursor,q->anchor,
                s,d,d->amount_field.text)) return false;
        box.y+=field;
    }
    if (*summary) {
        box.y+=gap;
        if (!sv_ui_label(r,c->font,box,summary,d->hint_size,s,d->title,false)) return false;
        box.y+=line;
    }
    box.y+=d->confirm_hint_gap*s;
    box.h=d->confirm_hint_height*s;
    const char *hint=!quantity?"Y confirms · Enter or Esc cancels":
        in->quantity.all_shortcut?"a or Space confirms all · Enter confirms":"Enter confirms · Esc cancels";
    return sv_ui_label(r,c->font,box,hint,d->small_size,s,d->hint,false);
}
