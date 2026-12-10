#include "login/ui/login-shell-layout.h"
#include "login/ui/scale.h"
#include "login/ui/native-endpoint.h"
#include "input/key-encoding.h"
#include "input/menu-key.h"
#include "login/ui/pregame-events.h"
#include "login/ui/server-selection-layout.h"
#include "ui/widget-settings-config.h"
#include <string.h>

static bool modifier(SDL_Scancode code)
{
    return code == SDL_SCANCODE_LCTRL || code == SDL_SCANCODE_RCTRL ||
           code == SDL_SCANCODE_LSHIFT || code == SDL_SCANCODE_RSHIFT ||
           code == SDL_SCANCODE_LALT || code == SDL_SCANCODE_RALT;
}

void sv_endpoint_input_begin(SvEndpointInput *input, const SvWidgetSettingsConfig *ui)
{
    sv_pregame_input_boundary();
    *input = (SvEndpointInput){.since_ns = SDL_GetTicksNS(), .ui = ui,
        .hover = SIZE_MAX, .hover_link = SIZE_MAX};
}

SvTextResult sv_contact_field_insert(SvTextField *field, const char *utf8)
{
    if (!field || !utf8) return SV_TEXT_INVALID;
    for (const unsigned char *byte = (const unsigned char *)utf8; *byte; ++byte)
        if (*byte < 0x20 || *byte > 0x7e) return SV_TEXT_ENCODING_ERROR;
    return sv_text_insert_utf8(field, utf8);
}

size_t sv_contact_draft_limit(bool password)
{
    (void)password;
    return 15;
}


static void move_row(SvEndpoint *endpoint, int direction)
{
    if (!endpoint->server_count) return;
    if (endpoint->selected >= endpoint->server_count) endpoint->selected = 0;
    else if (direction < 0 && endpoint->selected) --endpoint->selected;
    else if (direction > 0 && endpoint->selected + 1 < endpoint->server_count) ++endpoint->selected;
}

static bool links_event(SvEndpointInput *input,const SDL_Event *event,bool selecting)
{
    if(event->type==SDL_EVENT_WINDOW_FOCUS_LOST || event->type==SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        input->hover_link=SIZE_MAX;
        return false;
    }
    bool motion=event->type==SDL_EVENT_MOUSE_MOTION;
    if(!motion && (event->type!=SDL_EVENT_MOUSE_BUTTON_DOWN || event->button.button!=SDL_BUTTON_LEFT))return false;
    SDL_WindowID id=motion?event->motion.windowID:event->button.windowID;
    SDL_Window *window=SDL_GetWindowFromID(id);int w,h;
    float scale=window?sv_login_ui_scale(window):0,density=window?SDL_GetWindowPixelDensity(window):0;
    if(scale<=0 || density<=0 || !SDL_GetWindowSizeInPixels(window,&w,&h))return false;
    SvLoginLayout l=selecting?
        sv_login_server_shell(&input->ui->login_shell,&input->ui->server_selection,w/scale,h/scale):
        sv_login_layout(&input->ui->login_shell,w/scale,h/scale);
    SvLoginSideLayout sides=sv_login_side_layout(&input->ui->login_shell,l,w/scale,h/scale);
    float x=(motion?event->motion.x:event->button.x)*density/scale;
    float y=(motion?event->motion.y:event->button.y)*density/scale;
    static const char *urls[]={"https://www.tomenet.eu/","https://discord.gg/rASkhCg",
        "https://web.libera.chat/?channels=%23tomenet","https://www.tomenet.eu/guide.php?",
        "https://igroglaz.com/tomenet","http://github.com/TomenetGame/"};
    input->hover_link=SIZE_MAX;
    for(size_t i=0;i<SDL_arraysize(sides.hits);++i)if(sv_login_contains(sides.hits[i],x,y)) {
        input->hover_link=i;
        input->hover=SIZE_MAX;input->hover_enter=false;input->hover_manual=false;
        if(!motion && !SDL_OpenURL(urls[i]))SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Cannot open community link: %s",SDL_GetError());
        return true;
    }
    return false;
}

static bool chronicle_event(SvEndpointInput *input,const SDL_Event *event,bool selecting)
{
    if(event->type!=SDL_EVENT_MOUSE_WHEEL)return false;
    SDL_Window *window=SDL_GetWindowFromID(event->wheel.windowID);int w,h;
    float scale=window?sv_login_ui_scale(window):0,density=window?SDL_GetWindowPixelDensity(window):0;
    if(scale<=0 || density<=0 || !SDL_GetWindowSizeInPixels(window,&w,&h))return false;
    SvLoginLayout l=selecting?
        sv_login_server_shell(&input->ui->login_shell,&input->ui->server_selection,w/scale,h/scale):
        sv_login_layout(&input->ui->login_shell,w/scale,h/scale);
    float x=event->wheel.mouse_x*density/scale,y=event->wheel.mouse_y*density/scale;
    SvLoginSideLayout sides=sv_login_side_layout(&input->ui->login_shell,l,w/scale,h/scale);
    if(!sv_login_contains(sides.chronicle,x,y))return false;
    float direction=event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1:1;
    input->chronicle_scroll=SDL_clamp(input->chronicle_scroll-event->wheel.y*direction*.015f,0,1);
    return true;
}

bool sv_endpoint_links_event(SvEndpointInput *input,const SDL_Event *event)
{
    return links_event(input,event,false);
}

bool sv_endpoint_chronicle_event(SvEndpointInput *input,const SDL_Event *event)
{
    return chronicle_event(input,event,false);
}

static bool endpoint_event(SvEndpointInput *input, SvEndpoint *endpoint,
                       const SDL_Event *event, SvClipboardRead clipboard, void *context)
{
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        input->latch = 0;
        input->hover_link=SIZE_MAX;
        return false;
    }
    if (!sv_pregame_keyboard_event(event) && event->common.timestamp && event->common.timestamp < input->since_ns) return true;
    if(endpoint->phase==SV_ENDPOINT_LIST && links_event(input,event,true))return true;
    if(chronicle_event(input,event,true))return true;
    const SvServerSelectionUi *ui=&input->ui->server_selection;
    if (event->type == SDL_EVENT_MOUSE_MOTION && endpoint->phase == SV_ENDPOINT_LIST) {
        SDL_Window *window=SDL_GetWindowFromID(event->motion.windowID);int w,h;
        float scale=window?sv_login_ui_scale(window):0,density=window?SDL_GetWindowPixelDensity(window):0;
        if(scale>0 && density>0 && SDL_GetWindowSizeInPixels(window,&w,&h)) {
            SvLoginLayout l=sv_login_server_layout(&input->ui->login_shell,ui,w/scale,h/scale,endpoint).shell;
            float x=event->motion.x*density/scale,y=event->motion.y*density/scale;
            input->hover=SIZE_MAX;input->hover_enter=false;input->hover_manual=sv_login_contains(l.manual,x,y);
            for(size_t i=l.first;i<endpoint->server_count && i<l.first+l.rows;++i) {
                SvLoginRect row=sv_login_row(ui,l,i);
                if(sv_login_contains(sv_login_server_row_hit(l,row),x,y)) {
                    input->hover=i;
                    input->hover_enter=sv_login_contains(sv_login_server_door(ui,row),x,y);
                    break;
                }
            }
        }
        return true;
    }
    if(event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button==SDL_BUTTON_LEFT && endpoint->phase==SV_ENDPOINT_MANUAL) {
        SDL_Window *window=SDL_GetWindowFromID(event->button.windowID);int w,h;
        float scale=window?sv_login_ui_scale(window):0,density=window?SDL_GetWindowPixelDensity(window):0;
        if(scale>0 && density>0 && SDL_GetWindowSizeInPixels(window,&w,&h)) {
            SvLoginLayout l=sv_login_server_shell(&input->ui->login_shell,ui,w/scale,h/scale);
            SvServerDirectLayout f=sv_login_server_direct_layout(&ui->direct,l.panel);
            float x=event->button.x*density/scale,y=event->button.y*density/scale;
            if(sv_login_contains(f.cancel,x,y))sv_endpoint_key(endpoint,SV_EDIT_CANCEL);
            else if(sv_login_contains(f.connect,x,y))sv_endpoint_key(endpoint,SV_EDIT_ACCEPT);
            else if(sv_login_contains(f.address,x,y)) {
                float cell=input->text_cell>0?input->text_cell:11;
                float text_left=f.address.x+ui->direct.text_inset;
                size_t visible=SDL_max(1,(size_t)((f.address.w-2*ui->direct.text_inset-2)/cell));
                size_t start=endpoint->editor.cursor>=visible?endpoint->editor.cursor-visible+1:0;
                size_t cursor=start+(x>text_left?(size_t)((x-text_left)/cell+.5f):0);
                if(cursor>endpoint->editor.length)cursor=endpoint->editor.length;
                size_t anchor=(SDL_GetModState()&SDL_KMOD_SHIFT)?endpoint->editor.anchor:cursor;
                endpoint->editor.anchor=anchor;endpoint->editor.cursor=cursor;input->manual_focus=0;
            }
        }
        return true;
    }
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_LEFT && endpoint->phase == SV_ENDPOINT_LIST) {
        SDL_Window *window = SDL_GetWindowFromID(event->button.windowID);
        int width, height;
        if (!window || !SDL_GetWindowSizeInPixels(window, &width, &height)) return false;
        float scale = sv_login_ui_scale(window);
        float density = SDL_GetWindowPixelDensity(window);
        if (scale <= 0 || density <= 0) return false;
        SvLoginLayout layout = sv_login_server_layout(&input->ui->login_shell,ui,width/scale,height/scale,endpoint).shell;
        float x=event->button.x*density/scale, y=event->button.y*density/scale;
        if (sv_login_contains(layout.manual,x,y)) {input->manual_focus=0;sv_endpoint_manual(endpoint); }
        else for (size_t i=layout.first;i<endpoint->server_count && i<layout.first+layout.rows;++i) {
            SvLoginRect row=sv_login_row(ui,layout,i);
            if (sv_login_contains(sv_login_server_row_hit(layout,row),x,y)) {
                endpoint->selected=i;
                if(event->button.clicks>=2 || sv_login_contains(sv_login_server_door(ui,row),x,y))
                    (void)sv_endpoint_choose(endpoint,i);
                break;
            }
        }
        return true;
    }
    if (event->type != SDL_EVENT_KEY_DOWN && event->type != SDL_EVENT_TEXT_INPUT) return false;
    if (endpoint->phase == SV_ENDPOINT_SELECTED || endpoint->phase == SV_ENDPOINT_CANCELLED) return true;
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        if (endpoint->phase == SV_ENDPOINT_LIST) {
            if (!strcmp(event->text.text, "q") || !strcmp(event->text.text, "Q")) {input->manual_focus=0;sv_endpoint_manual(endpoint); }
            else if (strlen(event->text.text) == 1 && event->text.text[0] >= 'a' &&
                     (size_t)(event->text.text[0] - 'a') < endpoint->server_count)
                (void)sv_endpoint_choose(endpoint, (size_t)(event->text.text[0] - 'a'));
        } else if (!input->manual_focus) {
            input->text_error = sv_text_insert_utf8(&endpoint->editor, event->text.text);
            input->clipboard_unavailable = false;
        }
        return true;
    }
    if (event->key.repeat && endpoint->phase != SV_ENDPOINT_LIST) return true;
    SDL_Scancode scancode = event->key.scancode;
#ifdef SDL3_STICKY_KEYS
    if (modifier(scancode)) {
        if (scancode == SDL_SCANCODE_LCTRL || scancode == SDL_SCANCODE_RCTRL) input->latch |= SDL_KMOD_CTRL;
        if (scancode == SDL_SCANCODE_LSHIFT || scancode == SDL_SCANCODE_RSHIFT) input->latch |= SDL_KMOD_SHIFT;
        if (scancode == SDL_SCANCODE_LALT || scancode == SDL_SCANCODE_RALT) input->latch |= SDL_KMOD_ALT;
        return true;
    }
#else
    if (modifier(scancode)) return true;
#endif
    SvPhysicalKey physical;
    /* Native list navigation follows OS key repeat. Keep repeat suppression in
     * the baseline macro encoder and in activation/editing commands. */
    SDL_KeyboardEvent keyboard=event->key;keyboard.repeat=false;
    /* Navigation keys still have a physical identity when SDL has no mapped
     * keycode. Resolve only the native list arrows; macro bytes stay unchanged. */
    if(endpoint->phase==SV_ENDPOINT_LIST && keyboard.key==SDLK_UNKNOWN) {
        if(scancode==SDL_SCANCODE_UP)keyboard.key=SDLK_UP;
        else if(scancode==SDL_SCANCODE_DOWN)keyboard.key=SDLK_DOWN;
    }
    if(endpoint->phase==SV_ENDPOINT_LIST)keyboard.key=sv_menu_key(keyboard.key);
    if (!sv_physical_key(&keyboard,input->latch,&physical)) return true;
    int symbol = sv_physical_symbol(physical.bytes, physical.size);
    SDL_Keymod mods = physical.modifiers;
    input->latch = 0;
    SDL_Keycode key = physical.key;
    bool tab=key==SDLK_TAB || key==SDLK_LEFT_TAB || scancode==SDL_SCANCODE_TAB;
    bool reverse_tab=key==SDLK_LEFT_TAB || (mods&SDL_KMOD_SHIFT);
    if (endpoint->phase == SV_ENDPOINT_LIST) {
        if(event->key.repeat) {
            if(symbol==0xff52 || symbol==0xff97)move_row(endpoint,-1);
            else if(symbol==0xff54 || symbol==0xff99)move_row(endpoint,1);
            return true;
        }
        if(tab) { input->list_focus_manual=!input->list_focus_manual;return true; }
        if (key == SDLK_ESCAPE) sv_endpoint_key(endpoint, SV_EDIT_CANCEL);
        else if (symbol == 0xff52 || symbol == 0xff97) move_row(endpoint, -1);
        else if (symbol == 0xff54 || symbol == 0xff99) move_row(endpoint, 1);
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if(input->list_focus_manual) {input->manual_focus=0;sv_endpoint_manual(endpoint); }
            else if (endpoint->selected < endpoint->server_count)
                (void)sv_endpoint_choose(endpoint, endpoint->selected);
        }
        return true;
    }
    if(tab) {
        input->manual_focus=(input->manual_focus+(reverse_tab?2:1))%3;
        return true;
    }
    if((key==SDLK_RETURN || key==SDLK_KP_ENTER || key==SDLK_SPACE) && input->manual_focus) {
        sv_endpoint_key(endpoint,input->manual_focus==1?SV_EDIT_CANCEL:SV_EDIT_ACCEPT);return true;
    }
    SvEditKey action;
    bool handled = true;
    if (key == SDLK_ESCAPE) action = SV_EDIT_CANCEL;
    else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) action = SV_EDIT_ACCEPT;
    else if (key == SDLK_BACKSPACE) action = (mods & SDL_KMOD_CTRL) ? SV_EDIT_WORD_DELETE : SV_EDIT_BACKSPACE;
    else if (key == SDLK_DELETE) action = SV_EDIT_DELETE;
    else if (symbol == 0xff51 || symbol == 0xff96) action = (mods & SDL_KMOD_CTRL) ? SV_EDIT_WORD_LEFT : SV_EDIT_LEFT;
    else if (symbol == 0xff53 || symbol == 0xff98) action = (mods & SDL_KMOD_CTRL) ? SV_EDIT_WORD_RIGHT : SV_EDIT_RIGHT;
    else if (symbol == 0xff50 || symbol == 0xff95) action = SV_EDIT_HOME;
    else if (symbol == 0xff57 || symbol == 0xff9c) action = SV_EDIT_END;
    else if (symbol == 0xff52 || symbol == 0xff97) action = SV_EDIT_HISTORY_BACK;
    else if (symbol == 0xff54 || symbol == 0xff99) action = SV_EDIT_HISTORY_FORWARD;
    else if (mods & SDL_KMOD_CTRL) {
        switch (key) {
        case SDLK_A: action = SV_EDIT_LEFT; break;
        case SDLK_S: action = SV_EDIT_RIGHT; break;
        case SDLK_Q: action = SV_EDIT_WORD_LEFT; break;
        case SDLK_W: action = SV_EDIT_WORD_RIGHT; break;
        case SDLK_V: action = SV_EDIT_HOME; break;
        case SDLK_B: action = SV_EDIT_END; break;
        case SDLK_E: action = SV_EDIT_WORD_DELETE; break;
        case SDLK_P: action = SV_EDIT_HISTORY_BACK; break;
        case SDLK_N: action = SV_EDIT_HISTORY_FORWARD; break;
        case SDLK_C: action = SV_EDIT_SEARCH; break;
        case SDLK_L: {
            char *value = clipboard ? clipboard(context) : SDL_GetClipboardText();
            if (!value) input->clipboard_unavailable = true;
            else {
                input->clipboard_unavailable = false;
                input->text_error = sv_text_paste(&endpoint->editor, value, strlen(value));
                SDL_free(value);
            }
            return true;
        }
        default: handled = false;
        }
    } else handled = false;
    if (handled) {
        bool selecting=(mods&SDL_KMOD_SHIFT) &&
            (action==SV_EDIT_LEFT || action==SV_EDIT_RIGHT || action==SV_EDIT_HOME ||
             action==SV_EDIT_END || action==SV_EDIT_WORD_LEFT || action==SV_EDIT_WORD_RIGHT);
        size_t anchor=endpoint->editor.anchor;
        if(selecting)endpoint->editor.anchor=endpoint->editor.cursor;
        sv_endpoint_key(endpoint, action);
        if(selecting)endpoint->editor.anchor=anchor;
    }
    return true;
}

/* Switching between command list and editor retires the opening key's text
 * and repeat already queued for the previous owner. */
bool sv_endpoint_event(SvEndpointInput *input, SvEndpoint *endpoint,
                       const SDL_Event *event, SvClipboardRead clipboard, void *context)
{
    SvEndpointPhase before=endpoint->phase;
    bool handled=endpoint_event(input,endpoint,event,clipboard,context);
    if(endpoint->phase!=before)sv_pregame_input_boundary();
    return handled;
}

void sv_endpoint_view_native(SvEndpointView *view, const SvEndpointInput *input)
{
    view->ui = input->ui;
    view->text_error = input->text_error;
    view->clipboard_unavailable = input->clipboard_unavailable;
    view->hover = input->hover;
    view->hover_link = input->hover_link;
    view->hover_enter = input->hover_enter;
    view->hover_manual = input->hover_manual;
    view->list_focus_manual = input->list_focus_manual;
    view->manual_focus = input->manual_focus;
    view->chronicle_scroll = input->chronicle_scroll;
}
