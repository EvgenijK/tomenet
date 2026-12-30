/* Minimal production ingress/reply regression for temporary interactions. */
typedef struct { unsigned char bytes[256];size_t size; } TiFrame;
static void ti_byte(TiFrame *f,unsigned v){assert(f->size<sizeof(f->bytes));f->bytes[f->size++]=(unsigned char)v;}
static void ti_int(TiFrame *f,int32_t v){for(unsigned i=4;i;i--)ti_byte(f,(uint32_t)v>>((i-1)*8));}
static void ti_text(TiFrame *f,const char *s){do{ti_byte(f,(unsigned char)*s);}while(*s++);}
static SvApp *ti_app(void)
{
    const int version[6]={4,9,4,0,0,0};SvApp *a=sv_app_create((SvAlertSink){0});assert(a);
    assert(sv_app_open(a,version)==SV_OK);SvMapDecodeConfig config={1,1,44,0};
    assert(sv_app_configure_map(a,sv_app_view(a).generation,&config)==SV_OK);return a;
}
static void ti_receive(SvApp *a,const void *p,size_t n,size_t count)
{
    assert(sv_app_receive(a,sv_app_view(a).generation,p,n)==SV_OK);
    SvStep step=sv_app_step(a,32);assert(step.result==SV_WAITING||step.result==SV_OK);assert(step.processed==count);
}
static size_t ti_output(SvApp *a,unsigned char *p,size_t n)
{SvOutput o=sv_app_take_output(a,sv_app_view(a).generation,p,n);assert(o.result==SV_OK||(o.result==SV_WAITING&&!o.size));return o.size;}
static void ti_item(SvApp *app,unsigned type,unsigned slot,unsigned tval,const char *name)
{
    TiFrame frame={0};
    ti_byte(&frame,type);ti_byte(&frame,slot);
    ti_byte(&frame,1);ti_byte(&frame,0);ti_byte(&frame,20); /* Color and weight. */
    ti_byte(&frame,0);ti_byte(&frame,1);ti_byte(&frame,tval);ti_byte(&frame,0);
    ti_byte(&frame,0);ti_byte(&frame,0); /* Property. */
    ti_byte(&frame,0);ti_byte(&frame,0);ti_byte(&frame,0); /* Artifact and flags. */
    ti_text(&frame,name);
    ti_receive(app,frame.bytes,frame.size,1);
}
static void ti_key(SvApp *app,unsigned char key)
{
    assert(sv_app_physical(app,sv_app_view(app).generation,&key,1)==SV_OK);
}
static TiFrame ti_request(unsigned type)
{
    TiFrame f={0};ti_byte(&f,type);
    switch(type) {
    case 60:break;
    case 61:ti_byte(&f,2);break;
    case 185:ti_int(&f,101);ti_text(&f,"Amount?");ti_int(&f,99);break;
    case 218:ti_int(&f,102);ti_text(&f,"Number?");ti_int(&f,-3);ti_int(&f,-9);ti_int(&f,9);break;
    case 186:ti_int(&f,103);ti_text(&f,"Name?");ti_text(&f,"old");break;
    case 187:ti_int(&f,104);ti_text(&f,"Sure?");ti_byte(&f,1);break;
    default:assert(0);
    }
    return f;
}
static void ti_reply_and_cancel(void)
{
    /* C025 SPELL now has a real school owner; its reply/cancel and framing
     * are exercised with production Lua/book state in tests/sv/spells.c. */
    const unsigned types[]={61,185,218,186,187};unsigned char out[2048];
    for(size_t t=0;t<sizeof(types)/sizeof(types[0]);t++) {
        TiFrame f=ti_request(types[t]);
        for(size_t split=0;split<f.size;split++) {
            SvApp *a=ti_app();
            if(types[t]==61)ti_item(a,30,'a',36,"Soft Armour");
            ti_receive(a,f.bytes,split,0);assert(!sv_app_view(a).request.pending);
            assert(sv_app_view(a).item_selector.phase==SV_ITEM_SELECT_CLOSED);
            TiFrame tail={0};memcpy(tail.bytes,f.bytes+split,f.size-split);tail.size=f.size-split;ti_byte(&tail,11);
            ti_receive(a,tail.bytes,tail.size,2);SvAppView view=sv_app_view(a);
            assert(types[t]==61?view.item_selector.phase==SV_ITEM_SELECT_PICK:view.request.pending);
            assert(ti_output(a,out,sizeof(out))==0);
            if(types[t]==61)ti_key(a,27);
            else assert(sv_app_key(a,view.generation,view.request.sequence,27)==SV_OK);
            size_t n=ti_output(a,out,sizeof(out));
            if(types[t]==185||types[t]==218) {
                assert(n==9&&out[0]==types[t]&&out[4]==(types[t]==185?101:102));
                assert(!out[5]&&!out[6]&&!out[7]&&!out[8]);
            } else if(types[t]==186)assert(n==7&&out[0]==186&&out[4]==103&&out[5]==27&&!out[6]);
            else if(types[t]==187)assert(n==9&&out[0]==187&&out[4]==104&&out[8]==1);
            else assert(n==0);
            assert(!sv_app_view(a).request.pending);
            assert(sv_app_view(a).item_selector.phase==SV_ITEM_SELECT_CLOSED);
            assert(sv_app_key(a,view.generation,view.request.sequence,13)==SV_STALE);
            assert(ti_output(a,out,sizeof(out))==0);assert(sv_app_destroy(a)==SV_OK);
        }
    }
}
static void ti_item_selection(void)
{
    SvApp *app=ti_app();
    uint64_t generation=sv_app_view(app).generation;
    unsigned char out[2048];
    ti_item(app,30,'a',23,"Sword {@1}");
    ti_item(app,31,'a',23,"Worn blade {@2}");
    ti_key(app,':');
    assert(sv_app_view(app).message_input.active &&
        sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_CLOSED);
    assert(sv_app_message_text(app,generation,"/new anything")==SV_OK);
    assert(sv_app_message_edit(app,generation,SV_EDIT_ACCEPT)==SV_OK);
    assert(!sv_app_view(app).message_input.active);
    assert(sv_items_newest(sv_app_items(app))==0);
    assert(!ti_output(app,out,sizeof(out)));
    assert(sv_app_item_command(app,generation,"/NeW")==SV_OK);
    bool was_visible=sv_app_view(app).item_selector.show_list;
    ti_key(app,'*');
    assert(sv_app_view(app).item_selector.show_list!=was_visible);
    ti_key(app,'@');
    assert(sv_app_item_selector_text(app,generation,"BLADE")==SV_OK);
    assert(sv_app_item_selector_edit(app,generation,SV_EDIT_ACCEPT)==SV_OK);
    assert(sv_items_newest(sv_app_items(app))==SV_ITEM_EQUIPMENT);
    assert(!ti_output(app,out,sizeof(out)));
    assert(sv_app_item_command(app,generation,"/new a")==SV_OK);

    /* A busy inventory defers two ordered requests without tying them to the
     * generic request slot. Newest and digit are also equipment-only for rune. */
    const unsigned char requests[]={61,5,61,0,188};
    assert(sv_app_set_direction_blocked(app,generation,true)==SV_OK);
    ti_receive(app,requests,sizeof(requests),3);
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_CLOSED);
    assert(sv_app_set_direction_blocked(app,generation,false)==SV_OK);
    assert(sv_app_tick_map(app,generation,0)==SV_OK);
    assert(sv_app_view(app).item_selector.source==SV_ITEM_SOURCE_EQUIPMENT);
    ti_key(app,'+');ti_key(app,'1');
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_PICK);
    assert(!ti_output(app,out,sizeof(out)));
    ti_key(app,'a');
    assert(ti_output(app,out,sizeof(out))==3 && out[0]==61 && !out[1] && out[2]==24);
    assert(sv_app_view(app).item_selector.source==SV_ITEM_SOURCE_INVENTORY);
    ti_key(app,'A');
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_VERIFY);
    ti_item(app,30,'a',23,"Replacement sword");
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_PICK);
    assert(!ti_output(app,out,sizeof(out)));
    ti_key(app,27);
    assert(!ti_output(app,out,sizeof(out)));

    /* A selection waiting for queue space is discarded on a slot change. */
    size_t queued=0;
    while(sv_app_raw_key(app,generation,'x')==SV_OK){queued+=2;assert(queued<sizeof(out));}
    const unsigned char request[]={61,0};
    ti_receive(app,request,sizeof(request),1);
    ti_key(app,'a');
    assert(sv_app_view(app).item_selector.answer_waiting);
    ti_item(app,30,'a',23,"Third sword");
    assert(!sv_app_view(app).item_selector.answer_waiting);
    assert(ti_output(app,out,sizeof(out))==queued);
    ti_receive(app,NULL,0,0);
    assert(!ti_output(app,out,sizeof(out)));
    ti_key(app,'a');
    assert(ti_output(app,out,sizeof(out))==3 && out[0]==61 && !out[1] && !out[2]);

    queued=0;
    while(sv_app_raw_key(app,generation,'x')==SV_OK){queued+=2;assert(queued<sizeof(out));}
    ti_receive(app,request,sizeof(request),1);
    ti_key(app,'a');
    assert(sv_app_view(app).item_selector.answer_waiting);
    assert(ti_output(app,out,sizeof(out))==queued);
    assert(sv_app_tick_map(app,generation,1)==SV_OK);
    assert(ti_output(app,out,sizeof(out))==3 && out[0]==61 && !out[1] && !out[2]);
    assert(sv_app_tick_map(app,generation,2)==SV_OK);
    assert(!ti_output(app,out,sizeof(out)));

    const unsigned char satchel[]={30,'b',1,0,20,0,1,126,0,0,2,0,0,0,'B','a','g',0};
    const unsigned char ingredient[]={204,1,'a',1,0,20,0,1,48,0,0,0,0,0,0,'S','a','l','t',0};
    ti_receive(app,satchel,sizeof(satchel),1);
    ti_receive(app,ingredient,sizeof(ingredient),1);
    assert(sv_app_item_command(app,generation,"/new")==SV_OK);
    ti_key(app,'!');
    ti_key(app,'b');
    assert(sv_app_view(app).item_selector.bag==1);
    ti_key(app,'a');
    assert(sv_items_newest(sv_app_items(app))!=200);
    assert(!ti_output(app,out,sizeof(out)));
    assert(sv_app_set_direction_blocked(app,generation,true)==SV_OK);
    assert(sv_app_item_chemical_bag(app,generation,1)==SV_OK);
    const unsigned char chemical[]={61,9};
    ti_receive(app,chemical,sizeof(chemical),1);
    assert(sv_app_view(app).item_selector.bag==1);
    ti_key(app,'a');
    assert(ti_output(app,out,sizeof(out))==3 && out[0]==61 && !out[1] && out[2]==200);
    assert(sv_app_set_direction_blocked(app,generation,false)==SV_OK);

    ti_receive(app,request,sizeof(request),1);
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_PICK);
    assert(sv_app_close(app)==SV_OK);
    const int current_version[]={4,9,4,0,0,0};
    assert(sv_app_open(app,current_version)==SV_OK);
    assert(sv_app_item_select_slot(app,generation,0)==SV_STALE);
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_CLOSED);
    assert(!ti_output(app,out,sizeof(out)));
    assert(sv_app_destroy(app)==SV_OK);

    /* At the version boundary the incoming request has no hint byte. */
    const int old[]={4,5,2,0,0,0};
    app=open_map(old,1,0,22);
    const unsigned char old_item[]={30,'a',1,0,20,0,1,23,0,0,0,0,'O','l','d',0};
    ti_receive(app,old_item,sizeof(old_item),1);
    const unsigned char old_request[]={61,11};
    ti_receive(app,old_request,sizeof(old_request),2);
    assert(sv_app_view(app).item_selector.phase==SV_ITEM_SELECT_PICK);
    ti_key(app,'a');
    assert(ti_output(app,out,sizeof(out))==3 && out[0]==61 && !out[1] && !out[2]);
    assert(sv_app_destroy(app)==SV_OK);
    puts("C021 production item selection: PASS (/new, rune, FIFO, cancel, wire, pressure, relog)");
}
static void ti_number_abort_and_pressure(void)
{
    unsigned char out[2048];SvApp *a=ti_app();TiFrame f=ti_request(218);ti_receive(a,f.bytes,f.size,1);
    SvAppView v=sv_app_view(a);
    /* A value outside NUM bounds restarts at the server's predef. */
    assert(sv_app_request_text(a,v.generation,v.request.sequence,"-2147483649")==SV_OK);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
    assert(sv_app_view(a).request.pending&&ti_output(a,out,sizeof(out))==0);
    assert(!strcmp(sv_app_view(a).request_draft.text,"-3"));
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_HOME)==SV_OK);
    /* Abort follows numeric Escape, including its typed zero reply. */
    unsigned char abort=188;ti_receive(a,&abort,1,1);assert(!sv_app_view(a).request.pending);
    assert(ti_output(a,out,sizeof(out))==9&&out[0]==218&&!out[8]);
    assert(sv_app_request_text(a,v.generation,v.request.sequence,"2")==SV_STALE);
    ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    assert(sv_app_request_text(a,v.generation,v.request.sequence,"0")==SV_OK);
    size_t queued=0;
    for(;;){SvResult r=sv_app_send_ping(a,v.generation);if(r==SV_BACKPRESSURE)break;assert(r==SV_OK);queued+=15;assert(queued<2048);}
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_BACKPRESSURE);
    assert(sv_app_view(a).request.pending);assert(ti_output(a,out,sizeof(out))==queued);
    for(size_t i=0;i<queued;i+=15)assert(out[i]==166);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
    assert(ti_output(a,out,sizeof(out))==9&&out[0]==218&&!out[5]&&!out[6]&&!out[7]&&!out[8]);
    assert(!sv_app_view(a).request.pending);
    ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    assert(sv_app_close(a)==SV_OK);const int version[6]={4,9,4,0,0,0};assert(sv_app_open(a,version)==SV_OK);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_STALE);
    assert(!sv_app_view(a).request.pending&&!sv_app_view(a).request_draft.text[0]);assert(sv_app_destroy(a)==SV_OK);
    a=ti_app();f=ti_request(218);memset(f.bytes+f.size-4,255,4); /* maximum -1 */
    ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    assert(sv_app_request_text(a,v.generation,v.request.sequence,"2")==SV_OK);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
    assert(sv_app_view(a).request.pending&&ti_output(a,out,sizeof(out))==0);
    ti_receive(a,&abort,1,1);assert(ti_output(a,out,sizeof(out))==9&&!out[8]);
    ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
    assert(ti_output(a,out,sizeof(out))==9&&out[5]==255&&out[6]==255&&out[7]==255&&out[8]==253);
    assert(sv_app_destroy(a)==SV_OK);
}
static void ti_explicit_confirm_and_string(void)
{
    unsigned char out[256];SvApp *a=ti_app();TiFrame f=ti_request(187);ti_receive(a,f.bytes,f.size,1);SvAppView v=sv_app_view(a);
    assert(sv_app_key(a,v.generation,v.request.sequence,'y')==SV_OK);assert(ti_output(a,out,sizeof(out))==9&&out[8]==1);
    f=ti_request(186);ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    char text[80];memset(text,'x',79);text[79]=0;assert(sv_app_request_text(a,v.generation,v.request.sequence,text)==SV_OK);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
    assert(ti_output(a,out,sizeof(out))==85&&out[0]==186&&!out[84]);
    for(unsigned i=5;i<84;i++)assert(out[i]=='x');assert(sv_app_destroy(a)==SV_OK);
}
static void ti_numeric_grammar(void)
{
    static const struct { unsigned type;int32_t initial,min,max;const char *text;int32_t expected; } cases[]={
        {185,0,0,2000000,"1m35",1350000},
        {185,0,0,777,"k5",500},
        {185,0,0,777,"2k",777},
        {185,0,0,777,"a",777},
        {218,-3,-2000000,2000000,"-1m35",-1350000},
        {218,-3,-9,9,NULL,-3},
        {218,-3,-9,2000000000,"",2000000000},
        {218,2,-9,9,"z",9}
    };
    SvApp *a=ti_app();unsigned char out[128];
    for(size_t i=0;i<sizeof(cases)/sizeof(cases[0]);i++) {
        TiFrame f={0};ti_byte(&f,cases[i].type);ti_int(&f,77);ti_text(&f,"Number?");
        if(cases[i].type==218){ti_int(&f,cases[i].initial);ti_int(&f,cases[i].min);}
        ti_int(&f,cases[i].max);ti_receive(a,f.bytes,f.size,1);SvAppView v=sv_app_view(a);
        if(cases[i].text) {
            if(*cases[i].text)assert(sv_app_request_text(a,v.generation,v.request.sequence,cases[i].text)==SV_OK);
            else assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_BACKSPACE)==SV_OK);
        }
        assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
        assert(ti_output(a,out,sizeof(out))==9&&out[0]==cases[i].type&&out[4]==77);
        uint32_t value=(uint32_t)out[5]<<24|(uint32_t)out[6]<<16|(uint32_t)out[7]<<8|out[8];
        assert((int32_t)value==cases[i].expected&&!sv_app_view(a).request.pending);
    }
    /* A custom prompt does not turn SPACE into immediate all. */
    TiFrame f=ti_request(185);ti_receive(a,f.bytes,f.size,1);SvAppView v=sv_app_view(a);
    assert(sv_app_request_text(a,v.generation,v.request.sequence," ")==SV_OK);
    assert(sv_app_view(a).request.pending&&!ti_output(a,out,sizeof(out)));
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_CANCEL)==SV_OK);
    assert(ti_output(a,out,sizeof(out))==9&&!out[8]);assert(sv_app_destroy(a)==SV_OK);
}
static void ti_confirmation_modes_and_string_boundaries(void)
{
    SvApp *a=ti_app();unsigned char out[256];
    static const struct { unsigned char mode,key;int value; } cases[]={
        {0,27,-1},{0,13,-1},{0,'Y',1},{0,'n',0},
        {1,27,1},{1,'x',1},{1,'N',0},{2,27,0},{2,13,0},{2,'y',1}
    };
    for(size_t i=0;i<sizeof(cases)/sizeof(cases[0]);i++) {
        TiFrame f=ti_request(187);f.bytes[f.size-1]=cases[i].mode;
        ti_receive(a,f.bytes,f.size,1);SvAppView v=sv_app_view(a);
        assert(sv_app_key(a,v.generation,v.request.sequence,cases[i].key)==SV_OK);
        if(cases[i].value<0) {
            assert(sv_app_view(a).request.pending&&!ti_output(a,out,sizeof(out)));
            assert(sv_app_key(a,v.generation,v.request.sequence,'n')==SV_OK);
        }
        assert(ti_output(a,out,sizeof(out))==9&&out[0]==187&&out[4]==104);
        assert(out[8]==(cases[i].value<0?0:cases[i].value));
    }
    TiFrame f=ti_request(186);ti_receive(a,f.bytes,f.size,1);SvAppView v=sv_app_view(a);
    /* A rejected encoding keeps the selected initial text editable. */
    assert(sv_app_request_text(a,v.generation,v.request.sequence,"\xE2\x82\xAC")==SV_OK);
    SvServerRequestDraft draft=sv_app_view(a).request_draft;
    assert(!strcmp(draft.text,"old")&&draft.hint[0]&&draft.cursor==3&&draft.anchor==0);
    char text[161];for(size_t i=0;i<80;i++){text[i*2]=(char)0xc3;text[i*2+1]=(char)0xa9;}text[160]=0;
    assert(sv_app_request_text(a,v.generation,v.request.sequence,text)==SV_OK);
    draft=sv_app_view(a).request_draft;assert(draft.length==79&&draft.cursor==79&&draft.anchor==79&&draft.hint[0]);
    for(size_t i=0;i<79;i++)assert((unsigned char)draft.text[i]==0xe9);
    assert(sv_app_request_text(a,v.generation,v.request.sequence,"x")==SV_OK);
    assert(sv_app_view(a).request_draft.length==79);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
    assert(ti_output(a,out,sizeof(out))==85&&out[0]==186&&!out[84]);
    for(size_t i=5;i<84;i++)assert(out[i]==0xe9);
    /* Accepted empty is not the previously checked ESC-string. */
    ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_BACKSPACE)==SV_OK);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
    assert(ti_output(a,out,sizeof(out))==6&&out[0]==186&&!out[5]);
    assert(sv_app_destroy(a)==SV_OK);
}
static void ti_clipboard_text_and_editor_aliases(void)
{
    SvApp *a=ti_app();unsigned char out[256];TiFrame f=ti_request(186);
    ti_receive(a,f.bytes,f.size,1);SvAppView v=sv_app_view(a);
    assert(sv_app_key(a,v.generation,v.request.sequence,5)==SV_OK); /* Initial Ctrl+E enters edit. */
    assert(!strcmp(sv_app_view(a).request_draft.text,"old"));
    assert(!sv_app_view(a).request_draft.cursor&&!sv_app_view(a).request_draft.anchor);
    const unsigned char keys[]={19,1,23,17,2,22,4}; /* S,A,W,Q,B,V,D */
    const size_t positions[]={1,0,3,0,3,0,0};
    for(size_t i=0;i<sizeof(keys);++i) {
        assert(sv_app_key(a,v.generation,v.request.sequence,keys[i])==SV_OK);
        assert(sv_app_view(a).request_draft.cursor==positions[i]);
    }
    assert(!strcmp(sv_app_view(a).request_draft.text,"ld"));
    assert(sv_app_key(a,v.generation,v.request.sequence,2)==SV_OK);
    assert(sv_app_key(a,v.generation,v.request.sequence,5)==SV_OK);
    assert(!sv_app_view(a).request_draft.length); /* Edited Ctrl+E deletes a word. */
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_CANCEL)==SV_OK);
    assert(ti_output(a,out,sizeof(out))==7);
    const unsigned types[]={185,218,186};
    for(size_t i=0;i<sizeof(types)/sizeof(types[0]);++i) {
        f=ti_request(types[i]);ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
        assert(sv_app_request_paste(a,v.generation,v.request.sequence,"`")==SV_OK);
        assert(sv_app_view(a).request.pending&&!strcmp(sv_app_view(a).request_draft.text,"`"));
        assert(!ti_output(a,out,sizeof(out))); /* Pasted backquote is literal editor content. */
        assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_CANCEL)==SV_OK);
        assert(ti_output(a,out,sizeof(out))==(types[i]==186?7u:9u));
    }
    f=ti_request(186);ti_receive(a,f.bytes,f.size,1);v=sv_app_view(a);
    char text[161];for(size_t i=0;i<80;i++){text[i*2]=(char)0xc3;text[i*2+1]=(char)0xa9;}text[160]=0;
    assert(sv_app_request_paste(a,v.generation,v.request.sequence,text)==SV_OK);
    SvServerRequestDraft draft=sv_app_view(a).request_draft;
    assert(draft.length==79&&draft.hint[0]&&sv_app_view(a).request.pending);
    assert(sv_app_request_edit(a,v.generation,v.request.sequence,SV_EDIT_ACCEPT)==SV_OK);
    assert(ti_output(a,out,sizeof(out))==85&&!out[84]);
    for(size_t i=5;i<84;i++)assert(out[i]==0xe9);
    assert(sv_app_destroy(a)==SV_OK);
}
static void sv_test_temporary_interactive(void)
{
    ti_reply_and_cancel();ti_number_abort_and_pressure();ti_explicit_confirm_and_string();
    ti_numeric_grammar();ti_confirmation_modes_and_string_boundaries();ti_clipboard_text_and_editor_aliases();
    ti_item_selection();
}
