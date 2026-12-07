#include "ui/widget-settings.h"
#include "ui/hud.h"

void sv_widget_settings_reset(SvWidgetSettingsUi *ui)
{
    *ui=(SvWidgetSettingsUi){0};
}

void sv_widget_settings_open(SvWidgetSettingsUi *ui,uint64_t generation)
{
    *ui=(SvWidgetSettingsUi){.layer=SV_WIDGET_SETTINGS_MENU,.generation=generation,.focus=SV_WIDGET_UI_SETTING};
}

void sv_widget_settings_invalidate_layout(SvWidgetSettingsUi *ui)
{
    ui->layout_valid=false;
    ui->pointer_valid=false;
}

bool sv_widget_settings_active(const SvWidgetSettingsUi *ui)
{
    return ui->layer!=SV_WIDGET_SETTINGS_CLOSED;
}

unsigned sv_widget_settings_visibility(const SvWidgetSettingsUi *ui,unsigned committed)
{
    return (ui->layer==SV_WIDGET_SETTINGS_PANEL || ui->layer==SV_WIDGET_SETTINGS_DIRTY)
        ? ui->draft : committed;
}

static void show_layer(SvWidgetSettingsUi *ui,SvWidgetSettingsLayer layer,int focus)
{
    ui->layer=layer;
    ui->focus=focus;
    ui->layout_valid=false;
}

static void close_panel(SvWidgetSettingsUi *ui)
{
    ui->status=NULL;
    show_layer(ui,SV_WIDGET_SETTINGS_MENU,SV_WIDGET_UI_SETTING);
}

static unsigned changed(const SvWidgetSettingsUi *ui)
{
    return ui->opening ^ ui->draft;
}

static void save_panel(SvWidgetSettingsUi *ui,unsigned *committed,const SvFilePath *target)
{
    if (!changed(ui)) return;
    if (!ui->file_opening_valid)
        ui->file_opening_valid=sv_settings_config_read_widget_visibility(target,&ui->file_opening);
    SvFileResult result=ui->file_opening_valid
        ? sv_settings_config_save_widget_visibility(target,ui->file_opening,ui->draft,changed(ui))
        : SV_FILE_IO;
    if (result==SV_FILE_OK) {
        *committed=ui->draft;
        close_panel(ui);
    } else {
        ui->status=result==SV_FILE_CONFLICT
            ? "CFG changed elsewhere. Changes were not saved."
            : "Could not save right panel settings.";
    }
}

static void activate(SvWidgetSettingsUi *ui,unsigned *committed,const SvFilePath *target,int control)
{
    switch (ui->layer) {
    case SV_WIDGET_SETTINGS_MENU:
        if (control==SV_WIDGET_UI_CLOSE) {
            sv_widget_settings_reset(ui);
        } else {
            ui->opening=ui->draft=*committed;
            ui->file_opening_valid=sv_settings_config_read_widget_visibility(target,&ui->file_opening);
            ui->status=ui->file_opening_valid?NULL:"Could not read the client CFG.";
            show_layer(ui,SV_WIDGET_SETTINGS_PANEL,SV_WIDGET_MESSAGES);
        }
        break;
    case SV_WIDGET_SETTINGS_PANEL:
        if (control<SV_WIDGET_UI_SAVE) {
            ui->draft^=1u<<control;
            if (ui->file_opening_valid) ui->status=NULL;
        } else if (control==SV_WIDGET_UI_SAVE) {
            save_panel(ui,committed,target);
        } else if (control==SV_WIDGET_UI_CANCEL || !changed(ui)) {
            close_panel(ui);
        } else {
            show_layer(ui,SV_WIDGET_SETTINGS_DIRTY,SV_WIDGET_UI_BACK);
        }
        break;
    case SV_WIDGET_SETTINGS_DIRTY:
        if (control==SV_WIDGET_UI_SAVE) save_panel(ui,committed,target);
        else if (control==SV_WIDGET_UI_DISCARD) close_panel(ui);
        else show_layer(ui,SV_WIDGET_SETTINGS_PANEL,SV_WIDGET_UI_CLOSE);
        break;
    case SV_WIDGET_SETTINGS_CLOSED:
        break;
    }
}

static bool enabled(const SvWidgetSettingsUi *ui, int id)
{
    return ui->layer != SV_WIDGET_SETTINGS_PANEL || id != SV_WIDGET_UI_SAVE || changed(ui);
}

static int pointed_control(const SvWidgetSettingsUi *ui)
{
    if (!ui->pointer_valid || !ui->layout_valid) return -1;
    for (size_t i = 0; i < ui->layout.count; ++i) {
        const SvUiControl *control = &ui->layout.controls[i];
        if (enabled(ui, control->id) && SDL_PointInRectFloat(&ui->pointer, &control->bounds))
            return control->id;
    }
    return -1;
}

static const SvWidgetUiFooter *layer_footer(const SvWidgetSettingsConfig *config,
    SvWidgetSettingsLayer layer)
{
    return layer == SV_WIDGET_SETTINGS_PANEL ? &config->panel.footer : &config->unsaved.footer;
}

static void move_focus(SvWidgetSettingsUi *ui, const SvWidgetSettingsConfig *config, int step)
{
    int order[SV_WIDGET_COUNT + 3], count = 0;
    if (ui->layer == SV_WIDGET_SETTINGS_MENU) {
        order[count++] = SV_WIDGET_UI_SETTING;
    } else {
        if (ui->layer == SV_WIDGET_SETTINGS_PANEL) {
            for (size_t i = 0; i < SV_WIDGET_COUNT; ++i) order[count++] = config->panel.rows[i];
        }
        const SvWidgetUiFooter *footer = layer_footer(config, ui->layer);
        for (int i = 0; i < footer->count; ++i) order[count++] = footer->buttons[i].id;
    }
    order[count++] = SV_WIDGET_UI_CLOSE;
    int index = 0;
    while (index < count && order[index] != ui->focus) ++index;
    do {
        index = (index + step + count) % count;
    } while (!enabled(ui, order[index]));
    ui->focus = order[index];
}

void sv_widget_settings_event(SvWidgetSettingsUi *ui, unsigned *committed,
    const SvFilePath *target, const SvWidgetSettingsConfig *config, const SDL_Event *event)
{
    if (!sv_widget_settings_active(ui)) return;
    if (event->type == SDL_EVENT_MOUSE_MOTION) {
        ui->pointer = (SDL_FPoint){event->motion.x, event->motion.y};
        ui->pointer_valid = true;
        return;
    }
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        ui->pointer = (SDL_FPoint){event->button.x, event->button.y};
        ui->pointer_valid = true;
        if (!ui->layout_valid) return;
        if (!SDL_PointInRectFloat(&ui->pointer, &ui->layout.frame)) {
            if (ui->layer == SV_WIDGET_SETTINGS_PANEL && !changed(ui)) sv_widget_settings_reset(ui);
            else activate(ui, committed, target, SV_WIDGET_UI_CLOSE);
            return;
        }
        int control = pointed_control(ui);
        if (event->button.button == SDL_BUTTON_LEFT && control >= 0) {
            ui->focus = control;
            activate(ui, committed, target, control);
        }
        return;
    }
    if (event->type != SDL_EVENT_KEY_DOWN) return;
    SDL_Keycode key = event->key.key;
    SDL_Keymod mod = event->key.mod;
    if (mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) return;
    if (key == SDLK_TAB || key == SDLK_UP || key == SDLK_DOWN || key == SDLK_LEFT || key == SDLK_RIGHT) {
        int step = (key == SDLK_UP || key == SDLK_LEFT || (key == SDLK_TAB && (mod & SDL_KMOD_SHIFT))) ? -1 : 1;
        move_focus(ui, config, step);
    } else if (!event->key.repeat) {
        if (key == SDLK_ESCAPE) activate(ui, committed, target, SV_WIDGET_UI_CLOSE);
        else if ((key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) && enabled(ui, ui->focus))
            activate(ui, committed, target, ui->focus);
        else if (ui->layer == SV_WIDGET_SETTINGS_MENU && key == SDLK_E)
            activate(ui, committed, target, SV_WIDGET_UI_SETTING);
    }
}

static SDL_FRect area(SDL_FRect parent, SDL_FRect logical, float scale)
{
    return (SDL_FRect){parent.x + logical.x * scale, parent.y + logical.y * scale,
        logical.w * scale, logical.h * scale};
}

static float panel_status_top(const SvWidgetSettingsConfig *config)
{
    return config->panel.row.y + SV_WIDGET_COUNT * (config->panel.row.h + config->panel.row_gap);
}

static float footer_top(const SvWidgetSettingsUi *ui, const SvWidgetSettingsConfig *config)
{
    if (ui->layer == SV_WIDGET_SETTINGS_PANEL)
        return panel_status_top(config) + config->panel.status_height + config->panel.footer_gap;
    return config->unsaved.message.y + config->unsaved.message.h + config->unsaved.footer_gap;
}

static void add_control(SvWidgetSettingsUi *ui, int id, SDL_FRect logical, float scale)
{
    SvWidgetSettingsLayout *layout = &ui->layout;
    layout->controls[layout->count++] = (SvUiControl){
        .id = id, .bounds = area(layout->frame, logical, scale), .enabled = enabled(ui, id)
    };
}

static void layout_controls(SvWidgetSettingsUi *ui, const SvWidgetSettingsConfig *config,
    SDL_FRect frame, float scale)
{
    ui->layout = (SvWidgetSettingsLayout){.frame = frame};
    add_control(ui, SV_WIDGET_UI_CLOSE, (SDL_FRect){
        config->width - config->close_width - 1, 1, config->close_width, config->header_height - 2
    }, scale);
    if (ui->layer == SV_WIDGET_SETTINGS_MENU) {
        add_control(ui, SV_WIDGET_UI_SETTING, config->menu.entry, scale);
        return;
    }
    bool panel = ui->layer == SV_WIDGET_SETTINGS_PANEL;
    if (panel) {
        SDL_FRect row = config->panel.row;
        for (size_t i = 0; i < SV_WIDGET_COUNT; ++i) {
            add_control(ui, config->panel.rows[i], row, scale);
            row.y += row.h + config->panel.row_gap;
        }
    }
    const SvWidgetUiFooter *footer = layer_footer(config, ui->layer);
    float x = footer->inset;
    if (panel) {
        x = config->width - footer->inset - footer->gap * (footer->count - 1);
        for (int i = 0; i < footer->count; ++i) x -= footer->buttons[i].width;
    }
    for (int i = 0; i < footer->count; ++i) {
        add_control(ui, footer->buttons[i].id,
            (SDL_FRect){x, footer_top(ui, config), footer->buttons[i].width, footer->height}, scale);
        x += footer->buttons[i].width + footer->gap;
    }
}

static const char *button_label(int id)
{
    switch (id) {
    case SV_WIDGET_UI_SAVE: return "Save";
    case SV_WIDGET_UI_CANCEL: return "Cancel";
    case SV_WIDGET_UI_CLOSE: return "X";
    case SV_WIDGET_UI_DISCARD: return "Discard changes";
    case SV_WIDGET_UI_BACK: return "Back";
    default: return "";
    }
}

static bool draw_control(const SvWidgetSettingsUi *ui, const SvWidgetSettingsConfig *config,
    SDL_Renderer *renderer, SvFont *font, SvUiControl control, int hover, float scale)
{
    SDL_Color text;
    bool focused = control.id == ui->focus, hovered = control.id == hover;
    if (control.id < SV_WIDGET_COUNT) {
        bool on = (ui->draft & (1u << control.id)) != 0;
        SvUiPaint paint = on ? config->toggle_on : config->toggle_off;
        SDL_FRect toggle = area(control.bounds, config->panel.toggle, scale);
        return sv_ui_control_draw(renderer, control, &config->row, hovered, focused, &text) &&
            sv_ui_label(renderer, font, area(control.bounds, config->panel.label, scale),
                sv_widget_fields[control.id].label, config->label_size, scale, text, false) &&
            sv_ui_box(renderer, toggle, paint.background, paint.border) &&
            sv_ui_label(renderer, font, toggle, on ? "On" : "Off", config->small_size, scale, paint.text, true);
    }
    if (control.id == SV_WIDGET_UI_SETTING) {
        return sv_ui_control_draw(renderer, control, &config->menu_entry, hovered, focused, &text) &&
            sv_ui_label(renderer, font, area(control.bounds, config->menu.shortcut, scale),
                "e", config->label_size, scale, config->gold, true) &&
            sv_ui_label(renderer, font, area(control.bounds, config->menu.label, scale),
                "Setting", config->label_size, scale, text, false) &&
            sv_ui_label(renderer, font, area(control.bounds, config->menu.indicator, scale),
                "OPEN", config->hint_size, scale, config->muted, true);
    }
    return sv_ui_control_draw(renderer, control, &config->button, hovered, focused, &text) &&
        sv_ui_label(renderer, font, control.bounds, button_label(control.id),
            config->button_size, scale, text, true);
}

static bool backdrop(SDL_Renderer *renderer, SDL_FRect output, SDL_Color colour, int opacity)
{
    SDL_BlendMode blend;
    if (!SDL_GetRenderDrawBlendMode(renderer, &blend) ||
        !SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND)) return false;
    colour.a = (Uint8)opacity;
    bool ok = sv_ui_fill(renderer, output, colour);
    return SDL_SetRenderDrawBlendMode(renderer, blend) && ok;
}

static bool draw_frame(const SvWidgetSettingsUi *ui, const SvWidgetSettingsConfig *config,
    SDL_Renderer *renderer, SvFont *font, const char *title, float scale)
{
    SDL_FRect frame = ui->layout.frame;
    float w = config->width, h = config->header_height;
    bool painted = ui->layer == SV_WIDGET_SETTINGS_DIRTY
        ? sv_hud_dialog_frame(renderer, frame, scale, h*scale, &config->dialogs.frame)
        : sv_ui_box(renderer, frame, config->frame, config->border) &&
        sv_ui_fill(renderer, area(frame, (SDL_FRect){1, 1, w-2, h-2}, scale), config->header) &&
        sv_ui_fill(renderer, area(frame, (SDL_FRect){1, h-1, w-2, 1}, scale), config->border);
    return painted &&
        sv_ui_label(renderer, font, area(frame, (SDL_FRect){
            config->title_inset, 0, w - config->title_inset - config->close_width - 5, h-1
        }, scale), title, config->title_size, scale, config->gold, false);
}

static bool draw_content(const SvWidgetSettingsUi *ui, const SvWidgetSettingsConfig *config,
    SDL_Renderer *renderer, SvFont *font, float scale)
{
    SDL_FRect frame = ui->layout.frame;
    if (ui->layer == SV_WIDGET_SETTINGS_MENU) {
        return sv_ui_label(renderer, font, area(frame, config->menu.online, scale),
                "ONLINE / GAME CONTINUES", config->hint_size, scale, config->online, true) &&
            sv_ui_label(renderer, font, area(frame, config->menu.hint, scale),
                "Enter opens / Esc closes", config->hint_size, scale, config->muted, false);
    }
    if (ui->layer == SV_WIDGET_SETTINGS_PANEL) {
        SDL_FRect section = area(frame, config->panel.section, scale);
        SvUiPaint paint = config->section_label;
        SDL_FRect status = {config->panel.status_inset, panel_status_top(config),
            config->width - config->panel.status_inset - config->panel.footer.inset,
            config->panel.status_height};
        return sv_ui_box(renderer, section, paint.background, paint.border) &&
            sv_ui_label(renderer, font, section, "Right panel", config->button_size, scale, paint.text, true) &&
            (!ui->status || sv_ui_label(renderer, font, area(frame, status, scale),
                ui->status, config->small_size, scale, config->notice, false));
    }
    return sv_ui_label(renderer, font, area(frame, config->unsaved.message, scale),
        ui->status ? ui->status : "Save changes before closing Settings?",
        config->button_size, scale, config->ink, false);
}

bool sv_widget_settings_draw(SvWidgetSettingsUi *ui, const SvWidgetSettingsConfig *config,
    SDL_Renderer *renderer, SvFont *font, float scale)
{
    if (!sv_widget_settings_active(ui)) return true;
    int width, height;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height)) return false;
    float logical_height = config->menu.height;
    int opacity = config->menu.dim_opacity;
    const char *title = "GAME MENU";
    if (ui->layer == SV_WIDGET_SETTINGS_PANEL) {
        logical_height = footer_top(ui, config) + config->panel.footer.height + config->panel.bottom_inset;
        opacity = config->panel.dim_opacity;
        title = "Settings";
    } else if (ui->layer == SV_WIDGET_SETTINGS_DIRTY) {
        logical_height = footer_top(ui, config) + config->unsaved.footer.height + config->unsaved.bottom_inset;
        opacity = config->unsaved.dim_opacity;
        title = "Unsaved settings";
    }
    float margin = 2 * config->outer_margin;
    scale = SDL_min(scale, SDL_min((width - margin) / config->width, (height - margin) / logical_height));
    if (scale <= 0) {
        sv_widget_settings_invalidate_layout(ui);
        return true;
    }
    float w = config->width * scale, h = logical_height * scale;
    layout_controls(ui, config, (SDL_FRect){(width-w)/2, (height-h)/2, w, h}, scale);
    ui->layout_valid = true;
    int hover = pointed_control(ui);
    bool ok = backdrop(renderer, (SDL_FRect){0, 0, width, height}, config->backdrop, opacity) &&
        draw_frame(ui, config, renderer, font, title, scale) &&
        draw_content(ui, config, renderer, font, scale);
    for (size_t i = 0; ok && i < ui->layout.count; ++i)
        ok = draw_control(ui, config, renderer, font, ui->layout.controls[i], hover, scale);
    if (!ok) sv_widget_settings_invalidate_layout(ui);
    return ok;
}
