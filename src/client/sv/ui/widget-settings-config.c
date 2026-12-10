#include "ui/widget-settings-config.h"

#include <errno.h>
#include <jansson.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const char builtin[] = {
#include "widget-settings-default.inc"
};

enum { UI_SCHEMA = 1, UI_CONFIG_LIMIT = 128 * 1024, UI_METRIC_LIMIT = 2048 };

typedef struct {
    char *text;
    size_t size;
    bool ok;
} Diagnostic;

static void issue(Diagnostic *d, const char *format, ...)
{
    if (!d->ok) return;
    d->ok = false;
    va_list args;
    va_start(args, format);
    vsnprintf(d->text, d->size, format, args);
    va_end(args);
}

typedef struct {
    const char *key;
    int *out;
    int minimum, maximum;
} Metric;

static void metrics(Diagnostic *d, json_t *object, const char *section,
    const Metric *fields, size_t count)
{
    for (size_t i = 0; d->ok && i < count; ++i) {
        const Metric *f = &fields[i];
        json_t *value = json_object_get(object, f->key);
        json_int_t number = json_integer_value(value);
        if (!json_is_integer(value) || number < f->minimum || number > f->maximum)
            issue(d, "%s.%s: expected integer %d..%d", section, f->key, f->minimum, f->maximum);
        else
            *f->out = (int)number;
    }
}

static SDL_FRect bounds(Diagnostic *d, json_t *object, const char *section, const char *key)
{
    json_t *array = json_object_get(object, key);
    int xywh[4] = {0};
    bool valid = json_array_size(array) == 4;
    for (size_t i = 0; valid && i < 4; ++i) {
        json_t *value = json_array_get(array, i);
        json_int_t number = json_integer_value(value);
        valid = json_is_integer(value) && number >= (i < 2 ? 0 : 1) && number <= UI_METRIC_LIMIT;
        if (valid) xywh[i] = (int)number;
    }
    if (!valid) issue(d, "%s.%s: expected [x, y, width, height]", section, key);
    return (SDL_FRect){xywh[0], xywh[1], xywh[2], xywh[3]};
}

static int digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static SDL_Color colour(Diagnostic *d, json_t *value, const char *section, const char *key)
{
    const char *text = json_string_value(value);
    size_t length = text ? strlen(text) : 0;
    if ((length == 7 || length == 9) && *text == '#') {
        Uint8 rgba[4] = {0, 0, 0, 255};
        size_t i = 1;
        for (; i < length; i += 2) {
            int high = digit(text[i]), low = digit(text[i + 1]);
            if (high < 0 || low < 0) break;
            rgba[i / 2] = (Uint8)(high * 16 + low);
        }
        if (i == length) return (SDL_Color){rgba[0], rgba[1], rgba[2], rgba[3]};
    }
    issue(d, "%s.%s: expected #RRGGBB, #RRGGBBAA, or a known colour name", section, key);
    return (SDL_Color){0};
}

static SDL_Color paint_colour(Diagnostic *d, json_t *palette, json_t *style,
    const char *name, const char *key)
{
    json_t *value = json_object_get(style, key);
    const char *text = json_string_value(value);
    if (text && *text != '#') value = json_object_get(palette, text);
    return colour(d, value, name, key);
}

static SvUiPaint paint(Diagnostic *d, json_t *palette, json_t *styles, const char *name)
{
    json_t *value = json_object_get(styles, name);
    if (!json_is_object(value)) {
        issue(d, "styles.%s: expected a style object", name);
        return (SvUiPaint){0};
    }
    char path[128];
    snprintf(path, sizeof(path), "styles.%s", name);
    SvUiPaint out;
    out.background = paint_colour(d, palette, value, path, "background");
    out.border = paint_colour(d, palette, value, path, "border");
    out.text = paint_colour(d, palette, value, path, "text");
    return out;
}

static SvUiStyle style(Diagnostic *d, json_t *palette, json_t *styles, const char *name)
{
    SvUiStyle result;
    result.normal = paint(d, palette, styles, name);
    result.hover = result.keyboard_focus = result.disabled = result.normal;
    json_t *states = json_object_get(json_object_get(styles, name), "states");
    if (states && !json_is_object(states)) issue(d, "styles.%s.states: expected an object", name);
    const char *key;
    json_t *value;
    json_object_foreach(states, key, value) {
        SvUiPaint *target = !strcmp(key, "hover") ? &result.hover :
            !strcmp(key, "keyboardFocus") ? &result.keyboard_focus :
            !strcmp(key, "disabled") ? &result.disabled : NULL;
        const char *reference = json_string_value(value);
        if (!target || !reference || !json_object_get(styles, reference)) {
            issue(d, "styles.%s.states.%s: expected a supported state and known style (got %s)",
                name, key, reference ? reference : "non-string");
            break;
        }
        *target = paint(d, palette, styles, reference);
    }
    return result;
}

void sv_ui_style_catalog_dispose(SvUiStyleCatalog *catalog)
{
    for (size_t i = 0; i < catalog->count; ++i) SDL_free(catalog->entries[i].name);
    SDL_free(catalog->entries);
    *catalog = (SvUiStyleCatalog){0};
}

static unsigned style_variants(json_t *definition)
{
    json_t *states = json_object_get(definition, "states");
    return (json_object_get(states, "hover") ? SV_UI_STYLE_HOVER : 0) |
        (json_object_get(states, "keyboardFocus") ? SV_UI_STYLE_FOCUS : 0) |
        (json_object_get(states, "disabled") ? SV_UI_STYLE_DISABLED : 0);
}

static void appearance(Diagnostic *d, json_t *root, SvWidgetSettingsConfig *out,
    SvUiStyleCatalog *catalog)
{
    json_t *palette = json_object_get(root, "colors");
    json_t *styles = json_object_get(root, "styles");
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"frame",&out->frame}, {"header",&out->header}, {"gold",&out->gold},
        {"ink",&out->ink}, {"muted",&out->muted}, {"border",&out->border},
        {"backdrop",&out->backdrop}, {"notice",&out->notice}, {"online",&out->online}
    };
    const char *key;
    json_t *value;
    json_object_foreach(palette, key, value) {
        (void)colour(d, value, "colors", key);
        if (!d->ok) return;
    }
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out = colour(d, json_object_get(palette, roles[i].key), "colors", roles[i].key);
    if (catalog) {
        size_t count = json_object_size(styles);
        catalog->entries = count ? SDL_calloc(count, sizeof(*catalog->entries)) : NULL;
        if (count && !catalog->entries) {
            issue(d, "styles: could not allocate catalog");
            return;
        }
    }
    json_object_foreach(styles, key, value) {
        SvUiStyle entry = style(d, palette, styles, key);
        if (!d->ok) return;
        if (catalog) {
            char *name = SDL_strdup(key);
            if (!name) {
                issue(d, "styles: could not allocate style name");
                return;
            }
            catalog->entries[catalog->count++] = (SvUiNamedStyle){name, entry, style_variants(value)};
        }
    }
    out->button = style(d, palette, styles, "dialogButton");
    out->row = style(d, palette, styles, "settingRow");
    out->menu_entry = style(d, palette, styles, "menuEntry");
    out->toggle_on = paint(d, palette, styles, "toggleOn");
    out->toggle_off = paint(d, palette, styles, "toggleOff");
    out->section_label = paint(d, palette, styles, "sectionLabel");
}

static void row_order(Diagnostic *d, json_t *panel, SvWidgetSettingsConfig *out)
{
    json_t *rows = json_object_get(panel, "rows");
    if (json_array_size(rows) != SV_WIDGET_COUNT) {
        issue(d, "panel.rows: expected each widget ID exactly once");
        return;
    }
    unsigned seen = 0;
    for (size_t i = 0; i < SV_WIDGET_COUNT; ++i) {
        const char *id = json_string_value(json_array_get(rows, i));
        int index = 0;
        while (id && index < SV_WIDGET_COUNT &&
            strcmp(id, sv_widget_fields[index].key + sizeof("svBlockVisible_") - 1)) ++index;
        if (!id || index == SV_WIDGET_COUNT || (seen & (1u << index))) {
            issue(d, "panel.rows[%zu]: unknown or duplicate widget ID (%s)", i, id ? id : "non-string");
            return;
        }
        out->panel.rows[i] = index;
        seen |= 1u << index;
    }
}

static void footer(Diagnostic *d, json_t *object, const char *path, SvWidgetUiFooter *out,
    int width, bool unsaved)
{
    const Metric fields[] = {
        {"inset",&out->inset,0,UI_METRIC_LIMIT}, {"gap",&out->gap,0,UI_METRIC_LIMIT},
        {"height",&out->height,1,UI_METRIC_LIMIT}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    const char *ids[] = {"save", unsaved ? "discard" : "cancel", "back"};
    const SvWidgetUiControl controls[] = {SV_WIDGET_UI_SAVE,
        unsaved ? SV_WIDGET_UI_DISCARD : SV_WIDGET_UI_CANCEL, SV_WIDGET_UI_BACK};
    out->count = unsaved ? 3 : 2;
    json_t *buttons = json_object_get(object, "buttons");
    if (json_array_size(buttons) != (size_t)out->count) {
        issue(d, "%s.buttons: expected each action ID exactly once", path);
        return;
    }
    unsigned seen = 0;
    int span = out->gap * (out->count - 1);
    for (int i = 0; d->ok && i < out->count; ++i) {
        json_t *entry = json_array_get(buttons, i);
        const char *id = json_string_value(json_object_get(entry, "id"));
        int index = 0;
        while (id && index < out->count && strcmp(id, ids[index])) ++index;
        if (!id || index == out->count || (seen & (1u << index))) {
            issue(d, "%s.buttons[%d].id: unknown or duplicate action (%s)", path, i, id ? id : "non-string");
            return;
        }
        out->buttons[i].id = controls[index];
        seen |= 1u << index;
        const Metric button[] = {{"width",&out->buttons[i].width,1,UI_METRIC_LIMIT}};
        char item_path[128];
        snprintf(item_path, sizeof(item_path), "%s.buttons[%d]", path, i);
        metrics(d, entry, item_path, button, SDL_arraysize(button));
        span += out->buttons[i].width;
    }
    if (2 * out->inset + span > width) issue(d, "%s.buttons: buttons exceed the frame width", path);
}

static bool fits(SDL_FRect rect, float width, float height)
{
    return rect.x + rect.w <= width && rect.y + rect.h <= height;
}

static void geometry(Diagnostic *d, json_t *root, SvWidgetSettingsConfig *o)
{
    const Metric frame[] = {
        {"width",&o->width,32,UI_METRIC_LIMIT}, {"outerMargin",&o->outer_margin,0,128},
        {"headerHeight",&o->header_height,3,UI_METRIC_LIMIT}, {"titleInset",&o->title_inset,0,UI_METRIC_LIMIT},
        {"closeWidth",&o->close_width,1,UI_METRIC_LIMIT}
    };
    const Metric sizes[] = {
        {"title",&o->title_size,1,64}, {"label",&o->label_size,1,64}, {"button",&o->button_size,1,64},
        {"small",&o->small_size,1,64}, {"hint",&o->hint_size,1,64}
    };
    metrics(d, json_object_get(root, "frame"), "frame", frame, SDL_arraysize(frame));
    metrics(d, json_object_get(root, "textSizes"), "textSizes", sizes, SDL_arraysize(sizes));
    if (o->close_width + o->title_inset + 5 >= o->width)
        issue(d, "frame: title and close button exceed available width");

    json_t *menu = json_object_get(root, "menu");
    const Metric menu_fields[] = {
        {"height",&o->menu.height,1,UI_METRIC_LIMIT}, {"dimOpacity",&o->menu.dim_opacity,0,255}
    };
    metrics(d, menu, "menu", menu_fields, SDL_arraysize(menu_fields));
    o->menu.entry = bounds(d, menu, "menu", "entry");
    o->menu.shortcut = bounds(d, menu, "menu", "shortcut");
    o->menu.label = bounds(d, menu, "menu", "label");
    o->menu.indicator = bounds(d, menu, "menu", "indicator");
    o->menu.online = bounds(d, menu, "menu", "online");
    o->menu.hint = bounds(d, menu, "menu", "hint");
    if (!fits(o->menu.entry,o->width,o->menu.height) || o->menu.entry.y < o->header_height ||
        !fits(o->menu.shortcut,o->menu.entry.w,o->menu.entry.h) ||
        !fits(o->menu.label,o->menu.entry.w,o->menu.entry.h) ||
        !fits(o->menu.indicator,o->menu.entry.w,o->menu.entry.h) ||
        !fits(o->menu.online,o->width-o->close_width-1,o->header_height) ||
        !fits(o->menu.hint,o->width,o->menu.height))
        issue(d, "menu: layout exceeds the available area");

    json_t *panel = json_object_get(root, "panel");
    const Metric panel_fields[] = {
        {"dimOpacity",&o->panel.dim_opacity,0,255}, {"rowGap",&o->panel.row_gap,0,UI_METRIC_LIMIT},
        {"statusInset",&o->panel.status_inset,0,UI_METRIC_LIMIT},
        {"statusHeight",&o->panel.status_height,1,UI_METRIC_LIMIT},
        {"footerGap",&o->panel.footer_gap,0,UI_METRIC_LIMIT}, {"bottomInset",&o->panel.bottom_inset,0,UI_METRIC_LIMIT}
    };
    metrics(d, panel, "panel", panel_fields, SDL_arraysize(panel_fields));
    o->panel.section = bounds(d, panel, "panel", "section");
    o->panel.row = bounds(d, panel, "panel", "row");
    o->panel.label = bounds(d, panel, "panel", "label");
    o->panel.toggle = bounds(d, panel, "panel", "toggle");
    row_order(d, panel, o);
    footer(d, json_object_get(panel, "footer"), "panel.footer", &o->panel.footer, o->width, false);
    if (o->panel.section.y < o->header_height ||
        !fits(o->panel.section,o->width,o->panel.row.y) ||
        o->panel.row.x + o->panel.row.w > o->width ||
        o->panel.status_inset + o->panel.footer.inset >= o->width ||
        !fits(o->panel.label,o->panel.row.w,o->panel.row.h) ||
        !fits(o->panel.toggle,o->panel.row.w,o->panel.row.h))
        issue(d, "panel: layout exceeds the available area");

    json_t *unsaved = json_object_get(root, "unsaved");
    const Metric unsaved_fields[] = {
        {"dimOpacity",&o->unsaved.dim_opacity,0,255}, {"footerGap",&o->unsaved.footer_gap,0,UI_METRIC_LIMIT},
        {"bottomInset",&o->unsaved.bottom_inset,0,UI_METRIC_LIMIT}
    };
    metrics(d, unsaved, "unsaved", unsaved_fields, SDL_arraysize(unsaved_fields));
    o->unsaved.message = bounds(d, unsaved, "unsaved", "message");
    footer(d, json_object_get(unsaved, "footer"), "unsaved.footer", &o->unsaved.footer, o->width, true);
    if (o->unsaved.message.y < o->header_height ||
        o->unsaved.message.x + o->unsaved.message.w > o->width)
        issue(d, "unsaved.message: layout exceeds the available area");
}

static void overview_band_text(Diagnostic *d, json_t *object, const char *path,
    SvOverviewBandText *ui, int width, int height, bool centered)
{
    const Metric fields[] = {
        {"inset",&ui->inset,0,96}, {"size",&ui->size,1,48}, {"top",&ui->top,0,96}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields) - centered);
    if (2 * ui->inset >= width || ui->top + ui->size > height)
        issue(d, "%s: text metrics must fit its band", path);
}

static void overview_content(Diagnostic *d, json_t *object, json_t *palette, SvOverviewUiConfig *config)
{
    const char *path = "mapOverview.content";
    SvOverviewContentUi *ui = &config->content;
    int width = SDL_min(config->local_width, config->world_width);
    overview_band_text(d, json_object_get(object, "notice"), "mapOverview.content.notice",
        &ui->notice, width, config->notice_height, false);
    json_t *status = json_object_get(object, "status");
    overview_band_text(d, status, "mapOverview.content.status", &ui->status, width, config->status_height, false);
    const Metric status_fields[] = {{"left",&ui->status_left,0,96}};
    metrics(d, status, "mapOverview.content.status", status_fields, SDL_arraysize(status_fields));
    if (ui->status_left < ui->status.inset || ui->status_left + ui->status.inset >= width)
        issue(d, "mapOverview.content.status.left: must fit between the band insets");
    overview_band_text(d, json_object_get(object, "help"), "mapOverview.content.help",
        &ui->help, width, config->help_height, true);

    const Metric fields[] = {
        {"waitingSize",&ui->waiting_size,1,48}, {"sectorSize",&ui->sector_size,1,48},
        {"legendSize",&ui->legend_size,1,48}, {"legendIcon",&ui->legend_icon,1,64},
        {"legendIconGap",&ui->legend_icon_gap,0,48}, {"legendColumnGap",&ui->legend_column_gap,0,48},
        {"legendRowGap",&ui->legend_row_gap,0,48}, {"legendInset",&ui->legend_inset,0,96},
        {"legendTop",&ui->legend_top,0,48}, {"legendBottom",&ui->legend_bottom,0,48}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    if (ui->legend_size > config->legend_height || ui->sector_size > config->sector_height ||
        2 * ui->legend_inset + ui->legend_icon + ui->legend_icon_gap + ui->legend_column_gap >= width)
        issue(d, "%s: legend and sector labels must fit the available area", path);
    ui->waiting = paint_colour(d, palette, object, path, "waitingText");
    ui->legend = paint_colour(d, palette, object, path, "legendText");
}

static void map_overview(Diagnostic *d, json_t *root, SvWidgetSettingsConfig *config,
    const SvOverviewUiConfig *defaults)
{
    SvOverviewUiConfig *out = &config->overview;
    json_t *overview = json_object_get(root, "mapOverview");
    if (!overview && defaults) {
        *out = *defaults;
        out->backdrop = config->backdrop;
        out->backdrop.a = (Uint8)out->dim_opacity;
        out->title = config->gold;
        return;
    }

    const Metric fields[] = {
        {"outerMargin",&out->outer_margin,0,128}, {"localWidth",&out->local_width,160,UI_METRIC_LIMIT},
        {"worldWidth",&out->world_width,160,UI_METRIC_LIMIT}, {"mapInset",&out->map_inset,0,80},
        {"headerHeight",&out->header_height,1,128}, {"titleInset",&out->title_inset,0,128},
        {"titleTop",&out->title_top,0,128}, {"titleSize",&out->title_size,1,64},
        {"closeWidth",&out->close_width,1,128}, {"modeInset",&out->mode_inset,0,128},
        {"modeTopGap",&out->mode_top_gap,0,128}, {"modeWidth",&out->mode_width,1,256},
        {"modeHeight",&out->mode_height,1,128}, {"modeGap",&out->mode_gap,0,128},
        {"contentGap",&out->content_gap,0,128}, {"buttonInset",&out->button_inset,0,128},
        {"buttonTop",&out->button_top,0,128}, {"buttonSize",&out->button_size,1,64},
        {"noticeHeight",&out->notice_height,1,128}, {"legendHeight",&out->legend_height,1,128},
        {"sectorHeight",&out->sector_height,1,128}, {"statusHeight",&out->status_height,1,128},
        {"helpHeight",&out->help_height,1,128}, {"dimOpacity",&out->dim_opacity,0,255}
    };
    metrics(d, overview, "mapOverview", fields, SDL_arraysize(fields));
    int smallest = SDL_min(out->world_width, out->local_width);
    if (out->mode_inset + 2 * out->mode_width + out->mode_gap >= smallest ||
        2 * out->map_inset >= smallest || out->title_inset + out->close_width >= smallest ||
        out->title_top >= out->header_height || out->button_top >= SDL_min(out->mode_height, out->header_height) ||
        out->button_inset >= SDL_min(out->mode_width, out->close_width))
        issue(d, "mapOverview: controls exceed the available area");

    json_t *modes = json_object_get(overview, "modeOrder");
    const char *first = json_string_value(json_array_get(modes, 0));
    const char *second = json_string_value(json_array_get(modes, 1));
    bool local_first = first && second && !strcmp(first, "local") && !strcmp(second, "world");
    bool world_first = first && second && !strcmp(first, "world") && !strcmp(second, "local");
    if (json_array_size(modes) != 2 || (!local_first && !world_first)) {
        issue(d, "mapOverview.modeOrder: expected local and world exactly once");
        return;
    }
    out->modes[0] = local_first ? SV_OVERVIEW_FOCUS_LOCAL : SV_OVERVIEW_FOCUS_WORLD;
    out->modes[1] = local_first ? SV_OVERVIEW_FOCUS_WORLD : SV_OVERVIEW_FOCUS_LOCAL;
    out->backdrop = config->backdrop;
    out->backdrop.a = (Uint8)out->dim_opacity;
    out->title = config->gold;
    json_t *palette = json_object_get(root, "colors"), *styles = json_object_get(root, "styles");
    out->border = paint_colour(d, palette, overview, "mapOverview", "border");
    out->header = paint_colour(d, palette, overview, "mapOverview", "header");
    out->band = paint_colour(d, palette, overview, "mapOverview", "band");
    out->notice = paint_colour(d, palette, overview, "mapOverview", "notice");
    out->status = paint_colour(d, palette, overview, "mapOverview", "status");
    out->help_band = paint_colour(d, palette, overview, "mapOverview", "helpBand");
    out->hint = paint_colour(d, palette, overview, "mapOverview", "hint");
    const char *normal = json_string_value(json_object_get(overview, "buttonStyle"));
    const char *selected = json_string_value(json_object_get(overview, "selectedStyle"));
    if (!normal || !json_object_get(styles, normal))
        issue(d, "mapOverview.buttonStyle: expected a known style");
    if (!selected || !json_object_get(styles, selected))
        issue(d, "mapOverview.selectedStyle: expected a known style");
    if (d->ok) {
        out->button = style(d, palette, styles, normal);
        out->selected = style(d, palette, styles, selected);
    }
    json_t *content = json_object_get(overview, "content");
    if (d->ok && !content && defaults) out->content = defaults->content;
    else if (d->ok) overview_content(d, content, palette, out);
}

static const char *style_reference(Diagnostic *d, json_t *object, const char *section,
    const char *key, json_t *styles)
{
    const char *name = json_string_value(json_object_get(object, key));
    if (name && json_object_get(styles, name)) return name;
    issue(d, "%s.%s: expected a known style", section, key);
    return "";
}

static void item_density(Diagnostic *d, json_t *object, const char *section, SvItemListDensity *out)
{
    const Metric fields[] = {
        {"width",&out->width,150,UI_METRIC_LIMIT}, {"headerHeight",&out->header_height,12,128},
        {"rowHeight",&out->row_height,8,128}, {"minimumRows",&out->minimum_rows,1,24},
        {"titleSize",&out->title_size,1,64}, {"dimOpacity",&out->dim_opacity,0,255}
    };
    metrics(d, object, section, fields, SDL_arraysize(fields));
}

static float item_percent(Diagnostic *d, json_t *object, const char *section,
    const char *key, float minimum, float maximum)
{
    json_t *value = json_object_get(object, key);
    double percent = json_number_value(value);
    if (!json_is_number(value) || !(percent >= minimum && percent <= maximum))
        issue(d, "%s.%s: expected percent %g..%g", section, key, minimum, maximum);
    return (float)(percent / 100);
}

static SDL_FRect item_slot_part(Diagnostic *d, json_t *object, const char *section, const char *key)
{
    SDL_FRect rect = bounds(d, object, section, key);
    if (rect.x + rect.w > 100 || rect.y + rect.h > 100)
        issue(d, "%s.%s: rectangle must fit within 100 percent", section, key);
    return (SDL_FRect){rect.x/100, rect.y/100, rect.w/100, rect.h/100};
}

static void equipment_figure_config(Diagnostic *d, json_t *figure, json_t *palette,
    json_t *styles, SvEquipmentFigureUi *out)
{
    const char *section = "itemSurfaces.list.equipmentFigure";
    const char *positions_path = "itemSurfaces.list.equipmentFigure.slotPositions";
    static const char *const slots[] = {
        "weapon", "offHand", "shooter", "leftRing", "rightRing", "amulet", "light",
        "body", "cloak", "head", "gloves", "boots", "quiver", "tool"
    };
    _Static_assert(SDL_arraysize(slots) == SV_ITEM_TOTAL - SV_ITEM_EQUIPMENT, "equipment slot count");
    const Metric dimensions[] = {
        {"silhouetteScaleLimit", &out->silhouette_scale_limit, 1, 128},
        {"slotSizeLimit", &out->slot_size_limit, 1, 128},
        {"shortcutSize", &out->shortcut_size, 1, 64}
    };
    metrics(d, figure, section, dimensions, SDL_arraysize(dimensions));
    out->silhouette_center = item_percent(d, figure, section, "silhouetteCenterPercent", 0, 100);
    out->width_ratio = item_percent(d, figure, section, "slotWidthPercent", 1, 100);
    out->icon = item_slot_part(d, figure, section, "iconPercent");
    out->shortcut = item_slot_part(d, figure, section, "shortcutPercent");
    json_t *positions = json_object_get(figure, "slotPositions");
    if (json_object_size(positions) != SDL_arraysize(slots))
        issue(d, "%s: expected all equipment slot IDs", positions_path);
    for (size_t i = 0; d->ok && i < SDL_arraysize(slots); ++i) {
        json_t *point = json_object_get(positions, slots[i]);
        json_t *x = json_array_get(point, 0), *y = json_array_get(point, 1);
        json_int_t cx = json_integer_value(x), cy = json_integer_value(y);
        if (json_array_size(point) != 2 || !json_is_integer(x) || !json_is_integer(y) ||
            cx <= 0 || cx >= 100 || cy <= 0 || cy >= 100) {
            issue(d, "%s.%s: expected [x, y] in 1..99 percent", positions_path, slots[i]);
            break;
        }
        for (size_t other = 0; other < i; ++other)
            if (out->positions[other].x == cx && out->positions[other].y == cy)
                issue(d, "%s.%s: slots cannot share a center", positions_path, slots[i]);
        out->positions[i] = (SDL_FPoint){(float)cx, (float)cy};
    }
    if (!d->ok) return;
    json_t *item_color = json_object_get(figure, "useItemColor");
    if (!json_is_boolean(item_color)) issue(d, "%s.useItemColor: expected a boolean", section);
    out->use_item_color = json_is_true(item_color);
    out->panel = paint(d, palette, styles, style_reference(d, figure, section, "panelStyle", styles));
    out->slot = style(d, palette, styles, style_reference(d, figure, section, "slotStyle", styles));
    out->torso = paint_colour(d, palette, figure, section, "torso");
    out->head = paint_colour(d, palette, figure, section, "head");
}

static void item_list_details(Diagnostic *d, json_t *list, json_t *palette,
    json_t *styles, SvItemListUi *out, const SvItemListUi *defaults)
{
    json_t *figure = json_object_get(list, "equipmentFigure");
    if (!figure && defaults) out->figure = defaults->figure;
    else equipment_figure_config(d, figure, palette, styles, &out->figure);
    if (!d->ok) return;

    json_t *inventory = json_object_get(list, "inventoryCount");
    if (!inventory && defaults) {
        out->inventory_count = defaults->inventory_count;
        out->inventory_count.text_size = out->value_size;
        out->inventory_count.text = out->body.normal.text;
    } else {
        const char *path = "itemSurfaces.list.inventoryCount";
        const Metric dimensions[] = {
            {"width", &out->inventory_count.width, 1, 256},
            {"gap", &out->inventory_count.gap, 0, 64},
            {"textSize", &out->inventory_count.text_size, 1, 64}
        };
        metrics(d, inventory, path, dimensions, SDL_arraysize(dimensions));
        if (out->inventory_count.width + out->inventory_count.gap + out->standard.header_height >=
            out->standard.width)
            issue(d, "%s.width: counter must fit in the inventory header", path);
        out->inventory_count.text = paint_colour(d, palette, inventory, path, "text");
    }
    if (!d->ok) return;

    json_t *bag = json_object_get(list, "bagSummary");
    if (!bag && defaults) {
        out->bag_summary = defaults->bag_summary;
        out->bag_summary.name_size = out->name_size;
        out->bag_summary.value_size = out->detail_size;
    } else {
        const char *path = "itemSurfaces.list.bagSummary";
        SvBagSummaryUi *summary = &out->bag_summary;
        const Metric dimensions[] = {
            {"top", &summary->top, 0, 64}, {"bottom", &summary->bottom, 0, 64},
            {"iconInset", &summary->icon_inset, 0, 64}, {"iconSize", &summary->icon_size, 1, 64},
            {"nameInset", &summary->name_inset, 0, 128}, {"nameGap", &summary->name_gap, 0, 64},
            {"valueWidth", &summary->value_width, 1, 256},
            {"nameSize", &summary->name_size, 1, 64}, {"valueSize", &summary->value_size, 1, 64}
        };
        metrics(d, bag, path, dimensions, SDL_arraysize(dimensions));
        if (summary->top + summary->bottom + summary->icon_size > out->summary_height)
            issue(d, "%s.iconSize: icon and insets must fit in summaryHeight", path);
        if (summary->icon_inset + summary->icon_size > summary->name_inset)
            issue(d, "%s.nameInset: name must start after the icon", path);
        if (2 * out->margin + summary->name_inset + summary->name_gap + summary->value_width >=
            out->compact.width)
            issue(d, "%s.valueWidth: name and counter must fit in the bag summary", path);
    }
}

static void item_lists(Diagnostic *d, json_t *list, json_t *palette, json_t *styles,
    SvItemListUi *out, const SvItemListUi *defaults)
{
    const char *section = "itemSurfaces.list";
    item_density(d, json_object_get(list,"standard"), "itemSurfaces.list.standard", &out->standard);
    item_density(d, json_object_get(list,"compact"), "itemSurfaces.list.compact", &out->compact);
    const Metric fields[] = {
        {"margin",&out->margin,2,128}, {"minimumWidth",&out->minimum_width,120,UI_METRIC_LIMIT},
        {"footerHeight",&out->footer_height,2,128}, {"summaryHeight",&out->summary_height,36,128},
        {"titleGap",&out->title_gap,0,128}, {"iconColumn",&out->icon_column,1,128},
        {"keyColumn",&out->key_column,1,128}, {"valueColumn",&out->value_column,7,160},
        {"extraValueColumn",&out->extra_value_column,1,160}, {"nameInset",&out->name_inset,0,64},
        {"iconSize",&out->icon_size,1,64}, {"keySize",&out->key_size,1,64}, {"nameSize",&out->name_size,1,64},
        {"valueSize",&out->value_size,1,64}, {"detailSize",&out->detail_size,1,64},
        {"headerButtonSize",&out->header_button_size,1,64}, {"figureWidth",&out->figure_width,32,512},
        {"figureGap",&out->figure_gap,0,128}, {"figureMinWidth",&out->figure_min_width,150,UI_METRIC_LIMIT},
        {"figureMinHeight",&out->figure_min_height,24,UI_METRIC_LIMIT}, {"menuWidth",&out->menu_width,64,512},
        {"menuRowHeight",&out->menu_row_height,8,128}, {"menuInset",&out->menu_inset,0,32},
        {"menuMargin",&out->menu_margin,0,64}, {"menuOffset",&out->menu_offset,0,64}
    };
    metrics(d, list, section, fields, SDL_arraysize(fields));
    if (!d->ok) return;
    int smallest = SDL_min(out->compact.width,out->standard.width);
    int columns = out->icon_column + out->key_column + out->value_column +
        out->extra_value_column + out->name_inset + 10;
    if (smallest < out->minimum_width || smallest <= 2*out->margin + columns ||
        smallest <= out->margin + 2*out->compact.header_height + out->title_gap ||
        out->standard.width <= out->margin + out->standard.header_height + out->title_gap ||
        out->figure_min_width <= 2*out->margin + out->figure_width + out->figure_gap + columns ||
        out->menu_width <= 2*out->menu_inset + 14 || out->icon_size > out->icon_column) {
        issue(d, "%s: controls exceed the available area", section);
        return;
    }
    out->warm = colour(d, json_object_get(palette,"itemsWarm"), "colors", "itemsWarm");
    out->grid = paint_colour(d,palette,list,section,"rowGrid");
    out->divider = paint_colour(d,palette,list,section,"rowDivider");
    out->accent = paint_colour(d,palette,list,section,"focusAccent");
    out->newest_border = paint_colour(d,palette,list,section,"newestBorder");
    out->scroll_thumb = paint_colour(d,palette,list,section,"scrollThumb");
    out->row = style(d,palette,styles,style_reference(d,list,section,"rowStyle",styles));
    out->header_button = style(d,palette,styles,style_reference(d,list,section,"headerButtonStyle",styles));
    out->menu_row = style(d,palette,styles,style_reference(d,list,section,"menuRowStyle",styles));
    out->danger_row = style(d,palette,styles,style_reference(d,list,section,"dangerRowStyle",styles));
    out->body = style(d,palette,styles,style_reference(d,list,section,"bodyStyle",styles));
    out->footer = paint(d,palette,styles,style_reference(d,list,section,"footerStyle",styles));
    out->summary = paint(d,palette,styles,style_reference(d,list,section,"summaryStyle",styles));
    if (d->ok) item_list_details(d, list, palette, styles, out, defaults);
}

static void item_widget_counts(Diagnostic *d, json_t *counts, SvSidebarItemsUi *out,
    const SvSidebarItemsUi *defaults)
{
    if (!counts && defaults) {
        out->counts = defaults->counts;
        out->counts.bag_size = SDL_max(1, out->count_size - 1);
        return;
    }
    const char *path = "itemSurfaces.widgets.counts";
    SvSidebarItemCountsUi *ui = &out->counts;
    const Metric dimensions[] = {
        {"headerWidth", &ui->header_width, 1, 256},
        {"longHeaderWidth", &ui->long_header_width, 1, 256},
        {"headerInset", &ui->header_inset, 0, 64}, {"titleGap", &ui->title_gap, 0, 64},
        {"bagWidth", &ui->bag_width, 1, 256}, {"bagInset", &ui->bag_inset, 0, 64},
        {"bagSize", &ui->bag_size, 1, 64}, {"bagIconSize", &ui->bag_icon_size, 1, 64}
    };
    metrics(d, counts, path, dimensions, SDL_arraysize(dimensions));
    ui->header_ratio = item_percent(d, counts, path, "headerPercent", 1, 70);
    ui->long_header_ratio = item_percent(d, counts, path, "longHeaderPercent", 1, 70);
    ui->bag_ratio = item_percent(d, counts, path, "bagPercent", 1, 60);
    if (ui->header_inset >= SDL_min(ui->header_width, ui->long_header_width))
        issue(d, "%s.headerInset: inset must be smaller than the counter", path);
    if (ui->bag_inset >= ui->bag_width)
        issue(d, "%s.bagInset: inset must be smaller than the counter", path);
}

static void item_widgets(Diagnostic *d, json_t *widgets, json_t *palette, json_t *styles,
    SvSidebarItemsUi *out, const SvSidebarItemsUi *defaults)
{
    const char *section = "itemSurfaces.widgets";
    const Metric fields[] = {
        {"headerHeight",&out->header_height,8,128}, {"rowHeight",&out->row_height,6,96},
        {"bagHeaderHeight",&out->bag_header_height,6,96}, {"minimumRows",&out->minimum_rows,1,14},
        {"preferredBagRows",&out->preferred_bag_rows,1,24}, {"titleInset",&out->title_inset,0,64},
        {"iconColumn",&out->icon_column,1,128}, {"keyColumn",&out->key_column,1,128},
        {"weightColumn",&out->weight_column,8,160}, {"bagIndent",&out->bag_indent,0,64},
        {"scrollWidth",&out->scroll_width,3,32}, {"titleSize",&out->title_size,1,64},
        {"countSize",&out->count_size,1,64}, {"rowKeySize",&out->row_key_size,1,64},
        {"rowNameSize",&out->row_name_size,1,64}, {"rowWeightSize",&out->row_weight_size,1,64}
    };
    metrics(d, widgets, section, fields, SDL_arraysize(fields));
    if (!d->ok) return;
    out->bags_body = paint_colour(d,palette,widgets,section,"bagsBody");
    out->grid = paint_colour(d,palette,widgets,section,"rowGrid");
    out->divider = paint_colour(d,palette,widgets,section,"rowDivider");
    out->indent = paint_colour(d,palette,widgets,section,"bagIndentFill");
    out->status = paint_colour(d,palette,widgets,section,"statusText");
    out->count_text = paint_colour(d,palette,widgets,section,"countText");
    out->scroll_track = paint_colour(d,palette,widgets,section,"scrollTrack");
    out->scroll_thumb = paint_colour(d,palette,widgets,section,"scrollThumb");
    out->header = style(d,palette,styles,style_reference(d,widgets,section,"headerStyle",styles));
    out->row = style(d,palette,styles,style_reference(d,widgets,section,"rowStyle",styles));
    out->bag_group = style(d,palette,styles,style_reference(d,widgets,section,"bagGroupStyle",styles));
    if (d->ok) item_widget_counts(d, json_object_get(widgets, "counts"), out, defaults);
}

static void item_surfaces(Diagnostic *d, json_t *root, SvWidgetSettingsConfig *out,
    const SvWidgetSettingsConfig *defaults)
{
    json_t *items = json_object_get(root, "itemSurfaces");
    if (!items && defaults) {
        out->item_lists = defaults->item_lists;
        out->item_widgets = defaults->item_widgets;
    } else {
        json_t *palette = json_object_get(root, "colors"), *styles = json_object_get(root, "styles");
        item_lists(d, json_object_get(items, "list"), palette, styles,
            &out->item_lists, defaults ? &defaults->item_lists : NULL);
        if (d->ok) item_widgets(d, json_object_get(items, "widgets"), palette, styles,
            &out->item_widgets, defaults ? &defaults->item_widgets : NULL);
    }
    out->item_lists.title = out->gold;
    out->item_lists.backdrop = out->backdrop;
}

static void message_tabs(Diagnostic *d, json_t *object, const char *section,
    json_t *palette, json_t *styles, SvMessageTabsUi *out)
{
    json_t *widths = json_object_get(object, "widths");
    const Metric tabs[] = {
        {"all", &out->widths[SV_MESSAGES_ALL], 12, 400},
        {"chat", &out->widths[SV_MESSAGES_CHAT], 12, 400},
        {"noChat", &out->widths[SV_MESSAGES_NO_CHAT], 12, 400},
        {"important", &out->widths[SV_MESSAGES_IMPORTANT], 12, 400}
    };
    const Metric labels[] = {
        {"textSize", &out->text_size, 1, 32}, {"underlineHeight", &out->underline_height, 1, 8}
    };
    char path[64];
    snprintf(path, sizeof(path), "%s.widths", section);
    metrics(d, widths, path, tabs, SDL_arraysize(tabs));
    metrics(d, object, section, labels, SDL_arraysize(labels));
    if (!d->ok) return;
    out->tab = style(d, palette, styles, style_reference(d, object, section, "tabStyle", styles));
    out->selected = paint(d, palette, styles, style_reference(d, object, section, "selectedStyle", styles));
}

static void message_feed(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvMessageFeedUi *out)
{
    const char *section = "messages.feed";
    const Metric fields[] = {
        {"headerHeight", &out->header_height, 12, 96},
        {"titleInset", &out->title_inset, 0, 64},
        {"titleGap", &out->title_gap, 0, 64},
        {"titleSize", &out->title_size, 1, 32},
        {"tabInset", &out->tab_inset, 0, 32},
        {"tabTop", &out->tab_top, 0, 64},
        {"tabHeight", &out->tab_height, 8, 80},
        {"tabGap", &out->tab_gap, 0, 12},
        {"textInset", &out->text_inset, 0, 64},
        {"textTop", &out->text_top, 0, 64},
        {"textBottom", &out->text_bottom, 0, 64},
        {"textSize", &out->text_size, 1, 48},
        {"rowGap", &out->row_gap, 0, 16},
        {"glowHeight", &out->glow_height, 1, 96},
    };
    metrics(d, object, section, fields, SDL_arraysize(fields));
    if (out->tab_top + out->tab_height > out->header_height)
        issue(d, "%s: tabs exceed the header height", section);
    if (!d->ok) return;
    out->header = paint_colour(d, palette, object, section, "header");
    out->header_glow = paint_colour(d, palette, object, section, "headerGlow");
    out->body = paint_colour(d, palette, object, section, "body");
    out->empty = paint_colour(d, palette, object, section, "empty");
    message_tabs(d, json_object_get(object, "modes"), "messages.feed.modes", palette, styles, &out->modes);
}

static void message_history(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvMessageHistoryUi *out)
{
    const char *section = "messages.history";
    const Metric fields[] = {
        {"narrowWidth", &out->narrow_width, 360, 1600},
        {"lowHeight", &out->low_height, 240, 1200},
        {"maxWidth", &out->max_width, 360, 2048},
        {"maxHeight", &out->max_height, 240, 1600},
        {"margin", &out->margin, 0, 120},
        {"narrowMargin", &out->narrow_margin, 0, 64},
        {"lowMargin", &out->low_margin, 0, 64},
        {"headerHeight", &out->header_height, 18, 100},
        {"titleInset", &out->title_inset, 0, 64},
        {"titleGap", &out->title_gap, 0, 48},
        {"titleSize", &out->title_size, 1, 32},
        {"titleTracking", &out->title_tracking, 0, 30},
        {"closeWidth", &out->close_width, 16, 80},
        {"closeIcon", &out->close_icon, 2, 12},
        {"modeReserve", &out->mode_reserve, 80, 600},
        {"narrowModeReserve", &out->narrow_mode_reserve, 80, 600},
        {"modeTracking", &out->mode_tracking, 0, 30},
        {"searchHeight", &out->search_height, 18, 100},
        {"composerHeight", &out->composer_height, 18, 100},
        {"footerInset", &out->footer_inset, 0, 64},
        {"controlTop", &out->control_top, 0, 48},
        {"controlHeight", &out->control_height, 9, 80},
        {"buttonWidth", &out->button_width, 20, 120},
        {"narrowButtonWidth", &out->narrow_button_width, 20, 100},
        {"compactButtonWidth", &out->compact_button_width, 12, 80},
        {"compactWidth", &out->compact_width, 240, 800},
        {"buttonGap", &out->button_gap, 0, 24},
        {"fieldGap", &out->field_gap, 0, 32},
        {"buttonSize", &out->button_size, 1, 32},
        {"hintSize", &out->hint_size, 1, 32},
        {"narrowHintSize", &out->narrow_hint_size, 1, 32},
        {"fieldInset", &out->field_inset, 0, 24},
        {"fieldClip", &out->field_clip, 0, 12},
        {"caretInset", &out->caret_inset, 0, 16},
        {"rowInset", &out->row_inset, 0, 72},
        {"rowTop", &out->row_top, 0, 64},
        {"rowBottom", &out->row_bottom, 0, 64},
        {"lowRowInset", &out->low_row_inset, 0, 72},
        {"lowRowTop", &out->low_row_top, 0, 64},
        {"lowRowBottom", &out->low_row_bottom, 0, 64},
        {"textSize", &out->text_size, 1, 48},
        {"rowGap", &out->row_gap, 0, 32},
        {"emptySize", &out->empty_size, 1, 32},
        {"scrollWidth", &out->scroll_width, 2, 24},
        {"scrollInset", &out->scroll_inset, 0, 24},
        {"scrollGap", &out->scroll_gap, 0, 24},
        {"scrollMinimum", &out->scroll_minimum, 5, 96},
        {"latestWidth", &out->latest_width, 40, 400},
        {"latestHeight", &out->latest_height, 10, 80},
        {"latestBottom", &out->latest_bottom, 0, 64},
        {"shadowSize", &out->shadow_size, 0, 24},
        {"shadowOffset", &out->shadow_offset, 0, 24},
        {"glowPercent", &out->glow_percent, 1, 100},
    };
    metrics(d, object, section, fields, SDL_arraysize(fields));
    if (out->control_top + out->control_height > SDL_min(out->search_height, out->composer_height) ||
        2 * SDL_max(out->field_clip, out->caret_inset) >= out->control_height ||
        out->close_icon * 2 >= SDL_min(out->close_width, out->header_height) ||
        2 * SDL_max(out->row_inset, out->low_row_inset) + out->scroll_width + out->scroll_gap >= out->max_width ||
        out->header_height + out->search_height + out->composer_height +
            SDL_max(out->row_top + out->row_bottom, out->low_row_top + out->low_row_bottom) + 2 >= out->max_height)
        issue(d, "%s: controls exceed the available area", section);
    if (!d->ok) return;
    out->body = paint_colour(d, palette, object, section, "body");
    out->inset_border = paint_colour(d, palette, object, section, "insetBorder");
    out->inner_border = paint_colour(d, palette, object, section, "innerBorder");
    out->header_glow = paint_colour(d, palette, object, section, "headerGlow");
    out->selected_tab_end = paint_colour(d, palette, object, section, "selectedTabEnd");
    out->backdrop = paint_colour(d, palette, object, section, "backdrop");
    out->shadow = paint_colour(d, palette, object, section, "shadow");
    out->empty = paint_colour(d, palette, object, section, "empty");
    out->hint = paint_colour(d, palette, object, section, "hint");
    out->error = paint_colour(d, palette, object, section, "error");
    out->selection = paint_colour(d, palette, object, section, "selection");
    out->caret = paint_colour(d, palette, object, section, "caret");
    out->scroll_track = paint_colour(d, palette, object, section, "scrollTrack");
    out->scroll_thumb = paint_colour(d, palette, object, section, "scrollThumb");
    out->frame = paint(d, palette, styles, style_reference(d, object, section, "frameStyle", styles));
    out->band = paint(d, palette, styles, style_reference(d, object, section, "bandStyle", styles));
    out->field = paint(d, palette, styles, style_reference(d, object, section, "fieldStyle", styles));
    out->button = style(d, palette, styles, style_reference(d, object, section, "buttonStyle", styles));
    out->close = style(d, palette, styles, style_reference(d, object, section, "closeStyle", styles));
    message_tabs(d, json_object_get(object, "modes"), "messages.history.modes", palette, styles, &out->modes);
}

static void messages(Diagnostic *d, json_t *root, SvWidgetSettingsConfig *config,
    const SvWidgetSettingsConfig *defaults)
{
    SvMessagesUiConfig *ui = &config->messages;
    json_t *object = json_object_get(root, "messages");
    if (!object && defaults) {
        *ui = defaults->messages;
        ui->feed_title = config->gold;
        ui->history.frame.text = config->gold;
        ui->topline.caret = config->gold;
        return;
    }
    ui->feed_title = config->gold;
    const char *section = "messages";
    json_t *palette = json_object_get(root, "colors"), *styles = json_object_get(root, "styles");
    ui->rule = paint_colour(d, palette, object, section, "rule");
    ui->accent = paint_colour(d, palette, object, section, "accent");
    message_feed(d, json_object_get(object, "feed"), palette, styles, &ui->feed);
    if (d->ok) message_history(d, json_object_get(object, "history"), palette, styles, &ui->history);
    if (!d->ok) return;

    SvMessageToplineUi *out = &ui->topline;
    section = "messages.topline";
    object = json_object_get(object, "topline");
    const Metric fields[] = {
        {"height", &out->height, 12, 96},
        {"inset", &out->inset, 0, 64},
    };
    metrics(d, object, section, fields, SDL_arraysize(fields));
    if (!d->ok) return;
    out->caret = paint_colour(d, palette, object, section, "caret");
    out->background = paint_colour(d, palette, object, section, "background");
    out->border = paint_colour(d, palette, object, section, "border");
}

static void item_dialog_layout(Diagnostic *d, json_t *object, const char *section,
    SvItemDialogLayoutUi *out, const SvGameplayDialogsUi *ui, bool wraps)
{
    const Metric fields[] = {
        {"width", &out->width, 196, 1600},
        {"minimumWidth", &out->minimum_width, 140, 700},
        {"horizontalMargin", &out->horizontal_margin, 0, 80},
        {"headerHeight", &out->header_height, 18, 100},
        {"footerHeight", &out->footer_height, 18, 100},
        {"footerTop", &out->footer_top, 0, 64},
        {"closeWidth", &out->close_width, 16, 80},
        {"titleInset", &out->title_inset, 0, 64},
        {"titleGap", &out->title_gap, 0, 40},
    };
    metrics(d, object, section, fields, SDL_arraysize(fields));
    if (!wraps) metrics(d, object, section, &(Metric){"height", &out->height, 80, 700}, 1);
    if (out->width < out->minimum_width || out->footer_top + ui->button_height >= out->footer_height ||
        out->title_inset + out->close_width + out->title_gap + 1 >= out->minimum_width ||
        2 * ui->button_inset + ui->button_gap + 2 >= out->minimum_width ||
        2 * (ui->body_inset + ui->field_inset + 1) >= out->minimum_width ||
        2 * (ui->button_width + ui->button_inset) + ui->button_gap > out->width)
        issue(d, "%s: controls exceed the available area", section);
}

static void item_dialogs(Diagnostic *d, json_t *object, json_t *palette, json_t *styles, SvGameplayDialogsUi *out)
{
    const char *section = "gameplayDialogs.item";
    const Metric fields[] = {
        {"verticalMargin", &out->vertical_margin, 0, 64},
        {"bodyInset", &out->body_inset, 0, 64},
        {"titleSize", &out->title_size, 1, 32},
        {"bodySize", &out->body_size, 1, 32},
        {"hintSize", &out->hint_size, 1, 32},
        {"smallSize", &out->small_size, 1, 32},
        {"buttonSize", &out->button_size, 1, 32},
        {"closeSize", &out->close_size, 1, 40},
        {"buttonWidth", &out->button_width, 32, 180},
        {"buttonHeight", &out->button_height, 12, 64},
        {"buttonGap", &out->button_gap, 0, 32},
        {"buttonInset", &out->button_inset, 2, 64},
        {"fieldHeight", &out->field_height, 18, 80},
        {"fieldInset", &out->field_inset, 0, 32},
        {"selectionInset", &out->selection_inset, 0, 32},
        {"caretInset", &out->caret_inset, 0, 32},
        {"quantityBodyTop", &out->quantity_body_top, 5, 180},
        {"quantityBodyHeight", &out->quantity_body_height, 8, 64},
        {"quantityPromptOffset", &out->quantity_prompt_offset, 8, 64},
        {"quantityFieldTop", &out->quantity_field_top, 8, 220},
        {"quantityHintGap", &out->quantity_hint_gap, 0, 32},
        {"quantityHintHeight", &out->quantity_hint_height, 8, 64},
        {"nameFieldTop", &out->name_field_top, 8, 180},
        {"nameHintHeight", &out->name_hint_height, 8, 64},
        {"inscriptionLabelTop", &out->inscription_label_top, 8, 180},
        {"inscriptionLabelHeight", &out->inscription_label_height, 8, 64},
        {"inscriptionFieldTop", &out->inscription_field_top, 8, 220},
        {"inscriptionToggleTop", &out->inscription_toggle_top, 8, 240},
        {"inscriptionToggleHeight", &out->inscription_toggle_height, 22, 64},
        {"inscriptionHintTop", &out->inscription_hint_top, 8, 280},
        {"inscriptionHintHeight", &out->inscription_hint_height, 8, 64},
        {"confirmTop", &out->confirm_top, 0, 64},
        {"confirmLineHeight", &out->confirm_line_height, 8, 64},
        {"confirmHintGap", &out->confirm_hint_gap, 0, 32},
        {"confirmHintHeight", &out->confirm_hint_height, 8, 64},
        {"confirmBottom", &out->confirm_bottom, 0, 32},
    };
    metrics(d, object, section, fields, SDL_arraysize(fields));
    if (2 * SDL_max(out->caret_inset,out->selection_inset) >= out->field_height)
        issue(d, "%s: editor insets exceed the field height", section);
    if (!d->ok) return;
    out->backdrop = paint_colour(d, palette, object, section, "backdrop");
    out->title = paint_colour(d, palette, object, section, "title");
    out->hint = paint_colour(d, palette, object, section, "hint");
    out->prompt = paint_colour(d, palette, object, section, "prompt");
    out->amount_prompt = paint_colour(d, palette, object, section, "amountPrompt");
    out->quiet = paint_colour(d, palette, object, section, "quiet");
    out->inscription_body = paint_colour(d, palette, object, section, "inscriptionBody");
    out->inscription_hint = paint_colour(d, palette, object, section, "inscriptionHint");
    out->selection = paint_colour(d, palette, object, section, "selection");
    out->caret = paint_colour(d, palette, object, section, "caret");
    out->check_on = paint_colour(d, palette, object, section, "checkOn");
    out->check_off = paint_colour(d, palette, object, section, "checkOff");
    out->check_border = paint_colour(d, palette, object, section, "checkBorder");
    out->check_mark = paint_colour(d, palette, object, section, "checkMark");
    out->action = style(d, palette, styles, style_reference(d, object, section, "actionStyle", styles));
    out->danger = style(d, palette, styles, style_reference(d, object, section, "dangerStyle", styles));
    out->amount_button = style(d, palette, styles, style_reference(d, object, section, "amountButtonStyle", styles));
    out->close = style(d, palette, styles, style_reference(d, object, section, "closeStyle", styles));
    out->toggle = style(d, palette, styles, style_reference(d, object, section, "toggleStyle", styles));
    out->footer = paint(d, palette, styles, style_reference(d, object, section, "footerStyle", styles));
    out->field = paint(d, palette, styles, style_reference(d, object, section, "fieldStyle", styles));
    out->amount_field = paint(d, palette, styles, style_reference(d, object, section, "amountFieldStyle", styles));

    item_dialog_layout(d,json_object_get(object,"quantity"),"gameplayDialogs.item.quantity",&out->quantity,out,false);
    item_dialog_layout(d,json_object_get(object,"inscription"),"gameplayDialogs.item.inscription",&out->inscription,out,false);
    item_dialog_layout(d,json_object_get(object,"name"),"gameplayDialogs.item.name",&out->name,out,false);
    item_dialog_layout(d,json_object_get(object,"confirm"),"gameplayDialogs.item.confirm",&out->confirm,out,true);
    if (!d->ok) return;
    if (out->quantity_body_top < out->quantity.header_height ||
        out->quantity_body_top + out->quantity_prompt_offset + out->quantity_body_height > out->quantity_field_top ||
        out->quantity_field_top + out->field_height + out->quantity_hint_gap + out->quantity_hint_height >
            out->quantity.height - out->quantity.footer_height)
        issue(d, "%s.quantity: body does not fit between header and footer", section);
    if (out->inscription_label_top < out->inscription.header_height ||
        out->inscription_label_top + out->inscription_label_height > out->inscription_field_top ||
        out->inscription_field_top + out->field_height > out->inscription_toggle_top ||
        out->inscription_toggle_top + out->inscription_toggle_height > out->inscription_hint_top ||
        out->inscription_hint_top + out->inscription_hint_height > out->inscription.height - out->inscription.footer_height)
        issue(d, "%s.inscription: body does not fit between header and footer", section);
    if (out->name_field_top < out->name.header_height ||
        out->name_field_top + out->field_height + out->name_hint_height > out->name.height - out->name.footer_height)
        issue(d, "%s.name: body does not fit between header and footer", section);
    if (2 * (out->body_inset + 1) + 100 >= out->inscription.minimum_width)
        issue(d, "%s: body insets leave insufficient space for controls", section);
}

static void item_picker(Diagnostic *d, json_t *object, json_t *palette, json_t *styles, SvItemPickerUi *out)
{
    const char *section = "gameplayDialogs.picker";
    const Metric fields[] = {
        {"width", &out->width, 220, 1600},
        {"maxHeight", &out->max_height, 220, 1600},
        {"minimumWidth", &out->minimum_width, 140, 700},
        {"margin", &out->margin, 0, 80},
        {"headerMinimum", &out->header_minimum, 18, 100},
        {"titleInset", &out->title_inset, 0, 64},
        {"titleGap", &out->title_gap, 0, 40},
        {"titleSize", &out->title_size, 1, 32},
        {"lineHeight", &out->line_height, 8, 64},
        {"headerPadding", &out->header_padding, 4, 48},
        {"closeWidth", &out->close_width, 16, 80},
        {"tabsHeight", &out->tabs_height, 12, 100},
        {"pathHeight", &out->path_height, 12, 100},
        {"rowHeight", &out->row_height, 12, 80},
        {"listMinimum", &out->list_minimum, 12, 480},
        {"footerHeight", &out->footer_height, 12, 100},
        {"gutter", &out->gutter, 0, 32},
        {"scrollWidth", &out->scroll_width, 2, 16},
    };
    metrics(d, object, section, fields, SDL_arraysize(fields));
    if (out->width < out->minimum_width ||
        out->title_inset + out->close_width + out->title_gap + 1 >= out->minimum_width ||
        2 * (out->gutter + out->scroll_width) >= out->minimum_width ||
        out->tabs_height + out->path_height + out->footer_height + out->row_height +
            2*out->gutter + out->header_minimum > out->max_height)
        issue(d, "%s: controls exceed the available area", section);
    if (!d->ok) return;
    out->title = paint_colour(d, palette, object, section, "title");
    out->body = paint_colour(d, palette, object, section, "body");
    out->path_bottom = paint_colour(d, palette, object, section, "pathBottom");
    out->scroll_thumb = paint_colour(d, palette, object, section, "scrollThumb");
    out->tab = style(d, palette, styles, style_reference(d, object, section, "tabStyle", styles));
    out->selected_tab = paint(d, palette, styles, style_reference(d, object, section, "selectedTabStyle", styles));
    out->path = paint(d, palette, styles, style_reference(d, object, section, "pathStyle", styles));
}

static void server_dialog(Diagnostic *d, json_t *object, json_t *palette, json_t *styles, SvServerDialogUi *out)
{
    const char *section = "gameplayDialogs.request";
    const Metric fields[] = {
        {"standardWidth", &out->standard_width, 220, 1600},
        {"amountWidth", &out->amount_width, 180, 1000},
        {"margin", &out->margin, 0, 64},
        {"standardInset", &out->standard_inset, 4, 64},
        {"amountInset", &out->amount_inset, 4, 64},
        {"standardHeader", &out->standard_header, 18, 100},
        {"amountHeader", &out->amount_header, 18, 100},
        {"titleTop", &out->title_top, 0, 64},
        {"titleSize", &out->title_size, 1, 32},
        {"promptTop", &out->prompt_top, 18, 160},
        {"promptSize", &out->prompt_size, 1, 40},
        {"hintSize", &out->hint_size, 1, 32},
        {"promptRowGap", &out->prompt_row_gap, 0, 30},
        {"hintRowGap", &out->hint_row_gap, 0, 30},
        {"hintGap", &out->hint_gap, 0, 32},
        {"feedbackGap", &out->feedback_gap, 0, 32},
        {"editorGap", &out->editor_gap, 0, 32},
        {"editorInset", &out->editor_inset, 2, 32},
        {"editorAfter", &out->editor_after, 0, 48},
        {"caretInset", &out->caret_inset, 0, 24},
        {"buttonWidth", &out->button_width, 32, 220},
        {"amountButtonWidth", &out->amount_button_width, 32, 180},
        {"buttonHeight", &out->button_height, 12, 64},
        {"buttonGap", &out->button_gap, 0, 40},
        {"buttonBottom", &out->button_bottom, 2, 48},
        {"footerGap", &out->footer_gap, 2, 64},
        {"readOnlyFooterGap", &out->read_only_footer_gap, 2, 64},
    };
    metrics(d, object, section, fields, SDL_arraysize(fields));
    if (out->prompt_top < SDL_max(out->standard_header,out->amount_header) ||
        out->title_top + out->title_size > SDL_min(out->standard_header,out->amount_header) ||
        out->standard_width - 2*out->standard_inset <= SDL_max(out->button_gap+2,2*out->editor_inset) ||
        out->amount_width - 2*out->amount_inset <= SDL_max(out->button_gap+2,2*out->editor_inset) ||
        out->caret_inset > out->editor_inset)
        issue(d, "%s: controls exceed the available area", section);
    if (!d->ok) return;
    out->backdrop = paint_colour(d, palette, object, section, "backdrop");
    out->flat_header = paint_colour(d, palette, object, section, "flatHeader");
    out->flat_rule = paint_colour(d, palette, object, section, "flatRule");
    out->title = paint_colour(d, palette, object, section, "title");
    out->hint = paint_colour(d, palette, object, section, "hint");
    out->selection = paint_colour(d, palette, object, section, "selection");
    out->inactive_border = paint_colour(d, palette, object, section, "inactiveBorder");
    out->button = style(d, palette, styles, style_reference(d, object, section, "buttonStyle", styles));
    out->primary = style(d, palette, styles, style_reference(d, object, section, "primaryStyle", styles));
    out->field = paint(d, palette, styles, style_reference(d, object, section, "fieldStyle", styles));
}

static SDL_FColor frame_header(Diagnostic *d, json_t *palette, json_t *object, const char *path,
    const char *key)
{
    json_t *value = json_object_get(object, key);
    if (json_is_array(value)) {
        float channels[4];
        if (json_array_size(value) == SDL_arraysize(channels)) {
            size_t i;
            for (i = 0; i < SDL_arraysize(channels); ++i) {
                json_t *channel = json_array_get(value, i);
                double number = json_number_value(channel);
                if (!json_is_number(channel) || number < 0 || number > 1) break;
                channels[i] = (float)number;
            }
            if (i == SDL_arraysize(channels))
                return (SDL_FColor){channels[0],channels[1],channels[2],channels[3]};
        }
        issue(d, "%s.%s: expected four RGBA channels in 0..1", path, key);
        return (SDL_FColor){0};
    }
    SDL_Color color = paint_colour(d,palette,object,path,key);
    return (SDL_FColor){color.r/255.f,color.g/255.f,color.b/255.f,color.a/255.f};
}

static SvDialogFrameUi dialog_frame(Diagnostic *d, json_t *palette, json_t *frame, const char *path)
{
    return (SvDialogFrameUi){
        .header_top = frame_header(d,palette,frame,path,"headerTop"),
        .header_bottom = frame_header(d,palette,frame,path,"headerBottom"),
        .body = paint_colour(d,palette,frame,path,"body"),
        .rule = paint_colour(d,palette,frame,path,"rule"),
        .border = paint_colour(d,palette,frame,path,"border")
    };
}

static void gameplay_dialogs(Diagnostic *d, json_t *root, SvGameplayDialogsUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"gameplayDialogs");
    if (!object && defaults) {
        *ui = defaults->dialogs;
        return;
    }
    json_t *palette = json_object_get(root,"colors"), *styles = json_object_get(root,"styles");
    ui->frame = dialog_frame(d,palette,json_object_get(object,"frame"),"gameplayDialogs.frame");
    if (d->ok) item_dialogs(d,json_object_get(object,"item"),palette,styles,ui);
    if (d->ok) item_picker(d,json_object_get(object,"picker"),palette,styles,&ui->picker);
    if (d->ok) server_dialog(d,json_object_get(object,"request"),palette,styles,&ui->request);
}

static void game_frames(Diagnostic *d, json_t *root, SvWidgetSettingsConfig *ui,
    const SvWidgetSettingsConfig *defaults)
{
    const char *path = "gameFrames";
    json_t *object = json_object_get(root,path);
    SvDialogFrameUi *list = &ui->item_lists.frame;
    if (!object && defaults) {
        *list = defaults->item_lists.frame;
    } else {
        json_t *palette = json_object_get(root,"colors");
        *list = dialog_frame(d,palette,json_object_get(object,"itemList"),"gameFrames.itemList");
        list->rims[0] = paint_colour(d,palette,object,path,"outerRim");
        list->rims[1] = paint_colour(d,palette,object,path,"middleRim");
        list->rims[2] = paint_colour(d,palette,object,path,"innerRim");
    }
    SDL_memcpy(ui->overview.rims,list->rims,sizeof(list->rims));
    SDL_memcpy(ui->dialogs.frame.rims,list->rims,sizeof(list->rims));
}

static void document_layout(Diagnostic *d, json_t *object, json_t *palette, const char *path,
    SvDocumentLayoutUi *ui)
{
    const Metric fields[] = {
        {"width",&ui->width,100,UI_METRIC_LIMIT}, {"inset",&ui->inset,0,256},
        {"headerHeight",&ui->header_height,12,256}, {"titleTop",&ui->title_top,0,255},
        {"footerHeight",&ui->footer_height,12,256}, {"bodyBottom",&ui->body_bottom,0,128},
        {"cellScalePercent",&ui->cell_scale_percent,50,150}, {"lineGap",&ui->line_gap,0,32},
        {"minimumLineHeight",&ui->minimum_line_height,0,128}
    };
    json_t *layout = json_object_get(object,"layout");
    metrics(d,layout,path,fields,SDL_arraysize(fields));
    if (ui->width <= 2 * ui->inset || ui->title_top >= ui->header_height)
        issue(d,"%s: width and header must leave room for their insets",path);
    ui->title = paint_colour(d,palette,layout,path,"title");
    ui->hint = paint_colour(d,palette,layout,path,"hint");
}

static void document_viewer(Diagnostic *d, json_t *object, json_t *palette, SvDocumentViewerUi *ui)
{
    const char *path = "serverDocuments.viewer";
    document_layout(d,object,palette,"serverDocuments.viewer.layout",&ui->layout);
    const Metric fields[] = {
        {"maxHeight",&ui->max_height,100,UI_METRIC_LIMIT}, {"titleSize",&ui->title_size,6,40},
        {"titleInset",&ui->title_inset,0,256},
        {"serverTitleTop",&ui->server_title_top,0,255}, {"ruleGap",&ui->rule_gap,1,128},
        {"footerInset",&ui->footer_inset,0,256}, {"footerLineGap",&ui->footer_line_gap,1,128},
        {"positionSize",&ui->position_size,6,40},
        {"editorLabelSize",&ui->editor_label_size,6,40}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    const SvDocumentLayoutUi *layout = &ui->layout;
    if (ui->max_height <= layout->header_height + layout->footer_height + layout->body_bottom ||
        2 * ui->title_inset >= layout->width || 2 * ui->footer_inset >= layout->width ||
        ui->server_title_top >= layout->header_height || ui->rule_gap >= layout->header_height ||
        ui->footer_line_gap >= layout->footer_height)
        issue(d,"%s: header, text area, and footer must fit the frame",path);
    ui->rim[0] = paint_colour(d,palette,object,path,"outerRim");
    ui->rim[1] = paint_colour(d,palette,object,path,"middleRim");
    ui->rim[2] = paint_colour(d,palette,object,path,"innerRim");
    ui->rule = paint_colour(d,palette,object,path,"rule");
    ui->selection = paint_colour(d,palette,object,path,"selection");
    ui->caret = paint_colour(d,palette,object,path,"caret");
}

static void document_inspect(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvDocumentInspectUi *ui)
{
    const char *path = "serverDocuments.inspect";
    document_layout(d,object,palette,"serverDocuments.inspect.layout",&ui->layout);
    const Metric fields[] = {
        {"minBodyHeight",&ui->min_body_height,40,UI_METRIC_LIMIT},
        {"bodyHeightPadding",&ui->body_height_padding,0,256}, {"bodyTop",&ui->body_top,0,128},
        {"nameGap",&ui->name_gap,0,128}, {"nameRuleGap",&ui->name_rule_gap,0,64},
        {"titleInset",&ui->title_inset,0,256}, {"titleGap",&ui->title_gap,0,128},
        {"titleSize",&ui->title_size,6,40},
        {"stripeStart",&ui->stripe_start,0,128}, {"stripeStep",&ui->stripe_step,1,128},
        {"crossTextX",&ui->cross_text_x,0,255}, {"crossTextY",&ui->cross_text_y,0,255},
        {"crossSize",&ui->cross_size,6,40},
        {"buttonWidth",&ui->button_width,20,256}, {"buttonHeight",&ui->button_height,12,128},
        {"buttonRight",&ui->button_right,1,256}, {"buttonTop",&ui->button_top,0,128},
        {"buttonTextX",&ui->button_text_x,0,255}, {"footerTextTop",&ui->footer_text_top,0,255},
        {"footerTextGap",&ui->footer_text_gap,0,128}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    const SvDocumentLayoutUi *layout = &ui->layout;
    if (ui->body_top + layout->body_bottom >= ui->min_body_height ||
        ui->name_gap > layout->body_bottom ||
        ui->title_inset + ui->title_gap + layout->header_height >= layout->width ||
        ui->cross_text_x >= layout->header_height - 1 || ui->cross_text_y >= layout->header_height - 1 ||
        ui->button_right + ui->button_width >= layout->width ||
        ui->button_top + ui->button_height > layout->footer_height ||
        ui->footer_text_top < ui->button_top || ui->footer_text_top >= ui->button_top + ui->button_height ||
        ui->button_text_x >= ui->button_width)
        issue(d,"%s: header, text area, and close controls must fit the frame",path);
    ui->close = paint(d,palette,styles,style_reference(d,object,path,"closeStyle",styles));
    ui->body = paint_colour(d,palette,object,path,"body");
    ui->stripe = paint_colour(d,palette,object,path,"stripe");
    ui->name_rule = paint_colour(d,palette,object,path,"nameRule");
    ui->cross_rule = paint_colour(d,palette,object,path,"crossRule");
    ui->footer_rule = paint_colour(d,palette,object,path,"footerRule");
}

static void server_documents(Diagnostic *d, json_t *root, SvServerDocumentsUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"serverDocuments");
    if (!object && defaults) {
        *ui = defaults->documents;
        return;
    }
    const Metric fields[] = {
        {"safeMargin",&ui->safe_margin,0,128}, {"waitingSize",&ui->waiting_size,6,40},
        {"hintSize",&ui->hint_size,6,40}
    };
    const char *path = "serverDocuments";
    metrics(d,object,path,fields,SDL_arraysize(fields));
    json_t *palette = json_object_get(root,"colors"), *styles = json_object_get(root,"styles");
    ui->backdrop = paint_colour(d,palette,object,path,"backdrop");
    if (d->ok) document_viewer(d,json_object_get(object,"viewer"),palette,&ui->viewer);
    if (d->ok) document_inspect(d,json_object_get(object,"inspect"),palette,styles,&ui->inspect);
}

static void store_ui(Diagnostic *d, json_t *root, SvWidgetSettingsConfig *config,
    const SvWidgetSettingsConfig *defaults)
{
    const char *path = "store";
    json_t *object = json_object_get(root,path);
    SvStoreUi *ui = &config->store;
    if (!object && defaults) *ui = defaults->store;
    const SvServerDialogUi *request = &config->dialogs.request;
    ui->frame = config->dialogs.frame;
    ui->backdrop = request->backdrop;
    ui->title_text = request->title;
    ui->details_text = config->dialogs.prompt;
    ui->hint_text = request->hint;
    if (!object && defaults) return;
    const Metric fields[] = {
        {"height",&ui->height,64,320},
        {"textInset",&ui->text_inset,0,50}, {"textRightInset",&ui->text_right_inset,0,50},
        {"titleTop",&ui->title_top,0,220}, {"titleSize",&ui->title_size,8,24},
        {"detailsTop",&ui->details_top,0,250}, {"detailsSize",&ui->details_size,8,24},
        {"hintTop",&ui->hint_top,0,280}, {"hintSize",&ui->hint_size,8,24}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    bool centered = json_object_get(object,"width") != NULL;
    if (centered) {
        const Metric dialog[] = {
            {"width",&ui->width,220,UI_METRIC_LIMIT}, {"margin",&ui->margin,4,96},
            {"headerHeight",&ui->header_height,12,256}
        };
        metrics(d,object,path,dialog,SDL_arraysize(dialog));
        if (ui->header_height < ui->title_top + ui->title_size || ui->header_height >= ui->details_top)
            issue(d,"%s.headerHeight: must fit between the title and details",path);
    } else {
        const Metric anchored[] = {
            {"leftMargin",&ui->left_margin,0,96}, {"rightMargin",&ui->right_margin,0,96},
            {"top",&ui->top,0,220}
        };
        metrics(d,object,path,anchored,SDL_arraysize(anchored));
        ui->header_height = SDL_clamp(request->standard_header,
            ui->title_top + ui->title_size, ui->details_top);
    }
    if (ui->title_top + ui->title_size > ui->details_top ||
        ui->details_top + ui->details_size > ui->hint_top ||
        ui->hint_top + ui->hint_size > ui->height)
        issue(d,"%s.height: must fit the title, store details and hint in order",path);

    if (!d->ok) return;

    json_t *palette = json_object_get(root,"colors"), *styles = json_object_get(root,"styles");
    if (json_object_get(object,"panelStyle")) {
        SvUiPaint panel = paint(d,palette,styles,style_reference(d,object,path,"panelStyle",styles));
        if (panel.background.a) ui->frame.body = panel.background;
        ui->frame.rims[0] = panel.border;
        ui->title_text = panel.text;
    }
    if (json_object_get(object,"middleRim")) ui->frame.rims[1] = paint_colour(d,palette,object,path,"middleRim");
    if (json_object_get(object,"innerRim")) ui->frame.rims[2] = paint_colour(d,palette,object,path,"innerRim");
    if (json_object_get(object,"backdrop")) ui->backdrop = paint_colour(d,palette,object,path,"backdrop");
    if (json_object_get(object,"detailsText")) ui->details_text = paint_colour(d,palette,object,path,"detailsText");
    if (json_object_get(object,"hintText")) ui->hint_text = paint_colour(d,palette,object,path,"hintText");
}

static void hud_mode(Diagnostic *d, json_t *object, const char *path, SvHudModeUi *ui, bool small)
{
    const Metric shared[] = {
        {"leftWidth",&ui->left_width,200,UI_METRIC_LIMIT}, {"fitBottom",&ui->fit_bottom,0,96}
    };
    const Metric right[] = {{"rightWidth",&ui->right_width,96,UI_METRIC_LIMIT}};
    const Metric feed[] = {
        {"feedHeight",&ui->feed_height,38,256}, {"feedGap",&ui->feed_gap,0,64}
    };
    metrics(d,object,path,shared,SDL_arraysize(shared));
    if (small) {
        metrics(d,object,path,feed,SDL_arraysize(feed));
        ui->fit_height = true;
    } else {
        metrics(d,object,path,right,SDL_arraysize(right));
        json_t *fit = json_object_get(object,"fitHeight");
        if (!json_is_boolean(fit)) issue(d,"%s.fitHeight: expected a boolean",path);
        ui->fit_height = json_is_true(fit);
    }
}

static void hud_density(Diagnostic *d, json_t *object, const char *path, SvHudDensityUi *ui)
{
    const Metric fields[] = {
        {"inset",&ui->inset,0,64}, {"top",&ui->top,0,64},
        {"effectsInset",&ui->effects_inset,2,48}, {"effectsHeadingHeight",&ui->effects_heading_height,16,96},
        {"effectsTitleTop",&ui->effects_title_top,0,80}, {"effectsTitleSize",&ui->effects_title_size,6,40},
        {"effectsRuleTop",&ui->effects_rule_top,0,80},
        {"tileHeight",&ui->tile_height,16,64}, {"tileGap",&ui->tile_gap,0,20},
        {"effectsBottom",&ui->effects_bottom,0,48}, {"expandedMinimum",&ui->expanded_minimum,64,256}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if (ui->effects_title_top >= ui->effects_heading_height || ui->effects_rule_top >= ui->effects_heading_height)
        issue(d,"%s: status effects heading must contain its title and rule",path);
}

static void hud_chrome(Diagnostic *d, json_t *object, json_t *palette, SvHudChromeUi *ui)
{
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"clear",&ui->clear}, {"panelOuterRim",&ui->panel_rim[0]}, {"panelMiddleRim",&ui->panel_rim[1]},
        {"panelInnerRim",&ui->panel_rim[2]}, {"leftEdge",&ui->left_edge}, {"leftInnerEdge",&ui->left_inner_edge},
        {"mapWell",&ui->map_well}, {"mapBorder",&ui->map_border}, {"mapBackground",&ui->map_background},
        {"cardFill",&ui->card_fill}, {"cardTop",&ui->card_top}, {"cardShadow",&ui->card_shadow},
        {"cardRule",&ui->card_rule}, {"widgetBorder",&ui->widget_border}, {"blockCorner",&ui->block_corner},
        {"heading",&ui->heading}, {"label",&ui->label}, {"secondaryLabel",&ui->secondary_label},
        {"detailLabel",&ui->detail_label}, {"effectsRule",&ui->effects_rule}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out = paint_colour(d,palette,object,"hud.chrome",roles[i].key);
}

static float decimal_metric(Diagnostic *d, json_t *object, const char *path, const char *key,
    float min, float max)
{
    json_t *node = json_object_get(object,key);
    double value = json_number_value(node);
    if (!json_is_number(node) || !(value >= min && value <= max))
        issue(d,"%s.%s: expected a number in %g..%g",path,key,min,max);
    return (float)value;
}

static const char *const hud_shortcut_names[SV_HUD_SHORTCUT_COUNT] = {
    "character", "inventory", "equipment", "menu", "skills", "abilities"
};

static void hud_shortcut_content(Diagnostic *d, json_t *object, SvHudShortcutsUi *ui)
{
    const char *path = "hud.shortcuts.content";
    const Metric fields[] = {
        {"iconSize",&ui->icon_size,1,64}, {"innerInset",&ui->inner_inset,0,12},
        {"keySize",&ui->key_size,1,32}, {"badgeWidth",&ui->badge_width,1,64},
        {"longBadgeWidth",&ui->long_badge_width,1,64}, {"badgeHeight",&ui->badge_height,1,64},
        {"badgeRight",&ui->badge_right,0,36}, {"badgeBottom",&ui->badge_bottom,0,36},
        {"characterIconSize",&ui->character_icon_size,1,64},
        {"characterIconOffsetY",&ui->character_icon_offset_y,-24,24},
        {"characterKeyRight",&ui->character_key_right,1,32},
        {"characterKeyBottom",&ui->character_key_bottom,1,32}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    json_t *positions = json_object_get(object,"positions");
    bool occupied[2][3] = {{false}};
    for (size_t i = 0; d->ok && i < SDL_arraysize(hud_shortcut_names); ++i) {
        const char *name = hud_shortcut_names[i];
        json_t *position = json_object_get(positions,name);
        /* Existing user files only described the four original shortcuts. */
        if(!position && i>=SV_HUD_SHORTCUT_SKILLS){
            SDL_Point cell=ui->positions[i];
            if(cell.x<0||cell.x>=3||cell.y<0||cell.y>=2||occupied[cell.y][cell.x]){
                for(int y=0;y<2;++y)for(int x=0;x<3;++x)if(!occupied[y][x]){
                    cell=(SDL_Point){x,y};goto found_shortcut_cell;
                }
            }
found_shortcut_cell:
            occupied[cell.y][cell.x]=true;ui->positions[i]=cell;continue;
        }
        json_t *column = json_array_get(position,0), *row = json_array_get(position,1);
        json_int_t x = json_integer_value(column), y = json_integer_value(row);
        if (json_array_size(position) != 2 || !json_is_integer(column) || !json_is_integer(row) ||
            x < 0 || x >= 3 || y < 0 || y >= 2)
            issue(d,"%s.positions.%s: expected [column 0..2, row 0..1]",path,name);
        else if (occupied[y][x])
            issue(d,"%s.positions.%s: two buttons cannot share a cell",path,name);
        else {
            occupied[y][x] = true;
            ui->positions[i] = (SDL_Point){(int)x,(int)y};
        }
    }
}

static void hud_shortcut_tooltip(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvHudShortcutTooltipUi *ui)
{
    const char *path = "hud.shortcuts.tooltip";
    const Metric fields[] = {
        {"textSize",&ui->text_size,1,32}, {"insetX",&ui->inset_x,0,48},
        {"insetY",&ui->inset_y,0,48}, {"gap",&ui->gap,0,48}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    ui->paint = paint(d,palette,styles,style_reference(d,object,path,"style",styles));
    json_t *alignments = json_object_get(object,"alignment");
    for (size_t i = SV_HUD_SHORTCUT_INVENTORY; d->ok && i < SDL_arraysize(hud_shortcut_names); ++i) {
        const char *name = hud_shortcut_names[i];
        const char *alignment = json_string_value(json_object_get(alignments,name));
        if(!alignment&&i>=SV_HUD_SHORTCUT_SKILLS)continue;
        if (alignment && !strcmp(alignment,"center")) ui->centered[i] = true;
        else if (alignment && !strcmp(alignment,"start")) ui->centered[i] = false;
        else issue(d,"%s.alignment.%s: expected center or start",path,name);
    }
}

static void hud_status_tooltip(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvHudStatusTooltipUi *ui)
{
    const char *path = "hud.statusTooltip";
    const Metric fields[] = {
        {"textSize",&ui->text_size,1,32}, {"insetX",&ui->inset_x,0,48},
        {"textTop",&ui->text_top,0,48}, {"height",&ui->height,12,120}, {"bottom",&ui->bottom,0,48},
        {"mapGap",&ui->map_gap,0,64}, {"effectGap",&ui->effect_gap,0,64},
        {"encumbranceGap",&ui->encumbrance_gap,0,64}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if (ui->text_top + ui->text_size > ui->height)
        issue(d,"%s.height: must fit the text and its top inset",path);
    ui->paint = paint(d,palette,styles,style_reference(d,object,path,"style",styles));
}

static void hud_shortcuts(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvHudShortcutsUi *ui, const SvHudShortcutsUi *defaults, int minimum_left)
{
    const char *path = "hud.shortcuts";
    if (defaults) *ui = *defaults;
    const Metric fields[] = {
        {"inset",&ui->inset,1,48}, {"gap",&ui->gap,0,24}, {"height",&ui->height,28,64},
        {"bottom",&ui->bottom,1,36}, {"trayHeight",&ui->tray_height,64,256}, {"trayInset",&ui->tray_inset,0,24}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if (ui->tray_height + ui->tray_inset < 2 * ui->height + ui->gap + ui->bottom)
        issue(d,"%s: tray must fit both rows of buttons",path);
    ui->base = paint(d,palette,styles,style_reference(d,object,path,"baseStyle",styles));
    ui->character_hover = paint(d,palette,styles,style_reference(d,object,path,"characterHoverStyle",styles));
    ui->action_hover = paint(d,palette,styles,style_reference(d,object,path,"actionHoverStyle",styles));
    ui->key = paint_colour(d,palette,object,path,"key");
    ui->key_background = paint_colour(d,palette,object,path,"keyBackground");
    ui->inner = paint_colour(d,palette,object,path,"inner");
    ui->inner_hover = paint_colour(d,palette,object,path,"innerHover");
    json_t *content = json_object_get(object,"content"), *tooltip = json_object_get(object,"tooltip");
    if (d->ok && (content || !defaults)) hud_shortcut_content(d,content,ui);
    if (d->ok && (tooltip || !defaults)) hud_shortcut_tooltip(d,tooltip,palette,styles,&ui->tooltip);
    int available = minimum_left - 2 * (ui->inset + ui->gap);
    if (d->ok && available < 60) issue(d,"%s: inset and gap must leave room for the buttons",path);
    if (d->ok && content && (3 * SDL_max(ui->icon_size,ui->character_icon_size) > available ||
        3 * (SDL_max(ui->badge_width,ui->long_badge_width) + ui->badge_right) > available))
        issue(d,"%s: icons and badges must fit between the button insets",path);
    if (d->ok && (ui->icon_size > ui->height || 2 * ui->inner_inset >= ui->height ||
        6 * ui->inner_inset >= available || ui->badge_height + ui->badge_bottom > ui->height ||
        ui->character_icon_size + 2 * SDL_abs(ui->character_icon_offset_y) > ui->height ||
        ui->character_key_bottom > ui->height || 3 * ui->character_key_right > available))
        issue(d,"%s.content: icon, rim and key geometry must fit the buttons",path);
}

static SvHudMeterGradient hud_meter_gradient(Diagnostic *d, json_t *object, json_t *palette, const char *path)
{
    SvHudMeterGradient gradient;
    gradient.start = paint_colour(d,palette,object,path,"start");
    gradient.middle = paint_colour(d,palette,object,path,"middle");
    gradient.end = paint_colour(d,palette,object,path,"end");
    gradient.midpoint = decimal_metric(d,object,path,"midpoint",0.01f,0.99f);
    return gradient;
}

static SvHudEnamelUi hud_enamel(Diagnostic *d, json_t *object, json_t *palette, const char *section, const char *key)
{
    char path[80];
    SDL_snprintf(path,sizeof(path),"%s.%s",section,key);
    json_t *definition = json_object_get(object,key);
    SvHudEnamelUi fill;
    fill.gradient = hud_meter_gradient(d,definition,palette,path);
    fill.highlight = paint_colour(d,palette,definition,path,"highlight");
    fill.highlight_end = decimal_metric(d,definition,path,"highlightEnd",0,1);
    return fill;
}

static void hud_experience_meter(Diagnostic *d, json_t *object, json_t *palette, SvHudExperienceUi *ui,
    int group_height, int content_width)
{
    const char *path = "hud.meters.experience";
    const Metric fields[] = {
        {"height",&ui->height,14,80}, {"valueRight",&ui->value_right,0,40}, {"valueTop",&ui->value_top,0,72},
        {"valueSize",&ui->value_size,6,36}, {"valueShadow",&ui->value_shadow,0,8},
        {"levelSize",&ui->level_size,6,36}, {"capLeft",&ui->cap_left,0,100}, {"capTop",&ui->cap_top,0,72},
        {"capReserve",&ui->cap_reserve,0,512}, {"capSize",&ui->cap_size,6,36}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    ui->bar_inset = decimal_metric(d,object,path,"barInset",0,80);
    ui->bar_top = decimal_metric(d,object,path,"barTop",2,72);
    ui->badge_radius = decimal_metric(d,object,path,"badgeRadius",8,48);
    float center_y = ui->bar_top + ui->height / 2.f;
    if (ui->bar_top + ui->height + 2 > group_height || center_y - ui->badge_radius < 0 ||
        center_y + ui->badge_radius > group_height || ui->value_top + ui->value_size > ui->height ||
        ui->cap_top + ui->cap_size > ui->height || ui->level_size > ui->badge_radius ||
        ui->bar_inset + ui->badge_radius + ui->value_right + ui->value_size >= content_width)
        issue(d,"%s: bar, badge and text must fit inside the experience group",path);
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"border",&ui->border}, {"nearLevelBorder",&ui->near_level_border},
        {"valueText",&ui->value_text}, {"capText",&ui->cap_text},
        {"badgeEdge",&ui->badge_edge}, {"badgeOuter",&ui->badge_outer}, {"badgeInner",&ui->badge_inner},
        {"badgeDetail",&ui->badge_detail}, {"badgeLight",&ui->badge_light},
        {"badgeMiddle",&ui->badge_middle}, {"badgeDark",&ui->badge_dark}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out = paint_colour(d,palette,object,path,roles[i].key);
    if (!d->ok) return;
    ui->normal = hud_enamel(d,object,palette,path,"normal");
    ui->near_level = hud_enamel(d,object,palette,path,"nearLevel");
    ui->drained = hud_enamel(d,object,palette,path,"drained");
}

static void hud_resource_meters(Diagnostic *d, json_t *object, json_t *palette, SvHudResourcesUi *ui,
    int step, int content_width)
{
    const char *path = "hud.meters.resources";
    const Metric fields[] = {
        {"height",&ui->height,16,76}, {"top",&ui->top,2,48}, {"bottom",&ui->bottom,0,48},
        {"expandedTop",&ui->expanded_top,2,48}, {"expandedBottom",&ui->expanded_bottom,0,48},
        {"tallStamina",&ui->tall_stamina,0,32}, {"labelInset",&ui->label_inset,0,40},
        {"valueInset",&ui->value_inset,0,40}, {"labelSize",&ui->label_size,6,36},
        {"valueSize",&ui->value_size,6,36}, {"labelLineHeight",&ui->label_line_height,6,76},
        {"valueLineHeight",&ui->value_line_height,6,76}, {"shadow",&ui->shadow,0,8}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if (ui->height + 2 > step)
        issue(d,"%s.height: bars and rims must fit within hud.groups.resourceStep",path);
    if (ui->label_size > ui->label_line_height || ui->value_size > ui->value_line_height ||
        SDL_max(ui->label_line_height,ui->value_line_height) > ui->height ||
        ui->label_inset + ui->value_inset + ui->label_size + ui->value_size >= content_width)
        issue(d,"%s: labels and values must fit inside the bars",path);
    if (!d->ok) return;
    ui->unavailable = paint_colour(d,palette,object,path,"unavailable");
    ui->health = hud_enamel(d,object,palette,path,"health");
    ui->mana = hud_enamel(d,object,palette,path,"mana");
    ui->stamina = hud_enamel(d,object,palette,path,"stamina");
}

static void hud_ping_meter(Diagnostic *d, json_t *object, json_t *palette, json_t *styles, SvHudPingUi *ui,
    int group_height, int content_width)
{
    const char *path = "hud.meters.ping";
    const Metric fields[] = {
        {"labelWidth",&ui->label_width,20,110}, {"labelTop",&ui->label_top,0,72},
        {"labelSize",&ui->label_size,6,36}, {"height",&ui->height,10,76},
        {"valueInset",&ui->value_inset,0,40}, {"valueTop",&ui->value_top,0,72},
        {"valueSize",&ui->value_size,6,36}, {"shadow",&ui->shadow,0,8}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    ui->bar_top = decimal_metric(d,object,path,"barTop",1,72);
    if (ui->bar_top + ui->height + 1 > group_height || ui->label_top + ui->label_size > group_height ||
        ui->value_top < ui->bar_top || ui->value_top + ui->value_size > ui->bar_top + ui->height ||
        ui->label_width + ui->value_inset + ui->value_size >= content_width)
        issue(d,"%s: bar, label and value must fit inside the ping group",path);
    if (!d->ok) return;
    ui->paint = paint(d,palette,styles,style_reference(d,object,path,"style",styles));
    ui->outer_rim = paint_colour(d,palette,object,path,"outerRim");
    ui->good = paint_colour(d,palette,object,path,"good");
    ui->fair = paint_colour(d,palette,object,path,"fair");
    ui->slow = paint_colour(d,palette,object,path,"slow");
    ui->poor = paint_colour(d,palette,object,path,"poor");
}

static void hud_expanded_meters(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvHudExpandedMetersUi *ui, int minimum_height, int content_width)
{
    const char *path = "hud.meters.expanded";
    const Metric fields[] = {
        {"top",&ui->top,2,40}, {"bottom",&ui->bottom,2,40}, {"columnGap",&ui->column_gap,2,32},
        {"tickInset",&ui->tick_inset,1,24}, {"badgeWidth",&ui->badge_width,16,160},
        {"badgeHeight",&ui->badge_height,16,96}, {"badgeInset",&ui->badge_inset,0,24},
        {"valueTop",&ui->value_top,0,80}, {"valueSize",&ui->value_size,6,36},
        {"maximumTop",&ui->maximum_top,0,80}, {"maximumSize",&ui->maximum_size,6,36}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    int column = (content_width - 2 * ui->column_gap) / 3;
    if (ui->top + ui->bottom + ui->badge_height > minimum_height ||
        ui->value_top + ui->value_size > ui->maximum_top ||
        ui->maximum_top + ui->maximum_size > ui->badge_height ||
        column <= 2 * SDL_max(ui->tick_inset,ui->badge_inset) + 4)
        issue(d,"%s: leave room for three columns and their value badges",path);
    if (!d->ok) return;
    ui->badge = paint(d,palette,styles,style_reference(d,object,path,"badgeStyle",styles));
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"outerRim",&ui->outer_rim}, {"middleRim",&ui->middle_rim}, {"border",&ui->border},
        {"graphicsBorder",&ui->graphics_border}, {"tick",&ui->tick}, {"badgeTop",&ui->badge_top},
        {"badgeInner",&ui->badge_inner}, {"badgeRule",&ui->badge_rule}, {"maximumText",&ui->maximum_text}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out = paint_colour(d,palette,object,path,roles[i].key);
    ui->health_background = hud_meter_gradient(d,json_object_get(object,"healthBackground"),palette,
        "hud.meters.expanded.healthBackground");
    ui->mana_background = hud_meter_gradient(d,json_object_get(object,"manaBackground"),palette,
        "hud.meters.expanded.manaBackground");
    ui->health_fill = hud_meter_gradient(d,json_object_get(object,"healthFill"),palette,"hud.meters.expanded.healthFill");
    ui->mana_fill = hud_meter_gradient(d,json_object_get(object,"manaFill"),palette,"hud.meters.expanded.manaFill");
}

static void hud_meters(Diagnostic *d, json_t *object, json_t *palette, json_t *styles, SvHudUi *hud)
{
    const char *path = "hud.meters.enamel";
    json_t *enamel = json_object_get(object,"enamel");
    SvHudMetersUi *ui = &hud->meters;
    const Metric fields[] = {{"segmentStep",&ui->enamel.segment_step,4,80}};
    metrics(d,enamel,path,fields,SDL_arraysize(fields));
    if (!d->ok) return;
    ui->enamel.paint = paint(d,palette,styles,style_reference(d,enamel,path,"style",styles));
    ui->enamel.outer_rim = paint_colour(d,palette,enamel,path,"outerRim");
    ui->enamel.middle_rim = paint_colour(d,palette,enamel,path,"middleRim");
    ui->enamel.top_rule = paint_colour(d,palette,enamel,path,"topRule");
    ui->enamel.segment = paint_colour(d,palette,enamel,path,"segment");

    int width = hud->minimum_left_content - 2 * (SDL_max(hud->compact.inset,hud->regular.inset) +
        hud->groups.content_inset);
    int height = SDL_min(hud->compact.expanded_minimum,hud->regular.expanded_minimum);
    if (d->ok) hud_experience_meter(d,json_object_get(object,"experience"),palette,&ui->experience,
        hud->groups.experience,width);
    if (d->ok) hud_resource_meters(d,json_object_get(object,"resources"),palette,&ui->resources,
        hud->groups.resource_step,width);
    if (d->ok) hud_ping_meter(d,json_object_get(object,"ping"),palette,styles,&ui->ping,hud->groups.ping,width);
    if (d->ok) hud_expanded_meters(d,json_object_get(object,"expanded"),palette,styles,&ui->expanded,height,width);
}

static void hud_detail_row(Diagnostic *d, json_t *object, const char *path, SvHudDetailRowUi *ui,
    int height, int width)
{
    const Metric fields[] = {
        {"iconTop",&ui->icon_top,0,96}, {"iconSize",&ui->icon_size,1,64},
        {"labelLeft",&ui->label_left,0,128}, {"labelTop",&ui->label_top,0,96},
        {"labelSize",&ui->label_size,1,48}, {"valueTop",&ui->value_top,0,96},
        {"valueSize",&ui->value_size,1,48}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    if (ui->icon_top + ui->icon_size > height || ui->label_top + ui->label_size > height ||
        ui->value_top + ui->value_size > height || ui->icon_size > ui->label_left ||
        ui->label_left + ui->label_size + ui->value_size >= width)
        issue(d, "%s: icon and text must fit the row", path);
}

static void hud_encumbrance_strip(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvHudUi *hud)
{
    const char *path = "hud.details.encumbrance";
    SvHudEncumbranceStripUi *ui = &hud->details.encumbrance;
    const Metric fields[] = {
        {"regularInset",&ui->regular_inset,0,64}, {"compactInset",&ui->compact_inset,0,64},
        {"top",&ui->top,0,96}, {"height",&ui->height,4,96},
        {"regularIcon",&ui->regular_icon,1,48}, {"compactIcon",&ui->compact_icon,1,48},
        {"iconTop",&ui->icon_top,0,64}, {"dividerInset",&ui->divider_inset,0,32},
        {"textTop",&ui->text_top,0,64}, {"textSize",&ui->text_size,1,48}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    int inset = SDL_max(hud->regular.inset+ui->regular_inset, hud->compact.inset+ui->compact_inset);
    if (ui->top + ui->height > hud->groups.encumbrance || 2 * inset >= hud->minimum_left_content ||
        ui->text_top + ui->text_size > ui->height || 2 * ui->divider_inset >= ui->height ||
        ui->icon_top + SDL_max(ui->compact_icon,ui->regular_icon) > ui->height)
        issue(d, "%s: strip and content must fit the encumbrance group", path);
    ui->text_offset = decimal_metric(d, object, path, "textOffset", 0, 0.75f);
    ui->paint = paint(d, palette, styles, style_reference(d, object, path, "style", styles));
    ui->divider = paint_colour(d, palette, object, path, "divider");
}

static void hud_effects_content(Diagnostic *d, json_t *object, json_t *palette, SvHudUi *hud)
{
    const char *path = "hud.details.effects";
    SvHudEffectsContentUi *ui = &hud->details.effects;
    const Metric fields[] = {
        {"compactIcon",&ui->compact_icon,1,48}, {"regularIcon",&ui->regular_icon,1,48},
        {"headingGap",&ui->heading_gap,0,48}, {"afkSize",&ui->afk_size,1,36},
        {"extraTop",&ui->extra_top,0,64}, {"extraSize",&ui->extra_size,1,48},
        {"extraStep",&ui->extra_step,1,64}, {"extraPadding",&ui->extra_padding,0,96},
        {"extraRuleTop",&ui->extra_rule_top,0,64}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    if (ui->compact_icon > hud->compact.tile_height || ui->regular_icon > hud->regular.tile_height ||
        ui->afk_size + hud->compact.effects_title_top > hud->compact.effects_heading_height ||
        ui->afk_size + hud->regular.effects_title_top > hud->regular.effects_heading_height ||
        ui->extra_size > ui->extra_step || ui->extra_top > ui->extra_padding ||
        ui->extra_rule_top > ui->extra_top)
        issue(d, "%s: icons and headings must fit their available space", path);
    ui->afk = paint_colour(d, palette, object, path, "afkText");
    ui->extra_rule = paint_colour(d, palette, object, path, "extraRule");
}

static void hud_auxiliary_meters(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvHudUi *hud, int width)
{
    SvHudDetailsUi *ui = &hud->details;
    SvHudSanityMeterUi *sanity = &ui->sanity_meter;
    const char *path = "hud.details.sanityMeter";
    json_t *definition = json_object_get(object, "sanityMeter");
    const Metric sanity_fields[] = {
        {"width",&sanity->width,3,200}, {"reserve",&sanity->reserve,0,128},
        {"top",&sanity->top,1,64}, {"height",&sanity->height,3,64}
    };
    metrics(d, definition, path, sanity_fields, SDL_arraysize(sanity_fields));
    if (sanity->reserve + 2 >= width || sanity->top + sanity->height + 1 > ui->armour_top)
        issue(d, "%s: must leave room for the label and armour row", path);
    sanity->outer_rim = paint_colour(d, palette, definition, path, "outerRim");
    sanity->background = paint_colour(d, palette, definition, path, "background");
    sanity->border = paint_colour(d, palette, definition, path, "border");

    SvHudEnemyMeterUi *enemy = &ui->enemy_meter;
    path = "hud.details.enemyMeter";
    definition = json_object_get(object, "enemyMeter");
    const Metric enemy_fields[] = {
        {"inset",&enemy->inset,2,64}, {"top",&enemy->top,2,64}, {"height",&enemy->height,3,64}
    };
    metrics(d, definition, path, enemy_fields, SDL_arraysize(enemy_fields));
    if (enemy->top + enemy->height + 2 > hud->groups.enemy ||
        2 * (enemy->inset + SDL_max(hud->compact.inset,hud->regular.inset)) + 2 >= hud->minimum_left_content)
        issue(d, "%s: must fit inside the enemy group", path);
    enemy->frame.paint = paint(d, palette, styles, style_reference(d, definition, path, "style", styles));
    enemy->frame.outer_rim = paint_colour(d, palette, definition, path, "outerRim");
    enemy->frame.middle_rim = paint_colour(d, palette, definition, path, "middleRim");
    enemy->frame.top_rule = paint_colour(d, palette, definition, path, "topRule");
    enemy->inactive_fill = paint_colour(d, palette, definition, path, "inactiveFill");
    enemy->inactive_outer = paint_colour(d, palette, definition, path, "inactiveOuter");
    enemy->inactive_border = paint_colour(d, palette, definition, path, "inactiveBorder");
    enemy->inactive_rule = paint_colour(d, palette, definition, path, "inactiveRule");
    if (d->ok) enemy->enamel = hud_enamel(d, definition, palette, path, "enamel");
}

static void hud_details(Diagnostic *d, json_t *object, json_t *palette, json_t *styles, SvHudUi *hud)
{
    const char *path = "hud.details";
    SvHudDetailsUi *ui = &hud->details;
    const SvHudGroupsUi *groups = &hud->groups;
    const Metric fields[] = {
        {"armourTop",&ui->armour_top,1,96}, {"armourOnlyTop",&ui->armour_only_top,0,96},
        {"armourOnlyFrameInset",&ui->armour_only_frame_inset,0,64}, {"blowsReserve",&ui->blows_reserve,0,256}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    int width = hud->minimum_left_content - 2 * (SDL_max(hud->compact.inset,hud->regular.inset) +
        groups->content_inset);
    if (ui->blows_reserve >= width)
        issue(d, "%s.blowsReserve: must leave room for the value", path);
    int armour_height = SDL_min(groups->sanity-ui->armour_top,
        groups->armor_only-ui->armour_only_top-ui->armour_only_frame_inset);
    const struct { const char *key; SvHudDetailRowUi *row; int height; } rows[] = {
        {"gold",&ui->gold,groups->gold}, {"attribute",&ui->attribute,groups->stats-5*groups->stat_step},
        {"sanity",&ui->sanity,ui->armour_top}, {"armour",&ui->armour,armour_height},
        {"action",&ui->action,SDL_min(groups->speed,groups->blows)}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(rows); ++i) {
        char row_path[48];
        SDL_snprintf(row_path, sizeof(row_path), "%s.%s", path, rows[i].key);
        hud_detail_row(d, json_object_get(object, rows[i].key), row_path, rows[i].row, rows[i].height, width);
    }
    ui->gold_text = paint_colour(d, palette, object, path, "goldText");
    const Metric location[] = {
        {"size",&ui->location.size,1,48}, {"gap",&ui->location.gap,0,48}, {"markerGap",&ui->location.marker_gap,0,48}
    };
    metrics(d, json_object_get(object, "location"), "hud.details.location", location, SDL_arraysize(location));
    if (ui->location.size > hud->map.location_height)
        issue(d, "%s.location.size: must fit the map location strip", path);
    if (d->ok) hud_encumbrance_strip(d, json_object_get(object,"encumbrance"), palette, styles, hud);
    if (d->ok) hud_effects_content(d, json_object_get(object,"effects"), palette, hud);
    if (d->ok) hud_auxiliary_meters(d, object, palette, styles, hud, width);
}

static void hud(Diagnostic *d, json_t *root, SvHudUi *ui, const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"hud");
    if (!object && defaults) {
        *ui = defaults->hud;
        return;
    }
    const Metric layout[] = {
        {"referenceWidth",&ui->reference_width,480,4096}, {"widthMinPercent",&ui->width_min_percent,40,150},
        {"widthMaxPercent",&ui->width_max_percent,50,200}, {"compactBelow",&ui->compact_below,480,4096},
        {"minimumLeftContent",&ui->minimum_left_content,220,512}
    };
    const Metric map[] = {
        {"insetX",&ui->map.inset_x,2,96}, {"insetY",&ui->map.inset_y,2,96},
        {"minimumWidth",&ui->map.minimum_width,64,512}, {"locationHeight",&ui->map.location_height,16,96},
        {"locationInset",&ui->map.location_inset,0,64}, {"wellInset",&ui->map.well_inset,1,64}
    };
    SvHudGroupsUi *g = &ui->groups;
    const Metric groups[] = {
        {"contentInset",&g->content_inset,4,36}, {"experience",&g->experience,46,160},
        {"gold",&g->gold,36,160}, {"encumbrance",&g->encumbrance,34,160}, {"ping",&g->ping,36,160},
        {"stats",&g->stats,120,400}, {"statStep",&g->stat_step,17,50}, {"sanity",&g->sanity,47,160},
        {"armorOnly",&g->armor_only,36,160}, {"resourceStep",&g->resource_step,36,80},
        {"enemy",&g->enemy,34,160}, {"speed",&g->speed,30,160}, {"blows",&g->blows,30,160}
    };
    const Metric sidebar[] = {
        {"inset",&ui->sidebar.inset,0,64}, {"feedMinimum",&ui->sidebar.feed_minimum,38,512},
        {"characterMinimum",&ui->sidebar.character_minimum,32,512}, {"characterShare",&ui->sidebar.character_share,1,100}
    };
    metrics(d,object,"hud",layout,SDL_arraysize(layout));
    metrics(d,json_object_get(object,"map"),"hud.map",map,SDL_arraysize(map));
    metrics(d,json_object_get(object,"groups"),"hud.groups",groups,SDL_arraysize(groups));
    metrics(d,json_object_get(object,"sidebar"),"hud.sidebar",sidebar,SDL_arraysize(sidebar));
    if (ui->width_min_percent > ui->width_max_percent)
        issue(d,"hud.widthMinPercent: must not exceed widthMaxPercent");
    if (ui->map.well_inset >= SDL_min(ui->map.inset_x,ui->map.inset_y))
        issue(d,"hud.map.wellInset: must fit inside the map margins");
    if (g->stats < 30 + 5 * g->stat_step)
        issue(d,"hud.groups.stats: must fit six stat rows");
    if (d->ok) hud_mode(d,json_object_get(object,"wide"),"hud.wide",&ui->wide,false);
    if (d->ok) hud_mode(d,json_object_get(object,"small"),"hud.small",&ui->small,true);
    if (d->ok) hud_density(d,json_object_get(object,"compact"),"hud.compact",&ui->compact);
    if (d->ok) hud_density(d,json_object_get(object,"regular"),"hud.regular",&ui->regular);
    const SvHudDensityUi *densities[] = {&ui->compact,&ui->regular};
    for (size_t i = 0; d->ok && i < SDL_arraysize(densities); ++i) {
        const SvHudDensityUi *density = densities[i];
        if (2 * (density->inset + g->content_inset) + 145 > ui->minimum_left_content ||
            2 * (density->inset + density->effects_inset) + 7 * density->tile_gap + 32 > ui->minimum_left_content)
            issue(d,"hud.minimumLeftContent: too narrow for status cards and their insets");
    }
    json_t *palette = json_object_get(root,"colors"), *styles = json_object_get(root,"styles");
    if (d->ok) hud_shortcuts(d,json_object_get(object,"shortcuts"),palette,styles,&ui->shortcuts,
        defaults ? &defaults->hud.shortcuts : NULL,ui->minimum_left_content);
    json_t *status_tooltip = json_object_get(object,"statusTooltip");
    if (d->ok && !status_tooltip && defaults) ui->status_tooltip = defaults->hud.status_tooltip;
    else if (d->ok) hud_status_tooltip(d,status_tooltip,palette,styles,&ui->status_tooltip);
    if (d->ok) hud_chrome(d,json_object_get(object,"chrome"),palette,&ui->chrome);
    json_t *meters = json_object_get(object,"meters");
    if (d->ok && !meters && defaults) {
        ui->meters = defaults->hud.meters;
        /* Earlier schema-1 sections used the same gap after the final resource. */
        int extra = g->resource_step - defaults->hud.groups.resource_step;
        ui->meters.resources.bottom += extra;
        ui->meters.resources.expanded_bottom += extra;
    } else if (d->ok) hud_meters(d,meters,palette,styles,ui);
    json_t *details = json_object_get(object,"details");
    if (d->ok && !details && defaults) ui->details = defaults->hud.details;
    else if (d->ok) hud_details(d,details,palette,styles,ui);
}

static void server_density(Diagnostic *d, json_t *object, const char *path, SvServerListDensity *out, int hint_line_gap)
{
    const Metric fields[] = {
        {"hintTop",&out->hint_top,6,56}, {"listTop",&out->list_top,32,144},
        {"rowHeight",&out->row_height,64,144}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    if (d->ok && out->list_top < out->hint_top + hint_line_gap + 12)
        issue(d, "%s.listTop: leave room for the shortcut hints", path);
}

static void server_direct(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvServerDirectUi *out, int panel_width)
{
    const char *path = "serverSelection.direct";
    const Metric fields[] = {
        {"width",&out->width,340,740}, {"height",&out->height,235,440},
        {"inset",&out->inset,10,40}, {"centerOffset",&out->center_offset,100,285},
        {"addressTop",&out->address_top,92,190}, {"addressHeight",&out->address_height,36,64},
        {"textInset",&out->text_inset,4,35}, {"actionBottom",&out->action_bottom,8,36},
        {"actionHeight",&out->action_height,24,64}, {"cancelWidth",&out->cancel_width,66,200},
        {"connectWidth",&out->connect_width,75,220}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    if (!d->ok) return;
    if (out->width > panel_width)
        issue(d, "%s.width: must fit inside the minimum panel width", path);
    if (out->cancel_width + out->connect_width + 2 * out->inset + 8 > out->width)
        issue(d, "%s: Cancel and Connect must fit side by side", path);
    if (out->address_top + out->address_height + 32 >
        out->height - out->action_bottom - out->action_height)
        issue(d, "%s: allow space between the address and actions for the status", path);
    out->frame = paint(d, palette, styles, style_reference(d, object, path, "frameStyle", styles));
    out->field = style(d, palette, styles, style_reference(d, object, path, "fieldStyle", styles));
    out->cancel = style(d, palette, styles, style_reference(d, object, path, "cancelStyle", styles));
    out->connect = style(d, palette, styles, style_reference(d, object, path, "connectStyle", styles));
    out->shade = paint_colour(d, palette, object, path, "shade");
    out->selection = paint_colour(d, palette, object, path, "selection");
    out->caret = paint_colour(d, palette, object, path, "caret");
    out->error = paint_colour(d, palette, object, path, "error");
}

static void server_selection(Diagnostic *d, json_t *root, SvServerSelectionUi *out,
    const SvWidgetSettingsConfig *defaults)
{
    const char *path = "serverSelection";
    json_t *object = json_object_get(root, path);
    if (!object && defaults) {
        *out = defaults->server_selection;
        return;
    }
    const Metric fields[] = {
        {"panelWidthOffset",&out->panel_width_offset,240,600},
        {"panelMinimumWidth",&out->panel_min_width,390,630},
        {"panelMaximumWidth",&out->panel_max_width,390,1200}, {"panelRadius",&out->panel_radius,0,20},
        {"compactMaxHeight",&out->compact_max_height,740,960},
        {"listInset",&out->list_inset,8,55}, {"listBottom",&out->list_bottom,4,42},
        {"rowGap",&out->row_gap,2,36}, {"groupHeight",&out->group_height,24,60},
        {"rowRadius",&out->row_radius,0,20}, {"badgeInset",&out->badge_inset,4,36},
        {"addressInset",&out->address_inset,48,120}, {"columnGap",&out->column_gap,4,32},
        {"doorSize",&out->door_size,28,58}, {"doorInset",&out->door_inset,4,32},
        {"doorRadius",&out->door_radius,0,14}, {"hintInset",&out->hint_inset,0,64},
        {"hintLineGap",&out->hint_line_gap,15,32}, {"hintRadius",&out->hint_radius,0,7}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    if (!d->ok) return;
    double icon_inset = json_number_value(json_object_get(object, "doorIconInset"));
    if (!(icon_inset >= 1 && icon_inset <= 10))
        issue(d, "%s.doorIconInset: expected a number in 1..10", path);
    out->door_icon_inset = (float)icon_inset;
    if (out->panel_max_width < out->panel_min_width)
        issue(d, "%s.panelMaximumWidth: must be at least panelMinimumWidth", path);
    if (out->badge_inset + 36 + 4 > out->address_inset ||
        out->panel_min_width - 2 * out->list_inset <
            out->address_inset + out->door_size + out->door_inset + 2 * out->column_gap + 200)
        issue(d, "%s: panel and row insets must leave room for address and status columns", path);
    server_density(d, json_object_get(object, "compact"), "serverSelection.compact", &out->compact, out->hint_line_gap);
    server_density(d, json_object_get(object, "regular"), "serverSelection.regular", &out->regular, out->hint_line_gap);
    if (!d->ok) return;
    json_t *palette = json_object_get(root, "colors"), *styles = json_object_get(root, "styles");
    out->panel = paint(d, palette, styles, style_reference(d, object, path, "panelStyle", styles));
    out->card = style(d, palette, styles, style_reference(d, object, path, "cardStyle", styles));
    out->selected = paint(d, palette, styles, style_reference(d, object, path, "selectedStyle", styles));
    out->badge = paint(d, palette, styles, style_reference(d, object, path, "badgeStyle", styles));
    out->door = style(d, palette, styles, style_reference(d, object, path, "doorStyle", styles));
    out->hint_key = style(d, palette, styles, style_reference(d, object, path, "hintKeyStyle", styles));
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"muted",&out->muted}, {"hintText",&out->hint_text},
        {"groupTitle",&out->group_title}, {"groupRule",&out->group_rule},
        {"doorSelected",&out->door_selected}, {"detail",&out->detail}, {"pingOnline",&out->ping_online},
        {"playerCount",&out->player_count}, {"players",&out->players}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out = paint_colour(d, palette, object, path, roles[i].key);
    if (d->ok) server_direct(d, json_object_get(object, "direct"), palette, styles,
        &out->direct, out->panel_min_width);
}

static float account_measure(Diagnostic *d, json_t *object, const char *key, float min, float max)
{
    double value = json_number_value(json_object_get(object,key));
    if (!(value >= min && value <= max))
        issue(d,"accountLogin.layout.%s: expected a number in %g..%g",key,min,max);
    return (float)value;
}

static void account_login(Diagnostic *d, json_t *root, SvAccountLoginUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"accountLogin");
    if (!object && defaults) {
        *ui = defaults->account_login;
        return;
    }
    const char *layout_path = "accountLogin.layout";
    json_t *layout = json_object_get(object,"layout");
    const Metric dimensions[] = {
        {"maxWidth",&ui->max_width,360,760}, {"sideInset",&ui->side_inset,18,65},
        {"shortHeight",&ui->short_height,750,980}, {"compactTop",&ui->compact_top,115,210},
        {"regularTop",&ui->regular_top,115,220},
        {"fieldHeight",&ui->field_height,34,60}, {"fieldGap",&ui->field_gap,36,82},
        {"fieldTextInset",&ui->text_inset,6,26}, {"labelGap",&ui->label_gap,13,32},
        {"revealWidth",&ui->reveal_width,42,100}, {"revealInset",&ui->reveal_inset,6,30},
        {"submitGap",&ui->submit_gap,14,54}, {"actionHeight",&ui->action_height,24,52},
        {"backWidth",&ui->back_width,50,136}, {"footerHeight",&ui->footer_height,38,76},
        {"footerInset",&ui->footer_inset,8,50}, {"headingHeight",&ui->heading_height,48,66},
        {"headingInset",&ui->heading_inset,10,42}, {"introTop",&ui->intro_top,58,98},
        {"introStep",&ui->intro_step,15,28}, {"tipsTop",&ui->tips_top,36,72},
        {"guideIntroTop",&ui->guide_intro_top,76,126}, {"guideWidth",&ui->guide_width,154,260},
        {"statusTop",&ui->status_top,118,184}, {"statusHeight",&ui->status_height,20,78}
    };
    metrics(d,layout,layout_path,dimensions,SDL_arraysize(dimensions));
    if (!d->ok) return;
    ui->back_top = account_measure(d,layout,"backTop",3,16);
    ui->tip_step = account_measure(d,layout,"tipStep",13,24);
    ui->guide_height = account_measure(d,layout,"guideHeight",13,30);
    if (!d->ok) return;
    if (ui->back_top + ui->action_height > ui->footer_height ||
        ui->intro_top < ui->heading_height + 6 ||
        ui->intro_top + 2*ui->intro_step + ui->label_gap + 12 > SDL_min(ui->compact_top,ui->regular_top) ||
        ui->tips_top < ui->action_height + 5 ||
        ui->guide_intro_top < ui->tips_top + ui->tip_step + 12 ||
        ui->status_top < ui->guide_intro_top + ui->tip_step + ui->guide_height)
        issue(d,"%s: intro, fields, tips, status and footer must have space",layout_path);
    if (SDL_max(ui->compact_top,ui->regular_top) + 2*ui->field_height + ui->field_gap + ui->submit_gap +
        ui->guide_intro_top + ui->tip_step + ui->guide_height + ui->footer_height > 555)
        issue(d,"%s: controls must fit at the minimum window size",layout_path);

    const Metric typography[] = {
        {"titleSize",&ui->title_size,14,23}, {"bodySize",&ui->body_size,9,15},
        {"labelSize",&ui->label_size,8,14}, {"helpSize",&ui->help_size,8,13},
        {"actionSize",&ui->action.size,8,14}, {"actionTracking",&ui->action.tracking,0,3},
        {"revealSize",&ui->reveal_size,12,19}
    };
    metrics(d,json_object_get(object,"text"),"accountLogin.text",typography,SDL_arraysize(typography));
    const char *path = "accountLogin.chrome";
    json_t *chrome = json_object_get(object,"chrome");
    const Metric geometry[] = {
        {"panelRadius",&ui->panel_radius,0,18}, {"fieldRadius",&ui->field_radius,0,16},
        {"fieldFocusGap",&ui->field_focus_gap,2,7}, {"actionFocusGap",&ui->action.focus_gap,1,7},
        {"glowOpacity",&ui->action.glow_opacity,0,100}, {"glowHoverOpacity",&ui->action.glow_hover_opacity,0,100},
        {"glowHeight",&ui->action.glow_height,5,100}
    };
    metrics(d,chrome,path,geometry,SDL_arraysize(geometry));
    if (!d->ok) return;
    json_t *palette=json_object_get(root,"colors"), *styles=json_object_get(root,"styles");
    ui->panel=paint(d,palette,styles,style_reference(d,chrome,path,"panelStyle",styles));
    ui->heading=paint(d,palette,styles,style_reference(d,chrome,path,"headingStyle",styles));
    ui->footer=paint(d,palette,styles,style_reference(d,chrome,path,"footerStyle",styles));
    ui->field=paint(d,palette,styles,style_reference(d,chrome,path,"fieldStyle",styles));
    ui->action.submit=style(d,palette,styles,style_reference(d,chrome,path,"submitStyle",styles));
    ui->action.back=style(d,palette,styles,style_reference(d,chrome,path,"backStyle",styles));
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"fieldFocus",&ui->field_focus}, {"selection",&ui->selection}, {"caret",&ui->caret},
        {"actionFocus",&ui->action.focus}, {"label",&ui->label}, {"error",&ui->error},
        {"reveal",&ui->reveal}, {"revealHot",&ui->reveal_hot},
        {"guide",&ui->guide}, {"guideHot",&ui->guide_hot}, {"ornament",&ui->ornament},
        {"actionGlow",&ui->action.glow}, {"actionGlowHover",&ui->action.glow_hover}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out=paint_colour(d,palette,chrome,path,roles[i].key);
}

static void character_selection(Diagnostic *d, json_t *root, SvCharacterSelectionUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"characterSelection");
    if (!object && defaults) {
        *ui = defaults->character_selection;
        return;
    }
    const char *path = "characterSelection.layout";
    const Metric dimensions[] = {
        {"inset",&ui->inset,12,48}, {"headingHeight",&ui->heading_height,46,74},
        {"sectionTop",&ui->section_top,60,106}, {"shortcutsTop",&ui->shortcuts_top,80,132},
        {"ornamentWidth",&ui->ornament_width,60,240},
        {"listTop",&ui->list_top,118,180}, {"listBottom",&ui->list_bottom,4,30},
        {"listGutter",&ui->list_gutter,4,18}, {"scrollWidth",&ui->scroll_width,2,12},
        {"compactRowWidth",&ui->compact_row_width,540,720},
        {"rowHeight",&ui->row_height,26,48}, {"compactRowHeight",&ui->compact_row_height,42,63},
        {"slotHeight",&ui->slot_height,34,60}, {"rowGap",&ui->row_gap,2,18},
        {"rowRadius",&ui->row_radius,4,12}, {"nameInset",&ui->name_inset,64,100},
        {"rowEndInset",&ui->row_end_inset,6,26}, {"columnGap",&ui->column_gap,4,18},
        {"modeWidth",&ui->mode_width,74,128}, {"locationWidth",&ui->location_width,128,220},
        {"wideFooterWidth",&ui->wide_footer_width,735,860},
        {"footerHeight",&ui->footer_height,36,66}, {"compactFooterHeight",&ui->compact_footer_height,62,94},
        {"buttonHeight",&ui->button_height,26,45}, {"buttonTop",&ui->button_top,4,14},
        {"buttonGap",&ui->button_gap,5,20}, {"backWidth",&ui->back_width,50,100},
        {"createWidth",&ui->create_width,132,205}, {"exclusiveWidth",&ui->exclusive_width,152,225},
        {"playWidth",&ui->play_width,50,105}, {"hintWidth",&ui->hint_width,88,150},
        {"slotTextInset",&ui->slot_text_inset,48,80},
        {"noticeWidth",&ui->notice_width,330,640}, {"noticeHeight",&ui->notice_height,160,300}
    };
    metrics(d,json_object_get(object,"layout"),path,dimensions,SDL_arraysize(dimensions));
    if (!d->ok) return;
    int actions_width = 2*ui->inset + ui->back_width + ui->create_width + ui->exclusive_width +
        ui->play_width + 3*ui->button_gap;
    if (ui->section_top < ui->heading_height + 12 || ui->shortcuts_top < ui->section_top + 18 ||
        ui->list_top < ui->shortcuts_top + 36 || ui->scroll_width >= ui->list_gutter ||
        ui->button_height + ui->button_top > ui->footer_height ||
        ui->button_height + 2*ui->button_top + 16 > ui->compact_footer_height ||
        ui->compact_row_height < ui->row_height || actions_width > 610 ||
        actions_width + ui->button_gap + ui->hint_width + 40 > ui->wide_footer_width) {
        issue(d,"%s: headings, rows and footer controls must fit",path);
        return;
    }

    const Metric typography[] = {
        {"titleSize",&ui->title_size,14,23}, {"subtitleSize",&ui->subtitle_size,8,13},
        {"sectionSize",&ui->section_size,9,14}, {"rowNameSize",&ui->row_name_size,13,22},
        {"rowTextSize",&ui->row_text_size,8,15}, {"locationSize",&ui->location_size,9,16},
        {"badgeSize",&ui->badge_size,8,13}, {"modeSize",&ui->mode_size,8,13},
        {"hintSize",&ui->hint_size,8,13}, {"actionSize",&ui->action.size,8,14},
        {"actionTracking",&ui->action.tracking,0,3}
    };
    metrics(d,json_object_get(object,"text"),"characterSelection.text",typography,SDL_arraysize(typography));
    path = "characterSelection.chrome";
    json_t *chrome = json_object_get(object,"chrome");
    const Metric geometry[] = {
        {"panelRadius",&ui->panel_radius,0,18}, {"actionFocusGap",&ui->action.focus_gap,1,7},
        {"glowOpacity",&ui->action.glow_opacity,0,100}, {"glowHoverOpacity",&ui->action.glow_hover_opacity,0,100},
        {"glowHeight",&ui->action.glow_height,5,100}
    };
    metrics(d,chrome,path,geometry,SDL_arraysize(geometry));
    if (!d->ok) return;
    json_t *palette=json_object_get(root,"colors"), *styles=json_object_get(root,"styles");
    const struct { const char *key; SvUiPaint *out; } paints[] = {
        {"panelStyle",&ui->panel}, {"headingStyle",&ui->heading}, {"footerStyle",&ui->footer},
        {"shortcutStyle",&ui->shortcut}, {"slotStyle",&ui->slot}, {"exclusiveSlotStyle",&ui->exclusive_slot},
        {"levelBadgeStyle",&ui->level_badge}, {"disabledActionStyle",&ui->disabled_action}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(paints); ++i)
        *paints[i].out=paint(d,palette,styles,style_reference(d,chrome,path,paints[i].key,styles));
    ui->row=style(d,palette,styles,style_reference(d,chrome,path,"rowStyle",styles));
    ui->action.submit=style(d,palette,styles,style_reference(d,chrome,path,"playStyle",styles));
    ui->action.back=style(d,palette,styles,style_reference(d,chrome,path,"secondaryActionStyle",styles));
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"ornament",&ui->ornament}, {"sectionLabel",&ui->section}, {"shortcutLabel",&ui->shortcut_label},
        {"selectedCenter",&ui->selected_center},
        {"selectedLeft",&ui->selected_left}, {"selectedRight",&ui->selected_right},
        {"selectedBorder",&ui->selected_border}, {"rowDetail",&ui->row_detail}, {"rowKey",&ui->row_key},
        {"modeBorder",&ui->mode_border}, {"modeText",&ui->mode_text}, {"location",&ui->location},
        {"selectedLocation",&ui->selected_location}, {"slotDiamond",&ui->slot_diamond}, {"slotMark",&ui->slot_mark},
        {"levelRing",&ui->level_ring}, {"scrollThumb",&ui->scroll}, {"hint",&ui->hint},
        {"actionFocus",&ui->action.focus}, {"actionGlow",&ui->action.glow}, {"actionGlowHover",&ui->action.glow_hover}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out=paint_colour(d,palette,chrome,path,roles[i].key);
}

static void creation_stat_density(Diagnostic *d, json_t *object, const char *path,
    SvCreationStatsDensityUi *ui, int table_width, int inset, int buttons)
{
    const Metric fields[] = {
        {"nameSize",&ui->name_size,10,24}, {"headerSize",&ui->header_size,8,18}, {"gap",&ui->gap,0,8},
        {"baseWidth",&ui->base_width,36,80}, {"adjustmentWidth",&ui->adjustment_width,36,85},
        {"separatorWidth",&ui->separator_width,8,24}, {"currentWidth",&ui->current_width,54,104},
        {"buttonsWidth",&ui->buttons_width,44,80}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if (ui->buttons_width < buttons)
        issue(d,"%s.buttonsWidth: must fit both point-buy buttons",path);
    int total = ui->base_width + 2*ui->adjustment_width + ui->separator_width +
        ui->current_width + ui->buttons_width + 2*inset + 7*ui->gap;
    if (total + 56 > table_width)
        issue(d,"%s: fixed columns leave no space for the attribute and recommendation",path);
}

static void creation_attributes(Diagnostic *d, json_t *object, json_t *palette, json_t *styles,
    SvCharacterCreationUi *ui)
{
    const char *path = "characterCreation.attributes.table";
    json_t *table = json_object_get(object,"table");
    SvCreationLayoutUi *l = &ui->layout;
    SvCreationStatsLayoutUi *layout = &l->stats_table;
    const Metric table_fields[] = {
        {"compactMaxWidth",&layout->compact_max_width,680,960}, {"inset",&layout->inset,4,20}
    };
    metrics(d,table,path,table_fields,SDL_arraysize(table_fields));
    int minimum = 1024 - 2*l->outer_inset - 2*l->inset - l->compact_summary_width - l->stage_gap - 2;
    int buttons = 2*l->stat_button_size + l->stat_button_gap;
    creation_stat_density(d,json_object_get(table,"compact"),"characterCreation.attributes.table.compact",
        &layout->compact,minimum,layout->inset,buttons);
    creation_stat_density(d,json_object_get(table,"regular"),"characterCreation.attributes.table.regular",
        &layout->regular,layout->compact_max_width,layout->inset,buttons);

    path = "characterCreation.attributes.text";
    json_t *text = json_object_get(object,"text");
    SvCreationStatTextUi *t = &ui->stat_text;
    const Metric text_fields[] = {
        {"headerHeight",&t->header_height,26,50}, {"headerTop",&t->header_top,2,18},
        {"baseSize",&t->base_size,12,25}, {"adjustmentSize",&t->adjustment_size,10,22},
        {"currentSize",&t->current_size,12,25}, {"recommendationSize",&t->recommendation_size,8,20},
        {"buttonSize",&t->button_size,10,18}
    };
    metrics(d,text,path,text_fields,SDL_arraysize(text_fields));
    if (t->header_top + SDL_max(layout->compact.header_size,layout->regular.header_size) >= t->header_height)
        issue(d,"%s.headerHeight: must fit the column labels",path);
    t->base = paint_colour(d,palette,text,path,"base");
    t->adjustment = paint_colour(d,palette,text,path,"adjustment");
    t->negative_adjustment = paint_colour(d,palette,text,path,"negativeAdjustment");
    t->recommendation = paint_colour(d,palette,text,path,"recommendation");
    t->header_rule = paint_colour(d,palette,text,path,"headerRule");
    const struct { const char *key; SvCreationNumberUi *out; } values[] = {
        {"current",&t->current}, {"minimum",&t->minimum}, {"maximum",&t->maximum}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(values); ++i) {
        char number_path[64];
        SDL_snprintf(number_path,sizeof(number_path),"%s.%s",path,values[i].key);
        json_t *number = json_object_get(text,values[i].key);
        values[i].out->normal = paint_colour(d,palette,number,number_path,"normal");
        values[i].out->selected = paint_colour(d,palette,number,number_path,"selected");
    }

    path = "characterCreation.attributes.modifierBadge";
    json_t *badge = json_object_get(object,"modifierBadge");
    SvCreationModifierUi *m = &ui->modifier;
    const Metric badge_fields[] = {
        {"width",&m->width,50,68}, {"height",&m->height,20,36}, {"gap",&m->gap,2,10},
        {"textSize",&m->text_size,8,17}, {"labelInset",&m->label_inset,3,10},
        {"valueWidth",&m->value_width,19,31}, {"textTop",&m->text_top,2,10}
    };
    metrics(d,badge,path,badge_fields,SDL_arraysize(badge_fields));
    if (m->text_top + m->text_size >= m->height ||
        m->label_inset + m->value_width + 3*m->text_size*.61f >= m->width-5)
        issue(d,"%s: badge must fit its label and value",path);
    m->paint = paint(d,palette,styles,style_reference(d,badge,path,"style",styles));
    m->positive = paint_colour(d,palette,badge,path,"positiveText");
}

static void character_creation(Diagnostic *d, json_t *root, SvCharacterCreationUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"characterCreation");
    if (!object && defaults) {
        *ui = defaults->character_creation;
        return;
    }
    const char *path = "characterCreation.layout";
    SvCreationLayoutUi *l = &ui->layout;
    const Metric dimensions[] = {
        {"maxWidth",&l->max_width,1024,1800}, {"outerInset",&l->outer_inset,8,36},
        {"inset",&l->inset,14,34}, {"headingHeight",&l->heading_height,48,68},
        {"summaryTop",&l->summary_top,65,86}, {"compactSummaryWidth",&l->compact_summary_width,240,340},
        {"summaryWidth",&l->summary_width,270,440}, {"stageGap",&l->stage_gap,12,32},
        {"detailGap",&l->detail_gap,8,24}, {"listShare",&l->list_share,58,72},
        {"detailInset",&ui->detail_inset,12,26}, {"summaryInset",&ui->summary_inset,12,35},
        {"compactSummaryInset",&ui->compact_summary_inset,12,30},
        {"footerHeight",&l->footer_height,40,58}, {"compactFooterHeight",&l->compact_footer_height,64,82},
        {"buttonHeight",&l->button_height,26,38}, {"buttonBottom",&l->button_bottom,4,12},
        {"backWidth",&l->back_width,50,100}, {"continueWidth",&l->continue_width,76,125},
        {"createWidth",&l->create_width,110,180},
        {"nameWidth",&l->name_width,340,540}, {"nameHeight",&l->name_height,36,55},
        {"randomWidth",&l->random_width,76,116}, {"randomGap",&l->random_gap,6,16},
        {"nameRulesTop",&l->name_rules_top,82,115},
        {"optionRowHeight",&l->option_row_height,36,65}, {"optionGap",&l->option_gap,3,14},
        {"cardMinHeight",&l->card_min_height,50,90}, {"statsRowHeight",&l->stats_row_height,48,74},
        {"statButtonSize",&l->stat_button_size,20,25}, {"statButtonGap",&l->stat_button_gap,3,6},
        {"noticeWidth",&l->notice_width,410,660}, {"noticeHeight",&l->notice_height,170,290},
        {"noticeInset",&l->notice_inset,16,32}, {"noticeButtonWidth",&l->notice_button_width,130,180}
    };
    metrics(d,json_object_get(object,"layout"),path,dimensions,SDL_arraysize(dimensions));
    if (!d->ok) return;
    if (l->heading_height + 12 > l->summary_top ||
        l->button_height + l->button_bottom + 4 > l->footer_height ||
        l->button_height + l->button_bottom + 22 > l->compact_footer_height ||
        l->stats_row_height < l->stat_button_size + 12 ||
        2*l->stat_button_size + l->stat_button_gap > 54 ||
        2*(l->notice_inset + l->notice_button_width) + 10 > l->notice_width) {
        issue(d,"%s: heading, footer, or action controls do not fit",path);
        return;
    }

    const Metric typography[] = {
        {"titleSize",&ui->title_size,14,24}, {"subtitleSize",&ui->subtitle_size,8,13},
        {"stageSize",&ui->stage_size,18,26}, {"introSize",&l->intro_size,12,18},
        {"noteSize",&ui->note_size,10,16}, {"hintSize",&ui->hint_size,9,15}
    };
    metrics(d,json_object_get(object,"text"),"characterCreation.text",typography,SDL_arraysize(typography));
    path = "characterCreation.chrome";
    json_t *chrome = json_object_get(object,"chrome");
    const Metric geometry[] = {
        {"panelRadius",&ui->panel_radius,0,18}, {"optionRadius",&ui->option_radius,0,14}
    };
    metrics(d,chrome,path,geometry,SDL_arraysize(geometry));
    if (!d->ok) return;
    json_t *palette=json_object_get(root,"colors"), *styles=json_object_get(root,"styles");
    const struct { const char *key; SvUiPaint *out; } paints[] = {
        {"panelStyle",&ui->panel}, {"headingStyle",&ui->heading}, {"footerStyle",&ui->footer},
        {"summaryStyle",&ui->summary}, {"summaryStatStyle",&ui->summary_stat},
        {"guidanceStyle",&ui->guidance}, {"noticeStyle",&ui->notice},
        {"optionSelectedStyle",&ui->option_selected}, {"cardSelectedStyle",&ui->card_selected},
        {"statSelectedStyle",&ui->stat_selected}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(paints); ++i)
        *paints[i].out=paint(d,palette,styles,style_reference(d,chrome,path,paints[i].key,styles));
    const struct { const char *key; SvUiStyle *out; } controls[] = {
        {"optionStyle",&ui->option}, {"cardStyle",&ui->card}, {"statButtonStyle",&ui->stat_button},
        {"noticeBackStyle",&ui->notice_back}, {"noticeContinueStyle",&ui->notice_continue}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(controls); ++i)
        *controls[i].out=style(d,palette,styles,style_reference(d,chrome,path,controls[i].key,styles));
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"ornament",&ui->ornament}, {"muted",&ui->muted}, {"title",&ui->title}, {"intro",&ui->intro},
        {"error",&ui->error}, {"disabledLabel",&ui->disabled_label}, {"cardCopy",&ui->card_copy},
        {"cardSelectedCopy",&ui->card_selected_copy}, {"detailRule",&ui->detail_rule},
        {"detailTitle",&ui->detail_title}, {"detailBody",&ui->detail_body},
        {"summaryCorner",&ui->summary_corner}, {"summaryEnd",&ui->summary_end}, {"summaryGlow",&ui->summary_glow},
        {"summaryInner",&ui->summary_inner}, {"summaryTrim",&ui->summary_trim}, {"summaryEdge",&ui->summary_edge},
        {"summaryStar",&ui->summary_star}, {"summaryLabel",&ui->summary_label}, {"summarySection",&ui->summary_section},
        {"summaryRule",&ui->summary_rule}, {"summaryRowRule",&ui->summary_row_rule}, {"summaryStatLabel",&ui->summary_stat_label},
        {"selectedMark",&ui->selected_mark}, {"statRule",&ui->stat_rule}, {"statMark",&ui->stat_mark},
        {"statHeader",&ui->stat_header}, {"statSeparator",&ui->stat_separator},
        {"nameTitle",&ui->name_title}, {"nameLabel",&ui->name_label}, {"nameRules",&ui->name_rules},
        {"nameHint",&ui->name_hint}, {"birthHint",&ui->birth_hint},
        {"noticeShade",&ui->notice_shade}, {"noticeText",&ui->notice_text}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out=paint_colour(d,palette,chrome,path,roles[i].key);

    json_t *attributes = json_object_get(object,"attributes");
    if (!attributes && defaults) {
        ui->layout.stats_table = defaults->character_creation.layout.stats_table;
        ui->stat_text = defaults->character_creation.stat_text;
        ui->modifier = defaults->character_creation.modifier;
    } else creation_attributes(d,attributes,palette,styles,ui);

    json_t *summary_name = json_object_get(object,"summaryName");
    if (!summary_name && defaults) {
        ui->summary_name = defaults->character_creation.summary_name;
        ui->summary_name_size = defaults->character_creation.summary_name_size;
    } else {
        path = "characterCreation.summaryName";
        const Metric name_fields[] = {{"size",&ui->summary_name_size,18,34}};
        metrics(d,summary_name,path,name_fields,SDL_arraysize(name_fields));
        ui->summary_name = paint_colour(d,palette,summary_name,path,"text");
    }
}

static void character_density(Diagnostic *d, json_t *object, const char *path,
    json_t *palette, json_t *styles, SvCharacterDensityUi *ui)
{
    const Metric fields[] = {
        {"headerHeight",&ui->header_height,24,80}, {"titleSize",&ui->title_size,8,24},
        {"titleTop",&ui->title_top,0,40}, {"tabSize",&ui->tab_size,6,20},
        {"bodySize",&ui->body_size,7,24}, {"underlineInset",&ui->underline_inset,1,6}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if (ui->title_top + ui->title_size >= ui->header_height || ui->tab_size >= ui->header_height)
        issue(d,"%s.headerHeight: must fit the title and tabs",path);
    if (d->ok)
        ui->selected_tab = style(d,palette,styles,style_reference(d,object,path,"selectedTabStyle",styles));
}

static void character_body(Diagnostic *d, json_t *object, json_t *palette, SvCharacterBodyUi *ui)
{
    const char *path = "character.body";
    const Metric fields[] = {
        {"columnGap",&ui->column_gap,4,36}, {"detailMinimum",&ui->detail_minimum,60,220},
        {"locationHeight",&ui->location_height,12,48}, {"bottom",&ui->bottom,0,48},
        {"labelGap",&ui->label_gap,2,24}, {"valueGap",&ui->value_gap,0,18}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if (!d->ok) return;
    if (ui->value_gap > ui->label_gap) issue(d,"%s.valueGap: must not exceed labelGap",path);
    ui->padding = decimal_metric(d,object,path,"paddingEm",0.25f,2);
    ui->top = decimal_metric(d,object,path,"topEm",0,2);
    ui->row_step = decimal_metric(d,object,path,"rowStepEm",1.25f,3);
    ui->section_gap = decimal_metric(d,object,path,"sectionGapEm",0,2);
    ui->combat_gap = decimal_metric(d,object,path,"combatGapEm",0.25f,2);
    ui->columns_ratio = decimal_metric(d,object,path,"columnRatio",0.7f,1.8f);
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"label",&ui->label}, {"name",&ui->name}, {"section",&ui->section}, {"rule",&ui->rule},
        {"divider",&ui->divider}, {"columnDivider",&ui->column_divider}, {"rowRule",&ui->row_rule},
        {"unavailable",&ui->unavailable}, {"locationMissing",&ui->location_missing}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out = paint_colour(d,palette,object,path,roles[i].key);
}

static void character_resists_ui(Diagnostic *d, json_t *object, json_t *palette, SvCharacterResistsUi *ui)
{
    const char *path = "character.resists";
    const Metric fields[] = {
        {"labelExtra",&ui->label_extra,0,18}, {"cellMinimum",&ui->cell_minimum,4,32},
        {"cellGap",&ui->cell_gap,0,6}, {"footerHeight",&ui->footer_height,14,54},
        {"iconWidth",&ui->icon_width,8,24}, {"iconHeight",&ui->icon_height,8,40},
        {"iconTop",&ui->icon_top,0,12}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if (!d->ok) return;
    if (ui->icon_top + ui->icon_height > ui->footer_height)
        issue(d,"%s.footerHeight: must fit the icons",path);
    ui->padding = decimal_metric(d,object,path,"paddingEm",0.25f,2);
    ui->row_gap = decimal_metric(d,object,path,"rowGap",0,12);
    ui->group_gap = decimal_metric(d,object,path,"groupGapEm",0.25f,2);
    const struct { const char *key; SDL_Color *out; } roles[] = {
        {"heading",&ui->heading}, {"label",&ui->label}, {"columnLabel",&ui->column_label},
        {"unknown",&ui->unknown}, {"background",&ui->background}, {"rule",&ui->rule},
        {"divider",&ui->divider}, {"icon",&ui->icon}, {"legendText",&ui->legend_text}
    };
    for (size_t i = 0; d->ok && i < SDL_arraysize(roles); ++i)
        *roles[i].out = paint_colour(d,palette,object,path,roles[i].key);
}

static void character_ui(Diagnostic *d, json_t *root, SvCharacterUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"character");
    if (!object && defaults) {
        *ui = defaults->character;
        return;
    }
    const char *layout_path = "character.layout";
    json_t *layout = json_object_get(object,"layout");
    SvCharacterLayoutUi *l = &ui->layout;
    const Metric fields[] = {
        {"margin",&l->margin,6,48}, {"maximumWidth",&l->maximum_width,420,1600},
        {"minimumHeight",&l->minimum_height,180,820}, {"tabWidth",&l->tab_width,50,180},
        {"compactBelow",&l->compact_below,320,1000}, {"compactMinimum",&l->compact_minimum,28,96},
        {"titleReserve",&l->title_reserve,72,280}, {"closeWidth",&l->close_width,24,72},
        {"dumpWidth",&l->dump_width,32,104}, {"summaryWidth",&l->summary_width,56,160},
        {"resistsWidth",&l->resists_width,36,96}, {"widgetEnd",&l->widget_end,0,12},
        {"titleInset",&l->title_inset,4,28}
    };
    metrics(d,layout,layout_path,fields,SDL_arraysize(fields));
    if (!d->ok) return;
    if (l->compact_minimum > l->tab_width)
        issue(d,"%s.compactMinimum: must not exceed tabWidth",layout_path);
    l->width_share = decimal_metric(d,layout,layout_path,"widthShare",0.35f,0.9f);
    l->height_share = decimal_metric(d,layout,layout_path,"heightShare",0.3f,0.94f);
    l->resists_height = decimal_metric(d,layout,layout_path,"resistsHeight",160,900);
    json_t *palette = json_object_get(root,"colors"), *styles = json_object_get(root,"styles");
    if (d->ok) character_density(d,json_object_get(object,"primary"),"character.primary",palette,styles,&ui->primary);
    if (d->ok) character_density(d,json_object_get(object,"widget"),"character.widget",palette,styles,&ui->widget);
    if (d->ok) character_body(d,json_object_get(object,"body"),palette,&ui->body);
    if (d->ok) character_resists_ui(d,json_object_get(object,"resists"),palette,&ui->resists);
    if (!d->ok) return;
    const char *path = "character";
    ui->header = paint(d,palette,styles,style_reference(d,object,path,"headerStyle",styles));
    ui->tab = style(d,palette,styles,style_reference(d,object,path,"tabStyle",styles));
    ui->widget_title = style(d,palette,styles,style_reference(d,object,path,"widgetTitleStyle",styles));
    ui->close = style(d,palette,styles,style_reference(d,object,path,"closeStyle",styles));
    ui->dump = style(d,palette,styles,style_reference(d,object,path,"dumpStyle",styles));
    ui->backdrop = paint_colour(d,palette,object,path,"backdrop");
    ui->header_glow = paint_colour(d,palette,object,path,"headerGlow");
    ui->body_fill = paint_colour(d,palette,object,path,"bodyFill");
    json_t *rims = json_object_get(object,"rims");
    if (json_array_size(rims) != SDL_arraysize(ui->rims))
        issue(d,"character.rims: expected three frame colours");
    for (size_t i = 0; d->ok && i < SDL_arraysize(ui->rims); ++i)
        ui->rims[i] = colour(d,json_array_get(rims,i),path,"rims");
    json_t *notice = json_object_get(object,"notice");
    const char *notice_path = "character.notice";
    const Metric notice_geometry[] = {
        {"width",&ui->notice_width,180,900}, {"height",&ui->notice_height,18,64},
        {"gap",&ui->notice_gap,0,20}, {"inset",&ui->notice_inset,0,30},
        {"top",&ui->notice_top,0,24}, {"size",&ui->notice_size,7,20}
    };
    metrics(d,notice,notice_path,notice_geometry,SDL_arraysize(notice_geometry));
    if (ui->notice_top + ui->notice_size >= ui->notice_height)
        issue(d,"%s.height: must fit the notice text",notice_path);
    if (d->ok) ui->notice = paint(d,palette,styles,style_reference(d,notice,notice_path,"style",styles));
}

static void map_controls(Diagnostic *d, json_t *root, SvMapControlsUi *ui, const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"mapControls");
    if (!object && defaults) {
        *ui = defaults->map_controls;
        return;
    }
    const char *target_path = "mapControls.target";
    json_t *target = json_object_get(object,"target");
    const Metric target_fields[] = {
        {"sideInset",&ui->target.side_inset,0,64}, {"bottomInset",&ui->target.bottom_inset,0,64},
        {"maximumButtonWidth",&ui->target.maximum_button_width,48,320},
        {"buttonHeight",&ui->target.button_height,18,64}, {"gap",&ui->target.gap,0,24},
        {"textSize",&ui->target.text_size,7,24}
    };
    metrics(d,target,target_path,target_fields,SDL_arraysize(target_fields));
    if (ui->target.text_size >= ui->target.button_height)
        issue(d,"%s.buttonHeight: must fit the button label",target_path);

    const char *menu_path = "mapControls.activityMenu";
    json_t *menu = json_object_get(object,"activityMenu");
    SvMapActivityMenuUi *m = &ui->activity;
    const Metric menu_fields[] = {
        {"width",&m->width,132,480}, {"margin",&m->margin,0,40}, {"inset",&m->inset,0,20},
        {"rowHeight",&m->row_height,18,70}, {"rowGap",&m->row_gap,0,16}, {"textSize",&m->text_size,7,24},
        {"keyInset",&m->key_inset,0,24}, {"keyWidth",&m->key_width,12,56},
        {"labelInset",&m->label_inset,12,96}, {"labelGap",&m->label_gap,0,24},
        {"statusInset",&m->status_inset,0,24}, {"statusWidth",&m->status_width,18,72}
    };
    metrics(d,menu,menu_path,menu_fields,SDL_arraysize(menu_fields));
    if (m->text_size >= m->row_height)
        issue(d,"%s.rowHeight: must fit the row label",menu_path);
    if (m->key_inset + m->key_width > m->label_inset ||
        m->label_inset + m->label_gap + m->status_inset + m->status_width + 40 > m->width - 2*m->inset)
        issue(d,"%s.width: must fit the shortcut, label and status columns",menu_path);
    if (!d->ok) return;

    json_t *palette = json_object_get(root,"colors"), *styles = json_object_get(root,"styles");
    ui->target.button = style(d,palette,styles,style_reference(d,target,target_path,"buttonStyle",styles));
    m->panel = paint(d,palette,styles,style_reference(d,menu,menu_path,"panelStyle",styles));
    m->row = style(d,palette,styles,style_reference(d,menu,menu_path,"rowStyle",styles));
    m->active_row = style(d,palette,styles,style_reference(d,menu,menu_path,"activeRowStyle",styles));
    m->shortcut_text = paint_colour(d,palette,menu,menu_path,"shortcutText");
}

static void login_shell_density(Diagnostic *d, json_t *object, const char *path, SvLoginShellDensityUi *ui)
{
    const Metric fields[] = {
        {"top",&ui->top,0,40}, {"bottom",&ui->bottom,0,40},
        {"heroGap",&ui->hero_gap,0,30}, {"heroHeight",&ui->hero_height,96,280}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
}

static void login_shell_layout(Diagnostic *d, json_t *object, SvLoginShellLayoutUi *ui)
{
    const char *path = "loginShell.layout";
    const Metric fields[] = {
        {"compactWidth",&ui->compact_width,1040,1440}, {"shortHeight",&ui->short_height,750,920},
        {"panelWidthOffset",&ui->panel_width_offset,300,560}, {"panelMinWidth",&ui->panel_min_width,350,600},
        {"panelMaxWidth",&ui->panel_max_width,640,1040}, {"compactHeroBase",&ui->compact_hero_base,0,60},
        {"compactHeroMax",&ui->compact_hero_max,112,192}, {"compactLinksReserve",&ui->compact_links_reserve,20,70},
        {"logoBreakpoint",&ui->logo_breakpoint,900,1440}, {"logoWidthOffset",&ui->logo_width_offset,20,120},
        {"logoWideWidth",&ui->logo_wide_width,840,1400}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    ui->compact_hero_width_ratio = decimal_metric(d,object,path,"compactHeroWidthRatio",.08f,.18f);
    if (ui->logo_wide_width > ui->logo_breakpoint)
        issue(d,"%s.logoWideWidth: must fit at logoBreakpoint",path);
    login_shell_density(d,json_object_get(object,"regular"),"loginShell.layout.regular",&ui->regular);
    login_shell_density(d,json_object_get(object,"short"),"loginShell.layout.short",&ui->short_window);
}

static void login_shell(Diagnostic *d, json_t *root, SvLoginShellUi *ui, const SvWidgetSettingsConfig *defaults)
{
    const char *path = "loginShell";
    json_t *object = json_object_get(root,path);
    if (!object && defaults) {
        *ui = defaults->login_shell;
        return;
    }
    json_t *palette = json_object_get(root,"colors"), *styles = json_object_get(root,"styles");
    const Metric shell_fields[] = {{"panelRadius",&ui->panel_radius,0,16}};
    metrics(d,object,path,shell_fields,SDL_arraysize(shell_fields));
    ui->background = paint_colour(d,palette,object,path,"background");
    ui->panel = paint(d,palette,styles,style_reference(d,object,path,"panelStyle",styles));
    json_t *layout = json_object_get(object,"layout");
    if (!layout && defaults) ui->layout = defaults->login_shell.layout;
    else login_shell_layout(d,layout,&ui->layout);

    const char *chronicle_path = "loginShell.chronicle";
    json_t *chronicle = json_object_get(object,"chronicle");
    SvChronicleUi *c = &ui->chronicle;
    const Metric chronicle_fields[] = {
        {"maxWidth",&c->max_width,120,600}, {"outerMargin",&c->outer_margin,0,50},
        {"panelGap",&c->panel_gap,0,45}, {"inset",&c->inset,0,40},
        {"top",&c->top,0,60}, {"bottom",&c->bottom,0,60},
        {"regionWidth",&c->badge_width,20,80}, {"regionHeight",&c->badge_height,12,42},
        {"regionInset",&c->badge_inset,0,20}, {"metadataTop",&c->meta_top,0,20},
        {"metadataSize",&c->meta_size,7,20}, {"dateGap",&c->date_gap,0,25},
        {"bodyTop",&c->body_top,12,80}, {"eventGap",&c->event_gap,0,60},
        {"dividerGap",&c->divider_gap,1,25}, {"dividerInset",&c->divider_inset,0,40},
        {"emptyInset",&c->empty_inset,0,40}, {"emptyTop",&c->empty_top,0,80},
        {"statusGap",&c->status_gap,0,40}, {"textSize",&c->text_size,8,24}
    };
    metrics(d,chronicle,chronicle_path,chronicle_fields,SDL_arraysize(chronicle_fields));
    c->line_step = decimal_metric(d,chronicle,chronicle_path,"lineStep",10,40);
    if (c->line_step < c->text_size)
        issue(d,"%s.lineStep: must fit the body text",chronicle_path);
    if (c->meta_top + c->meta_size > c->badge_height ||
        c->badge_inset + 3*c->meta_size * .6f > c->badge_width)
        issue(d,"%s.regionWidth: region badge must fit its label",chronicle_path);
    if (c->body_top < c->badge_height || c->event_gap < c->divider_gap)
        issue(d,"%s.bodyTop: body and divider must clear the metadata and adjacent rows",chronicle_path);
    c->panel = paint(d,palette,styles,style_reference(d,chronicle,chronicle_path,"panelStyle",styles));
    c->badge = paint(d,palette,styles,style_reference(d,chronicle,chronicle_path,"regionStyle",styles));
    c->date = paint_colour(d,palette,chronicle,chronicle_path,"dateText");

    const char *links_path = "loginShell.links";
    json_t *links = json_object_get(object,"links");
    SvLoginLinksUi *l = &ui->links;
    const Metric link_fields[] = {
        {"compactSize",&l->compact_size,20,40}, {"compactGap",&l->compact_gap,0,24},
        {"size",&l->size,24,64}, {"gap",&l->gap,0,32},
        {"left",&l->left,0,80}, {"top",&l->top,0,90},
        {"labelGap",&l->label_gap,0,24}, {"labelTop",&l->label_top,0,24},
        {"labelSize",&l->label_size,8,18}, {"hoverShift",&l->hover_shift,0,8}
    };
    metrics(d,links,links_path,link_fields,SDL_arraysize(link_fields));
    if (l->label_size + l->label_top > l->size)
        issue(d,"%s.size: must fit the label",links_path);
    l->label = style(d,palette,styles,style_reference(d,links,links_path,"style",styles));

    const char *motd_path = "loginShell.motd";
    json_t *motd = json_object_get(object,"motd");
    const Metric motd_fields[] = {
        {"insetX",&ui->motd.inset_x,0,160}, {"insetY",&ui->motd.inset_y,0,160},
        {"padding",&ui->motd.padding,0,48}
    };
    metrics(d,motd,motd_path,motd_fields,SDL_arraysize(motd_fields));
    if (ui->motd.inset_y + ui->motd.padding > 144)
        issue(d,"%s.insetY: leave room for the fixed-height message at minimum window size",motd_path);
    ui->motd.frame = paint(d,palette,styles,style_reference(d,motd,motd_path,"style",styles));

    const char *state_path = "loginShell.states";
    json_t *states = json_object_get(object,"states");
    SvLoginStateUi *s = &ui->states;
    const Metric state_fields[] = {
        {"inset",&s->inset,4,50}, {"titleTop",&s->title_top,0,50},
        {"titleSize",&s->title_size,12,32}, {"bodyTop",&s->body_top,32,115},
        {"bodyBottom",&s->body_bottom,0,55}, {"bodySize",&s->body_size,8,22},
        {"bodyStep",&s->body_step,10,36}, {"preparationSize",&s->preparation_size,8,22},
        {"panelMargin",&s->panel_margin,0,48}
    };
    metrics(d,states,state_path,state_fields,SDL_arraysize(state_fields));
    if (s->title_top + s->title_size > s->body_top || s->body_step < s->body_size)
        issue(d,"%s.bodyTop: body must fit below the title and have sufficient line spacing",state_path);
    s->panel = paint(d,palette,styles,style_reference(d,states,state_path,"panelStyle",styles));
    s->error = paint(d,palette,styles,style_reference(d,states,state_path,"errorStyle",styles));
    s->action = style(d,palette,styles,style_reference(d,states,state_path,"actionStyle",styles));
    s->shade = paint_colour(d,palette,states,state_path,"shade");
    s->status = paint_colour(d,palette,states,state_path,"statusText");
    s->preparation_text = paint_colour(d,palette,states,state_path,"preparationText");

    const char *contact_path = "loginShell.states.contact";
    json_t *contact = json_object_get(states,"contact");
    const Metric contact_fields[] = {
        {"top",&s->contact_top,0,48}, {"height",&s->contact_height,172,320},
        {"statusTop",&s->contact_status_top,26,85}, {"statusHeight",&s->contact_status_height,20,180},
        {"cancelWidth",&s->cancel_width,65,160}, {"cancelHeight",&s->cancel_height,20,42},
        {"cancelTop",&s->cancel_top,0,10}, {"retryTop",&s->retry_top,100,230},
        {"retryHeight",&s->retry_height,22,60}, {"actionSize",&s->action_size,8,20}
    };
    metrics(d,contact,contact_path,contact_fields,SDL_arraysize(contact_fields));
    if (s->title_top + s->title_size > s->contact_top + s->contact_status_top ||
        s->contact_status_top + s->body_size >= s->retry_top ||
        s->contact_top + s->retry_top + s->retry_height > s->contact_height)
        issue(d,"%s.height: title, status and retry must fit in the card",contact_path);
    if (s->action_size >= SDL_min(s->cancel_height,s->retry_height))
        issue(d,"%s.actionSize: must fit both buttons",contact_path);

    const char *character_path = "loginShell.states.character";
    const Metric character_fields[] = {
        {"bodyTop",&s->character_body_top,36,95}, {"footer",&s->character_footer,20,60},
        {"hintBottom",&s->character_hint_bottom,15,48}
    };
    metrics(d,json_object_get(states,"character"),character_path,character_fields,SDL_arraysize(character_fields));
    if (s->title_top + s->title_size > s->character_body_top ||
        s->character_hint_bottom < s->body_size || s->character_hint_bottom > s->character_footer)
        issue(d,"%s.bodyTop: text and dismissal hint must fit below the title",character_path);

    const char *notice_path = "loginShell.states.notice";
    json_t *notice = json_object_get(states,"notice");
    const Metric notice_fields[] = {
        {"inset",&s->notice_inset,0,40}, {"bottom",&s->notice_bottom,0,48}, {"height",&s->notice_height,18,64},
        {"textTop",&s->notice_top,0,24}, {"textSize",&s->notice_size,8,20}
    };
    metrics(d,notice,notice_path,notice_fields,SDL_arraysize(notice_fields));
    if (s->notice_size + s->notice_top > s->notice_height)
        issue(d,"%s.height: must fit the text",notice_path);
    s->notice = paint(d,palette,styles,style_reference(d,notice,notice_path,"style",styles));
}

static void font_editor(Diagnostic *d, json_t *root, SvFontEditorUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    json_t *object = json_object_get(root,"resourceEditor");
    if (!object && defaults) {
        *ui = defaults->font_editor;
        return;
    }

    const char *form_path = "resourceEditor.form";
    json_t *form = json_object_get(object,"form");
    const Metric form_fields[] = {
        {"inset",&ui->inset,0,96}, {"top",&ui->top,0,64},
        {"rowStep",&ui->row_step,16,56}, {"textSize",&ui->text_size,10,32}
    };
    metrics(d,form,form_path,form_fields,SDL_arraysize(form_fields));
    if (ui->text_size > ui->row_step)
        issue(d,"%s.rowStep: must fit the text",form_path);

    const char *preview_path = "resourceEditor.preview";
    json_t *preview = json_object_get(object,"preview");
    const Metric preview_fields[] = {
        {"top",&ui->preview_top,96,544}, {"bottomInset",&ui->bottom_inset,0,96},
        {"definitionsGapColumns",&ui->definitions_gap,0,5}, {"tileGapColumns",&ui->tile_gap,0,5},
        {"rawTileRow",&ui->raw_row,1,14}, {"compositionGapColumns",&ui->composition_gap,0,6},
        {"compositionBottomInset",&ui->composition_bottom_inset,0,96},
        {"compositionHeadingGap",&ui->composition_heading_gap,10,54}
    };
    metrics(d,preview,preview_path,preview_fields,SDL_arraysize(preview_fields));
    if (ui->preview_top < ui->top + (SV_FONT_EDITOR_FORM_ROWS - 1)*ui->row_step + ui->text_size)
        issue(d,"%s.top: must leave room for the form and preview heading",preview_path);
    if (ui->composition_heading_gap < ui->text_size)
        issue(d,"%s.compositionHeadingGap: must fit the composition heading",preview_path);
    if (!d->ok) return;

    json_t *palette = json_object_get(root,"colors"), *styles = json_object_get(root,"styles");
    ui->frame = paint(d,palette,styles,style_reference(d,form,form_path,"frameStyle",styles));
    ui->field = style(d,palette,styles,style_reference(d,form,form_path,"fieldStyle",styles));
    ui->status = paint(d,palette,styles,style_reference(d,form,form_path,"statusStyle",styles));
    ui->preview = paint(d,palette,styles,style_reference(d,preview,preview_path,"style",styles));
}

static void gallery_window(Diagnostic *d, json_t *object, const char *path, SvGalleryWindow *ui)
{
    const Metric fields[] = {
        {"width",&ui->width,800,UI_METRIC_LIMIT}, {"height",&ui->height,560,UI_METRIC_LIMIT},
        {"minWidth",&ui->min_width,800,UI_METRIC_LIMIT}, {"minHeight",&ui->min_height,500,UI_METRIC_LIMIT}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    if (ui->width < ui->min_width || ui->height < ui->min_height)
        issue(d, "%s: initial size must be at least the minimum size", path);
}

static void kit_gallery(Diagnostic *d, json_t *root, SvKitGalleryUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    const char *path = "kitGallery";
    json_t *object = json_object_get(root, path);
    if (!object && defaults) {
        *ui = defaults->kit_gallery;
        return;
    }
    gallery_window(d, json_object_get(object, "window"), "kitGallery.window", &ui->window);
    const Metric fields[] = {
        {"margin",&ui->margin,16,56}, {"navTop",&ui->nav_top,100,140},
        {"navHeight",&ui->nav_height,32,55}, {"navMaxWidth",&ui->nav_max_width,120,240},
        {"toolsGap",&ui->tools_gap,8,24}, {"columnsGap",&ui->columns_gap,4,24},
        {"columnsHeight",&ui->columns_height,26,42}, {"headerGap",&ui->header_gap,0,10},
        {"rowHeight",&ui->row_height,60,110},
        {"footerHeight",&ui->footer_height,40,64}, {"scrollbarWidth",&ui->scrollbar_width,4,12},
        {"filterWidth",&ui->filter_width,200,400}, {"filterHeight",&ui->filter_height,30,44},
        {"badgeWidth",&ui->badge_width,170,260}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    int content_top = ui->nav_top + ui->nav_height + ui->tools_gap + ui->filter_height +
        ui->columns_gap + ui->columns_height + ui->header_gap;
    if (ui->window.min_height < content_top + ui->row_height + ui->footer_height)
        issue(d, "%s.window.minHeight: must fit at least one sample row", path);
    json_t *palette = json_object_get(root, "colors"), *styles = json_object_get(root, "styles");
    ui->frame = paint(d,palette,styles,style_reference(d,object,path,"frameStyle",styles));
    ui->stripe = paint(d,palette,styles,style_reference(d,object,path,"stripeStyle",styles));
    ui->source = paint(d,palette,styles,style_reference(d,object,path,"sourceStyle",styles));
    ui->selected = paint(d,palette,styles,style_reference(d,object,path,"selectedTabStyle",styles));
    ui->tab = style(d,palette,styles,style_reference(d,object,path,"tabStyle",styles));
    ui->filter = style(d,palette,styles,style_reference(d,object,path,"filterStyle",styles));
    ui->row_background = paint_colour(d,palette,object,path,"rowBackground");
    ui->fallback_text = paint_colour(d,palette,object,path,"fallbackText");
}

static void cursor_gallery(Diagnostic *d, json_t *root, SvCursorGalleryUi *ui,
    const SvWidgetSettingsConfig *defaults)
{
    const char *path = "cursorGallery";
    json_t *object = json_object_get(root, path);
    if (!object && defaults) {
        *ui = defaults->cursor_gallery;
        return;
    }
    gallery_window(d, json_object_get(object, "window"), "cursorGallery.window", &ui->window);
    const Metric fields[] = {
        {"inset",&ui->inset,8,30}, {"top",&ui->top,65,112},
        {"columnGap",&ui->column_gap,6,24}, {"rowGap",&ui->row_gap,6,24},
        {"footerHeight",&ui->footer_height,44,72},
        {"labelInset",&ui->label_inset,4,18}, {"labelTop",&ui->label_top,4,18},
        {"previewsInset",&ui->previews_inset,12,30}, {"previewsTop",&ui->previews_top,22,48},
        {"previewLabelTop",&ui->preview_label_top,77,105}
    };
    metrics(d, object, path, fields, SDL_arraysize(fields));
    if (ui->preview_label_top < ui->previews_top + 48)
        issue(d, "%s.previewLabelTop: must leave room for the 48 px preview", path);
    if (ui->window.min_height < ui->top + ui->footer_height + 3*ui->row_gap + 4*(ui->preview_label_top+14))
        issue(d, "%s.window.minHeight: must fit four rows of previews", path);
    json_t *palette = json_object_get(root, "colors"), *styles = json_object_get(root, "styles");
    ui->frame = paint(d,palette,styles,style_reference(d,object,path,"frameStyle",styles));
    ui->card = style(d,palette,styles,style_reference(d,object,path,"cardStyle",styles));
    ui->pinned = paint(d,palette,styles,style_reference(d,object,path,"pinnedStyle",styles));
    ui->title = paint_colour(d,palette,object,path,"title");
    ui->sample_text = paint_colour(d,palette,object,path,"sampleText");
    ui->status = paint_colour(d,palette,object,path,"status");
}

static void abilities_ui(Diagnostic *d,json_t *root,SvAbilitiesUiConfig *ui,
    const SvWidgetSettingsConfig *defaults)
{
    const char *path="skills.abilities";
    json_t *object=json_object_get(json_object_get(root,"skills"),"abilities");
    if(defaults){*ui=defaults->skills.abilities;if(!object)return;}
    const Metric fields[]={
        {"headerHeight",&ui->header_height,30,80},{"minimumBodyHeight",&ui->minimum_body_height,80,500},
        {"listInset",&ui->list_inset,2,30},{"rowInset",&ui->row_inset,2,30},
        {"rowGap",&ui->row_gap,1,20},{"columnGap",&ui->column_gap,1,20},
        {"headerInset",&ui->header_inset,4,30},{"footerInset",&ui->footer_inset,4,30},
        {"nameLineHeight",&ui->name_line_height,10,40},
        {"promptLabelWidth",&ui->prompt_label_width,80,200},{"promptInset",&ui->prompt_inset,4,20},
        {"promptFieldHeight",&ui->prompt_field_height,20,50}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    ui->height_ratio=decimal_metric(d,object,path,"heightRatio",.4f,1.f);
    ui->row_height=decimal_metric(d,object,path,"rowHeight",30.f,100.f);
    json_t *palette=json_object_get(root,"colors"),*styles=json_object_get(root,"styles");
    ui->row=style(d,palette,styles,style_reference(d,object,path,"rowStyle",styles));
    ui->selected=style(d,palette,styles,style_reference(d,object,path,"selectedStyle",styles));
    ui->close=style(d,palette,styles,style_reference(d,object,path,"closeStyle",styles));
#define ABILITIES_COLOUR(key,field) ui->field=paint_colour(d,palette,object,path,key)
    ABILITIES_COLOUR("rowTint",row_tint);ABILITIES_COLOUR("selectedLeft",selected_left);
    ABILITIES_COLOUR("selectedRight",selected_right);ABILITIES_COLOUR("innerBorder",inner_border);
    ABILITIES_COLOUR("selectedInner",selected_inner);ABILITIES_COLOUR("count",count);
    ABILITIES_COLOUR("footerBackground",footer_background);
#undef ABILITIES_COLOUR
    if(ui->name_line_height>ui->row_height)
        issue(d,"skills.abilities: text must fit rowHeight");
}

static void skills_ui(Diagnostic *d,json_t *root,SvSkillsUiConfig *ui,
    const SvWidgetSettingsConfig *defaults)
{
    const char *path="skills";
    json_t *object=json_object_get(root,path);
    if(!object && defaults){*ui=defaults->skills;return;}
    json_t *font_value=json_object_get(object,"proseFont");
    const char *font_name=json_string_value(font_value);SvFilePath font_path;
    if(!font_name||!json_string_length(font_value)||json_string_length(font_value)!=strlen(font_name)||
       strlen(font_name)>=sizeof(ui->prose_font)||!sv_file_path(&font_path,".",font_name,SV_FILE_BUNDLED))
        issue(d,"skills.proseFont: expected a bounded relative resource path");
    else SDL_strlcpy(ui->prose_font,font_name,sizeof(ui->prose_font));
    if(defaults)SDL_strlcpy(ui->node_font,defaults->skills.node_font,sizeof(ui->node_font));
    font_value=json_object_get(object,"nodeFont");
    if(!defaults||font_value){
        font_name=json_string_value(font_value);
        if(!font_name||!json_string_length(font_value)||json_string_length(font_value)!=strlen(font_name)||
           strlen(font_name)>=sizeof(ui->node_font)||!sv_file_path(&font_path,".",font_name,SV_FILE_BUNDLED))
            issue(d,"skills.nodeFont: expected a bounded relative resource path");
        else SDL_strlcpy(ui->node_font,font_name,sizeof(ui->node_font));
    }
    const Metric fields[]={
        {"width",&ui->width,400,2000},{"height",&ui->height,300,1400},
        {"abilitiesWidth",&ui->abilities_width,300,1400},{"abilitiesHeight",&ui->abilities_height,250,1200},
        {"margin",&ui->margin,4,80},{"headerHeight",&ui->header_height,30,80},
        {"footerHeight",&ui->footer_height,20,60},{"promptHeight",&ui->prompt_height,35,100},
        {"pagesHeight",&ui->pages_height,24,64},{"inset",&ui->inset,4,40},{"gap",&ui->gap,1,24},
        {"abilityRowHeight",&ui->ability_row_height,36,100},
        {"tableHeaderHeight",&ui->table_header_height,16,40},{"treeTop",&ui->tree_top,0,20},
        {"nodeSize",&ui->node_size,6,24},{"leafSize",&ui->leaf_size,3,14},
        {"limitWidth",&ui->limit_width,90,220},{"pointsWidth",&ui->points_width,70,180},
        {"progressHeight",&ui->progress_height,4,24},{"mechanicsGap",&ui->mechanics_gap,2,30},
        {"mechanicsPadding",&ui->mechanics_padding,4,24},{"reasonHeight",&ui->reason_height,12,40},
        {"indent",&ui->indent,8,36},{"keyWidth",&ui->key_width,20,60},
        {"valueWidth",&ui->value_width,50,160},{"modifierWidth",&ui->modifier_width,60,180},
        {"closeWidth",&ui->close_width,24,64},{"toggleWidth",&ui->toggle_width,80,240},
        {"textSize",&ui->text_size,8,28},{"titleSize",&ui->title_size,9,32},
        {"smallSize",&ui->small_size,7,24},{"detailTitleSize",&ui->detail_title_size,12,36},
        {"closeSize",&ui->close_size,12,36},
        {"lineHeight",&ui->line_height,12,52},{"detailInset",&ui->detail_inset,8,40},
        {"detailHeadingHeight",&ui->detail_heading_height,40,120},{"mechanicsHeight",&ui->mechanics_height,100,280},
        {"trainWidth",&ui->train_width,80,220},{"trainHeight",&ui->train_height,24,64},
        {"scrollbarWidth",&ui->scrollbar_width,3,16},{"scrollbarMinimum",&ui->scrollbar_minimum,12,64},
        {"studyWidth",&ui->study_width,60,200},{"badgeSize",&ui->badge_size,4,20},
        {"scrollLines",&ui->scroll_lines,1,10}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    if(defaults)ui->node_text_size=defaults->skills.node_text_size;
    if(!defaults||json_object_get(object,"nodeTextSize")){
        const Metric node_text[]={ {"nodeTextSize",&ui->node_text_size,6,20} };
        metrics(d,object,path,node_text,SDL_arraysize(node_text));
    }
    if(defaults)ui->node_text_offset_y=defaults->skills.node_text_offset_y;
    if(!defaults||json_object_get(object,"nodeTextOffsetY")){
        const Metric node_offset[]={ {"nodeTextOffsetY",&ui->node_text_offset_y,-8,8} };
        metrics(d,object,path,node_offset,SDL_arraysize(node_offset));
    }
    ui->width_ratio=decimal_metric(d,object,path,"widthRatio",.4f,1.f);
    ui->height_ratio=decimal_metric(d,object,path,"heightRatio",.4f,1.f);
    ui->tree_ratio=decimal_metric(d,object,path,"treeRatio",.3f,.75f);
    ui->row_height=decimal_metric(d,object,path,"rowHeight",18.f,60.f);
    ui->prose_size=decimal_metric(d,object,path,"proseSize",8.f,28.f);
    ui->leaf_outline=decimal_metric(d,object,path,"leafOutline",0.f,4.f);
    ui->leaf_halo=decimal_metric(d,object,path,"leafHalo",0.f,6.f);
    ui->leaf_glow=decimal_metric(d,object,path,"leafGlow",0.f,6.f);
    ui->unrelated_opacity=decimal_metric(d,object,path,"unrelatedOpacity",0.f,1.f);
    json_t *palette=json_object_get(root,"colors"),*styles=json_object_get(root,"styles");
    ui->row=style(d,palette,styles,style_reference(d,object,path,"rowStyle",styles));
    ui->selected=style(d,palette,styles,style_reference(d,object,path,"selectedStyle",styles));
    ui->button=style(d,palette,styles,style_reference(d,object,path,"buttonStyle",styles));
    ui->field=style(d,palette,styles,style_reference(d,object,path,"fieldStyle",styles));
    ui->train=style(d,palette,styles,style_reference(d,object,path,"trainStyle",styles));
#define SKILLS_COLOUR(key,field) ui->field=paint_colour(d,palette,object,path,key)
    SKILLS_COLOUR("backdrop",backdrop);SKILLS_COLOUR("background",background);
    SKILLS_COLOUR("treeBackground",tree_background);SKILLS_COLOUR("divider",divider);
    SKILLS_COLOUR("title",title);SKILLS_COLOUR("text",text);SKILLS_COLOUR("muted",muted);
    SKILLS_COLOUR("green",green);SKILLS_COLOUR("gold",gold);SKILLS_COLOUR("maxed",maxed);
    SKILLS_COLOUR("unavailable",unavailable);SKILLS_COLOUR("zero",zero);
    SKILLS_COLOUR("scrollTrack",scroll_track);SKILLS_COLOUR("scrollThumb",scroll_thumb);
    SKILLS_COLOUR("treeLine",tree_line);SKILLS_COLOUR("treeTrained",tree_trained);
    SKILLS_COLOUR("treeRoute",tree_route);SKILLS_COLOUR("selectedEnd",selected_end);
    SKILLS_COLOUR("trainedBackground",trained_background);SKILLS_COLOUR("routeBackground",route_background);
    SKILLS_COLOUR("progressBackground",progress_background);SKILLS_COLOUR("progressFill",progress_fill);
    SKILLS_COLOUR("reason",reason);SKILLS_COLOUR("trainBottom",train_bottom);
    SKILLS_COLOUR("leafBackground",leaf_background);SKILLS_COLOUR("leafTrainedGlow",leaf_trained_glow);
    SKILLS_COLOUR("leafRouteGlow",leaf_route_glow);
#undef SKILLS_COLOUR
    ui->frame=dialog_frame(d,palette,json_object_get(object,"frame"),"skills.frame");
    abilities_ui(d,root,&ui->abilities,defaults);
    if(ui->text_size>ui->row_height || ui->line_height<SDL_max(ui->text_size,ui->prose_size))
        issue(d,"skills: rowHeight and lineHeight must fit textSize");
}

static void spells_ui(Diagnostic *d,json_t *root,SvSpellsUiConfig *ui,
    const SvWidgetSettingsConfig *defaults)
{
    const char *path="spells";
    json_t *object=json_object_get(root,path);
    if(!object&&defaults){*ui=defaults->spells;return;}
    const Metric fields[]={
        {"margin",&ui->margin,4,80},{"headerHeight",&ui->header_height,24,80},
        {"footerHeight",&ui->footer_height,18,80},
        {"hintHeight",&ui->hint_height,20,60},{"mimicPowerMinWidth",&ui->mimic_power_min_width,220,440},
        {"mimicActionColumns",&ui->mimic_action_columns,1,2},{"tableHeight",&ui->table_height,18,60},
        {"inset",&ui->inset,4,40},{"gap",&ui->gap,2,30},
        {"textSize",&ui->text_size,8,28},{"titleSize",&ui->title_size,9,32},
        {"proseSize",&ui->prose_size,9,32},{"smallSize",&ui->small_size,7,24},
        {"lineHeight",&ui->line_height,12,52},{"closeWidth",&ui->close_width,24,64},
        {"keyWidth",&ui->key_width,20,60},{"buttonWidth",&ui->button_width,70,240},
        {"buttonHeight",&ui->button_height,24,64},{"promptHeight",&ui->prompt_height,30,100},
        {"scrollbarWidth",&ui->scrollbar_width,3,16},{"scrollbarMinimum",&ui->scrollbar_minimum,12,64},
        {"scrollLines",&ui->scroll_lines,1,10},{"compactWidth",&ui->compact_width,400,1400},
        {"inlineHeight",&ui->inline_height,120,400},
        {"techniqueDetailHeight",&ui->technique_detail_height,100,300},{"mimicMinRowHeight",&ui->mimic_min_row_height,18,32},{"findWidth",&ui->find_width,50,160},
        {"runeProgressHeight",&ui->rune_progress_height,40,100},
        {"runeTitleHeight",&ui->rune_title_height,20,50},{"runeWarningHeight",&ui->rune_warning_height,35,160},
        {"runeProseSize",&ui->rune_prose_size,9,24},{"runeLineHeight",&ui->rune_line_height,12,36},
        {"runeMarkSize",&ui->rune_mark_size,4,16},{"runeMarkGlow",&ui->rune_mark_glow,0,12},
        {"sourceRowHeight",&ui->source_row_height,24,80},{"sourceTextSize",&ui->source_text_size,8,24},
        {"sourceLineHeight",&ui->source_line_height,10,40},
        {"sourceIconSize",&ui->source_icon_size,10,28},{"sourceIconGap",&ui->source_icon_gap,3,14},
        {"schoolTitleSize",&ui->school_title_size,12,28},{"schoolProseSize",&ui->school_prose_size,9,24},
        {"schoolLineHeight",&ui->school_line_height,12,36},{"schoolInset",&ui->school_inset,8,32},
        {"schoolSmallSize",&ui->school_small_size,8,18},
        {"immunityWidth",&ui->immunity_width,300,900},{"immunityHeight",&ui->immunity_height,250,900}
    };
    metrics(d,object,path,fields,SDL_arraysize(fields));
    ui->book_ratio=decimal_metric(d,object,path,"bookRatio",.15f,.4f);
    ui->school_compact_height_ratio=decimal_metric(d,object,path,"schoolCompactHeightRatio",.7f,.94f);
    ui->mimic_ratio=decimal_metric(d,object,path,"mimicRatio",.2f,.5f);
    ui->compact_book_ratio=decimal_metric(d,object,path,"compactBookRatio",.2f,.5f);
    ui->compact_detail_ratio=decimal_metric(d,object,path,"compactDetailRatio",.3f,.6f);
    ui->rune_skill_ratio=decimal_metric(d,object,path,"runeSkillRatio",.1f,.3f);
    ui->rune_mode_name_ratio=decimal_metric(d,object,path,"runeModeNameRatio",.18f,.4f);
    ui->rune_type_name_ratio=decimal_metric(d,object,path,"runeTypeNameRatio",.18f,.4f);
    ui->rune_type_info_ratio=decimal_metric(d,object,path,"runeTypeInfoRatio",.25f,.5f);
    static const char *rune_colors[]={"runeLight","runeDarkness","runeNexus","runeNether","runeChaos","runeMana"};
    for(size_t i=0;i<SDL_arraysize(rune_colors);++i)ui->rune_colors[i]=paint_colour(d,json_object_get(root,"colors"),object,path,rune_colors[i]);
    static const char *names[]={"school","mimic","stance","melee","ranged","rune","breath","ghost","trap","mycorrhiza"};
    json_t *surfaces=json_object_get(object,"surfaces");
    for(size_t i=0;i<SDL_arraysize(names);++i){
        SvSpellSurfaceUi *surface=&ui->surfaces[i];
        char section[80];snprintf(section,sizeof(section),"spells.surfaces.%s",names[i]);
        json_t *entry=json_object_get(surfaces,names[i]);
        const Metric dimensions[]={ {"width",&surface->width,300,1800},
            {"height",&surface->height,200,1200},{"rowHeight",&surface->row_height,20,80} };
        metrics(d,entry,section,dimensions,SDL_arraysize(dimensions));
        surface->height_ratio=decimal_metric(d,entry,section,"heightRatio",.4f,.95f);
        surface->detail_ratio=decimal_metric(d,entry,section,"detailRatio",.2f,.6f);
        if(surface->row_height<ui->text_size)issue(d,"%s: rowHeight must fit textSize",section);
    }
    json_t *palette=json_object_get(root,"colors"),*styles=json_object_get(root,"styles");
    ui->row=style(d,palette,styles,style_reference(d,object,path,"rowStyle",styles));
    ui->selected=style(d,palette,styles,style_reference(d,object,path,"selectedStyle",styles));
    ui->button=style(d,palette,styles,style_reference(d,object,path,"buttonStyle",styles));
    ui->field=style(d,palette,styles,style_reference(d,object,path,"fieldStyle",styles));
#define SPELL_COLOUR(key,field) ui->field=paint_colour(d,palette,object,path,key)
    SPELL_COLOUR("backdrop",backdrop);SPELL_COLOUR("background",background);
    SPELL_COLOUR("pane",pane);SPELL_COLOUR("divider",divider);SPELL_COLOUR("title",title);
    SPELL_COLOUR("text",text);SPELL_COLOUR("muted",muted);SPELL_COLOUR("green",green);
    SPELL_COLOUR("gold",gold);SPELL_COLOUR("scrollTrack",scroll_track);SPELL_COLOUR("scrollThumb",scroll_thumb);
    SPELL_COLOUR("activeStart",active_start);SPELL_COLOUR("activeEnd",active_end);
    SPELL_COLOUR("selectedStart",selected_start);SPELL_COLOUR("selectedEnd",selected_end);
    SPELL_COLOUR("bookStart",book_start);SPELL_COLOUR("bookEnd",book_end);
    SPELL_COLOUR("detailStart",detail_start);SPELL_COLOUR("detailEnd",detail_end);
    SPELL_COLOUR("buttonTop",button_top);SPELL_COLOUR("buttonBottom",button_bottom);
#undef SPELL_COLOUR
    ui->frame=dialog_frame(d,palette,json_object_get(object,"frame"),"spells.frame");
    json_t *mimic=json_object_get(object,"mimicLayout");
    if(!mimic&&defaults)ui->mimic_layout=defaults->spells.mimic_layout;
    else{
        SvMimicLayoutUi *m=&ui->mimic_layout;
        const Metric dimensions[]={
            {"textSize",&m->text_size,10,28},{"compactTextSize",&m->compact_text_size,10,24},
            {"smallSize",&m->small_size,9,20},{"compactSmallSize",&m->compact_small_size,9,18},
            {"titleSize",&m->title_size,12,32},{"compactTitleSize",&m->compact_title_size,12,28},
            {"compactRowHeight",&m->compact_row_height,20,40},
            {"actionRowHeight",&m->action_row_height,24,60},{"compactActionRowHeight",&m->compact_action_row_height,22,44},
            {"actionGap",&m->action_gap,0,8},
            {"compactHeight",&m->compact_height,400,900},{"singleWidth",&m->single_width,400,1000},
            {"singleRows",&m->single_rows,1,16},{"groupGap",&m->group_gap,4,30},
            {"compactHeaderHeight",&m->compact_header_height,28,64},{"compactHintHeight",&m->compact_hint_height,20,40},
            {"compactPromptHeight",&m->compact_prompt_height,30,60},{"compactInset",&m->compact_inset,4,24},
            {"compactTableHeight",&m->compact_table_height,18,40},{"compactGroupGap",&m->compact_group_gap,4,24}
        };
        metrics(d,mimic,"spells.mimicLayout",dimensions,SDL_arraysize(dimensions));
        m->mana=paint_colour(d,palette,mimic,"spells.mimicLayout","mana");
        if(m->text_size>ui->surfaces[SV_SPELL_UI_MIMIC].row_height||
           m->compact_text_size>m->compact_row_height||m->text_size>m->action_row_height-m->action_gap||
           m->compact_text_size>m->compact_action_row_height-m->action_gap)
            issue(d,"spells.mimicLayout: row heights must fit text sizes");
    }
    json_t *rune=json_object_get(object,"runeLayout");
    if(!rune&&defaults)ui->rune_layout=defaults->spells.rune_layout;
    else{
        SvRuneLayoutUi *m=&ui->rune_layout;
        const Metric dimensions[]={
            {"progressInset",&m->progress_inset,1,200},
            {"progressTop",&m->progress_top,1,200},
            {"progressBottom",&m->progress_bottom,1,200},
            {"progressGap",&m->progress_gap,1,200},
            {"chipInset",&m->chip_inset,1,200},
            {"badgeSize",&m->badge_size,1,200},
            {"badgeGap",&m->badge_gap,1,200},
            {"previewGap",&m->preview_gap,1,200},
            {"labelSize",&m->label_size,6,24},
            {"valueSize",&m->value_size,6,24},
            {"paneInset",&m->pane_inset,1,200},
            {"skillWidth",&m->skill_width,1,200},
            {"markGap",&m->mark_gap,1,200},
            {"keyGap",&m->key_gap,1,200},
            {"tableTextSize",&m->table_text_size,6,24},
            {"compactWidth",&m->compact_width,400,1400},
            {"warningInset",&m->warning_inset,1,200},
            {"warningMinHeight",&m->warning_min_height,1,200},
            {"typeNameWeight",&m->type_name_weight,1,200},
            {"typeInfoWeight",&m->type_info_weight,1,200},
            {"compactTypeNameWeight",&m->compact_type_name_weight,1,200},
            {"compactTypeInfoWeight",&m->compact_type_info_weight,1,200}
        };
        metrics(d,rune,"spells.runeLayout",dimensions,SDL_arraysize(dimensions));
        struct {const char *name;int *values;size_t count;} columns[]={
            {"modeWidths",m->mode_widths,7},
            {"compactModeWidths",m->compact_mode_widths,4},
            {"typeWidths",m->type_widths,3},
            {"compactTypeWidths",m->compact_type_widths,3}
        };
        for(size_t i=0;i<SDL_arraysize(columns);++i){
            json_t *values=json_object_get(rune,columns[i].name);
            if(json_array_size(values)!=columns[i].count){issue(d,"spells.runeLayout.%s: wrong column count",columns[i].name);continue;}
            for(size_t j=0;j<columns[i].count;++j){
                json_t *value=json_array_get(values,j);json_int_t width=json_integer_value(value);
                if(!json_is_integer(value)||width<20||width>180)issue(d,"spells.runeLayout.%s: column width must be20..180",columns[i].name);
                else columns[i].values[j]=(int)width;
            }
        }
        m->progress_background=paint_colour(d,palette,rune,"spells.runeLayout","progressBackground");
        m->chip_border=paint_colour(d,palette,rune,"spells.runeLayout","chipBorder");
        m->chip_text=paint_colour(d,palette,rune,"spells.runeLayout","chipText");
        m->chip_value=paint_colour(d,palette,rune,"spells.runeLayout","chipValue");
        m->badge_border=paint_colour(d,palette,rune,"spells.runeLayout","badgeBorder");
        m->badge_text=paint_colour(d,palette,rune,"spells.runeLayout","badgeText");
        m->complete_border=paint_colour(d,palette,rune,"spells.runeLayout","completeBorder");
        m->complete_text=paint_colour(d,palette,rune,"spells.runeLayout","completeText");
        m->complete_value=paint_colour(d,palette,rune,"spells.runeLayout","completeValue");
        m->complete_badge=paint_colour(d,palette,rune,"spells.runeLayout","completeBadge");
        m->active_border=paint_colour(d,palette,rune,"spells.runeLayout","activeBorder");
        m->active_badge=paint_colour(d,palette,rune,"spells.runeLayout","activeBadge");
        m->header_background=paint_colour(d,palette,rune,"spells.runeLayout","headerBackground");
        m->header_text=paint_colour(d,palette,rune,"spells.runeLayout","headerText");
        m->active_header_background=paint_colour(d,palette,rune,"spells.runeLayout","activeHeaderBackground");
        m->active_header_text=paint_colour(d,palette,rune,"spells.runeLayout","activeHeaderText");
        m->low_text=json_object_get(rune,"lowText")?paint_colour(d,palette,rune,"spells.runeLayout","lowText"):
            defaults?defaults->spells.rune_layout.low_text:(SDL_Color){105,109,103,255};
        m->low_skill=json_object_get(rune,"lowSkill")?paint_colour(d,palette,rune,"spells.runeLayout","lowSkill"):
            defaults?defaults->spells.rune_layout.low_skill:(SDL_Color){173,113,56,255};
        m->list_start=paint_colour(d,palette,rune,"spells.runeLayout","listStart");
        m->list_end=paint_colour(d,palette,rune,"spells.runeLayout","listEnd");
        m->active_start=paint_colour(d,palette,rune,"spells.runeLayout","activeStart");
        m->active_end=paint_colour(d,palette,rune,"spells.runeLayout","activeEnd");
        m->selected_start=paint_colour(d,palette,rune,"spells.runeLayout","selectedStart");
        m->selected_end=paint_colour(d,palette,rune,"spells.runeLayout","selectedEnd");
        m->rule=paint_colour(d,palette,rune,"spells.runeLayout","rule");
        if(ui->rune_progress_height<=m->progress_top+m->progress_bottom+m->badge_size)
            issue(d,"spells.runeLayout: progress height must fit numbered chips");
    }
    if(ui->line_height<SDL_max(ui->text_size,ui->prose_size))issue(d,"spells.lineHeight must fit text");
    if(ui->source_line_height<ui->source_text_size||ui->source_row_height<2*ui->source_line_height)
        issue(d,"spells source rows must fit two text lines");
}

static void ability_help_ui(Diagnostic *d,json_t *root,SvWidgetSettingsConfig *config,
    const SvWidgetSettingsConfig *defaults)
{
    SvUiHelpStyle *ui=&config->skills.ability_help;
    json_t *object=json_object_get(root,"abilityHelp");
    if(!object&&defaults)*ui=defaults->skills.ability_help;
    else{
        const Metric fields[]={
            {"height",&ui->height,48,100},{"inset",&ui->inset,4,30},{"padding",&ui->padding,0,10},
            {"keyHeight",&ui->key_height,16,30},{"keyPadding",&ui->key_padding,2,12},
            {"keyGap",&ui->key_gap,2,12},{"groupGap",&ui->group_gap,4,24},
            {"textSize",&ui->text_size,12,20},{"keySize",&ui->key_size,11,18},
            {"lineHeight",&ui->line_height,14,24}
        };
        metrics(d,object,"abilityHelp",fields,SDL_arraysize(fields));
        json_t *palette=json_object_get(root,"colors");
#define HELP_COLOUR(key,field) ui->field=paint_colour(d,palette,object,"abilityHelp",key)
        HELP_COLOUR("backgroundStart",background_start);HELP_COLOUR("backgroundEnd",background_end);
        HELP_COLOUR("text",text);HELP_COLOUR("keyBackground",key_background);
        HELP_COLOUR("keyBorder",key_border);HELP_COLOUR("keyText",key_text);HELP_COLOUR("rule",rule);
        HELP_COLOUR("noticeBackground",notice_background);HELP_COLOUR("noticeText",notice_text);
        HELP_COLOUR("noticeRule",notice_rule);
#undef HELP_COLOUR
        if(ui->height<2*ui->padding+2*ui->line_height+ui->key_height||ui->line_height<ui->text_size)
            issue(d,"abilityHelp: height must fit two message lines and the key row");
    }
    config->spells.ability_help=*ui;
}

static bool decode(SvWidgetSettingsConfig *out, const char *bytes, size_t size,
    char *reason, size_t capacity, const SvWidgetSettingsConfig *defaults, SvUiStyleCatalog *catalog)
{
    json_error_t error;
    json_t *root = json_loadb(bytes, size, JSON_REJECT_DUPLICATES, &error);
    Diagnostic d = {reason, capacity, true};
    if (!root) {
        issue(&d, "line %d, column %d: %s", error.line, error.column, error.text);
        return false;
    }
    json_t *version = json_object_get(root, "schemaVersion");
    if (!json_is_integer(version)) issue(&d, "schemaVersion: expected an integer");
    else if (json_integer_value(version) != UI_SCHEMA)
        issue(&d, "schemaVersion: file has %" JSON_INTEGER_FORMAT ", client supports %d",
            json_integer_value(version), UI_SCHEMA);
    SvWidgetSettingsConfig config = {0};
    if (d.ok) appearance(&d, root, &config, catalog);
    if (d.ok) geometry(&d, root, &config);
    if (d.ok) map_overview(&d, root, &config, defaults ? &defaults->overview : NULL);
    if (d.ok) map_controls(&d, root, &config.map_controls, defaults);
    if (d.ok) item_surfaces(&d, root, &config, defaults);
    if (d.ok) messages(&d, root, &config, defaults);
    if (d.ok) gameplay_dialogs(&d, root, &config.dialogs, defaults);
    if (d.ok) game_frames(&d, root, &config, defaults);
    if (d.ok) server_documents(&d, root, &config.documents, defaults);
    if (d.ok) store_ui(&d, root, &config, defaults);
    if (d.ok) hud(&d, root, &config.hud, defaults);
    if (d.ok) character_ui(&d, root, &config.character, defaults);
    if (d.ok) login_shell(&d, root, &config.login_shell, defaults);
    if (d.ok) font_editor(&d, root, &config.font_editor, defaults);
    if (d.ok) server_selection(&d, root, &config.server_selection, defaults);
    if (d.ok) account_login(&d, root, &config.account_login, defaults);
    if (d.ok) character_selection(&d, root, &config.character_selection, defaults);
    if (d.ok) character_creation(&d, root, &config.character_creation, defaults);
    if (d.ok) kit_gallery(&d, root, &config.kit_gallery, defaults);
    if (d.ok) cursor_gallery(&d, root, &config.cursor_gallery, defaults);
    if (d.ok) skills_ui(&d, root, &config.skills, defaults);
    if (d.ok) spells_ui(&d, root, &config.spells, defaults);
    if (d.ok) ability_help_ui(&d, root, &config, defaults);
    SDL_memcpy(config.skills.frame.rims,config.item_lists.frame.rims,sizeof(config.skills.frame.rims));
    SDL_memcpy(config.spells.frame.rims,config.item_lists.frame.rims,sizeof(config.spells.frame.rims));
    json_decref(root);
    if (d.ok) *out = config;
    else if (catalog) sv_ui_style_catalog_dispose(catalog);
    return d.ok;
}

static bool read_external(SvWidgetSettingsConfig *out, const SvFilePath *path,
    char *reason, size_t capacity, const SvWidgetSettingsConfig *defaults, SvUiStyleCatalog *catalog)
{
    FILE *stream = sv_file_open(path, "rb");
    if (!stream) {
        snprintf(reason, capacity, "%s", strerror(errno));
        return false;
    }
    char *bytes = SDL_malloc(UI_CONFIG_LIMIT + 1);
    if (!bytes) {
        fclose(stream);
        snprintf(reason, capacity, "could not allocate file buffer");
        return false;
    }
    size_t count = fread(bytes, 1, UI_CONFIG_LIMIT + 1, stream);
    bool read_ok = !ferror(stream);
    fclose(stream);
    bool ok = false;
    if (!read_ok)
        snprintf(reason, capacity, "could not read file");
    else if (count > UI_CONFIG_LIMIT)
        snprintf(reason, capacity, "file exceeds %d bytes", UI_CONFIG_LIMIT);
    else
        ok = decode(out, bytes, count, reason, capacity, defaults, catalog);
    SDL_free(bytes);
    return ok;
}

const SvWidgetSettingsConfig *sv_widget_settings_config_builtin(char *diagnostic, size_t capacity)
{
    static SDL_InitState initialized;
    static SvWidgetSettingsConfig defaults;
    if (SDL_ShouldInit(&initialized)) {
        char reason[256];
        bool ok = decode(&defaults, builtin, sizeof(builtin), reason, sizeof(reason), NULL, NULL);
        SDL_SetInitialized(&initialized, ok);
        if (!ok) {
            snprintf(diagnostic, capacity, "built-in %s: %s", SV_WIDGET_UI_CONFIG_PATH, reason);
            return NULL;
        }
    }
    return &defaults;
}

SvWidgetUiConfigResult sv_widget_settings_config_load_catalog(SvWidgetSettingsConfig *out,
    SvUiStyleCatalog *catalog, const char *library, char *diagnostic, size_t diagnostic_size)
{
    if (catalog) *catalog = (SvUiStyleCatalog){0};
    if (diagnostic_size) diagnostic[0] = 0;
    SvFilePath path;
    char reason[256];
    const SvWidgetSettingsConfig *defaults = sv_widget_settings_config_builtin(diagnostic, diagnostic_size);
    if (!defaults) return SV_WIDGET_UI_CONFIG_ERROR;
    if (library) {
        if (sv_file_path(&path, library, SV_WIDGET_UI_CONFIG_PATH, SV_FILE_BUNDLED)) {
            if (read_external(out, &path, reason, sizeof(reason), defaults, catalog))
                return SV_WIDGET_UI_CONFIG_OK;
            snprintf(diagnostic, diagnostic_size, "%s: %s", path.path, reason);
        } else {
            snprintf(diagnostic, diagnostic_size, "%s: invalid library path", SV_WIDGET_UI_CONFIG_PATH);
        }
    }
    if (catalog) {
        char builtin_reason[256];
        if (!decode(out, builtin, sizeof(builtin), builtin_reason, sizeof(builtin_reason), NULL, catalog)) {
            snprintf(diagnostic, diagnostic_size, "built-in %s: %s", SV_WIDGET_UI_CONFIG_PATH, builtin_reason);
            return SV_WIDGET_UI_CONFIG_ERROR;
        }
    } else {
        *out = *defaults;
    }
    return library ? SV_WIDGET_UI_CONFIG_FALLBACK : SV_WIDGET_UI_CONFIG_OK;
}

SvWidgetUiConfigResult sv_widget_settings_config_load(SvWidgetSettingsConfig *out,
    const char *library, char *diagnostic, size_t diagnostic_size)
{
    return sv_widget_settings_config_load_catalog(out, NULL, library, diagnostic, diagnostic_size);
}
