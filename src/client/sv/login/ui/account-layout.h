#ifndef SV_ACCOUNT_LOGIN_LAYOUT_H
#define SV_ACCOUNT_LOGIN_LAYOUT_H

#include "login/ui/account-config.h"
#include "login/ui/login-layout.h"

typedef struct {
    SvLoginRect account, password, reveal, submit, status, guide, account_back;
    SvLoginRect heading, footer;
} SvLoginFormLayout;

static inline SvLoginFormLayout sv_login_form_layout(const SvAccountLoginUi *ui,
    SvLoginLayout shell, float height)
{
    SvLoginRect p = shell.panel;
    float width = SDL_min(ui->max_width, p.w - 2*ui->side_inset);
    float x = p.x + (p.w - width)/2;
    float y = p.y + (height <= ui->short_height ? ui->compact_top : ui->regular_top);
    float password_y = y + ui->field_height + ui->field_gap;
    float submit_y = password_y + ui->field_height + ui->submit_gap;
    float footer_y = p.y + p.h - ui->footer_height;
    float status_y = submit_y + ui->status_top;
    return (SvLoginFormLayout){
        .account = {x,y,width,ui->field_height},
        .password = {x,password_y,width,ui->field_height},
        .reveal = {x+width-ui->reveal_inset-ui->reveal_width,password_y,ui->reveal_width,ui->field_height},
        .submit = {x,submit_y,width,ui->action_height},
        .account_back = {p.x+ui->footer_inset,footer_y+ui->back_top,ui->back_width,ui->action_height},
        .status = {x,status_y,width,SDL_clamp(footer_y-status_y,0,ui->status_height)},
        .guide = {x,submit_y+ui->guide_intro_top+ui->tip_step,ui->guide_width,ui->guide_height},
        .heading = {p.x,p.y,p.w,ui->heading_height},
        .footer = {p.x,footer_y,p.w,ui->footer_height}
    };
}

#endif
