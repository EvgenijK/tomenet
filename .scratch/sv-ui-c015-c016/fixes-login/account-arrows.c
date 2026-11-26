#include "settings/config.h"
#include "login/flow-internal.h"
#include "login/account/credentials.h"
#include "login/characters/native-login.h"
#include <stdio.h>
#include <string.h>

int main(int argc,char **argv)
{
    if(argc!=2)return 2;
    if(!strcmp(argv[1],"account-default") || !strcmp(argv[1],"account-explicit")) {
        SvSettingsConfig cfg;
        sv_settings_config_defaults(&cfg);
        bool explicit_name=!strcmp(argv[1],"account-explicit");
        if(explicit_name) {
            const char text[]="nick SavedExample\n";
            if(sv_settings_config_parse(&cfg,text,sizeof(text)-1)!=SV_SETTINGS_CONFIG_OK)return 2;
        }
        SvLoginFlow *flow=sv_login_flow_create((SvEndpointOptions){.account=*cfg.nick?cfg.nick:NULL});
        if(!flow)return 2;
        SvCredentialInput input;
        SvCredentialPresentation view;
        sv_credentials_begin(&input,&flow->endpoint,flow->account,flow->password);
        sv_credentials_view(&input,&view);
        bool okay=explicit_name?!strcmp(view.account,"SavedExample"):!view.account[0];
        printf("%s expected=%s actual=%s\n",okay?"PASS":"FAIL",explicit_name?"SavedExample":"empty",view.account);
        /* This isolated process has no vault lookup or network attempt. */
        return okay?0:1;
    }
    if(!strcmp(argv[1],"arrows-repeat")) {
        SvCharacterViewport viewport={0};
        SvCharacterLayout layout=sv_character_layout(sv_character_shell_layout(1024,768,0),0);
        SvLoginCommand command={0};
        SDL_Event event={.type=SDL_EVENT_KEY_DOWN};
        event.key.key=SDLK_DOWN;
        bool activate=sv_native_character_command(&event,layout,&viewport,5,5,&command);
        if(activate || viewport.selected!=1)return 2;
        event.key.repeat=true;
        activate=sv_native_character_command(&event,layout,&viewport,5,5,&command);
        bool okay=!activate && viewport.selected==2;
        for(int i=0;i<20;++i)okay &= !sv_native_character_command(&event,layout,&viewport,5,5,&command);
        okay &= viewport.selected==4;
        event.key.key=SDLK_UP;
        okay &= !sv_native_character_command(&event,layout,&viewport,5,5,&command) && viewport.selected==3;
        event.key.key=SDLK_RETURN;
        okay &= !sv_native_character_command(&event,layout,&viewport,5,5,&command) && viewport.selected==3;
        event.key.key=SDLK_TAB;
        okay &= !sv_native_character_command(&event,layout,&viewport,5,5,&command) && viewport.focus==0;
        event.type=SDL_EVENT_KEY_UP;event.key.key=SDLK_DOWN;
        okay &= !sv_native_character_command(&event,layout,&viewport,5,5,&command) && viewport.selected==3;
        event.type=SDL_EVENT_KEY_DOWN;event.key.repeat=false;event.key.key=SDLK_RETURN;
        okay &= sv_native_character_command(&event,layout,&viewport,5,5,&command) && command.kind==SV_LOGIN_COMMAND_CHOOSE && command.slot==3;
        printf("%s initial_down=1 repeat_bounds_up_enter_tab_release=checked final_selected=%zu activated=%d\n",okay?"PASS":"FAIL",viewport.selected,activate);
        return okay?0:1;
    }
    return 2;
}
