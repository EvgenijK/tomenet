/* C018 wire fixtures exercise the production SvApp owner, not a local target
 * implementation. Included in the existing map ingress check. */
static void c018_key(SvApp *a,unsigned char key)
{SvResult r=sv_app_physical(a,sv_app_view(a).generation,&key,1);assert(r==SV_OK||r==SV_WAITING);}
static void c018_output(SvApp *a,unsigned type,unsigned direction,unsigned width)
{
    unsigned char output[2048];size_t n=ti_output(a,output,sizeof(output));
    assert(n==width+1&&output[0]==type);
    if(width==2)assert(!output[1]&&output[2]==direction);
    else assert(output[1]==direction);
}
static void c018_info_ingress(void)
{
    const int old[]={4,9,0,0,0,0};
    for(unsigned modern=0;modern<2;++modern){
        /* A maximum legal field proves the 80/256-byte branch, control bytes
         * and every incomplete boundary without publishing a partial update. */
        Packet p={0};byte(&p,53);byte(&p,254);byte(&p,255);
        unsigned limit=modern?256:80;
        byte(&p,255);byte(&p,'r');for(unsigned i=2;i<limit-1;i++)byte(&p,'X');byte(&p,0);
        for(size_t split=0;split<p.size;++split){
            SvApp *a=open_map(modern?current:old,1,0,22);
            feed(a,p.bytes,split,0);assert(!sv_app_view(a).target_interaction.info.available);
            Packet tail={0};memcpy(tail.bytes,p.bytes+split,p.size-split);tail.size=p.size-split;
            byte(&tail,11);feed(a,tail.bytes,tail.size,2);
            SvTargetInfo info=sv_app_view(a).target_interaction.info;
            assert(info.available&&info.x==254&&info.y==255&&info.length==limit-1);
            assert(info.bytes[0]==255&&info.bytes[1]=='r'&&!info.bytes[limit-1]);
            assert(!memcmp(info.bytes,info.text,limit));
            const unsigned char empty[]={53,13,1,0};feed(a,empty,sizeof(empty),1);
            info=sv_app_view(a).target_interaction.info;
            assert(info.x==13&&info.y==1&&!info.length&&!info.bytes[0]&&info.text[0]==255);
            assert(sv_app_close(a)==SV_OK&&!sv_app_view(a).target_interaction.info.available);
            close_app(a);
        }
    }
    /* The existing temporary-passive check also tests unterminated full fields. */
    for(unsigned history=0;history<2;++history)for(unsigned message=0;message<2;++message){
        SvApp *a=open_map(current,1,0,22);SvMessageHistory *h=sv_message_history_create();assert(h);
        assert(sv_app_set_message_history(a,h)==SV_OK);
        SvSettingsOptions options;sv_settings_options_defaults(&options);
        assert(sv_settings_option_set(&options,"target_history",history));
        assert(sv_settings_option_set(&options,"targetinfo_msg",message));
        assert(sv_app_message_options(a,&options,"Fixture")==SV_OK);
        const unsigned char description[]={53,13,1,'t','a','r','g','e','t',0};
        uint64_t generation=sv_app_view(a).generation;
        assert(sv_app_target_action(a,generation,SV_TARGET_FRIENDLY,0)==SV_OK);
        c018_output(a,117,0,2);assert(!sv_app_view(a).target_interaction.active);
        feed(a,description,sizeof(description),1);
        assert(sv_message_history_count(h,SV_MESSAGES_ALL)==(history||message?1u:0u));
        if(!history){
            SvAppView visible=sv_app_view(a);
            assert(visible.message_topline_visible&&!strcmp((const char*)visible.message_topline.bytes,"target"));
            uint64_t revision=visible.message_topline_revision;
            const unsigned char empty[]={53,14,2,0};feed(a,empty,sizeof(empty),1);
            assert(sv_app_view(a).message_topline_revision==revision&&sv_app_view(a).message_topline_visible);
            feed(a,description,sizeof(description),1);
            assert(sv_app_view(a).message_topline_revision>revision);
        }
        assert(sv_app_step(a,32).processed==0);
        assert(sv_message_history_count(h,SV_MESSAGES_ALL)==(history?1u:message?2u:0u));
        close_app(a);sv_message_history_destroy(h);
    }
}
static void c018_actions_and_lifecycle(void)
{
    unsigned char output[2048];SvApp *a=open_map(current,1,0,22);
    uint64_t g=sv_app_view(a).generation;
    c018_key(a,'*');c018_output(a,90,0,2);assert(sv_app_view(a).target_interaction.active);
    const unsigned char target_description[]={53,15,3,'t',0};
    feed(a,target_description,sizeof(target_description),1);
    SvMapIndicator marker=sv_map_indicator(sv_app_map(a),SV_MAP_TARGET);
    assert(marker.visible&&marker.x==2&&marker.y==2); /* Panel padding13/1. */
    c018_key(a,'6');c018_output(a,90,6,2);
    c018_key(a,'p');c018_output(a,90,128,2);assert(sv_app_view(a).target_interaction.manual);
    c018_key(a,'p');c018_output(a,90,128,2);assert(!sv_app_view(a).target_interaction.manual);
    c018_key(a,'t');c018_output(a,90,5,2);assert(!sv_app_view(a).target_interaction.active);
    c018_key(a,'*');c018_output(a,90,0,2);c018_key(a,'p');c018_output(a,90,128,2);
    const unsigned char manual[]={53,15,3,'[','<','d','i','r','>',']',0};
    feed(a,manual,sizeof(manual),1);
    c018_key(a,'2');c018_output(a,90,130,2);c018_key(a,'5');c018_output(a,90,133,2);
    for(unsigned i=0;i<3;i++){
        c018_key(a,'*');c018_output(a,90,0,2);c018_key(a,i==0?27:i==1?'q':'!');
        assert(!sv_app_view(a).target_interaction.active&&!ti_output(a,output,sizeof(output)));
    }
    c018_key(a,'(');c018_output(a,117,0,2);assert(!sv_app_view(a).target_interaction.active);
    c018_key(a,'l');c018_output(a,78,0,2);c018_key(a,'!');
    assert(sv_app_view(a).target_interaction.active&&!ti_output(a,output,sizeof(output)));
    c018_key(a,'l');assert(!ti_output(a,output,sizeof(output))); /* Not manual. */
    c018_key(a,'p');c018_output(a,78,128,2);feed(a,manual,sizeof(manual),1);c018_key(a,'6');c018_output(a,78,134,2);
    c018_key(a,'l');c018_output(a,78,133,2);assert(sv_app_view(a).target_interaction.active);
    /* Real server request temporarily owns input; target info keeps arriving. */
    TiFrame request=ti_request(187);request.bytes[request.size-1]=1;
    ti_receive(a,request.bytes,request.size,1);
    const unsigned char description[]={53,15,3,'l','o','o','k',0};feed(a,description,sizeof(description),1);
    assert(sv_app_view(a).request.pending&&sv_app_view(a).target_interaction.manual);
    const unsigned char abort=188;feed(a,&abort,1,1);
    assert(!sv_app_view(a).request.pending&&sv_app_view(a).target_interaction.active);
    assert(sv_app_view(a).target_interaction.info.x==15&&sv_app_view(a).target_interaction.info.y==3);
    assert(sv_app_view(a).target_interaction.cursor_visible); /* Look draws its own semantic role. */
    assert(ti_output(a,output,sizeof(output))==9&&output[0]==187&&output[8]==1);
    c018_key(a,'p');c018_output(a,78,128,2);c018_key(a,'q');
    assert(!sv_app_view(a).target_interaction.active&&!ti_output(a,output,sizeof(output)));
    /* One bounded command survives pressure exactly once. */
    size_t queued=0;while(sv_app_send_ping(a,g)==SV_OK){queued+=15;assert(queued<sizeof(output));}
    /* Ping15 leaves four bytes in a1024-byte output queue, enough for target3.
     * Fill the remainder through the existing production two-byte raw path. */
    while(sv_app_raw_key(a,g,'x')==SV_OK){queued+=2;assert(queued<sizeof(output));}
    SvResult result=sv_app_target_action(a,g,SV_TARGET_START,0);
    assert(result==SV_OK&&sv_app_view(a).target_interaction.pending);
    assert(sv_app_target_action(a,g,SV_TARGET_CANCEL,0)==SV_OK);
    assert(sv_app_view(a).target_interaction.pending); /* Accepted init must survive cancel. */
    assert(ti_output(a,output,sizeof(output))==queued);
    assert(sv_app_step(a,32).processed==0);c018_output(a,90,0,2);
    assert(!sv_app_view(a).target_interaction.active&&sv_app_view(a).target_interaction.cancelled);
    assert(sv_app_step(a,32).processed==0&&!ti_output(a,output,sizeof(output)));
    /* A committed hostile confirmation retains success, even when output is
     * delayed; a later cancellation cannot reinterpret the admitted command. */
    c018_key(a,'*');c018_output(a,90,0,2);queued=0;
    while(sv_app_send_ping(a,g)==SV_OK){queued+=15;assert(queued<sizeof(output));}
    assert(sv_app_target_action(a,g,SV_TARGET_DIRECTION,6)==SV_OK);
    assert(!sv_app_view(a).target_interaction.pending);queued+=3;
    assert(sv_app_target_action(a,g,SV_TARGET_CONFIRM,0)==SV_OK&&sv_app_view(a).target_interaction.pending);
    assert(sv_app_target_action(a,g,SV_TARGET_CANCEL,0)==SV_STALE);
    assert(sv_app_view(a).target_interaction.pending&&!sv_app_view(a).target_interaction.cancelled);
    assert(ti_output(a,output,sizeof(output))==queued);
    assert(sv_app_step(a,32).processed==0);c018_output(a,90,5,2);
    assert(!sv_app_view(a).target_interaction.active&&!sv_app_view(a).target_interaction.cancelled);
    assert(sv_app_step(a,32).processed==0&&!ti_output(a,output,sizeof(output)));
    assert(sv_app_close(a)==SV_OK&&!sv_app_view(a).target_interaction.active);
    assert(sv_app_open(a,current)==SV_OK);
    assert(sv_app_target_action(a,g,SV_TARGET_CONFIRM,0)==SV_STALE);
    close_app(a);
    /* Exact old LOOK serializer boundary; rogue binding is exercised by the
     * scoped actual-server native run rather than another preference fixture. */
    const int boundary[]={4,4,9,3,0,0},newer[]={4,4,9,3,0,1};
    for(unsigned wide=0;wide<2;wide++){
        a=open_map(wide?newer:boundary,1,0,22);c018_key(a,'l');c018_output(a,78,0,wide?2:1);
        c018_key(a,'p');c018_output(a,78,128,wide?2:1);c018_key(a,'l');c018_output(a,78,133,wide?2:1);close_app(a);
    }
}
static void c018_pointer_selection(void)
{
    for(int look=0;look<2;++look){
        SvApp *a=open_map(current,1,0,22);uint64_t g=sv_app_view(a).generation;
        unsigned type=look?78:90;
        assert(sv_app_target_action(a,g,look?SV_TARGET_LOOK:SV_TARGET_START,0)==SV_OK);
        c018_output(a,type,0,2);
        c018_key(a,'p');c018_output(a,type,128,2);
        assert(sv_app_target_cell(a,g,4,3,false)==SV_OK);
        assert(sv_app_target_cell(a,g,5,3,false)==SV_OK); /* Coalesce motion. */
        assert(sv_app_tick_map(a,g,100)==SV_OK);
        assert(sv_app_view(a).target_interaction.manual);
        unsigned char output[128];
        assert(sv_app_tick_map(a,g,101)==SV_OK&&!ti_output(a,output,sizeof(output)));
        /* An earlier automatic description is not the manual reset reply. */
        const unsigned char automatic[]={53,30,3,'m',0};feed(a,automatic,sizeof(automatic),1);
        assert(sv_app_tick_map(a,g,101)==SV_OK&&!ti_output(a,output,sizeof(output)));
        const unsigned char initial[]={53,15,3,'[','<','d','i','r','>',']',0};feed(a,initial,sizeof(initial),1); /* cell2,2 */
        assert(sv_app_tick_map(a,g,102)==SV_OK);c018_output(a,type,131,2);
        assert(sv_app_target_cell(a,g,5,3,true)==SV_OK);
        assert(sv_app_target_cell(a,g,7,3,false)==SV_WAITING); /* Click freezes its cell. */
        assert(sv_app_tick_map(a,g,103)==SV_OK&&!ti_output(a,output,sizeof(output)));
        unsigned char reply[]={53,16,4,0};feed(a,reply,sizeof(reply),1); /* cell3,3 */
        assert(sv_app_tick_map(a,g,104)==SV_OK);
        if(look)c018_output(a,type,134,2);
        else assert(ti_output(a,output,sizeof(output))==6&&
            !memcmp(output,(unsigned char[]){90,0,134,90,0,134},6));
        ++reply[1];feed(a,reply,sizeof(reply),1);
        assert(sv_app_tick_map(a,g,105)==SV_OK);
        if(look)c018_output(a,type,134,2);
        else assert(!ti_output(a,output,sizeof(output))); /* Intermediate acknowledgment. */
        ++reply[1];feed(a,reply,sizeof(reply),1);
        assert(sv_app_tick_map(a,g,106)==SV_OK);c018_output(a,type,133,2);
        assert(sv_app_view(a).target_interaction.active==(bool)look);
        close_app(a);
    }
    /* A server-denied Look step must not confirm the previous cell. */
    SvApp *a=open_map(current,1,0,22);uint64_t g=sv_app_view(a).generation;
    c018_key(a,'l');c018_output(a,78,0,2);c018_key(a,'p');c018_output(a,78,128,2);
    const unsigned char initial[]={53,15,3,'[','<','d','i','r','>',']',0};feed(a,initial,sizeof(initial),1);
    assert(sv_app_target_cell(a,g,4,2,true)==SV_OK);
    assert(sv_app_tick_map(a,g,100)==SV_OK);c018_output(a,78,134,2);
    feed(a,initial,sizeof(initial),1);
    unsigned char output[128];assert(sv_app_tick_map(a,g,101)==SV_OK&&!ti_output(a,output,sizeof(output)));
    assert(sv_app_view(a).notice[0]);
    assert(sv_app_target_cell(a,g,3,2,true)==SV_OK);
    assert(sv_app_tick_map(a,g,102)==SV_OK);c018_output(a,78,134,2);
    assert(sv_app_target_cell(a,g,-1,-1,false)==SV_OK); /* Focus/geometry invalidation. */
    const unsigned char moved[]={53,16,3,0};feed(a,moved,sizeof(moved),1);
    assert(sv_app_tick_map(a,g,103)==SV_OK&&!ti_output(a,output,sizeof(output)));
    c018_key(a,'q');assert(!ti_output(a,output,sizeof(output)));close_app(a);
}
static void c018_pointer_pressure(void)
{
    SvApp *a=open_map(current,1,0,22);uint64_t g=sv_app_view(a).generation;
    c018_key(a,'l'); /* Retain the three-byte init while filling output. */
    unsigned char output[2048];size_t queued=3;
    while(sv_app_send_ping(a,g)==SV_OK)queued+=15;
    assert(sv_app_target_cell(a,g,2,2,true)==SV_OK);
    assert(sv_app_view(a).target_interaction.pending);
    assert(sv_app_tick_map(a,g,100)==SV_OK&&sv_app_view(a).target_interaction.pending);
    assert(ti_output(a,output,sizeof(output))==queued);
    assert(sv_app_step(a,32).processed==0);c018_output(a,78,128,2);
    assert(sv_app_tick_map(a,g,3001)==SV_OK&&!ti_output(a,output,sizeof(output)));
    const unsigned char reply[]={53,15,3,'[','<','d','i','r','>',']',0};feed(a,reply,sizeof(reply),1);
    assert(sv_app_tick_map(a,g,3002)==SV_OK);c018_output(a,78,133,2);
    close_app(a);
}
static void c018_pointer_latency(void)
{
    SvApp *a=open_map(current,1,0,22);uint64_t g=sv_app_view(a).generation;
    c018_key(a,'l');c018_output(a,78,0,2);
    (void)sv_app_target_cell(a,g,5,3,false);
    assert(sv_app_tick_map(a,g,100)==SV_OK);
    bool automatic_preserved=!sv_app_view(a).target_interaction.manual;
    close_app(a);
    a=open_map(current,1,0,22);g=sv_app_view(a).generation;
    c018_key(a,'*');c018_output(a,90,0,2);c018_key(a,'p');c018_output(a,90,128,2);
    const unsigned char initial[]={53,15,3,'[','<','d','i','r','>',']',0};feed(a,initial,sizeof(initial),1);
    assert(sv_app_target_cell(a,g,50,10,false)==SV_OK);
    SvMapIndicator marker=sv_map_indicator(sv_app_map(a),SV_MAP_TARGET);
    bool immediate=marker.visible&&marker.x==50&&marker.y==10;
    assert(sv_app_target_cell(a,g,10,3,false)==SV_OK);
    marker=sv_map_indicator(sv_app_map(a),SV_MAP_TARGET);
    bool latest=marker.visible&&marker.x==10&&marker.y==3;
    const unsigned char late[]={53,16,3,0};feed(a,late,sizeof(late),1);
    marker=sv_map_indicator(sv_app_map(a),SV_MAP_TARGET);
    assert(marker.x==10&&marker.y==3);
    assert(sv_app_view(a).target_interaction.cell_x==3); /* Server state stays separate. */
    fprintf(stderr,"C018 hover repro automatic_preserved=%d immediate=%d latest_without_reply=%d\n",automatic_preserved,immediate,latest);
    assert(automatic_preserved&&immediate&&latest);
    close_app(a);
}
static void c018_click_enters_manual(void)
{
    for(int look=0;look<2;++look){
        SvApp *a=open_map(current,1,0,22);uint64_t g=sv_app_view(a).generation;
        unsigned type=look?78:90;
        assert(sv_app_target_action(a,g,look?SV_TARGET_LOOK:SV_TARGET_START,0)==SV_OK);
        c018_output(a,type,0,2);
        assert(sv_app_target_cell(a,g,2,2,false)==SV_WAITING);
        assert(sv_app_tick_map(a,g,100)==SV_OK&&!sv_app_view(a).target_interaction.manual);
        unsigned char output[128];assert(!ti_output(a,output,sizeof(output)));
        assert(sv_app_target_cell(a,g,2,2,true)==SV_OK);
        assert(sv_app_view(a).target_interaction.manual);
        c018_output(a,type,128,2);
        assert(sv_app_view(a).target_interaction.pointer_visible);
        assert(sv_app_target_cell(a,g,5,5,false)==SV_WAITING);
        /* A delayed automatic description at the same cell cannot confirm it. */
        const unsigned char old[]={53,15,3,'o','l','d',0};feed(a,old,sizeof(old),1);
        assert(sv_app_tick_map(a,g,101)==SV_OK&&!ti_output(a,output,sizeof(output)));
        const unsigned char reset[]={53,15,3,'[','<','d','i','r','>',']',0};feed(a,reset,sizeof(reset),1);
        assert(sv_app_tick_map(a,g,102)==SV_OK);c018_output(a,type,133,2);
        assert(sv_app_view(a).target_interaction.active==(bool)look);
        close_app(a);
    }
}
static void c018_manual_bounds(void)
{
    static const int dx[10]={0,-1,0,1,-1,0,1,-1,0,1};
    static const int dy[10]={0,1,1,1,0,0,0,-1,-1,-1};
    for(int look=0;look<2;++look)for(int rows=22;rows<=44;rows+=22){
        SvApp *a=open_map(current,1,0,rows);
        uint64_t g=sv_app_view(a).generation;unsigned type=look?78:90;
        assert(sv_app_target_action(a,g,look?SV_TARGET_LOOK:SV_TARGET_START,0)==SV_OK);
        c018_output(a,type,0,2);c018_key(a,'p');c018_output(a,type,128,2);
        for(int edge=0;edge<4;++edge)for(int direction=1;direction<=9;++direction){
            int x=edge==0?0:edge==1?65:20,y=edge==2?0:edge==3?rows-1:10;
            unsigned char info[]={53,(unsigned char)(x+13),(unsigned char)(y+1),'[','<','d','i','r','>',']',0};
            feed(a,info,sizeof(info),1);
            SvResult r=sv_app_target_action(a,g,SV_TARGET_DIRECTION,direction);
            assert(r==SV_OK||r==SV_WAITING);
            bool outside=x+dx[direction]<0||x+dx[direction]>=66||y+dy[direction]<0||y+dy[direction]>=rows;
            if(outside){
                unsigned char output[128];size_t n=ti_output(a,output,sizeof(output));
                fprintf(stderr,"C018 bounds look=%d rows=%d edge=%d direction=%d outgoing=%zu\n",look,rows,edge,direction,n);
                assert(!n);
            }else c018_output(a,type,128+direction,2);
        }
        /* Repeated keys before the reply must not send multiple steps from
         * the same near-edge coordinate. The real reply enables the next key. */
        unsigned char near_edge[]={53,77,11,'[','<','d','i','r','>',']',0}; /* x64 */
        feed(a,near_edge,sizeof(near_edge),1);
        c018_key(a,'6');c018_output(a,type,134,2);
        c018_key(a,'6');c018_key(a,'6');
        unsigned char output[128];assert(!ti_output(a,output,sizeof(output)));
        ++near_edge[1];feed(a,near_edge,sizeof(near_edge),1); /* x65 */
        c018_key(a,'6');assert(!ti_output(a,output,sizeof(output)));
        c018_key(a,'4');c018_output(a,type,132,2);
        close_app(a);
    }
}
static void c018_empty_perimeter(void)
{
    for(int look=0;look<2;++look)for(int rows=22;rows<=44;rows+=22){
        SvApp *a=open_map(current,1,0,rows);uint64_t g=sv_app_view(a).generation;
        unsigned type=look?78:90;
        assert(sv_app_target_action(a,g,look?SV_TARGET_LOOK:SV_TARGET_START,0)==SV_OK);
        c018_output(a,type,0,2);c018_key(a,'p');c018_output(a,type,128,2);
        unsigned char initial[]={53,23,(unsigned char)(rows-1),'[','<','d','i','r','>',']',0}; /* x10, penultimate row */
        feed(a,initial,sizeof(initial),1);
        /* Unknown presentation is not rejected. A row arriving before the
         * next tick can invalidate the coalesced mouse goal safely. */
        assert(sv_app_target_cell(a,g,10,rows-1,false)==SV_OK);
        packet(a,row(1,false,false,rows,' ',0,0,false));
        assert(sv_app_tick_map(a,g,99)==SV_OK);
        /* The invisible level boundary is still inside the wire viewport.
         * Neither input method should send the silently rejected down step. */
        assert(sv_app_target_cell(a,g,10,rows-1,false)==SV_WAITING);
        assert(sv_app_target_cell(a,g,10,rows-1,true)==SV_WAITING);
        c018_key(a,'2');assert(sv_app_tick_map(a,g,100)==SV_OK);
        assert(sv_app_tick_map(a,g,2102)==SV_OK);
        unsigned char output[128];size_t n=ti_output(a,output,sizeof(output));
        fprintf(stderr,"C018 empty edge look=%d rows=%d outgoing=%zu notice=%s\n",look,rows,n,sv_app_view(a).notice);
        assert(!n&&!sv_app_view(a).notice[0]);
        c018_key(a,'8');c018_output(a,type,136,2); /* Moving inward remains available. */
        feed(a,initial,sizeof(initial),1);
        /* A real tile anywhere in the last row keeps that row available. */
        packet(a,cell(CHAR,24,rows,1,false,'.',1,0,0));
        c018_key(a,'2');c018_output(a,type,130,2);
        close_app(a);
    }
}
static void context_menu_look(void)
{
    SvApp *a=open_map(current,1,0,22);uint64_t g=sv_app_view(a).generation;
    SvSettingsOptions options;sv_settings_options_defaults(&options);
    assert(sv_settings_option_set(&options,"target_history",true));
    assert(sv_app_message_options(a,&options,"Fixture")==SV_OK);
    const unsigned char reset[]={53,15,3,'[','<','d','i','r','>',']',0};
    const unsigned char next[]={53,16,3,'[','<','d','i','r','>',']',0};
    const unsigned char description[]="\x35\x10\x03" "A door [<dir>, p, q]";

    assert(sv_app_look_cell(a,g,3,2)==SV_OK);
    unsigned char output[128];size_t n=ti_output(a,output,sizeof(output));
    assert(n==6&&!memcmp(output,(unsigned char[]){78,0,0,78,0,128},n));
    feed(a,reset,sizeof(reset),1);
    assert(sv_app_tick_map(a,g,100)==SV_OK);c018_output(a,78,134,2);
    feed(a,next,sizeof(next),1);
    assert(sv_app_tick_map(a,g,101)==SV_OK);c018_output(a,78,133,2);
    assert(sv_app_view(a).target_interaction.active);
    feed(a,next,sizeof(next),1); /* A cursor prompt is not a description. */
    assert(sv_app_view(a).target_interaction.active);
    feed(a,description,sizeof(description),1);
    SvAppView view=sv_app_view(a);
    assert(view.context==SV_CONTEXT_GAME&&!view.target_interaction.active);
    assert(view.message_topline_visible&&!strcmp((const char *)view.message_topline.bytes,"A door"));
    assert(!ti_output(a,output,sizeof(output)));

    assert(sv_app_look_cell(a,g,3,2)==SV_OK);
    assert(ti_output(a,output,sizeof(output))==6);
    feed(a,reset,sizeof(reset),1);
    assert(sv_app_tick_map(a,g,200)==SV_OK);c018_output(a,78,134,2);
    feed(a,reset,sizeof(reset),1); /* The server refused the step. */
    assert(sv_app_tick_map(a,g,201)==SV_OK&&!ti_output(a,output,sizeof(output)));
    view=sv_app_view(a);
    assert(view.context==SV_CONTEXT_GAME&&!view.target_interaction.active&&!view.notice[0]);
    assert(view.message_topline_visible&&!strcmp((const char *)view.message_topline.bytes,"Cannot select that cell."));

    assert(sv_app_look_cell(a,g,2,2)==SV_OK);
    assert(ti_output(a,output,sizeof(output))==6);
    feed(a,reset,sizeof(reset),1);
    assert(sv_app_tick_map(a,g,300)==SV_OK);c018_output(a,78,133,2);
    assert(sv_app_tick_map(a,g,301)==SV_OK&&sv_app_view(a).target_interaction.active);
    assert(sv_app_tick_map(a,g,2301)==SV_OK&&!ti_output(a,output,sizeof(output)));
    view=sv_app_view(a);
    assert(view.context==SV_CONTEXT_GAME&&!view.notice[0]);
    assert(view.message_topline_visible&&!strcmp((const char *)view.message_topline.bytes,"Look response timed out."));
    close_app(a);
}
static void context_menu_look_distance_and_edge(void)
{
    const unsigned char reset[]={53,15,3,'[','<','d','i','r','>',']',0};
    SvApp *a=open_map(current,1,0,22);uint64_t g=sv_app_view(a).generation;
    unsigned char output[128];
    assert(sv_app_look_cell(a,g,20,2)==SV_OK);
    assert(ti_output(a,output,sizeof(output))==6);
    feed(a,reset,sizeof(reset),1);
    assert(sv_app_tick_map(a,g,100)==SV_OK);
    size_t distance_bytes=ti_output(a,output,sizeof(output));
    for(size_t i=0;i<distance_bytes;i+=3)
        assert(!memcmp(output+i,(unsigned char[]){78,0,134},3));
    assert(distance_bytes==18*3);
    Packet replies={0};
    for(unsigned x=16;x<33;++x){
        byte(&replies,53);byte(&replies,x);
        for(size_t i=2;i<sizeof(reset);++i)byte(&replies,reset[i]);
    }
    feed(a,replies.bytes,replies.size,17);
    assert(sv_app_tick_map(a,g,101)==SV_OK&&!ti_output(a,output,sizeof(output)));
    unsigned char reached[sizeof(reset)];memcpy(reached,reset,sizeof(reached));reached[1]=33;
    feed(a,reached,sizeof(reached),1);
    assert(sv_app_tick_map(a,g,102)==SV_OK);c018_output(a,78,133,2);
    close_app(a);

    a=open_map(current,1,0,44);g=sv_app_view(a).generation;
    packet(a,row(1,false,false,44,'#',5,0,false));
    assert(sv_app_look_cell(a,g,2,43)==SV_OK);
    assert(ti_output(a,output,sizeof(output))==6);
    unsigned char edge[sizeof(reset)];memcpy(edge,reset,sizeof(edge));edge[2]=43;
    feed(a,edge,sizeof(edge),1);
    assert(sv_app_tick_map(a,g,100)==SV_OK);
    size_t edge_bytes=ti_output(a,output,sizeof(output));
    assert(edge_bytes==18&&!memcmp(output,(unsigned char[]){78,0,130,166,0},5));
    /* A drawn outer wall can be silently refused by do_cmd_look. */
    output[4]=1;
    feed(a,output+3,15,1);
    assert(sv_app_tick_map(a,g,101)==SV_OK&&!ti_output(a,output,sizeof(output)));
    SvAppView view=sv_app_view(a);
    assert(view.context==SV_CONTEXT_GAME&&!view.notice[0]);
    assert(view.message_topline_visible&&!strcmp((const char *)view.message_topline.bytes,"Cannot inspect that cell."));
    close_app(a);
}
static void sv_test_target(void){context_menu_look();context_menu_look_distance_and_edge();c018_empty_perimeter();c018_manual_bounds();c018_click_enters_manual();c018_pointer_latency();c018_info_ingress();c018_actions_and_lifecycle();c018_pointer_selection();c018_pointer_pressure();}
