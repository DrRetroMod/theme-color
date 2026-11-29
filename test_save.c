/* SPDX-License-Identifier: GPL-3.0-only */

/* Host test of save.c against a fake core: settings in memory that a reboot
 * without a sleep loses, a data folder holding one file, and timers that fire
 * when the test says so.
 *   cc -std=c11 -I$SDK -fsanitize=address,undefined -Wno-unknown-attributes \
 *      test_save.c save.c -o build/test-save && build/test-save */

#include "save.h"
#include "rv_api.h"
#include "shared.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const struct rv_api *api;
rv_extension_handle self;

static int failures;
#define CHECK(cond, msg)                                                               \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            failures++;                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, msg);                   \
        }                                                                              \
    } while (0)

#define KEYS 6
static const int32_t fallbacks[KEYS] = {0, PRESET_CLASSIC, DEFAULT_HUE, DEFAULT_SATURATION,
                                        DEFAULT_BRIGHTNESS, 1};
static int32_t settings[KEYS];
static int set_calls;

static int32_t get_int(rv_extension_handle h, uint16_t key)
{
    (void)h;
    return key < KEYS ? settings[key] : 0;
}

static int set_int(rv_extension_handle h, uint16_t key, int32_t value)
{
    (void)h;
    if (key < KEYS)
        settings[key] = value;
    set_calls++;
    return RV_OK;
}

/* One file, color.bin. */
static uint8_t disk[64];
static uint32_t disk_bytes;
static int disk_exists, file_open_count;
static struct rv_file *const handle = (struct rv_file *)&disk;
static uint32_t read_pos;

static int file_open(rv_extension_handle h, const char *name, enum rv_file_mode mode,
                     struct rv_file **out)
{
    (void)h;
    if (strcmp(name, "color.bin"))
        return RV_BAD_ARGUMENT;
    if (mode == RV_FILE_READ && !disk_exists)
        return RV_NOT_FOUND;
    if (mode == RV_FILE_WRITE && !disk_exists) {
        disk_exists = 1;
        disk_bytes = 0;
    }
    read_pos = 0;
    file_open_count++;
    *out = handle;
    return RV_OK;
}

static int file_read(rv_extension_handle h, struct rv_file *f, void *out, uint32_t n,
                     uint32_t *got)
{
    (void)h;
    (void)f;
    uint32_t left = disk_bytes - read_pos;
    *got = n < left ? n : left;
    memcpy(out, disk + read_pos, *got);
    read_pos += *got;
    return RV_OK;
}

static int file_write(rv_extension_handle h, struct rv_file *f, const void *data,
                      uint32_t n)
{
    (void)h;
    (void)f;
    if (disk_bytes + n > sizeof disk)
        return RV_NO_MEMORY;
    memcpy(disk + disk_bytes, data, n);
    disk_bytes += n;
    return RV_OK;
}

static void file_close(rv_extension_handle h, struct rv_file *f)
{
    (void)h;
    (void)f;
    file_open_count--;
}

static int file_delete(rv_extension_handle h, const char *name)
{
    (void)h;
    (void)name;
    disk_exists = 0;
    disk_bytes = 0;
    return RV_OK;
}

/* One timer at a time, fired by fire(). */
static void (*timer_fn)(void *);
static int timers_started;

static struct rv_timer *timer_start(rv_extension_handle h, uint32_t ms, int repeat,
                                    void (*fn)(void *), void *arg)
{
    (void)h;
    (void)ms;
    (void)repeat;
    (void)arg;
    timer_fn = fn;
    timers_started++;
    return (struct rv_timer *)&timer_fn;
}

static void timer_stop(rv_extension_handle h, struct rv_timer *t)
{
    (void)h;
    (void)t;
    timer_fn = NULL;
}

static void fire(void)
{
    void (*fn)(void *) = timer_fn;
    timer_fn = NULL;
    if (fn)
        fn(NULL);
}

static void choose(int32_t preset, int32_t hue, int32_t sat, int32_t bri)
{
    settings[KEY_PRESET] = preset;
    settings[KEY_HUE] = hue;
    settings[KEY_SATURATION] = sat;
    settings[KEY_BRIGHTNESS] = bri;
}

/* A restart before the core flushed: its settings fall back to the defaults. */
static void reboot_without_sleep(void)
{
    memcpy(settings, fallbacks, sizeof settings);
}

int main(void)
{
    static struct rv_api fake;
    fake.size = sizeof fake;
    fake.setting_get_int = get_int;
    fake.setting_set_int = set_int;
    fake.file_open = file_open;
    fake.file_read = file_read;
    fake.file_write = file_write;
    fake.file_close = file_close;
    fake.file_delete = file_delete;
    fake.timer_start = timer_start;
    fake.timer_stop = timer_stop;
    api = &fake;
    reboot_without_sleep();

    /* No file yet: nothing changes. */
    save_restore();
    CHECK(settings[KEY_PRESET] == PRESET_CLASSIC && set_calls == 0,
          "no file, no change");

    /* A wheel spin: several changes, one write after the delay. */
    choose(PRESET_CUSTOM, 120, 50, 40);
    save_later();
    save_later();
    save_later();
    CHECK(!disk_exists, "nothing written before the delay");
    fire();
    CHECK(disk_exists && disk_bytes == 32, "one record written after the delay");

    /* Restart without a sleep: the colour comes back from color.bin. */
    reboot_without_sleep();
    save_restore();
    CHECK(settings[KEY_PRESET] == PRESET_CUSTOM && settings[KEY_HUE] == 120 &&
              settings[KEY_SATURATION] == 50 && settings[KEY_BRIGHTNESS] == 40,
          "custom colour restored after reboot");
    CHECK(!save_restoring(), "restoring cleared");

    /* A later change replaces the record rather than appending to it. */
    choose(PRESET_RED, 120, 50, 40);
    save_later();
    fire();
    CHECK(disk_bytes == 32, "record replaced, not appended");
    reboot_without_sleep();
    save_restore();
    CHECK(settings[KEY_PRESET] == PRESET_RED, "newest preset restored");

    /* Off survives a restart without a sleep, and keeps the colour. */
    settings[KEY_ENABLED] = 0;
    save_later();
    fire();
    reboot_without_sleep();
    save_restore();
    CHECK(settings[KEY_ENABLED] == 0 && settings[KEY_PRESET] == PRESET_RED,
          "off and the colour restored after reboot");
    settings[KEY_ENABLED] = 1;
    save_later();
    fire();
    reboot_without_sleep();
    save_restore();
    CHECK(settings[KEY_ENABLED] == 1, "on again restored after reboot");

    /* A version 1 file from 0.1.0: the colour comes back, the switch stays on. */
    {
        uint8_t saved[32];
        memcpy(saved, disk, sizeof saved);
        uint32_t v1[7] = {0x4c4f4354, 1, PRESET_GREEN, 10, 20, 30, 0};
        uint32_t sum = 0x811c9dc5;
        const uint8_t *b = (const uint8_t *)v1;
        for (unsigned i = 0; i < 24; i++)
            sum = (sum ^ b[i]) * 0x01000193;
        v1[6] = sum;
        memcpy(disk, v1, sizeof v1);
        disk_bytes = sizeof v1;
        reboot_without_sleep();
        save_restore();
        CHECK(settings[KEY_PRESET] == PRESET_GREEN && settings[KEY_HUE] == 10 &&
                  settings[KEY_BRIGHTNESS] == 30 && settings[KEY_ENABLED] == 1,
              "version 1 record restored");
        memcpy(disk, saved, sizeof saved);
        disk_bytes = sizeof saved;
    }

    /* A damaged record is ignored. */
    disk[10] ^= 0xff;
    reboot_without_sleep();
    save_restore();
    CHECK(settings[KEY_PRESET] == PRESET_CLASSIC, "corrupt record ignored");
    disk_bytes = 5;
    save_restore();
    CHECK(settings[KEY_PRESET] == PRESET_CLASSIC, "short record ignored");

    /* Reset All Settings removes the copy and cancels a pending write. */
    choose(PRESET_TEAL, 0, 0, 0);
    save_later();
    fire();
    save_later();
    save_forget();
    CHECK(!disk_exists && !timer_fn, "reset removes the file and the pending write");
    reboot_without_sleep();
    save_restore();
    CHECK(settings[KEY_PRESET] == PRESET_CLASSIC, "reset stays reset after reboot");

    CHECK(file_open_count == 0, "every file closed");
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    puts("theme-color: all save tests passed");
    return 0;
}
