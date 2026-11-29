/* SPDX-License-Identifier: GPL-3.0-only */

/* Theme Color: Settings > Theme Color turns it on or off, picks a preset, or
 * Custom Color opens the editor screen, which mixes the Custom colour from a
 * hue, a saturation and a brightness. Every change applies at once. Off puts
 * back the stock look and stops the timer, and keeps the colour for later. */

#include "ext.h"
#include "rv_menus.h"
#include "rv_sites.h"
#include "rv_ui.h"
#include "shared.h"
#include "save.h"
#include "theme.h"

const struct rv_api *api;
rv_extension_handle self;

static struct hsb custom(void)
{
    return (struct hsb){api->setting_get_int(self, KEY_HUE),
                        api->setting_get_int(self, KEY_SATURATION),
                        api->setting_get_int(self, KEY_BRIGHTNESS)};
}

static int first_load = 1;

static void changed(uint16_t key)
{
    if (key == RV_SETTING_KEY_ALL) {
        if (first_load)
            save_restore(); /* the colour as last chosen, slept or not */
        else
            save_forget(); /* Reset All Settings */
        first_load = 0;
    } else if (!save_restoring()) {
        save_later();
    }
    api->ui_pane_refresh(self); /* the Settings caption: Off or the colour */
    int preset = api->setting_get_int(self, KEY_PRESET);
    if (!api->setting_get_int(self, KEY_ENABLED) || preset == PRESET_CLASSIC) {
        theme_apply(NULL);
        return;
    }
    struct rgb color = preset_color(preset, custom());
    theme_apply(&color);
}

static const struct rv_setting settings[] = {
    RV_SETTING_CHOICE(KEY_PRESET, "Color", PRESET_CLASSIC, preset_labels),
    RV_SETTING_INT(KEY_HUE, "Hue", DEFAULT_HUE, 0, 359),
    RV_SETTING_INT(KEY_SATURATION, "Saturation", DEFAULT_SATURATION, 0, 100),
    RV_SETTING_INT(KEY_BRIGHTNESS, "Brightness", DEFAULT_BRIGHTNESS, 0, 100),
    RV_SETTING_BOOL(KEY_ENABLED, "Theme Color", 1),
};

/* The Settings row's caption: Off, or the colour while on. */
static const char *caption(const struct rv_context *ctx)
{
    (void)ctx;
    if (!api->setting_get_int(self, KEY_ENABLED))
        return "Off";
    int preset = api->setting_get_int(self, KEY_PRESET);
    return preset >= 0 && preset < PRESET_COUNT ? preset_labels[preset] : "";
}

static const struct rv_row rows[] = {
    RV_ROW_SETTING("Theme Color", KEY_ENABLED),
    RV_ROW_SETTING("Color", KEY_PRESET),
    RV_ROW_PUSH("Custom Color", "custom"),
};

static const struct rv_screen screens[] = {
    RV_SCREEN_LIST("theme-color", "Theme Color", rows,
                   .bitmap = RV_BITMAP("settings-theme-color")),
};

static const struct rv_menu_entry entries[] = {
    RV_MENU_ENTRY(RV_MENU_SETTINGS, RV_SETTINGS_BRIGHTNESS,
                  RV_ROW_PUSH("Theme Color", "theme-color"),
                  .pane = RV_PANE(.bitmap = RV_BITMAP("settings-theme-color"),
                                  .caption_text = caption)),
};

static const struct rv_hook hooks[] = {
    RV_HOOK_FILTER(RV_SITE_TextView_DrawColor_call, theme_text_color),
    RV_HOOK_FILTER(RV_SITE_MarqueeTextView_DrawColor_call, theme_text_color),
    RV_HOOK_FILTER(RV_SITE_GraphicsContext_FillRect_call, theme_fill),
    RV_HOOK_FILTER(RV_SITE_Sleep_Idle_call, theme_sleep),
    RV_HOOK_FILTER(RV_SITE_Sleep_Request_call, theme_sleep),
};

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_HOOKS(hooks),
    RV_SETTINGS(settings),
    RV_SCREENS(screens),
    RV_ENTRIES(entries),
    .setting_changed = changed,
    .unload = theme_stop,
};

const struct rv_descriptor *rv_module_entry(const struct rv_api *core,
                                            rv_extension_handle handle)
{
    api = core;
    self = handle;
    return &extension;
}
