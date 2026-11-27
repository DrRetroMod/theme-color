/* SPDX-License-Identifier: GPL-3.0-only */

#include "shared.h"

const char *const preset_labels[PRESET_COUNT] = {
    "Classic Blue", "Red",    "Orange", "Yellow",   "Green",  "Teal",
    "Indigo",       "Purple", "Pink",   "Graphite", "Custom",
};

/* Fills dark enough to keep white text on the selection bar readable. */
static const struct rgb presets[PRESET_CUSTOM] = {
    [PRESET_CLASSIC] = {35, 108, 197}, [PRESET_RED] = {204, 36, 48},
    [PRESET_ORANGE] = {212, 96, 16},   [PRESET_YELLOW] = {190, 146, 0},
    [PRESET_GREEN] = {36, 148, 68},    [PRESET_TEAL] = {0, 128, 140},
    [PRESET_INDIGO] = {84, 72, 196},   [PRESET_PURPLE] = {142, 70, 182},
    [PRESET_PINK] = {212, 52, 124},    [PRESET_GRAPHITE] = {98, 102, 110},
};

struct rgb preset_color(int preset, struct hsb custom)
{
    if (preset == PRESET_CUSTOM)
        return color_from_hsb(custom);
    if (preset < 0 || preset >= PRESET_CUSTOM)
        preset = PRESET_CLASSIC;
    return presets[preset];
}
