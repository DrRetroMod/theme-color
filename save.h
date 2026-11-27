/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef THEME_COLOR_SAVE_H
#define THEME_COLOR_SAVE_H

/* The core writes extension settings to disk only when the iPod sleeps, so a
 * restart without a sleep first (Menu and Select, a crash, a flat battery)
 * loses a new colour. Theme Color keeps its own copy in its data folder,
 * written shortly after each change. */

/* At the first load: puts the saved colour into the settings when the core's
 * copy is older or missing. */
void save_restore(void);
/* After a change: writes the colour a moment after the last one. */
void save_later(void);
/* After Reset All Settings: removes the copy. */
void save_forget(void);
/* Set while save_restore writes the settings, whose changes need no save. */
int save_restoring(void);

#endif
