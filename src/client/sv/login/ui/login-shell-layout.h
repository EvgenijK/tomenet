#ifndef SV_LOGIN_SHELL_LAYOUT_H
#define SV_LOGIN_SHELL_LAYOUT_H

#include "login/ui/account-layout.h"
#include "login/ui/login-shell-config.h"

static inline SvLoginRect sv_login_exit_button(const SvLoginShellUi *ui, float width, float height)
{
    const SvLoginExitUi *button = &ui->exit_button;
    return (SvLoginRect){width-button->right-button->width,height-button->bottom-button->height,
                         button->width,button->height};
}

static const char *const sv_login_link_labels[] = {
    "TomeNET website", "Discord chat", "IRC channel", "Official Guide", "Tangar's Ru Guide", "Github"
};

typedef struct {
    SvLoginRect chronicle;
    SvLoginRect icons[SDL_arraysize(sv_login_link_labels)];
    SvLoginRect hits[SDL_arraysize(sv_login_link_labels)];
} SvLoginSideLayout;

/* A single arrangement supplies the Chronicle viewport and the visible link
 * controls, including their full pointer targets. */
static inline SvLoginSideLayout sv_login_side_layout(const SvLoginShellUi *ui,
    SvLoginLayout shell, float width, float height)
{
    SvLoginSideLayout layout = {0};
    const SvLoginLinksUi *links = &ui->links;
    float x, y, size, dx = 0, dy = 0;
    if (shell.compact) {
        size = links->compact_size;
        dx = size + links->compact_gap;
        x = (width - (SDL_arraysize(layout.icons) - 1)*dx - size)/2;
        y = height - shell.bottom_margin - size;
    } else {
        const SvChronicleUi *chronicle = &ui->chronicle;
        float side = SDL_clamp(shell.panel.x - chronicle->panel_gap - chronicle->outer_margin,0,chronicle->max_width);
        layout.chronicle = (SvLoginRect){shell.panel.x-chronicle->panel_gap-side,shell.panel.y,side,shell.panel.h};
        size = links->size;
        dy = size + links->gap;
        x = shell.panel.x + shell.panel.w + links->left;
        /* On short widescreen windows keep the last link clear of EXIT. */
        float exit_top = sv_login_exit_button(ui,width,height).y;
        y = SDL_max(0,SDL_min(shell.panel.y + links->top,exit_top-SDL_arraysize(layout.icons)*dy));
    }
    for (size_t i = 0; i < SDL_arraysize(layout.icons); ++i) {
        layout.icons[i] = layout.hits[i] = (SvLoginRect){x+i*dx,y+i*dy,size,size};
        if (!shell.compact)
            layout.hits[i].w += links->label_gap + strlen(sv_login_link_labels[i])*links->label_size*.62f;
    }
    return layout;
}

typedef struct {
    SvLoginRect card, status, cancel, retry;
} SvContactLayout;

static inline SvContactLayout sv_login_contact_layout(const SvLoginStateUi *ui, SvLoginFormLayout form)
{
    SvLoginRect field = form.account;
    return (SvContactLayout){
        .card = {field.x-ui->inset,field.y-ui->contact_top,field.w+2*ui->inset,ui->contact_height},
        .status = {field.x,field.y+ui->contact_status_top,field.w,ui->contact_status_height},
        .cancel = {form.account_back.x,form.footer.y+ui->cancel_top,ui->cancel_width,ui->cancel_height},
        .retry = {field.x,field.y+ui->retry_top,field.w,ui->retry_height}
    };
}

static inline SvLoginRect sv_login_state_card(const SvLoginStateUi *ui, SvLoginRect panel)
{
    float margin = ui->panel_margin;
    return (SvLoginRect){panel.x+margin,panel.y+margin,panel.w-2*margin,panel.h-2*margin};
}

#endif
