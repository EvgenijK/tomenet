/* Current C024 caller: real PRFs, Receive_various, effective physical macros.
 * Included by spells.c, reusing its production app wire helpers. */
#include "settings/form-macros.h"
static void form_write(const char *root,const char *name,const char *text)
{
    char path[4096];int length=snprintf(path,sizeof(path),"%s/user/%s",root,name);
    assert(length>0&&(size_t)length<sizeof(path));
    FILE *file=fopen(path,"wb");assert(file);
    assert(fputs(text,file)>=0&&!fclose(file));
}
static void form_remove(const char *root,const char *name)
{
    char path[4096];assert(snprintf(path,sizeof(path),"%s/user/%s",root,name)>0);
    assert(!unlink(path));
}
static void form_body(SvApp *app,const char *body)
{
    unsigned char bytes[512],*at=bytes;*at++=27;
    app_word(&at,180);app_word(&at,75);app_word(&at,40);app_word(&at,1);
    size_t size=strlen(body)+1;memcpy(at,body,size);at+=size;
    app_feed(app,bytes,(size_t)(at-bytes));
    assert(sv_app_frame(app,sv_app_view(app).generation,0)==SV_OK);
}
static void form_empty(SvApp *app)
{
    unsigned char output[128];SvOutput taken=sv_app_take_output(app,sv_app_view(app).generation,output,sizeof(output));
    assert(!taken.size);
}
static void form_stance(SvApp *app,int stance)
{
    unsigned char output[128],expected[]={155,13,0,(unsigned char)stance,0,0,0,0,0,0,0};
    SvOutput taken=sv_app_take_output(app,sv_app_view(app).generation,output,sizeof(output));
    if(taken.size!=sizeof(expected))fprintf(stderr,"form stance%d output%zu context%d notice%s\n",stance,taken.size,sv_app_view(app).context,sv_app_view(app).notice);
    assert(taken.result==SV_OK&&taken.size==sizeof(expected)&&!memcmp(output,expected,sizeof(expected)));
    form_empty(app);
}
static void form_seed(SvApp *app,const SvPreferences *base)
{
    const int version[]={4,9,4,0,0,0};assert(sv_app_open(app,version)==SV_OK);
    uint64_t generation=sv_app_view(app).generation;
    assert(sv_app_set_input_preferences(app,generation,base)==SV_OK);
    SvContactSetup setup={.race_count=1,.class_count=1,.trait_count=1};
    assert(sv_app_set_character_setup(app,generation,&setup)==SV_OK);
    const unsigned char identity[]={26,0,0,0,0,0,0,0,0,0,0,0,0,0,1,'T',0};
    app_feed(app,identity,sizeof(identity));
    unsigned char bytes[256],*at=bytes;
    *at++=154;app_word(&at,10);app_word(&at,65535);app_word(&at,1);app_word(&at,13);
    app_number(&at,UINT32_C(0x08000000));*at++=0;
    const char strings[]="Stance\0Stance\0Change stance\0";
    memcpy(at,strings,sizeof(strings)-1);at+=sizeof(strings)-1;
    app_feed(app,bytes,(size_t)(at-bytes));at=bytes;
    *at++=65;app_number(&at,10);app_number(&at,1000);app_number(&at,0);app_number(&at,0);
    *at++=0;app_number(&at,13);app_feed(app,bytes,(size_t)(at-bytes));
}
typedef struct { bool capture;size_t events,message,input; } FormMacroOrder;
static uint64_t form_order_time(void *context) { (void)context;return 1; }
static void form_order(void *context,SvPresentationEvent event)
{
    FormMacroOrder *order=context;if(!order->capture)return;
    ++order->events;
    if(event.origin==SV_PRESENT_MESSAGE&&!order->message)order->message=order->events;
    if(event.origin==SV_PRESENT_INPUT&&!order->input)order->input=order->events;
}
static void form_stance_pair(SvApp *app)
{
    unsigned char output[128];
    const unsigned char expected[]={155,13,0,2,0,0,0,0,0,0,0,155,13,0,1,0,0,0,0,0,0,0};
    SvOutput taken=sv_app_take_output(app,sv_app_view(app).generation,output,sizeof(output));
    assert(taken.result==SV_OK&&taken.size==sizeof(expected)&&!memcmp(output,expected,sizeof(expected)));
    form_empty(app);
}
static void form_macro_integration(void)
{
    char user[]="/tmp/sv-c024-form-XXXXXX",bundled[]="/tmp/sv-c024-form-lib-XXXXXX",path[4096];
    assert(mkdtemp(user)&&mkdtemp(bundled));
    assert(snprintf(path,sizeof(path),"%s/user",user)>0&&!mkdir(path,0700));
    assert(snprintf(path,sizeof(path),"%s/user",bundled)>0&&!mkdir(path,0700));
    form_write(user,"base.prf","A:maa\nP:x\n");
    form_write(user,"T.prf","A:maa\nP:x\n?:mac\n#:Player restored\n");
    /* Keep body bytes exact: this is a game-encoded Latin1 byte, not UTF8. */
    const char *wolf="W\351lf",*wolf_file="T^W\351lf.prf";
    form_write(user,wolf_file,"%:wolf-extra.prf\nA:mab\nP:x\n?:mac\n!:mab\n#:Wolf loaded\n!:mac\n");
    form_write(user,"wolf-extra.prf","A:mac\nP:y\n?:mac\n");
    form_write(bundled,"T^Bear.prf","A:mac\nP:x\n");
    SvSettingsOptions options;sv_settings_options_defaults(&options);
    assert(sv_settings_option_set(&options,"load_form_macros",true));
    SvPreferences *base=sv_preferences_create(user,bundled,&options);assert(base);
    SvPreferenceContext ctx=sv_preferences_default_context();ctx.generation=1;ctx.macro_only=true;
    assert(sv_preferences_load(base,SV_OPTION_SHARED,"base.prf",SV_PREF_OPTIONAL,&ctx).status==SV_PREF_CLEAN);
    size_t original_count=sv_preferences_macro_count(base);
    /* The loader retains prior effects, suppresses ? (including includes),
     * and returns a private cumulative snapshot without modifying base. */
    SvPreferenceResult result;
    SvPreferences *candidate=sv_preferences_form_macros(base,"T",wolf,&ctx,&result);
    assert(candidate&&result.status==SV_PREF_CLEAN&&result.files==2);
    assert(sv_preferences_macro_count(base)==original_count);
    size_t actions=0,messages=0;
    for(size_t i=0;i<sv_preferences_effect_count(candidate);++i) {
        const SvPreferenceEffect *effect=sv_preferences_effect(candidate,i);
        actions+=effect->kind==SV_PREF_ACTION;messages+=effect->kind==SV_PREF_MESSAGE;
        assert(effect->generation==1&&effect->in_game);
    }
    assert(actions==2&&messages==1);
    SvPreferences *missing=sv_preferences_form_macros(candidate,"T","Missing",&ctx,&result);
    assert(missing&&result.status==SV_PREF_CLEAN&&!result.files&&
        sv_preferences_effect_count(missing)==sv_preferences_effect_count(candidate));
    sv_preferences_destroy(missing);sv_preferences_destroy(candidate);
    SvApp *app=sv_app_create((SvAlertSink){0});assert(app);
    SvMessageHistory *history=sv_message_history_create();assert(history);
    assert(sv_app_set_message_history(app,history)==SV_OK);
    form_seed(app,base);
    FormMacroOrder order={0};assert(sv_app_observe(app,(SvPresentationObserver){.context=&order,.now=form_order_time,.changed=form_order})==SV_OK);
    form_body(app,wolf);form_empty(app); /* ! must wait for actual live adoption. */
    order.capture=true;
    assert(sv_app_set_form_macros_ready(app,sv_app_view(app).generation,true)==SV_OK);
    order.capture=false;
    assert(order.message&&order.input&&order.message<order.input);
    SvStep pumped=sv_app_step(app,64);assert(pumped.result==SV_OK||pumped.result==SV_WAITING);
    form_stance_pair(app);
    size_t count=sv_message_history_count(history,SV_MESSAGES_ALL);assert(count==1);
    form_body(app,wolf);form_empty(app);assert(sv_message_history_count(history,SV_MESSAGES_ALL)==count);
    app_key(app,'x');form_stance(app,1);
    form_body(app,"Missing");form_empty(app);app_key(app,'x');form_stance(app,1);
    form_body(app,"Player");form_empty(app);app_key(app,'x');form_stance(app,0);
    app_key(app,'y');form_stance(app,2); /* Player load overlays, never wipes unrelated triggers. */
    assert(sv_preferences_macro_count(base)==original_count);
    assert(sv_app_close(app)==SV_OK);
    assert(sv_settings_option_set(sv_preferences_options_mutable(base),"load_form_macros",false));
    form_seed(app,base);
    assert(sv_app_set_form_macros_ready(app,sv_app_view(app).generation,true)==SV_OK);
    form_body(app,wolf);form_empty(app);app_key(app,'x');form_stance(app,0);
    assert(sv_settings_option_set(sv_preferences_options_mutable(base),"load_form_macros",true));
    form_body(app,wolf);form_empty(app);app_key(app,'x');form_stance(app,0);
    form_body(app,"Bear");form_empty(app);app_key(app,'x');form_stance(app,2);
    assert(sv_app_close(app)==SV_OK);
    form_seed(app,base);form_body(app,wolf);form_empty(app);
    assert(sv_app_set_form_macros_ready(app,sv_app_view(app).generation,true)==SV_OK);
    pumped=sv_app_step(app,64);assert(pumped.result==SV_OK||pumped.result==SV_WAITING);
    form_stance_pair(app); /* Generation reset must forget the prior body. */
    assert(sv_app_destroy(app)==SV_OK);sv_message_history_destroy(history);sv_preferences_destroy(base);
    form_remove(user,"base.prf");form_remove(user,"T.prf");form_remove(user,wolf_file);
    form_remove(user,"wolf-extra.prf");form_remove(bundled,"T^Bear.prf");
    assert(snprintf(path,sizeof(path),"%s/user",user)>0&&!rmdir(path)&&!rmdir(user));
    assert(snprintf(path,sizeof(path),"%s/user",bundled)>0&&!rmdir(path)&&!rmdir(bundled));
    puts("C024 form macros: Various/body guard, shared fallback, physical overrides, Player and generation reset PASS");
}
