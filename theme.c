/* SPDX-License-Identifier: GPL-3.0-only */

/* Theme Color recolours the stock interface in four places:
 *
 * The selection bar. Its drawer has two renderers for the shared, cached
 * selection-gradient bitmap: the stock one blends fixed colours, the other
 * draws a highlight line and a gradient from the RAM colour words
 * SelectionBar_RamHighlight and SelectionBar_RamGradient, behind a beq the
 * stock firmware never takes (the core's SelectionBar_StyleBranch_word site).
 * The accent's colours go into the RAM words, the branch becomes a plain b,
 * and the cache's bounds are cleared so the next draw rebuilds the bar.
 *
 * The stock accent blues. Labels and fills pass the core's colour sites
 * with the colour they draw in; the stock accent fill (35, 108, 197) and
 * accent text (49, 133, 208) are swapped for the accent. These filters run
 * before RepriseOS's own Dark Mode mapping, which leaves other colours alone.
 *
 * The blue bar artwork, recoloured in place by art.c.
 *
 * Extension canvases, through api->ui_set_colors, with the light or dark
 * roles RepriseOS uses and the accent's colours in the highlight, accent and
 * bar roles.
 *
 * Sleep and power use: the iPod sleeps, dims and redraws exactly as stock. One
 * one-shot timer runs only while a colour is applied and the iPod is awake:
 * every RETRY_MS while something boot was too early for is still pending
 * (the bar's branch, the artwork, the canvas roles), and otherwise every
 * DARK_POLL_MS, a cheap read of Dark Mode's record. A wake redraws only when
 * something it applied or Dark Mode changed. Filters on the iPod's two sleep
 * calls stop the timer before the iPod sleeps and start it again after. */

#include "theme.h"
#include "art.h"
#include "ext.h"
#include "osos-2.0.5.h"
#include "rv_libc.h"
#include "rv_sites.h"
#include "rv_ui.h"

enum {
    STORE_DARK = 0x4b524144, /* "DARK": RepriseOS's Dark Mode record */
    DARK_ON = 0x314b5244,    /* "DRK1" */
    RETRY_MS = 1000,         /* while something is still pending */
    DARK_POLL_MS = 10000,    /* otherwise: Dark Mode's record, nothing more */
    ART_RETRIES = 10,        /* ten seconds of retries, for what boot was too early for */
    LIGHT_ACCENT_LUMA = 170, /* above this, white text on the bar is hard to read */
    LIGHT_TEXT_LUMA = 150,   /* above this, accent text on white is hard to read */
    DARK_TEXT_LUMA = 96,     /* below this, accent text on black is hard to read */
};

static const struct rgb stock_fill = {35, 108, 197}, stock_text = {49, 133, 208};
static const struct rgb white = {255, 255, 255}, black = {0, 0, 0};
static const struct rgb dark_on_bar_text = {32, 32, 32};

/* RepriseOS's canvas roles, light then dark, in rv_color_role order. */
static const rv_color stock_roles[2][RV_COLOR_ROLE_COUNT] = {
    {0xffffffff, 0xff202020, 0xff2688db, 0xffffffff, 0xff555555, 0xff202020, 0xff1479d5,
     0xff5da9eb, 0xff53a6ee, 0xff2278cc, 0xff196bb8},
    {0xff181818, 0xffe8e8e8, 0xff157fc4, 0xffffffff, 0xffa8a8a8, 0xffe8e8e8, 0xff30abff,
     0xff318ac0, 0xff257dab, 0xff145e90, 0xff104c73},
};

/* `b` to the RAM-colour renderer, in place of the stock `beq` there. */
static const struct rv_hook ram_colors =
    RV_HOOK_WORD(RV_SITE_SelectionBar_StyleBranch_word, 0xea000138);

static int active;            /* the hooks recolour */
static struct rgb accent;     /* what is applied while active */
static struct rgb fill, text; /* the accent as a fill and as text */
static int dark_on_bar;       /* highlighted white labels turn dark */
static int dark;              /* Dark Mode was on at the last look */
static int bar_bound, roles_held, stock_saved;
static int art_pending; /* ticks left to look for artwork not resident yet */
static int bar_pending; /* ticks left to bind the selection bar's branch */
static int roles_pending; /* fast ticks left to take the canvas roles */
static int asleep;        /* inside the iPod's own sleep call: no timer */
static uint8_t stock_gradient[2][4], stock_highlight[4];
static rv_color roles[RV_COLOR_ROLE_COUNT]; /* stays valid while set */
static struct rv_timer *poll;

static rv_color argb(struct rgb c)
{
    return RV_RGB(c.r, c.g, c.b);
}

static void put(uint8_t out[4], struct rgb c, uint8_t alpha)
{
    out[0] = c.r;
    out[1] = c.g;
    out[2] = c.b;
    out[3] = alpha;
}

static int same(const uint8_t *rgba, struct rgb c)
{
    return rgba[0] == c.r && rgba[1] == c.g && rgba[2] == c.b;
}

static int dark_mode(void)
{
    uint32_t record = 0;
    return rv_has_reprise_services(api) &&
           api->legacy_preference(STORE_DARK, &record, sizeof record) ==
               sizeof record &&
           record == DARK_ON;
}

/* The bar rebuilds its cached bitmap when the bounds no longer match. */
static void invalidate_bar(void)
{
    int32_t *bounds = (int32_t *)(SelectionGradient_Bitmap + Bitmap_bounds);
    for (unsigned i = 0; i < 4; i++)
        bounds[i] = 0;
}

static void bar_apply(void)
{
    if (!stock_saved) {
        memcpy(stock_gradient, SelectionBar_RamGradient, sizeof stock_gradient);
        memcpy(stock_highlight, SelectionBar_RamHighlight, sizeof stock_highlight);
        stock_saved = 1;
    }
    /* The stock bar runs from a lighter top to the accent, under a bright line. */
    put(SelectionBar_RamGradient[0], color_mix(accent, white, 64), 255);
    put(SelectionBar_RamGradient[1], accent, 255);
    put(SelectionBar_RamHighlight, color_mix(accent, white, 140), 255);
    if (!bar_bound)
        bar_bound = api->hook_bind(self, &ram_colors) == RV_OK;
    invalidate_bar();
}

static void bar_restore(void)
{
    if (stock_saved) {
        memcpy(SelectionBar_RamGradient, stock_gradient, sizeof stock_gradient);
        memcpy(SelectionBar_RamHighlight, stock_highlight, sizeof stock_highlight);
    }
    if (bar_bound)
        api->hook_unbind(self, &ram_colors);
    bar_bound = 0;
    invalidate_bar();
}

/* The accent as text, kept readable on the light or dark background. */
static struct rgb readable_text(void)
{
    unsigned luma = color_luma(accent);
    if (!dark && luma > LIGHT_TEXT_LUMA)
        return color_mix(accent, black, (luma - LIGHT_TEXT_LUMA) * 2 + 40);
    if (dark && luma < DARK_TEXT_LUMA)
        return color_mix(accent, white, (DARK_TEXT_LUMA - luma) + 60);
    return accent;
}

static void roles_apply(void)
{
    memcpy(roles, stock_roles[dark], sizeof roles);
    roles[RV_COLOR_HIGHLIGHT] = argb(fill);
    roles[RV_COLOR_HIGHLIGHT_TEXT] = argb(dark_on_bar ? dark_on_bar_text : white);
    roles[RV_COLOR_ACCENT_TEXT] = argb(text);
    roles[RV_COLOR_BAR_TOP_LINE] = argb(color_mix(accent, white, 140));
    roles[RV_COLOR_BAR_START] = argb(color_mix(accent, white, 64));
    roles[RV_COLOR_BAR_END] = argb(accent);
    roles[RV_COLOR_BAR_BOTTOM_LINE] = argb(color_mix(accent, black, 40));
    /* Another extension, such as a full theme, may hold the roles. */
    if (roles_held || api->ui_set_colors(self, roles) == RV_OK)
        roles_held = 1;
}

static void roles_restore(void)
{
    if (roles_held)
        api->ui_set_colors(self, NULL);
    roles_held = 0;
}

static void derive(void)
{
    fill = accent;
    text = readable_text();
    dark_on_bar = color_luma(accent) > LIGHT_ACCENT_LUMA;
}

static void tick(void *unused);

/* Something boot was too early for is still to be applied. */
static int pending(void)
{
    return (bar_pending && !bar_bound) || art_pending || (roles_pending && !roles_held);
}

/* After every tick, after a change and after the iPod wakes: the next look,
 * soon while something is pending, rarely otherwise, never while no colour is
 * applied or the iPod is in its own sleep call. */
static void arm(void)
{
    rv_timer_cancel(api, self, &poll);
    if (active && !asleep)
        poll = api->timer_start(self, pending() ? RETRY_MS : DARK_POLL_MS, 0, tick, NULL);
}

/* The settings arrive early in boot, before the UI's resource bank and colour
 * roles are ready: what could not be applied then is applied here. Dark Mode
 * also changes the canvas roles and how the accent reads as text. */
static void tick(void *unused)
{
    (void)unused;
    poll = NULL; /* a one-shot timer ends by itself */
    if (!active || asleep)
        return;
    int changed = 0;
    if (bar_pending && !bar_bound) {
        bar_apply();
        bar_pending = bar_bound ? 0 : bar_pending - 1;
        changed = bar_bound;
    }
    if (art_pending) {
        int done = art_apply(accent);
        art_pending = done ? 0 : art_pending - 1;
        changed |= done;
    }
    if (!roles_held) {
        roles_apply();
        changed |= roles_held;
        if (roles_pending)
            roles_pending = roles_held ? 0 : roles_pending - 1;
    }
    int now = dark_mode();
    if (now != dark) {
        dark = now;
        derive();
        roles_apply();
        changed = 1;
    }
    if (changed)
        api->ui_redraw(self);
    arm();
}

/* The iPod's idle and requested sleep calls (core sites, shared with the
 * core's own settings flush). The timer stops before the iPod sleeps and
 * starts again once it is awake, so nothing of Theme Color runs while it
 * sleeps or can bear on when it sleeps. The mode goes in and the wake flags
 * come back untouched. */
uint32_t theme_sleep(uint32_t mode, const void *next)
{
    asleep = 1;
    rv_timer_cancel(api, self, &poll);
    uint32_t flags = api->hook_next(next, mode, 0, 0, 0, 0, 0);
    asleep = 0;
    arm();
    return flags;
}

void theme_apply(const struct rgb *next)
{
    if (!next) {
        if (!active)
            return;
        active = 0;
        rv_timer_cancel(api, self, &poll);
        bar_restore();
        art_restore();
        art_pending = bar_pending = roles_pending = 0;
        roles_restore();
        api->ui_redraw(self);
        return;
    }
    int now = dark_mode();
    if (active && color_equal(*next, accent) && now == dark) {
        if (!poll)
            arm();
        return;
    }
    accent = *next;
    dark = now;
    derive();
    bar_apply();
    art_pending = art_apply(accent) ? 0 : ART_RETRIES;
    bar_pending = bar_bound ? 0 : ART_RETRIES;
    roles_apply();
    roles_pending = roles_held ? 0 : ART_RETRIES;
    active = 1;
    api->ui_redraw(self);
    arm();
}

void theme_stop(void)
{
    theme_apply(NULL);
}

uint32_t theme_text_color(uint32_t context, uint32_t rgba, uint32_t view,
                          const void *next)
{
    uint8_t mapped[4];
    const uint8_t *color = (const uint8_t *)rgba;
    if (active && color) {
        if (same(color, stock_fill) || same(color, stock_text)) {
            put(mapped, text, color[3]);
            rgba = (uint32_t)mapped;
        } else if (dark_on_bar && color == Palette_White && view &&
                   (RV_FIELD(view, View_flags, uint32_t) & ViewFlags_Highlighted)) {
            put(mapped, dark_on_bar_text, color[3]);
            rgba = (uint32_t)mapped;
        }
    }
    return api->hook_next(next, context, rgba, view, 0, 0, 0);
}

uint32_t theme_fill(uint32_t surface, uint32_t rect, uint32_t rgba, uint32_t mode,
                    const void *next, uint32_t clip)
{
    uint8_t mapped[4];
    const uint8_t *color = (const uint8_t *)rgba;
    /* A coverage mask takes coverage, not colour: leave it alone. */
    if (active && color && surface && same(color, stock_fill) &&
        (RV_FIELD(surface, Surface_format, uint16_t) & ~BMapFormat_ByteSwapped) >
            BMapFormat_Mask8) {
        put(mapped, fill, color[3]);
        rgba = (uint32_t)mapped;
    }
    return api->hook_next(next, surface, rect, rgba, mode, clip, 0);
}
