/* SPDX-License-Identifier: GPL-3.0-only */

/* color.bin in the data folder: a magic word, a version, the four settings
 * and a checksum over what comes before it, little endian like the iPod. */

#include "save.h"
#include "ext.h"
#include "rv_libc.h"
#include "shared.h"
#include <stddef.h>

#define FILE_NAME "color.bin"

enum {
    MAGIC = 0x4c4f4354, /* "TCOL" */
    VERSION = 1,
    SAVE_DELAY_MS = 2000, /* after the last change, so a wheel spin writes once */
};

struct record {
    uint32_t magic;
    uint32_t version;
    int32_t values[4]; /* preset, hue, saturation, brightness */
    uint32_t check;
};

static const uint16_t keys[4] = {KEY_PRESET, KEY_HUE, KEY_SATURATION, KEY_BRIGHTNESS};
static struct rv_timer *pending;
static int restoring;

static uint32_t checksum(const struct record *r)
{
    const uint8_t *bytes = (const uint8_t *)r;
    uint32_t sum = 0x811c9dc5; /* FNV-1a */
    for (uint32_t i = 0; i < offsetof(struct record, check); i++)
        sum = (sum ^ bytes[i]) * 0x01000193;
    return sum;
}

static void write_now(void *unused)
{
    (void)unused;
    pending = NULL; /* a one-shot timer ends by itself */
    struct record r = {MAGIC, VERSION, {0}, 0};
    for (unsigned i = 0; i < 4; i++)
        r.values[i] = api->setting_get_int(self, keys[i]);
    r.check = checksum(&r);
    struct rv_file *f;
    api->file_delete(self, FILE_NAME); /* file_open does not truncate */
    if (api->file_open(self, FILE_NAME, RV_FILE_WRITE, &f) != RV_OK)
        return;
    if (api->file_write(self, f, &r, sizeof r) != RV_OK) {
        api->file_close(self, f);
        api->file_delete(self, FILE_NAME); /* never leave a torn record */
        return;
    }
    api->file_close(self, f);
}

void save_later(void)
{
    rv_timer_cancel(api, self, &pending);
    pending = api->timer_start(self, SAVE_DELAY_MS, 0, write_now, NULL);
    if (!pending)
        write_now(NULL);
}

void save_restore(void)
{
    struct record r;
    struct rv_file *f;
    uint32_t got = 0;
    if (api->file_open(self, FILE_NAME, RV_FILE_READ, &f) != RV_OK)
        return;
    int ok = api->file_read(self, f, &r, sizeof r, &got) == RV_OK && got == sizeof r;
    api->file_close(self, f);
    if (!ok || r.magic != MAGIC || r.version != VERSION || r.check != checksum(&r))
        return;
    restoring = 1;
    for (unsigned i = 0; i < 4; i++)
        if (api->setting_get_int(self, keys[i]) != r.values[i])
            api->setting_set_int(self, keys[i], r.values[i]); /* clamps to range */
    restoring = 0;
}

void save_forget(void)
{
    rv_timer_cancel(api, self, &pending);
    api->file_delete(self, FILE_NAME);
}

int save_restoring(void)
{
    return restoring;
}
