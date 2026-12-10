#ifndef SV_WIDGET_SETTINGS_CONFIG_H
#define SV_WIDGET_SETTINGS_CONFIG_H

#include "settings/config.h"
#include "login/ui/login-shell-config.h"
#include "login/ui/server-selection-config.h"
#include "login/ui/account-config.h"
#include "login/ui/character-selection-config.h"
#include "login/ui/character-creation-config.h"
#include "ui/overview-config.h"
#include "ui/map-controls-config.h"
#include "ui/item-ui-config.h"
#include "ui/messages-config.h"
#include "ui/gameplay-dialogs-config.h"
#include "ui/document-config.h"
#include "ui/hud-config.h"
#include "ui/character-config.h"
#include "ui/font-editor-config.h"
#include "ui/store-config.h"
#include "ui/gallery-config.h"
#include "ui/skills-config.h"
#include "ui/spells-config.h"

#define SV_WIDGET_UI_CONFIG_PATH "xtra/sv/ui/widget-settings.json"

typedef enum {
    SV_WIDGET_UI_SAVE = SV_WIDGET_COUNT,
    SV_WIDGET_UI_CANCEL,
    SV_WIDGET_UI_CLOSE,
    SV_WIDGET_UI_SETTING,
    SV_WIDGET_UI_DISCARD,
    SV_WIDGET_UI_BACK
} SvWidgetUiControl;

typedef struct {
    int inset, gap, height, count;
    struct { SvWidgetUiControl id; int width; } buttons[3];
} SvWidgetUiFooter;

typedef struct SvWidgetSettingsConfig {
    int width, outer_margin, header_height, title_inset, close_width;
    int title_size, label_size, button_size, small_size, hint_size;
    SDL_Color frame, header, gold, ink, muted, border, backdrop, notice, online;
    SvUiStyle button, row, menu_entry;
    SvUiPaint toggle_on, toggle_off, section_label;
    struct {
        int height, dim_opacity;
        SDL_FRect entry, shortcut, label, indicator, online, hint;
    } menu;
    struct {
        int dim_opacity, row_gap, status_inset, status_height, footer_gap, bottom_inset;
        SDL_FRect section, row, label, toggle;
        int rows[SV_WIDGET_COUNT];
        SvWidgetUiFooter footer;
    } panel;
    struct {
        int dim_opacity, footer_gap, bottom_inset;
        SDL_FRect message;
        SvWidgetUiFooter footer;
    } unsaved;
    SvOverviewUiConfig overview;
    SvMapControlsUi map_controls;
    SvItemListUi item_lists;
    SvSidebarItemsUi item_widgets;
    SvMessagesUiConfig messages;
    SvGameplayDialogsUi dialogs;
    SvServerDocumentsUi documents;
    SvStoreUi store;
    SvHudUi hud;
    SvCharacterUi character;
    SvLoginShellUi login_shell;
    SvFontEditorUi font_editor;
    SvServerSelectionUi server_selection;
    SvAccountLoginUi account_login;
    SvCharacterSelectionUi character_selection;
    SvCharacterCreationUi character_creation;
    SvKitGalleryUi kit_gallery;
    SvCursorGalleryUi cursor_gallery;
    SvSkillsUiConfig skills;
    SvSpellsUiConfig spells;
} SvWidgetSettingsConfig;

typedef enum {
    SV_WIDGET_UI_CONFIG_OK,
    SV_WIDGET_UI_CONFIG_FALLBACK,
    SV_WIDGET_UI_CONFIG_ERROR
} SvWidgetUiConfigResult;

const SvWidgetSettingsConfig *sv_widget_settings_config_builtin(char *diagnostic, size_t capacity);

/* NULL library requests only the built-in description. Otherwise diagnostic
 * identifies the external file and its reason on FALLBACK. */
SvWidgetUiConfigResult sv_widget_settings_config_load(SvWidgetSettingsConfig *,
    const char *library, char *diagnostic, size_t diagnostic_size);

enum {
    SV_UI_STYLE_HOVER = 1u << 0,
    SV_UI_STYLE_FOCUS = 1u << 1,
    SV_UI_STYLE_DISABLED = 1u << 2
};

typedef struct {
    char *name;
    SvUiStyle style;
    unsigned variants;
} SvUiNamedStyle;

typedef struct {
    SvUiNamedStyle *entries;
    size_t count;
} SvUiStyleCatalog;

/* Load the same accepted snapshot and optionally enumerate its named styles. */
SvWidgetUiConfigResult sv_widget_settings_config_load_catalog(SvWidgetSettingsConfig *,
    SvUiStyleCatalog *, const char *library, char *diagnostic, size_t diagnostic_size);
void sv_ui_style_catalog_dispose(SvUiStyleCatalog *);

#endif
