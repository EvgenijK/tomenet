/* Receive_various' existing preference consumer, isolated from legacy globals.
 * Definitions install immediately; executable effects wait for live ownership. */
struct SvFormMacroAction {
    size_t effect;
    struct SvFormMacroAction *next;
};
static void clear_form_macro_actions(SvApp *app)
{
    while(app->form_actions) {
        struct SvFormMacroAction *next=app->form_actions->next;
        free(app->form_actions);app->form_actions=next;
    }
}
static size_t form_keymap_count(const SvPreferences *preferences)
{
    size_t count=0;while(sv_preferences_keymap_record(preferences,count))++count;return count;
}
static SvResult receive_form_macros(SvApp *app,const char *body)
{
    if(!body||strlen(body)>=sizeof(app->form_body))return SV_INVALID;
    if(!strcmp(app->form_body,body))return SV_OK;
    snprintf(app->form_body,sizeof(app->form_body),"%s",body);
    if(!input_option(app,"load_form_macros")||!app->input_preferences||!*body)return SV_OK;
    SvCharacterIdentity identity=sv_session_identity(app->session);
    const char *character=identity.name_available?identity.name:app->message_character;
    if(!character[0])return SV_OK;
    size_t previous=sv_preferences_effect_count(app->input_preferences);
    size_t keymap_at=form_keymap_count(app->input_preferences);
    SvPreferenceContext context=sv_preferences_default_context();context.generation=app->view.generation;
    if(app->view.server_flags[0]&0x00000008U)context.arcade_file="arcade-sdl3.prf";
    SvPreferenceResult result;
    SvPreferences *loaded=sv_preferences_form_macros(app->input_preferences,character,body,&context,&result);
    if(!loaded)return SV_NO_MEMORY;
    if(!app->form_preferences)app->form_effect_at=previous;
    SvPreferences *old=app->form_preferences;
    app->form_preferences=loaded;app->input_preferences=loaded;
    app->form_keymap_at=keymap_at;
    sv_keymap_preferences(&app->keymap,loaded,&app->form_keymap_at);
    sv_preferences_destroy(old);
    if(result.status==SV_PREF_PARTIAL||result.status==SV_PREF_UNAVAILABLE)
        snprintf(app->view.notice,sizeof(app->view.notice),"Some form preferences could not be loaded.");
    return SV_OK;
}
static SvResult pump_form_macros(SvApp *app)
{
    if(!app->form_macros_ready||!app->form_preferences||app->busy||app->view.paused||
       app->view.request.pending||app->view.temporary.document_open||app->view.temporary.store_open||
       app->view.temporary.sell_pending)return SV_OK;
    /* Loading executes #/option records before returning to queued input.
     * Each ! pushes its action at the front of the key queue, so later records
     * (including a later body load) execute before earlier pending actions. */
    while(app->form_effect_at<sv_preferences_effect_count(app->form_preferences)) {
        const SvPreferenceEffect *effect=sv_preferences_effect(app->form_preferences,app->form_effect_at);
        if(effect->generation&&effect->generation!=app->view.generation){++app->form_effect_at;continue;}
        if(effect->kind==SV_PREF_MESSAGE) {
            size_t at=0;
            while(at<effect->size) {
                size_t size=effect->size-at;if(size>=SV_MESSAGE_BYTES)size=SV_MESSAGE_BYTES-1;
                if(size&&effect->bytes[at+size-1]==255&&at+size<effect->size)--size;
                if(!size)break;
                SvResult printed=local_message(app,effect->bytes+at,size);
                if(printed!=SV_OK)return printed;
                at+=size;
            }
        } else if(effect->kind==SV_PREF_OPTION) {
            if(effect->option_slot>=0&&effect->option_slot<SV_SETTINGS_OPTION_COUNT)
                app->message_options.values[effect->option_slot]=effect->option_value;
            if(app->message_sink.options)app->message_sink.options(app->message_sink.context,
                message_option(app,"clone_to_stdout"),message_option(app,"clone_to_file"));
        } else if(effect->kind==SV_PREF_ACTION) {
            struct SvFormMacroAction *action=malloc(sizeof(*action));
            if(!action)return SV_NO_MEMORY;
            *action=(struct SvFormMacroAction){app->form_effect_at,app->form_actions};
            app->form_actions=action;
        }
        ++app->form_effect_at;
    }
    while(app->form_actions) {
        if(app->input_macro_size)return SV_OK;
        struct SvFormMacroAction *action=app->form_actions;
        const SvPreferenceEffect *effect=sv_preferences_effect(app->form_preferences,action->effect);
        if(!effect||effect->kind!=SV_PREF_ACTION)return SV_INVALID;
        if(effect->generation&&effect->generation!=app->view.generation) {
            app->form_actions=action->next;free(action);continue;
        }
        SvPreferenceMacro macro={.kind=SV_PREF_MACRO_COMMAND,.action=effect->bytes,.action_size=effect->size};
        bool skills=skills_macro(app,&macro);
        if((skills||directional_macro(&macro)||stair_macro(&macro))&&
           effect->size<=sizeof(app->input_macro)) {
            memcpy(app->input_macro,effect->bytes,effect->size);
            app->input_macro_at=0;app->input_macro_size=effect->size;
            app->input_macro_request=0;app->skills_macro=skills;
            app->form_actions=action->next;free(action);
            SvResult played=pump_input_macro(app);
            if(played==SV_BUSY||played==SV_BACKPRESSURE)return SV_OK;
            if(played!=SV_OK&&played!=SV_WAITING)return played;
            continue;
        }
        /* Unsupported general chains/WAIT stay retained as actual effects
         * for C053. An explicit notice distinguishes this from execution. */
        ++app->form_deferred_actions;
        snprintf(app->view.notice,sizeof(app->view.notice),"A loaded macro action cannot run yet.");
        app->form_actions=action->next;free(action);
    }
    return SV_OK;
}
SvResult sv_app_set_form_macros_ready(SvApp *app,uint64_t generation,bool ready)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    app->form_macros_ready=ready;return ready?pump_form_macros(app):SV_OK;
}
