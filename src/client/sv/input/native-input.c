#include "input/native-input.h"
#include "input/key-encoding.h"
#include "input/menu-key.h"
static bool modifier(SDL_Scancode code)
{
    return code == SDL_SCANCODE_LCTRL || code == SDL_SCANCODE_RCTRL ||
           code == SDL_SCANCODE_LSHIFT || code == SDL_SCANCODE_RSHIFT ||
           code == SDL_SCANCODE_LALT || code == SDL_SCANCODE_RALT;
}
void sv_native_input_begin(SvNativeInput *input, SvApp *app)
{
    SvAppView view=sv_app_view(app);
    *input = (SvNativeInput){.generation = view.generation, .last_result = SV_WAITING};
    (void)sv_native_input_sync_direction(input,view);
}
void sv_native_input_boundary(SvNativeInput *input)
{
    ++input->epoch;
    input->latch=0;
    input->paired_keypad_text=0;
    input->repeated_text=false;
}
void sv_native_input_discard(SvNativeInput *input)
{
    sv_native_input_boundary(input);
    SDL_FlushEvents(SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP);
    SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
    SDL_FlushEvent(SDL_EVENT_TEXT_EDITING);
}
bool sv_native_input_sync_direction(SvNativeInput *input,SvAppView view)
{
    if(input->direction_sequence==view.direction.sequence&&
       input->direction_active==view.direction.active&&
       input->direction_targeting==view.direction.targeting)return false;
    input->direction_sequence=view.direction.sequence;
    input->direction_active=view.direction.active;
    input->direction_targeting=view.direction.targeting;
    sv_native_input_boundary(input);
    return true;
}
void sv_native_input_pause(SvNativeInput *input, SvAppView view)
{
    (void)sv_native_input_sync_direction(input,view);
    input->generation = view.generation;
    input->pause_sequence = view.pause_sequence;
    SDL_PumpEvents();
    sv_native_input_discard(input);
}
static void physical_input(SvNativeInput *input,SvApp *app,SvAppView before,
    const unsigned char *bytes,size_t size,bool repeat)
{
    input->last_result=repeat?sv_app_map_repeat_physical(app,before.generation,bytes,size):
        input->map_entry_only&&before.context==SV_CONTEXT_GAME?
        sv_app_map_entry_physical(app,before.generation,bytes,size):
        sv_app_physical(app,before.generation,bytes,size);
    SvAppView after=sv_app_view(app);
    bool target_boundary=after.target_interaction.active!=before.target_interaction.active ||
        after.target_interaction.completion_sequence!=before.target_interaction.completion_sequence ||
        after.target_interaction.input_discard_sequence!=before.target_interaction.input_discard_sequence;
    unsigned char paired=input->paired_keypad_text;
    if(after.generation==before.generation&&(target_boundary||
       (after.context==SV_CONTEXT_LOCATE&&
        after.map_interaction.input_discard_sequence!=before.map_interaction.input_discard_sequence))) {
        /* Invalid locate bell's keyboard flush is independent of audio. Keep
         * window, pointer and network events serviceable. */
        sv_native_input_discard(input);
    }
    (void)sv_native_input_sync_direction(input,after);
    if(after.generation==before.generation) {
        /* Text from the triggering gesture remains paired after it closes
         * a target or direction owner and returns to gameplay. */
        input->paired_keypad_text=paired;
    }
}
static unsigned char keypad_text(SDL_Scancode code)
{
    switch(code) {
    case SDL_SCANCODE_KP_0:return '0';case SDL_SCANCODE_KP_1:return '1';
    case SDL_SCANCODE_KP_2:return '2';case SDL_SCANCODE_KP_3:return '3';
    case SDL_SCANCODE_KP_4:return '4';case SDL_SCANCODE_KP_5:return '5';
    case SDL_SCANCODE_KP_6:return '6';case SDL_SCANCODE_KP_7:return '7';
    case SDL_SCANCODE_KP_8:return '8';case SDL_SCANCODE_KP_9:return '9';
    default:return 0;
    }
}
bool sv_native_document_press(SvAppView view, const SDL_Event *event)
{
    return (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_TEXT_INPUT ||
        event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) && !view.paused && !view.request.pending &&
        sv_document_dismiss_on_press(view.document);
}
bool sv_native_input_consume_companion(SvNativeInput *input,const SDL_Event *event)
{
    if(!input||!event||event->type!=SDL_EVENT_TEXT_INPUT)return false;
    unsigned char paired=input->paired_keypad_text;
    input->paired_keypad_text=0;
    if(!paired||event->text.windowID!=input->paired_window||!event->text.text||
       (unsigned char)event->text.text[0]!=paired||event->text.text[1])return false;
    input->repeated_text=false;input->last_result=SV_WAITING;
    return true;
}
bool sv_native_input(SvNativeInput *input, SvApp *app, const SDL_Event *event)
{
    SvAppView view = sv_app_view(app);
    bool document_active=!view.request.pending&&view.temporary.document_open;
    bool document_edit=document_active&&view.document_input.edit!=SV_DOCUMENT_EDIT_NONE;
    bool item_active=!view.request.pending&&!document_active&&
        view.item_selector.phase!=SV_ITEM_SELECT_CLOSED;
    bool item_edit=item_active&&view.item_selector.phase==SV_ITEM_SELECT_NAME;
    bool skills_active=!view.request.pending&&!document_active&&!item_active&&
        !view.temporary.store_open&&!view.temporary.sell_pending&&
        view.skills.surface!=SV_SKILLS_CLOSED&&!view.message_input.active;
    bool skills_edit=skills_active&&view.skills.prompt!=SV_SKILLS_PROMPT_NONE;
    bool skills_repeat=skills_active&&!skills_edit;
    bool spells_active=view.spells&&view.spells->stage!=SV_SPELL_CLOSED&&
        !view.request.pending&&!document_active&&!item_active&&!view.direction.sequence&&
        (!view.temporary.store_open||view.store_book);
    bool spells_edit=spells_active&&view.spells->stage==SV_SPELL_TEXT;
    bool spells_repeat=spells_active&&view.spells->stage==SV_SPELL_LIST;
    bool message_edit=view.message_input.active&&!view.request.pending&&!document_active&&
        (!view.temporary.store_open||view.store_chat);
    bool store=view.temporary.store_open&&!view.request.pending&&!document_active&&
        !item_active&&!view.store_book&&!view.store_chat;
    bool store_edit=store&&view.store_stage==SV_STORE_QUANTITY;
    bool store_nav=store&&(view.store_stage==SV_STORE_ROOT||view.store_stage==SV_STORE_STOCK);
    input->last_result = SV_WAITING;
    (void)sv_native_input_sync_direction(input,view);
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        input->unfocused=true;
        sv_native_input_boundary(input);
        (void)sv_app_cancel_map_entry(app,view.generation);return false;
    }
    if (event->type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
        input->unfocused=false;
        sv_native_input_boundary(input);
        return false;
    }
    bool document_press=sv_native_document_press(view,event);
    if (!document_press && event->type != SDL_EVENT_TEXT_INPUT && event->type != SDL_EVENT_KEY_DOWN)
        return false;
    /* Native backends need not timestamp events with the SDL tick clock.
     * The queue order, its boundaries and the generation establish ownership. */
    if (input->generation != view.generation || input->unfocused) {
        input->last_result = SV_STALE;
        return true;
    }
    if(event->type==SDL_EVENT_KEY_DOWN)
        input->repeated_text=event->key.repeat&&event->key.key>=32&&event->key.key<=255&&
            !(event->key.mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT));
    if (view.paused) {
        /* The native frame owner retires queued input after presentation. */
        if (input->pause_sequence != view.pause_sequence) {
            input->last_result = SV_STALE;
            return true;
        }
        if (event->type == SDL_EVENT_TEXT_INPUT && (!event->text.text || !*event->text.text))
            return true;
        if (event->type == SDL_EVENT_KEY_DOWN && event->key.repeat) return true;
        if (event->type == SDL_EVENT_KEY_DOWN && modifier(event->key.scancode)) return true;
        /* Printable KEY_DOWN is paired with TEXT_INPUT; acknowledge only once,
         * then retire its queued tail before returning to the parent. */
        if (event->type == SDL_EVENT_KEY_DOWN && event->key.key >= 32 &&
            event->key.key <= 255 && !(event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT)))
            return true;
        input->last_result = sv_app_ack_pause(app, view.generation, view.pause_sequence);
        if (input->last_result == SV_OK) {
            sv_native_input_pause(input, sv_app_view(app));
        }
        return true;
    }
    if (document_press) {
        if (event->type == SDL_EVENT_KEY_DOWN && event->key.repeat) return true;
        if (event->type == SDL_EVENT_TEXT_INPUT &&
            (!event->text.text || !*event->text.text || input->repeated_text)) return true;
        input->last_result=sv_app_close_temporary(app,view.generation,
            view.temporary.document_sequence,true);
        if (input->last_result == SV_OK) SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
        return true;
    }
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        bool repeated=input->repeated_text;
        if(sv_native_input_consume_companion(input,event))return true;
        input->repeated_text=false;
        if(repeated&&view.direction.active)return true;
        if(view.request.pending&&sv_server_request_editable(view.request.kind)) {
            input->last_result=sv_app_request_text(app,view.generation,view.request.sequence,event->text.text);
            return true;
        }
        if(document_edit) {
            input->last_result=sv_app_document_text(app,view.generation,
                view.temporary.document_sequence,event->text.text,false);
            return true;
        }
        if(item_edit) {
            input->last_result=sv_app_item_selector_text(app,view.generation,event->text.text);
            return true;
        }
        if(skills_edit) {
            const unsigned char *text=(const unsigned char *)event->text.text;
            /* A typed normal-macro trigger belongs to the field owner. Bulk
             * paste and non-ASCII text retain the shared UTF-8 editor route. */
            if(!repeated&&text&&text[0]>=32&&text[0]<127&&text[0]!='`'&&!text[1])
                physical_input(input,app,view,text,1,false);
            else input->last_result=sv_app_skills_text(app,view.generation,event->text.text);
            return true;
        }
        if(spells_edit) {
            const unsigned char *text=(const unsigned char *)event->text.text;
            if(!repeated&&text&&text[0]>=32&&text[0]<127&&text[0]!='`'&&!text[1])
                physical_input(input,app,view,text,1,false);
            else input->last_result=sv_app_spells_text(app,view.generation,event->text.text);
            return true;
        }
        if(message_edit) {
            input->last_result=sv_app_message_text(app,view.generation,event->text.text);
            return true;
        }
        if(repeated&&item_active)return true;
        if (!view.request.pending && !view.temporary.store_open &&
            !view.temporary.document_open && (view.quantity_active || view.quantity_completed)) {
            if (view.quantity_active)
                input->last_result = sv_app_quantity_text(app, view.generation, event->text.text);
            else input->last_result = SV_BUSY;
            return true;
        }
        /* UTF-8 field editing is owned by the endpoint adapter; a server
         * one-key request and raw gameplay dispatch accept one protocol byte. */
        const unsigned char *text = (const unsigned char *)event->text.text;
        if (!text || !text[0] || text[0] >= 128 || text[1]) return true;
        if (view.request.pending)
            input->last_result = sv_app_accept_key(app, view.generation, view.request.sequence, text[0]);
        else physical_input(input,app,view,text,1,repeated);
        if(input->last_result==SV_BACKPRESSURE||input->last_result==SV_BUSY)
            input->repeated_text=repeated;
        return true;
    }
    input->paired_keypad_text=0;
    bool repeat=event->key.repeat;
    bool map_active=view.context==SV_CONTEXT_OVERVIEW||view.context==SV_CONTEXT_LOCATE||
        view.target_interaction.active;
    bool command_active=(document_active&&!document_edit)||
        (!document_active&&(map_active||view.direction.active||(skills_active&&!skills_edit)||
          (spells_active&&!spells_edit)));
    bool game=view.context==SV_CONTEXT_GAME;
    if(repeat&&!store_nav&&!store_edit&&!view.store_book&&!skills_edit&&!spells_edit&&!item_edit&&!item_active&&((!map_active&&!game&&!skills_repeat&&!spells_repeat)||view.request.pending||view.quantity_active||view.quantity_completed||
       view.temporary.store_open||view.temporary.document_open||view.temporary.sell_pending))return true;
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
    /* The shared encoder continues rejecting repeat for all other callers. */
    SDL_KeyboardEvent key_event=event->key;key_event.repeat=false;
    bool menu_navigation=store_nav||(item_active&&(view.item_selector.phase==SV_ITEM_SELECT_PICK||
        view.item_selector.phase==SV_ITEM_SELECT_BAGS))||
        skills_repeat||(spells_active&&(view.spells->stage==SV_SPELL_LIST||view.spells->stage==SV_SPELL_CONFIRM));
    if(menu_navigation)key_event.key=sv_menu_key(key_event.key);
    /* Map and direction commands use key events without the system editor.
     * SDL keycodes are unshifted; preserve the layout's Shift/Caps result. */
    if(command_active && key_event.key>=32 && key_event.key<=255 &&
       (key_event.mod&(SDL_KMOD_SHIFT|SDL_KMOD_CAPS)) &&
       !(key_event.mod&(SDL_KMOD_CTRL|SDL_KMOD_ALT))) {
        SDL_Keycode translated=SDL_GetKeyFromScancode(scancode,key_event.mod,false);
        if(translated!=SDLK_UNKNOWN)key_event.key=translated;
    }
    if (!sv_physical_key(&key_event, input->latch, &physical)) return true;
    input->latch = 0;
    if(menu_navigation&&sv_menu_keypad_text(scancode)){
        input->paired_keypad_text=sv_menu_keypad_text(scancode);
        input->paired_window=event->key.windowID;
    }
    if(store_nav && !(physical.modifiers&(SDL_KMOD_CTRL|SDL_KMOD_ALT|SDL_KMOD_GUI))) {
        /* With a pager, physical keypad digits take priority over menu
         * arrows even when Num Lock is off and SDL sends no text. */
        unsigned char digit=view.store&&view.store->stock_num>view.store_input->page_size?
            keypad_text(scancode):0;
        if(physical.key>=SDLK_0&&physical.key<=SDLK_9)digit=(unsigned char)physical.key;
        if(!(physical.modifiers&SDL_KMOD_SHIFT)&&digit) {
            input->paired_keypad_text=digit;
            input->paired_window=event->key.windowID;
            if(!repeat)physical_input(input,app,view,&digit,1,false);
            return true;
        }
        int key=0;
        switch(physical.key) {
        case SDLK_UP:key=SV_STORE_UP;break;
        case SDLK_DOWN:key=SV_STORE_DOWN;break;
        case SDLK_LEFT:key=SV_STORE_LEFT;break;
        case SDLK_RIGHT:key=SV_STORE_RIGHT;break;
        case SDLK_KP_ENTER:key=13;break;
        case SDLK_TAB:key=9;break;
        }
        if(key) {
            if(!repeat||key>=SV_STORE_UP)
                input->last_result=sv_app_store_key(app,view.generation,view.store_revision,key);
            return true;
        }
        if(repeat)return true;
    }
    if(store_edit&&keypad_text(scancode)) {
        input->paired_keypad_text=keypad_text(scancode);
        input->paired_window=event->key.windowID;
        input->last_result=sv_app_store_key(app,view.generation,view.store_revision,keypad_text(scancode));
        return true;
    }
    if((view.request.pending&&sv_server_request_editable(view.request.kind))||document_edit||item_edit||message_edit||skills_edit||spells_edit) {
        SvEditKey edit;bool control=(physical.modifiers&SDL_KMOD_CTRL)!=0;
        /* askfor_aux uses Ctrl+L for clipboard input; Ctrl+V remains its
         * legacy Home binding. Paste is bulk editor content, so a literal
         * backquote must not become the post-inkey Escape gesture. */
        if(control&&!(physical.modifiers&(SDL_KMOD_SHIFT|SDL_KMOD_ALT|SDL_KMOD_GUI))&&physical.key==SDLK_L){
            char *clipboard=SDL_GetClipboardText();
            input->last_result=!clipboard?SV_INVALID:document_edit?
                sv_app_document_text(app,view.generation,view.temporary.document_sequence,clipboard,true):
                skills_edit?sv_app_skills_text(app,view.generation,clipboard):
                spells_edit?sv_app_spells_text(app,view.generation,clipboard):
                item_edit?sv_app_item_selector_text(app,view.generation,clipboard):
                message_edit?sv_app_message_text(app,view.generation,clipboard):
                    sv_app_request_paste(app,view.generation,view.request.sequence,clipboard);
            SDL_free(clipboard);return true;
        }
        switch(physical.key) {
        case SDLK_ESCAPE:edit=SV_EDIT_CANCEL;break;
        case SDLK_RETURN:case SDLK_KP_ENTER:edit=SV_EDIT_ACCEPT;break;
        case SDLK_LEFT:edit=control?SV_EDIT_WORD_LEFT:SV_EDIT_LEFT;break;
        case SDLK_RIGHT:edit=control?SV_EDIT_WORD_RIGHT:SV_EDIT_RIGHT;break;
        case SDLK_HOME:edit=SV_EDIT_HOME;break;
        case SDLK_END:edit=SV_EDIT_END;break;
        case SDLK_BACKSPACE:edit=control?SV_EDIT_WORD_DELETE:SV_EDIT_BACKSPACE;break;
        case SDLK_DELETE:edit=SV_EDIT_DELETE;break;
        default:
            if(message_edit)return true;
            if(physical.key>=32&&physical.key<=255&&!(physical.modifiers&(SDL_KMOD_CTRL|SDL_KMOD_ALT)))return true;
            input->last_result=sv_app_physical(app,view.generation,physical.bytes,physical.size);return true;
        }
        input->last_result=document_edit?
            sv_app_document_edit(app,view.generation,view.temporary.document_sequence,edit):
            skills_edit?sv_app_skills_edit(app,view.generation,edit):
            spells_edit?sv_app_spells_edit(app,view.generation,edit):
            item_edit?sv_app_item_selector_edit(app,view.generation,edit):
            message_edit?sv_app_message_edit(app,view.generation,edit):
                sv_app_request_edit(app,view.generation,view.request.sequence,edit);
        return true;
    }
    if(item_active) {
        if((view.item_selector.phase==SV_ITEM_SELECT_PICK||view.item_selector.phase==SV_ITEM_SELECT_BAGS)&&
           (physical.key==SDLK_LEFT||physical.key==SDLK_RIGHT)) {
            input->last_result=sv_app_item_selector_source_move(app,view.generation,
                physical.key==SDLK_LEFT?-1:1);
            return true;
        }
        if(physical.key==SDLK_UP||physical.key==SDLK_DOWN||
           physical.key==SDLK_PAGEUP||physical.key==SDLK_PAGEDOWN) {
            bool up=physical.key==SDLK_UP||physical.key==SDLK_PAGEUP;
            input->last_result=sv_app_item_selector_move(app,view.generation,up?-1:1);
            return true;
        }
        if(repeat)return true;
    }
    if(document_active&&!(physical.modifiers&(SDL_KMOD_CTRL|SDL_KMOD_SHIFT|SDL_KMOD_ALT|SDL_KMOD_GUI))) {
        unsigned char key=0;
        switch(physical.key) {
        case SDLK_UP:key='k';break;
        case SDLK_DOWN:key='j';break;
        case SDLK_LEFT:key='h';break;
        case SDLK_RIGHT:key='l';break;
        case SDLK_PAGEUP:key='p';break;
        case SDLK_PAGEDOWN:key=' ';break;
        case SDLK_HOME:key='g';break;
        case SDLK_END:key='G';break;
        case SDLK_KP_ENTER:key=13;break;
        default:break;
        }
        if(key) {
            input->last_result=sv_app_physical(app,view.generation,&key,1);
            return true;
        }
    }
    if (store_edit||(!view.request.pending && !view.temporary.store_open &&
        !view.temporary.document_open && (view.quantity_active || view.quantity_completed))) {
        if (!store_edit&&!view.quantity_active) { input->last_result = SV_BUSY; return true; }
        SvEditKey edit;
        bool control = (physical.modifiers & SDL_KMOD_CTRL) != 0;
        switch (physical.key) {
        case SDLK_ESCAPE: edit = SV_EDIT_CANCEL; break;
        case SDLK_RETURN: case SDLK_KP_ENTER: edit = SV_EDIT_ACCEPT; break;
        case SDLK_LEFT: edit = control ? SV_EDIT_WORD_LEFT : SV_EDIT_LEFT; break;
        case SDLK_RIGHT: edit = control ? SV_EDIT_WORD_RIGHT : SV_EDIT_RIGHT; break;
        case SDLK_HOME: edit = SV_EDIT_HOME; break;
        case SDLK_END: edit = SV_EDIT_END; break;
        case SDLK_BACKSPACE: edit = control ? SV_EDIT_WORD_DELETE : SV_EDIT_BACKSPACE; break;
        case SDLK_DELETE: edit = SV_EDIT_DELETE; break;
        default:
            /* Printable editing arrives as SDL_TEXT_INPUT; other physical
             * triggers retain the existing normal field-binding route. */
            if (physical.key >= 32 && physical.key <= 255 &&
                !(physical.modifiers & (SDL_KMOD_CTRL | SDL_KMOD_ALT))) return true;
            input->last_result = sv_app_physical(app, view.generation,
                physical.bytes, physical.size);
            return true;
        }
        if(store_edit&&repeat&&(edit==SV_EDIT_CANCEL||edit==SV_EDIT_ACCEPT))return true;
        input->last_result = store_edit?sv_app_store_edit(app,view.generation,view.store_revision,edit):
            sv_app_quantity_edit(app, view.generation, edit);
        return true;
    }
    /* Fields and the GAME entry gate use SDL_TEXT_INPUT. Command owners
     * also receive printable physical gestures when text input is disabled. */
    unsigned char keypad=keypad_text(scancode);
    if (physical.key >= 32 && physical.key <= 255 && !keypad&&
        !(physical.modifiers & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) && !command_active) return true;
    if((command_active||game)&&(keypad||!(physical.modifiers&(SDL_KMOD_CTRL|SDL_KMOD_ALT)))) {
        /* Consume only a matching companion text event already queued before
         * the command owner disabled text input; never execute it twice. */
        input->paired_keypad_text=keypad;
        if(!input->paired_keypad_text && physical.size==1 && physical.bytes[0]>=32)
            input->paired_keypad_text=physical.bytes[0];
        input->paired_window=event->key.windowID;
    }
    physical_input(input,app,view,physical.bytes,physical.size,repeat);
    return true;
}
