/* SPDX-License-Identifier: GPL-3.0-only */

/* Apple's bitmaps are resources resident in RAM, and the views that draw
 * them, the progress bar's caches included, point at those bytes rather than
 * copying them: a bitmap recoloured in place draws in its new colours at the
 * next draw. Each piece is looked up by its resource id, its layout checked
 * against the length the bank reports, and its colours (the palette of a
 * paletted bitmap, the rows of a BGRA one) copied aside before the first
 * change; every apply recolours from that copy and restore writes it back.
 *
 * Only artwork RepriseOS's Dark Mode leaves alone is touched: Dark Mode swaps
 * its own bitmaps in place and checks their bytes against the stock checksum
 * before it switches on, so recolouring one of those (the scroll bar, say)
 * would keep Dark Mode from turning on. */

#include "art.h"
#include "ext.h"
#include "osos-2.0.5.h"
#include "rv_libc.h"

struct piece {
    uint32_t id;
    uint16_t format, width, height;
};

static const struct piece pieces[] = {
    {0x0dad0883, BMapFormat_Indexed8, 8,
     28}, /* NowPlaying_ProgressBar_Active_Fill: progress and volume */
    {0x0dad0885, BMapFormat_Indexed8, 13,
     28}, /* NowPlaying_ProgressBar_Scrub: the knob while scrubbing */
    {0x0dad08c1, BMapFormat_BGRA8888, 6, 34}, /* Genius_Slider_Endcap */
    {0x0dad08c2, BMapFormat_BGRA8888, 1, 34}, /* Genius_Slider_Fill */
    /* The blue thumb of the option bars, the sliding On/Off switches such as
     * the alarm's, in their white and black styles. The wells are grey and
     * the Now Playing style is white: those stay. */
    {0x0dad0184, BMapFormat_BGRA8888, 8, 29}, /* OptionBar_White_Thumb_LeftCap */
    {0x0dad0185, BMapFormat_BGRA8888, 1, 29}, /* OptionBar_White_Thumb_Center */
    {0x0dad0186, BMapFormat_BGRA8888, 8, 29}, /* OptionBar_White_Thumb_RightCap */
    {0x0dad018a, BMapFormat_BGRA8888, 6, 26}, /* OptionBar_Black_Thumb_LeftCap */
    {0x0dad018b, BMapFormat_BGRA8888, 1, 26}, /* OptionBar_Black_Thumb_Center */
    {0x0dad018c, BMapFormat_BGRA8888, 6, 26}, /* OptionBar_Black_Thumb_RightCap */
};

enum { PIECES = sizeof pieces / sizeof pieces[0] };

/* The BGRA quads of a piece in place, and their stock copy. */
static struct {
    uint8_t *quads, *stock;
    uint32_t count;
    uint8_t argb; /* rows of pixels: clear ones keep their bytes */
} held[PIECES];

static uint32_t le16(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8;
}

static uint32_t le32(const uint8_t *p)
{
    return le16(p) | le16(p + 2) << 16;
}

/* The quads of `piece` in the resident bank, or NULL when the resource is
 * missing or its bytes are not laid out as expected. A BMap's data length
 * word sits at BMap_payload_bytes or one word later, right before the data;
 * a paletted one's data starts with its colour count and BGRA palette. */
static uint8_t *locate(const struct piece *piece, uint32_t *count)
{
    void *bank = UI_GetResourceBank();
    uint32_t size = 0;
    uint8_t *p =
        bank ? ResourceBank_GetResource(bank, Resource_BMap, piece->id, &size) : NULL;
    if (!p || size < BMap_payload + 4)
        return NULL;
    uint32_t format = le16(p + BMap_format), stride = le16(p + BMap_stride);
    uint32_t depth = le16(p + BMap_depth);
    uint32_t top = le32(p + BMap_bounds), left = le32(p + BMap_bounds + 4);
    uint32_t height = le32(p + BMap_bounds + 8), width = le32(p + BMap_bounds + 12);
    if (format != piece->format || top || left || width != piece->width ||
        height != piece->height)
        return NULL;
    uint32_t start = le32(p + BMap_payload_bytes) == size - BMap_payload
                         ? BMap_payload
                         : BMap_payload + 4;
    if (size < start + 4 || le32(p + start - 4) != size - start)
        return NULL;
    if (format == BMapFormat_Indexed8) {
        uint32_t colors = le32(p + start);
        if (depth != 8 || stride < width || !colors || colors > 256 ||
            4 + colors * 4 + height * stride != size - start)
            return NULL;
        *count = colors;
        return p + start + 4;
    }
    if (depth != 32 || stride != width * 4 || height * stride != size - start)
        return NULL;
    *count = width * height;
    return p + start;
}

static int hold(unsigned i)
{
    if (held[i].quads)
        return 1;
    uint32_t count;
    uint8_t *quads = locate(&pieces[i], &count);
    uint8_t *stock = quads ? api->alloc(self, count * 4) : NULL;
    if (!stock)
        return 0;
    memcpy(stock, quads, count * 4);
    held[i].quads = quads;
    held[i].stock = stock;
    held[i].count = count;
    held[i].argb = pieces[i].format == BMapFormat_BGRA8888;
    return 1;
}

int art_apply(struct rgb accent)
{
    int all = 1;
    for (unsigned i = 0; i < PIECES; i++) {
        if (!hold(i)) {
            all = 0;
            continue;
        }
        const uint8_t *from = held[i].stock;
        uint8_t *to = held[i].quads;
        for (uint32_t q = 0; q < held[i].count; q++, from += 4, to += 4) {
            if (held[i].argb && !from[3])
                continue;
            struct rgb c = color_tint((struct rgb){from[2], from[1], from[0]}, accent);
            to[0] = c.b;
            to[1] = c.g;
            to[2] = c.r;
            to[3] = from[3];
        }
    }
    return all;
}

void art_restore(void)
{
    for (unsigned i = 0; i < PIECES; i++) {
        if (!held[i].quads)
            continue;
        memcpy(held[i].quads, held[i].stock, held[i].count * 4);
        api->free(self, held[i].stock);
        held[i].quads = held[i].stock = NULL;
    }
}
