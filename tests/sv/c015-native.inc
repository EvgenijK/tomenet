/* C015's bounded visual sequence reuses the actual login/application host.
 * The peer supplies explicit wire fixtures; it does not decode or render, and
 * the frame observer only queues SDL gestures and records production views. */
/* Test-thread coordination only: emit a real palette packet after the actual
 * native selector has been captured, without new gameplay commands or timing
 * assumptions about renderer/capture speed. */
static SDL_AtomicInt c015_selector_palette_ready;
static unsigned c015_map_rows(void)
{return getenv("SV_C015_SMALL")&&!getenv("SV_C015_SMALL_BIG")?22u:44u;}
#ifdef SV_C011_TEST_WRAPPERS
static bool c015_drawn_blink;
static void c015_key(SDL_Keycode key)
{
    SDL_Event event={.type=SDL_EVENT_KEY_DOWN};event.key.key=key;
    event.key.scancode=SDL_GetScancodeFromKey(key,NULL);assert(SDL_PushEvent(&event));
}
static void c015_repeat(SDL_Keycode key)
{
    SDL_Event event={.type=SDL_EVENT_KEY_DOWN};event.key.key=key;
    event.key.scancode=SDL_GetScancodeFromKey(key,NULL);event.key.repeat=true;
    assert(SDL_PushEvent(&event));
}
static void c015_numlock_direction(bool repeat)
{
    SDL_Event event={.type=SDL_EVENT_KEY_DOWN};event.key.key=SDLK_6;
    event.key.scancode=SDL_SCANCODE_KP_6;event.key.mod=SDL_KMOD_NUM;
    event.key.repeat=repeat;assert(SDL_PushEvent(&event));
}
static void c015_hover(const SvOverviewLayout *layout,int x,int y)
{
    SDL_Event event={.type=SDL_EVENT_MOUSE_MOTION};
    float density=SDL_GetWindowPixelDensity(SDL_GetKeyboardFocus());
    event.motion.x=(layout->cells.x+(x+.5f)*layout->cell_width)/density;
    event.motion.y=(layout->cells.y+(y+.5f)*layout->cell_height)/density;
    assert(SDL_PushEvent(&event));
}
static void c015_click(SDL_FRect rect)
{
    SDL_Event event={.type=SDL_EVENT_MOUSE_BUTTON_DOWN};
    event.button.button=SDL_BUTTON_LEFT;event.button.x=rect.x+rect.w/2;
    event.button.y=rect.y+rect.h/2;assert(SDL_PushEvent(&event));
}
static void c015_frame_capture(const char *name,SvAppView view)
{
    static FILE *trace;
    if(!trace) {
        char path[4096];assert(snprintf(path,sizeof(path),"%s/native-frames.log",getenv("SV_C011_CAPTURE_DIR"))<(int)sizeof(path));
        trace=fopen(path,"w");assert(trace);
    }
    const SvOverviewView *map=sv_overview_view(sv_app_overview(c015_native_app));
    fprintf(trace,"capture=%s stage=%u generation=%llu overview=%d locate=%d selecting=%d pending=%d mode=%u ready=%d receiving=%d rows=%u/%u marker=%d,%d selection=%d,%d sector=%d,%d revision=%llu\n",
        name,c015_native_stage,(unsigned long long)view.generation,
        view.map_interaction.overview,view.map_interaction.locate,view.map_interaction.selecting,
        view.map_interaction.pending,view.map_interaction.mode,map->ready,map->receiving,
        map->received_rows,map->rows,map->marker.x,map->marker.y,
        view.map_interaction.selection_x,view.map_interaction.selection_y,
        view.map_interaction.world_x,view.map_interaction.world_y,(unsigned long long)map->revision);
    SvMapEffects *effects=sv_app_map_effects(c015_native_app);
    SvMapColour white=sv_map_effects_colour(effects,1,0,0,SV_EFFECT_AUXILIARY);
    SvMapColour original=sv_map_effects_colour(effects,map->marker.attribute,map->marker.x,map->marker.y,SV_EFFECT_AUXILIARY);
    fprintf(trace,"palette white=%02x%02x%02x markerAttr=%u markerGlyph=%u markerColour=%02x%02x%02x player=%d,%d depthKnown=%d rowsNegotiated=%u smallConfigInjected=%d blinkPhase=%d\n",
        white.r,white.g,white.b,map->marker.attribute,map->marker.glyph,original.r,original.g,original.b,
        view.hud.depth.x,view.hud.depth.y,sv_hud_has(&view.hud,SV_HUD_DEPTH),c015_map_rows()+2,
        getenv("SV_C015_SMALL_BIG")!=NULL,c015_drawn_blink);
    if(c015_graphics_compat() && c015_graphics_prepared) {
        const SvPreparationResources *resources=sv_session_preparation_resources(c015_graphics_prepared);
        SvGraphics *graphics=sv_session_preparation_graphics(c015_graphics_prepared);
        const SvMapCell *tile=sv_map_cell(sv_app_map(c015_native_app),2,0);
        fprintf(trace,"graphics peer=4.9.2.0 requested=%d effective=%d actualOwnerMode=%d resourceGeneration=%llu mainTile=%u rejected=%d notice=%s\n",
            resources->requested_graphics,resources->effective_graphics,sv_graphics_mode(graphics),
            (unsigned long long)sv_graphics_generation(graphics),tile?tile->foreground.glyph:0,
            c015_graphics_rejected,view.notice);
    }
    fflush(trace);capture_pending=name;
}
static void c015_hover_capture(const char *name,SvAppView view,
    const SvOverviewLayout *layout,int x,int y)
{
    c015_frame_capture(name,view);
    char path[4096];assert(snprintf(path,sizeof(path),"%s/%s.json",getenv("SV_C011_CAPTURE_DIR"),name)<(int)sizeof(path));
    FILE *file=fopen(path,"w");assert(file);
    fprintf(file,"{\"cell\":[%g,%g,%g,%g],\"status\":[%g,%g,%g,%g]}\n",
        layout->cells.x+x*layout->cell_width,layout->cells.y+y*layout->cell_height,
        layout->cell_width,layout->cell_height,layout->window.x,
        layout->body.y+layout->body.h,layout->window.w,34*layout->scale);
    assert(!fclose(file));
}
static void c015_overview_digest(unsigned char digest[16])
{
    const SvOverview *overview=sv_app_overview(c015_native_app);
    const SvOverviewView *view=sv_overview_view(overview);MD5_CTX hash;MD5Init(&hash);
    for(unsigned y=0;y<view->rows;++y)for(unsigned x=0;x<SV_OVERVIEW_COLUMNS;++x) {
        const SvMapCell *cell=sv_overview_cell(overview,(int)x,(int)y);assert(cell);
        uint32_t values[]={cell->background_rgb,cell->terrain.glyph,cell->terrain.attribute,
            cell->foreground.glyph,cell->foreground.attribute,cell->terrain.present,cell->foreground.present};
        MD5Update(&hash,(const unsigned char *)values,sizeof(values));
    }
    MD5Final(digest,&hash);
}
static void c015_reject_graphics(SvAppView before)
{
    assert(c015_graphics_flow && c015_graphics_prepared && before.map_interaction.selecting);
    SvLogin *login=c015_graphics_flow->attempt.login;
    const SvPreparationResources *resources=sv_session_preparation_resources(c015_graphics_prepared);
    SvGraphics *graphics=sv_session_preparation_graphics(c015_graphics_prepared);
    uint64_t resource_generation=sv_graphics_generation(graphics);
    SvStartupPrefixConfig prefix=sv_login_startup_prefix_config(login);
    SvOutput queued=sv_login_take_output(login,NULL,0);
    SvOutput app_queued=sv_app_take_output(c015_native_app,before.generation,NULL,0);
    SvOverviewView overview=*sv_overview_view(sv_app_overview(c015_native_app));
    uint64_t map_revision=sv_map_revision(sv_app_map(c015_native_app));
    SDL_Window *focus=SDL_GetKeyboardFocus();unsigned char digest[16],after_digest[16];
    c015_overview_digest(digest);
    assert(sv_login_update_rendering(login,&resources->map_font.definitions,2,
        resources->effective_tiles,resources->map_font.effective)==SV_UNSUPPORTED);
    SvOutput after_queued=sv_login_take_output(login,NULL,0);
    SvOutput after_app=sv_app_take_output(c015_native_app,before.generation,NULL,0);
    SvStartupPrefixConfig after_prefix=sv_login_startup_prefix_config(login);
    SvAppView after=sv_app_view(c015_native_app);
    assert(queued.result==after_queued.result && queued.size==after_queued.size &&
        app_queued.result==after_app.result && app_queued.size==after_app.size);
    assert(prefix.graphics==1 && after_prefix.graphics==1 &&
        prefix.char_transfer_bytes==after_prefix.char_transfer_bytes);
    assert(after.generation==before.generation && after.context==before.context &&
        !memcmp(&before.map_interaction,&after.map_interaction,sizeof(before.map_interaction)) &&
        !strcmp(before.notice,after.notice));
    const SvOverviewView *after_overview=sv_overview_view(sv_app_overview(c015_native_app));
    assert(after_overview->revision==overview.revision && after_overview->rows==overview.rows &&
        after_overview->received_rows==overview.received_rows && after_overview->ready==overview.ready);
    assert(sv_map_revision(sv_app_map(c015_native_app))==map_revision && SDL_GetKeyboardFocus()==focus);
    c015_overview_digest(after_digest);assert(!memcmp(digest,after_digest,sizeof(digest)));
    assert(sv_session_preparation_graphics(c015_graphics_prepared)==graphics &&
        sv_graphics_generation(graphics)==resource_generation && sv_graphics_mode(graphics)==1);
    c015_graphics_rejected=true;
    fprintf(stderr,"C015 current-world live graphics2 rejected: generation/epoch/selection/rows/digest/focus/resources/prefix/output unchanged; no product editor/reject notice simulated\n");
}
static void c015_native_frame(void *context,SvAppView view)
{
    if(!c015_native_app||!view.identity.available)return;
    const SvOverviewView *map=sv_overview_view(sv_app_overview(c015_native_app));
    const SvOverviewLayout *layout=sv_native_map_overview_layout(context);
    SvMapInteractionView interaction=view.map_interaction;
    c015_drawn_blink=layout->marker_blink;
    if(interaction.overview&&map->ready){
        SvOverviewInformation info=sv_overview_information(map,&view.hud);
        assert(layout->cells.y+layout->cells.h<=layout->key.y+.1f);
        assert(layout->key.y+layout->key.h<=layout->body.y+layout->body.h+.1f);
        if(info.current_sector_available)assert(layout->current_sector.h>0);
        if(info.full_key)assert(layout->key.h>26*layout->scale);
    }
    static uint64_t replied_request,acknowledged_pause,rapid_revision;
    static bool rapid_local_sent,pan_started,center_started,keyboard_local_started;
    static uint64_t pan_revision,keyboard_local_revision;
    static unsigned custom_phases,runtime_phases;
    static bool locate_original;
    static uint64_t invalid_discard;
    static int input_selection_x;
    static bool selector_palette_before;
    static unsigned hover_phase,bounds_phase;
    static SvMapInteractionView selector_before;
    if(view.request.pending) {
        if(replied_request!=(uint64_t)view.request.id) {
            replied_request=(uint64_t)view.request.id;c015_frame_capture(view.request.id==889?"overview-request-big-ready":"overview-request",view);
            push_text("r");
        }
        return;
    }
    if(view.paused) {
        if(acknowledged_pause!=view.pause_sequence) {
            acknowledged_pause=view.pause_sequence;c015_frame_capture("overview-pause",view);
            push_text(" ");
        }
        return;
    }
    switch(c015_native_stage) {
    case 0:
        if(c015_graphics_compat()) {
            const SvMapCell *tile=sv_map_cell(sv_app_map(c015_native_app),2,0);
            if(!c015_graphics_flow || !tile || tile->foreground.glyph!=306)break;
        }
        c015_frame_capture("game-initial",view);push_text("M");++c015_native_stage;break;
    case 1:
        if(interaction.overview&&!map->ready){c015_frame_capture("local-loading",view);++c015_native_stage;}break;
    case 2:
        if(interaction.overview&&map->ready&&!interaction.pending) {
            if(!keyboard_local_started){c015_frame_capture("local-ready",view);keyboard_local_started=true;
                keyboard_local_revision=map->revision;c015_key(SDLK_TAB);c015_key(SDLK_RETURN);break;}
            if(map->revision==keyboard_local_revision)break;
            c015_frame_capture("local-keyboard",view);c015_key(SDLK_TAB);c015_key(SDLK_TAB);c015_key(SDLK_RETURN);++c015_native_stage;
        }break;
    case 3:
        if(interaction.overview&&interaction.mode==1&&map->ready&&!interaction.pending) {
            if(getenv("SV_C015_INPUT_PARITY"))
                assert(!SDL_TextInputActive(SDL_GetKeyboardFocus()));
            if(getenv("SV_C015_HOVER")&&!pan_started&&hover_phase<3) {
                if(hover_phase==0)c015_hover(layout,map->marker.x,map->marker.y);
                else if(hover_phase==1) {
                    c015_frame_capture("world-hover-player",view);
                    c015_hover(layout,map->marker.x+1,map->marker.y-1);
                }else c015_frame_capture("world-hover-neighbour",view);
                ++hover_phase;break;
            }
            if(getenv("SV_C015_HOVER_BOUNDS")&&!pan_started) {
                const int xs[]={2,7,72,77,40,40,8,71,10};
                const int ys[]={23,23,23,23,0,(int)map->rows-1,1,(int)map->rows-2,10};
                const char *names[]={"hover-outside-left","hover-border-left","hover-border-right",
                    "hover-outside-right","hover-border-top","hover-border-bottom",
                    "hover-first-sector","hover-last-sector","hover-unknown-sector"};
                if(bounds_phase<2*SDL_arraysize(xs)) {
                    unsigned index=bounds_phase/2;
                    if(!(bounds_phase%2))c015_hover(layout,xs[index],ys[index]);
                    else c015_hover_capture(names[index],view,layout,xs[index],ys[index]);
                    ++bounds_phase;break;
                }
            }
            if(!pan_started) {c015_frame_capture("world-before-pan",view);pan_started=true;pan_revision=map->revision;
                if(getenv("SV_C015_INPUT_PARITY"))c015_key(SDLK_UP);else push_text("8");break;}
            if(map->revision==pan_revision)break;
            if(getenv("SV_C015_HOVER")&&!center_started&&hover_phase<5) {
                if(hover_phase==3)c015_hover(layout,map->marker.x+1,map->marker.y-1);
                else c015_frame_capture("world-hover-panned",view);
                ++hover_phase;break;
            }
            if(!center_started) {c015_frame_capture("world-panned",view);center_started=true;pan_revision=map->revision;push_text("r");break;}
            if(getenv("SV_C015_PARITY")) {
                SvMapColour white=sv_map_effects_colour(sv_app_map_effects(c015_native_app),1,0,0,SV_EFFECT_AUXILIARY);
                bool custom=white.r==0x80&&white.g==0xc0&&white.b==0xe0;
                bool changed=white.r==0xe0&&white.g==0xa0&&white.b==0xc0;
                unsigned bit=layout->marker_blink?1:2;
                if(custom&&!(custom_phases&bit)){
                    c015_frame_capture(layout->marker_blink?"marker-custom-white":"marker-custom-original",view);
                    custom_phases|=bit;break;
                }
                if(custom_phases!=3)break;
                if(changed&&!(runtime_phases&bit)){
                    c015_frame_capture(layout->marker_blink?"marker-runtime-white":"marker-runtime-original",view);
                    runtime_phases|=bit;break;
                }
                if(runtime_phases!=3)break;
            }
            c015_frame_capture("world-ready",view);
            if(getenv("SV_C015_INPUT_PARITY"))c015_key(SDLK_S);else push_text("s");++c015_native_stage;
        }break;
    case 4:
        if(interaction.selecting) {
            c015_frame_capture("world-selector",view);
            SDL_FRect cell={layout->cells.x+60.f*layout->cells.w/80.f,
                layout->cells.y+10.f*layout->cells.h/(float)layout->rows,
                layout->cells.w/80.f,layout->cells.h/(float)layout->rows};
            c015_click(cell);++c015_native_stage;
        }break;
    case 5:
        if(interaction.selecting&&interaction.selection_x==60&&interaction.selection_y==10) {
            if(getenv("SV_C015_PARITY")) {
                if(!selector_palette_before) {
                    selector_before=interaction;selector_palette_before=true;
                    c015_frame_capture("world-selected-before-palette",view);
                    SDL_SetAtomicInt(&c015_selector_palette_ready,1);break;
                }
                SvMapColour white=sv_map_effects_colour(sv_app_map_effects(c015_native_app),1,0,0,SV_EFFECT_AUXILIARY);
                if(white.r!=0x90||white.g!=0xb8||white.b!=0xf0)break;
                assert(interaction.generation==selector_before.generation&&interaction.epoch==selector_before.epoch&&
                    interaction.world_x==selector_before.world_x&&interaction.world_y==selector_before.world_y&&
                    interaction.offset_x==selector_before.offset_x&&interaction.offset_y==selector_before.offset_y&&
                    interaction.distance==selector_before.distance&&interaction.distance_attribute==selector_before.distance_attribute);
            }
            c015_frame_capture("world-selected",view);
            if(c015_graphics_compat()) {
                c015_frame_capture("graphics-before-reject",view);
                c015_reject_graphics(view);c015_native_stage=86;break;
            }
            if(getenv("SV_C015_INPUT_PARITY")) {
                input_selection_x=interaction.selection_x;
                c015_key(SDLK_RIGHT);c015_repeat(SDLK_RIGHT);
                c015_numlock_direction(false);c015_numlock_direction(true);
                c015_repeat(SDLK_S);push_text("s");
                c015_key(SDLK_6);push_text("6");
                c015_repeat(SDLK_TAB);c015_repeat(SDLK_RETURN);
                c015_native_stage=85;
            }else {c015_key(SDLK_ESCAPE);++c015_native_stage;}
        }break;
    case 86:
        assert(c015_graphics_rejected && interaction.selecting && interaction.selection_x==60 && interaction.selection_y==10);
        c015_frame_capture("graphics-after-reject",view);
        c015_key(SDLK_ESCAPE);c015_native_stage=6;break;
    case 6:
        if(interaction.overview&&!interaction.selecting) {
            c015_frame_capture("world-cancelled",view);
            if(getenv("SV_C015_INPUT_PARITY")) {
                SDL_Event event={.type=SDL_EVENT_KEY_DOWN};event.key.key=SDLK_M;
                event.key.scancode=SDL_SCANCODE_M;event.key.mod=SDL_KMOD_SHIFT;
                assert(SDL_PushEvent(&event));
            }else c015_key(SDLK_ESCAPE);
            ++c015_native_stage;
        }break;
    case 7:
        if(!interaction.overview) {
            if(getenv("SV_C015_INPUT_PARITY"))
                assert(SDL_TextInputActive(SDL_GetKeyboardFocus()));
            c015_frame_capture("overview-closed",view);
            if(getenv("SV_C015_INPUT_PARITY"))push_text("\\");
            push_text("L");++c015_native_stage;
        }break;
    case 8:
        if(interaction.locate&&strstr(interaction.status,"North")) {
            if(getenv("SV_C015_INPUT_PARITY"))
                assert(!SDL_TextInputActive(SDL_GetKeyboardFocus()));
            if(getenv("SV_C015_PARITY")){
                if(!locate_original){c015_frame_capture("locate-entry",view);locate_original=true;break;}
                SvMapColour white=sv_map_effects_colour(sv_app_map_effects(c015_native_app),1,0,0,SV_EFFECT_MESSAGE);
                if(white.r!=0x88||white.g!=0xdd||white.b!=0xcc)break;
                c015_frame_capture("locate-runtime-colours",view);
            }else c015_frame_capture("locate-entry",view);
            if(getenv("SV_C015_INPUT_PARITY")) {
                c015_key(SDLK_RIGHT);c015_repeat(SDLK_RIGHT);
                c015_repeat(SDLK_KP_6);push_text("6");
                c015_repeat(SDLK_ESCAPE);
            }else push_text("6");
            ++c015_native_stage;
        }break;
    case 9:
        if(interaction.locate&&strstr(interaction.status,"East")) {
            c015_frame_capture("locate-panel",view);push_text(" ");
            c015_native_stage=getenv("SV_C015_INPUT_PARITY")?80:c015_native_stage+1;
        }break;
    case 80:
        if(!interaction.locate) {
            c015_frame_capture("input-bypass-locate-closed",view);
            push_text("^");push_event(SDL_EVENT_WINDOW_FOCUS_LOST,0);
            push_event(SDL_EVENT_WINDOW_FOCUS_GAINED,0);push_text("W");
            c015_native_stage=81;
        }break;
    case 81:
        assert(!interaction.locate);
        c015_frame_capture("input-prefix-focus-cancelled",view);
        push_text("^");push_text("W");c015_native_stage=82;break;
    case 82:
        if(interaction.locate&&strstr(interaction.status,"North")) {
            c015_frame_capture("input-control-locate-entry",view);
            invalid_discard=interaction.input_discard_sequence;
            push_text("!");c015_key(SDLK_LEFT);c015_native_stage=83;
        }break;
    case 83:
        if(interaction.input_discard_sequence==invalid_discard+1) {
            assert(interaction.locate);
            c015_frame_capture("input-invalid-tail-discarded",view);
            c015_key(SDLK_RIGHT);c015_native_stage=84;
        }break;
    case 84:
        if(interaction.locate&&strstr(interaction.status,"East")) {
            c015_frame_capture("input-fresh-locate-direction",view);
            push_text(" ");c015_native_stage=10;
        }break;
    case 85:
        if(interaction.selecting&&interaction.selection_x==input_selection_x+5) {
            c015_frame_capture("input-selector-repeat-no-double",view);
            c015_key(SDLK_ESCAPE);c015_native_stage=6;
        }break;
    case 10:
        if(!interaction.locate) {
            c015_frame_capture("locate-closed-no-ack",view);push_text("M");++c015_native_stage;
        }break;
    case 11:
        if(interaction.overview&&map->receiving&&!map->ready) {
            c015_frame_capture("close-inflight",view);push_text("M");++c015_native_stage;
        }break;
    case 12:
        if(!interaction.overview) {
            c015_frame_capture("drain-closed",view);push_text("M");++c015_native_stage;
        }break;
    case 13:
        if(interaction.overview&&map->ready&&!interaction.pending) {
            c015_frame_capture("reopened-local",view);rapid_revision=map->revision;
            c015_click(layout->world);++c015_native_stage;
        }break;
    case 14:
        if(interaction.overview&&interaction.mode==1&&map->receiving&&!rapid_local_sent) {
            c015_frame_capture("rapid-switch-pending",view);c015_click(layout->local);rapid_local_sent=true;
        }else if(interaction.overview&&map->ready&&!interaction.pending&&interaction.mode==0&&map->revision>rapid_revision&&rapid_local_sent) {
            c015_frame_capture("rapid-switch-final",view);
            SDL_Window *window=SDL_GetKeyboardFocus();assert(window);
            int w,h;assert(SDL_GetWindowSize(window,&w,&h));assert(SDL_SetWindowSize(window,w+24,h+24));
            push_event(SDL_EVENT_WINDOW_FOCUS_LOST,0);
            push_event(SDL_EVENT_WINDOW_FOCUS_GAINED,0);++c015_native_stage;
        }break;
    case 15:
        c015_frame_capture("focus-resize",view);
        assert(SDL_SetWindowSize(SDL_GetKeyboardFocus(),getenv("SV_C015_SMALL")?1024:1932,getenv("SV_C015_SMALL")?768:1208));
        c015_key(SDLK_ESCAPE);++c015_native_stage;break;
    case 16:
        if(!interaction.overview) {c015_frame_capture("final-closed",view);push_text("M");++c015_native_stage;}break;
    case 17:
        if(interaction.overview&&map->receiving){c015_frame_capture("disconnect-inflight",view);++c015_native_stage;}break;
    default:break;
    }
}
#endif
static void c015_wire_cell(Peer *peer,unsigned char **at,uint32_t glyph,unsigned char attr)
{
    unsigned width=peer->glyph_width?peer->glyph_width:1;
    for(unsigned i=width;i>0;--i)*(*at)++=(unsigned char)(glyph>>(8*(i-1)));
    *(*at)++=attr;
}
static void c015_send_map(Peer *peer,int socket,bool world,unsigned serial)
{
    unsigned height=world?c015_map_rows()+2:24;
    unsigned char packet[963],*at=packet;
    *at++=PKT_MINI_MAP_POS;put16(&at,40);put16(&at,(uint16_t)(world?height/2+(serial==3?9:0):12));
    put16(&at,serial==3?(uint16_t)-9:0);*at++=getenv("SV_C015_PARITY")?5:1;put32(&at,getenv("SV_C015_PARITY")?'*':'.');file_send(peer,socket,packet,(size_t)(at-packet));
    SDL_Delay(serial==5?420:180);
    for(unsigned y=0;y<height;++y) {
        at=packet;*at++=PKT_MINI_MAP;put16(&at,(uint16_t)y);
        for(unsigned x=0;x<80;++x) {
            unsigned char glyph=' ',attr=1;
            unsigned left=world?7:6,right=world?72:73;
            if(x>=left&&x<=right) {
                if(y==0||y+1==height)glyph=x==left||x==right?'+':'-';
                else if(x==left||x==right)glyph='|';
                else if(world){glyph=(x+y)%9==0?'^':(x+2*y)%7==0?'*':'.';attr=glyph=='^'?8:glyph=='*'?5:13;}
                else{glyph=(y%6==0||x%13==0)?'#':'.';attr=glyph=='#'?9:2;}
            }
            if(getenv("SV_C015_PARITY")&&world&&x==40&&y==height/2){glyph='*';attr=5;}
            /* Unknown terrain is a real sector, unlike padding or the frame. */
            if(getenv("SV_C015_HOVER_BOUNDS")&&world&&x==10&&y==10){glyph=' ';attr=0;}
            c015_wire_cell(peer,&at,glyph,attr);
        }
        if(y==3){file_send(peer,socket,packet,5);SDL_Delay(10);file_send(peer,socket,packet+5,(size_t)(at-packet)-5);}
        else file_send(peer,socket,packet,(size_t)(at-packet));
    }
    if(world){at=packet;*at++=PKT_MINI_MAP;put16(&at,UINT16_MAX);file_send(peer,socket,packet,3);}
}
static void c015_peer_stream(Peer *peer,int socket,unsigned char *packet,unsigned char *at)
{
    *at++=PKT_CHAR_INFO;put16(&at,0);put16(&at,0);put16(&at,0);put16(&at,1);
    if(c015_graphics_compat())put16(&at,0x101);else put32(&at,0x101);
    put16(&at,3);memcpy(at,"Accepted",9);at+=9;
    *at++=PKT_DEPTH;put16(&at,32);put16(&at,32);put16(&at,1);
    *at++=1;*at++=1;*at++=1;memcpy(at,"Bree",5);at+=5;*at++=0;*at++=0;
    file_send(peer,socket,packet,(size_t)(at-packet));
    for(unsigned y=1;y<=c015_map_rows();++y) {
        at=packet;*at++=PKT_LINE_INFO;put16(&at,(uint16_t)y);
        for(unsigned x=0;x<80;++x) {
            uint32_t glyph=x<13||x>=79?0:(x%11==0||y%7==0)?'#':'.';
            if(c015_graphics_compat() && x>=15 && x<=17 && y<=3)glyph=306;
            c015_wire_cell(peer,&at,glyph,x%11==0?9:1);
        }
        file_send(peer,socket,packet,(size_t)(at-packet));
    }
    unsigned maps=0,locates=0;unsigned char bytes[512];ssize_t count;
    while((count=recv(socket,bytes,1,0))>0) {
        if(bytes[0]==PKT_KEEPALIVE||bytes[0]==PKT_QUIT)continue;
        if(bytes[0]==PKT_MAP) {
            assert(exact(socket,bytes+1,1));wire_log(peer,"C015 MAP",bytes,2);
            const unsigned modes[]={0,0,1,9,1,0,0,1,0,0};assert(maps<SDL_arraysize(modes)&&bytes[1]==modes[maps]);
            if(maps==2) {
                unsigned char request[]={PKT_REQUEST_KEY,0,0,3,120,'C','o','n','t','i','n','u','e','?',0};
                file_send(peer,socket,request,sizeof(request));
            }
            if(maps==9) {
                SDL_Delay(240);static const unsigned char ended[]={PKT_QUIT,'C','0','1','5',' ','p','e','e','r',' ','s','e','s','s','i','o','n',' ','e','n','d','e','d',0};
                file_send(peer,socket,ended,sizeof(ended));
            }else c015_send_map(peer,socket,(bytes[1]&1)!=0,maps);
            if(maps==4&&getenv("SV_C015_PARITY")){
                /* Real palette packets arrive after ready, without a new MAP,
                 * marker, selector action or status message. */
                SDL_Delay(1100);
                unsigned char palette[]={PKT_PALETTE,1,0xe0,0xa0,0xc0,
                    PKT_PALETTE,5,0x30,0xd0,0xb0,PKT_PALETTE,3,0xf0,0x98,0x48};
                file_send(peer,socket,palette,sizeof(palette));
                unsigned char request[]={PKT_REQUEST_KEY,0,0,3,121,'C','o','n','t','i','n','u','e','?',0};
                file_send(peer,socket,request,sizeof(request));
            }
            ++maps;
        } else if(bytes[0]==PKT_LOCATE) {
            assert(exact(socket,bytes+1,1));wire_log(peer,"C015 LOCATE",bytes,2);
            const unsigned directions[]={5,6,0},input_directions[]={5,6,6,6,0,5,6,0};
            const unsigned *expected=getenv("SV_C015_INPUT_PARITY")?input_directions:directions;
            unsigned expected_count=getenv("SV_C015_INPUT_PARITY")?SDL_arraysize(input_directions):SDL_arraysize(directions);
            assert(locates<expected_count&&bytes[1]==expected[locates]);
            if(bytes[1]) {
                at=packet;*at++=PKT_MESSAGE;
                const char *status=getenv("SV_C015_PARITY")?(bytes[1]==5?"North \377ypanel":"East \377ypanel"):
                    bytes[1]==5?"North panel":"East panel";
                memcpy(at,status,strlen(status)+1);at+=strlen(status)+1;
                if(bytes[1]==6)c013_map_character(peer,&at,'B');
                file_send(peer,socket,packet,(size_t)(at-packet));
                if(bytes[1]==5&&getenv("SV_C015_PARITY")){
                    SDL_Delay(500);
                    unsigned char palette[]={PKT_PALETTE,1,0x88,0xdd,0xcc,PKT_PALETTE,11,0xee,0x99,0x55};
                    file_send(peer,socket,palette,sizeof(palette));
                }
            }
            /* LOCATE0 intentionally has no reply: this panel may already be current. */
            ++locates;
        } else if(bytes[0]==PKT_REQUEST_KEY) {
            assert(exact(socket,bytes+1,5)&&bytes[5]=='r');wire_log(peer,"C015 request reply",bytes,6);
            if(getenv("SV_C015_PARITY")&&!bytes[1]&&!bytes[2]&&bytes[3]==3&&bytes[4]==121) {
                Uint64 deadline=SDL_GetTicks()+10000;
                while(!SDL_GetAtomicInt(&c015_selector_palette_ready)&&SDL_GetTicks()<deadline)SDL_Delay(1);
                assert(SDL_GetAtomicInt(&c015_selector_palette_ready));
                const unsigned char palette[]={PKT_PALETTE,1,0x90,0xb8,0xf0,PKT_PALETTE,3,0x70,0xde,0x90};
                file_send(peer,socket,palette,sizeof(palette));
            }
        } else {
            assert(bytes[0]==PKT_AUDIO||bytes[0]==PKT_FONT);
            size_t used=bytes[0]==PKT_AUDIO?5:3;assert(exact(socket,bytes+1,used-1));
            unsigned fields=bytes[0]==PKT_AUDIO?(c015_graphics_compat()?0:4):2;
            for(unsigned i=0;i<fields;++i){assert(field(socket,(char *)bytes+used,sizeof(bytes)-used));used+=strlen((char *)bytes+used)+1;}
            wire_log(peer,"C015 report",bytes,used);
        }
    }
    assert(count==0&&maps==10&&locates==(getenv("SV_C015_INPUT_PARITY")?8u:3u));peer->closed=true;close(socket);
    fprintf(peer->transcript,"C015 exact commands MAP=%u LOCATE=%u no WALK/RUN; no LOCATE ACK required\n",maps,locates);fflush(peer->transcript);
}
