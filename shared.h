/* SPDX-License-Identifier: GPL-3.0-only */

/* What the main and editor modules agree on: the setting keys and the colour
 * each choice stands for. */

#ifndef THEME_COLOR_SHARED_H
#define THEME_COLOR_SHARED_H
#include "color.h"

enum {
    KEY_PRESET = 1,     /* int: a preset below */
    KEY_HUE = 2,        /* int: degrees, 0..359, the Custom colour */
    KEY_SATURATION = 3, /* int: percent */
    KEY_BRIGHTNESS = 4, /* int: percent */
    KEY_ENABLED = 5,    /* bool: off shows the stock look and keeps the colour */
};

enum {
    PRESET_CLASSIC, /* the stock blue: nothing is recoloured */
    PRESET_RED,
    PRESET_ORANGE,
    PRESET_YELLOW,
    PRESET_GREEN,
    PRESET_TEAL,
    PRESET_INDIGO,
    PRESET_PURPLE,
    PRESET_PINK,
    PRESET_GRAPHITE,
    PRESET_CUSTOM, /* the hue, saturation and brightness settings */
    PRESET_COUNT,
};

/* The stock accent fill, (35, 108, 197), in HSB: where Custom starts. */
enum { DEFAULT_HUE = 213, DEFAULT_SATURATION = 82, DEFAULT_BRIGHTNESS = 77 };

extern const char *const preset_labels[PRESET_COUNT];
/* The fill colour of a preset; Custom is `custom`. */
struct rgb preset_color(int preset, struct hsb custom);

#endif
