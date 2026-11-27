/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef THEME_COLOR_THEME_H
#define THEME_COLOR_THEME_H
#include "color.h"
#include <stdint.h>

/* Recolours the stock look around `accent`, or puts it back with NULL. */
void theme_apply(const struct rgb *accent);
/* Back to the stock look, at unload. */
void theme_stop(void);

/* (context, rgba, view): every label of a text or marquee view. */
uint32_t theme_text_color(uint32_t context, uint32_t rgba, uint32_t view,
                          const void *next);
/* (surface, rect, rgba, mode, clip): every fill. */
uint32_t theme_fill(uint32_t surface, uint32_t rect, uint32_t rgba, uint32_t mode,
                    const void *next, uint32_t clip);

/* (mode): the iPod's idle and requested sleep calls; the wake flags. */
uint32_t theme_sleep(uint32_t mode, const void *next);

#endif
