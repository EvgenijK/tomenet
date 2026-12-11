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
        printf("%s initial_down=1 repeated_down=%zu expected=2 activated=%d\n",okay?"PASS":"FAIL",viewport.selected,activate);
        return okay?0:1;
    }
    return 2;
}
