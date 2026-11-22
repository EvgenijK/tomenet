#ifndef SV_ENDPOINT_RUN_H
#define SV_ENDPOINT_RUN_H
#include "login/options.h"
#include "protocol/lifecycle.h"
int sv_endpoint_run(SvEndpointOptions options);
/* Runs the moved preparation's same app/socket/resources. frames=0 is ordinary
 * interactive lifetime; optional BMP capture observes the final native frame. */
SvLiveControl sv_session_preparation_run_live(SvSessionPreparation *,int frames,const char *capture_path);
int sv_session_preparation_run_native(SvSessionPreparation *,int frames,const char *capture_path);
#endif
