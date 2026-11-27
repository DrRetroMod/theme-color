/* SPDX-License-Identifier: GPL-3.0-only */

/* Host tests of the colour maths:
 *   cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
 *      test.c color.c presets.c -o build/test-theme-color && build/test-theme-color */

#include "color.h"
#include "shared.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond, ...)                                                               \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            failures++;                                                                \
            fprintf(stderr, "%s:%d: ", __FILE__, __LINE__);                            \
            fprintf(stderr, __VA_ARGS__);                                              \
            fputc('\n', stderr);                                                       \
        }                                                                              \
    } while (0)

static int near(struct rgb a, struct rgb b, int tolerance)
{
    return abs(a.r - b.r) <= tolerance && abs(a.g - b.g) <= tolerance &&
           abs(a.b - b.b) <= tolerance;
}

static void primaries(void)
{
    static const struct {
        struct hsb hsb;
        struct rgb rgb;
    } cases[] = {
        {{0, 100, 100}, {255, 0, 0}},    {{60, 100, 100}, {255, 255, 0}},
        {{120, 100, 100}, {0, 255, 0}},  {{180, 100, 100}, {0, 255, 255}},
        {{240, 100, 100}, {0, 0, 255}},  {{300, 100, 100}, {255, 0, 255}},
        {{360, 100, 100}, {255, 0, 0}},  {{-120, 100, 100}, {0, 0, 255}},
        {{77, 0, 100}, {255, 255, 255}}, {{77, 100, 0}, {0, 0, 0}},
        {{0, 0, 50}, {128, 128, 128}},
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct rgb got = color_from_hsb(cases[i].hsb);
        CHECK(color_equal(got, cases[i].rgb), "hsb(%d,%d,%d) gave %d,%d,%d",
              cases[i].hsb.hue, cases[i].hsb.saturation, cases[i].hsb.brightness, got.r,
              got.g, got.b);
    }
}

/* The editor starts from the stock blue's HSB: it must come back as that blue. */
static void stock_default(void)
{
    struct rgb stock = {35, 108, 197};
    struct rgb got = color_from_hsb(
        (struct hsb){DEFAULT_HUE, DEFAULT_SATURATION, DEFAULT_BRIGHTNESS});
    CHECK(near(got, stock, 2), "default gave %d,%d,%d", got.r, got.g, got.b);
    struct hsb back = color_to_hsb(stock);
    CHECK(back.hue == DEFAULT_HUE && back.saturation == DEFAULT_SATURATION &&
              back.brightness == DEFAULT_BRIGHTNESS,
          "stock blue is hsb(%d,%d,%d)", back.hue, back.saturation, back.brightness);
}

/* Every colour survives RGB -> HSB -> RGB within the rounding of whole
 * degrees and percent. */
static void round_trip(void)
{
    for (int r = 0; r < 256; r += 5)
        for (int g = 0; g < 256; g += 5)
            for (int b = 0; b < 256; b += 5) {
                struct rgb c = {(uint8_t)r, (uint8_t)g, (uint8_t)b};
                struct hsb h = color_to_hsb(c);
                CHECK(h.hue >= 0 && h.hue < 360 && h.saturation >= 0 &&
                          h.saturation <= 100 && h.brightness >= 0 &&
                          h.brightness <= 100,
                      "%d,%d,%d out of range", r, g, b);
                struct rgb back = color_from_hsb(h);
                if (!near(back, c, 4)) {
                    CHECK(0, "%d,%d,%d -> hsb(%d,%d,%d) -> %d,%d,%d", r, g, b, h.hue,
                          h.saturation, h.brightness, back.r, back.g, back.b);
                    return;
                }
            }
}

static void helpers(void)
{
    struct rgb black = {0, 0, 0}, white = {255, 255, 255};
    CHECK(color_equal(color_mix(black, white, 0), black), "mix 0");
    CHECK(color_equal(color_mix(black, white, 255), white), "mix 255");
    CHECK(color_equal(color_mix(black, white, 999), white), "mix clamps");
    CHECK(color_mix(black, white, 128).r == 128, "mix half");
    CHECK(color_luma(black) == 0 && color_luma(white) == 255, "luma ends");
    char hex[8];
    color_hex((struct rgb){35, 108, 197}, hex);
    CHECK(strcmp(hex, "#236CC5") == 0, "hex %s", hex);
}

/* White text on the bar stays readable on every preset (the editor and the
 * theme switch to dark text above luma 170). */
static void presets(void)
{
    for (int p = 0; p < PRESET_CUSTOM; p++)
        CHECK(color_luma(preset_color(p, (struct hsb){0, 0, 0})) <= 170, "%s too light",
              preset_labels[p]);
    struct rgb custom = preset_color(PRESET_CUSTOM, (struct hsb){120, 100, 100});
    CHECK(color_equal(custom, (struct rgb){0, 255, 0}), "custom");
    CHECK(color_equal(preset_color(99, (struct hsb){0, 0, 0}),
                      (struct rgb){35, 108, 197}),
          "out of range falls back to classic");
}

/* Artwork tint: stock blue becomes the accent, greys stay, shades keep order. */
static void tint(void)
{
    struct rgb stock = {35, 108, 197}, red = {204, 36, 48};
    CHECK(near(color_tint(stock, red), red, 1), "stock blue -> accent");
    CHECK(near(color_tint(stock, stock), stock, 1),
          "classic is a no-op on the reference");
    struct rgb greys[] = {{0, 0, 0}, {128, 128, 128}, {255, 255, 255}, {120, 130, 140}};
    for (size_t i = 0; i < sizeof greys / sizeof greys[0]; i++)
        CHECK(color_equal(color_tint(greys[i], red), greys[i]), "grey %zu changed", i);
    struct rgb light = color_tint((struct rgb){90, 160, 235}, red);
    struct rgb dark = color_tint((struct rgb){20, 60, 120}, red);
    CHECK(color_luma(light) > color_luma(red) && color_luma(dark) < color_luma(red),
          "shades keep their order: light %u red %u dark %u", color_luma(light),
          color_luma(red), color_luma(dark));
    CHECK(light.r > light.b && dark.r > dark.b, "shades take the accent's hue");
    /* Every input stays a valid colour (no overflow under UBSan). */
    for (int r = 0; r < 256; r += 15)
        for (int g = 0; g < 256; g += 15)
            for (int b = 0; b < 256; b += 15)
                (void)color_tint((struct rgb){(uint8_t)r, (uint8_t)g, (uint8_t)b}, red);
}

int main(void)
{
    tint();
    primaries();
    stock_default();
    round_trip();
    helpers();
    presets();
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    puts("theme-color: all colour tests passed");
    return 0;
}
