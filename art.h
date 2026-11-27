/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef THEME_COLOR_ART_H
#define THEME_COLOR_ART_H
#include "color.h"

/* Recolours the stock blue bar artwork (the Now Playing progress and volume
 * fill, its scrub knob and the Genius slider) around `accent`. 0 when a piece
 * could not be found yet, as at boot before the UI's resource bank exists:
 * call again later. */
int art_apply(struct rgb accent);
/* Puts the stock artwork back, byte for byte. */
void art_restore(void);

#endif
