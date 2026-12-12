/**
 * @file memtest.c
 * @brief Memory test patterns: address-in-address, March C-, pseudo-random.
 */
#include "memtest.h"

/** @brief Byte i of the device: the second half starts gap bytes after the first one ends. */
#define MT_AT(d, i) ((d)->base[(i) + ((i) >= (d)->half ? (d)->gap : 0)])

/* Host tests override these to inject faults. */
#ifndef MT_RD
/** @brief Read byte i of the device. */
#define MT_RD(d, i) MT_AT(d, i)
/** @brief Write byte i of the device. */
#define MT_WR(d, i, v) (MT_AT(d, i) = (v))
#endif

/** @brief Cells between two progress callbacks. */
#define TICK_CELLS 64

enum { SRC_BG, SRC_ADDR, SRC_RAND };

void mt_init(mt_dev *d, volatile uint8_t *base, uint32_t size, uint32_t gap, void (*tick)(mt_dev *))
{
    uint32_t i;
    d->base = base;
    d->size = size;
    d->half = size / 2;
    d->gap = gap;
    d->cell_size = size / MT_CELLS;
    d->errors = 0;
    d->bad_cells = 0;
    d->bad_bits = 0;
    d->first = 0;
    d->first_exp = d->first_got = 0;
    for (i = 0; i < MT_CELLS; i++)
        d->bad[i] = 0;
    d->name = "";
    d->step = 0;
    d->steps = 0;
    d->pos = 0;
    d->tick = tick;
}

/** Value "0" of a data source at byte i; value "1" is its inverse. */
static uint8_t gen(int src, uint8_t bg, uint32_t i)
{
    uint32_t h;
    switch (src)
    {
    case SRC_ADDR:
        /* every address bit toggles a distinct data bit: catches stuck/shorted address lines and aliasing */
        return (uint8_t)(i ^ (i >> 8) ^ (i >> 16));
    case SRC_RAND:
        h = i * 2654435761u;
        h ^= h >> 15;
        h *= 0x2c1b3c6du;
        h ^= h >> 12;
        return (uint8_t)h;
    default:
        return bg;
    }
}

static void mark_bad(mt_dev *d, uint32_t i, uint8_t exp, uint8_t got)
{
    uint32_t c = i / d->cell_size;
    if (d->errors++ == 0)
    {
        d->first = (uint32_t)(&MT_AT(d, i) - d->base); /* the bank gap included */
        d->first_exp = exp;
        d->first_got = got;
    }
    /* 16-bit bus, big-endian: even bytes travel on D15-D8 */
    d->bad_bits |= (uint16_t)((uint8_t)(exp ^ got) << (i & 1 ? 0 : 8));
    if (!d->bad[c])
    {
        d->bad[c] = 1;
        d->bad_cells++;
    }
}

/** One march element: walk the device up or down, applying ops ("w0", "r0w1", ...) to each byte. */
static void sweep(mt_dev *d, int down, int src, uint8_t bg, const char *ops)
{
    uint32_t n, i, tick_mask = d->cell_size * TICK_CELLS - 1;
    int k, nops = 0;
    uint8_t write[2], inv[2]; /* ops decoded once, not per byte: at most 2 ("r0w1") */

    for (; ops[0]; ops += 2, nops++)
    {
        write[nops] = ops[0] == 'w';
        inv[nops] = ops[1] == '1' ? 0xFF : 0x00;
    }
    d->step++;
    for (n = 0; n < d->size; n++)
    {
        uint8_t v0;
        i = down ? d->size - 1 - n : n;
        if ((n & tick_mask) == 0 && d->tick)
        {
            d->pos = n;
            d->tick(d);
        }
        v0 = gen(src, bg, i);
        for (k = 0; k < nops; k++)
        {
            uint8_t v = v0 ^ inv[k];
            if (write[k])
                MT_WR(d, i, v);
            else
            {
                uint8_t got = MT_RD(d, i);
                if (got != v)
                    mark_bad(d, i, v, got);
            }
        }
    }
}

/** write all, verify + write inverse, verify inverse */
static void fill_verify(mt_dev *d, const char *name, int src)
{
    d->name = name;
    sweep(d, 0, src, 0, "w0");
    sweep(d, 0, src, 0, "r0w1");
    sweep(d, 0, src, 0, "r1");
}

/** March C-: stuck-at, transition and coupling faults */
static void march_c(mt_dev *d, const char *name, uint8_t bg)
{
    d->name = name;
    sweep(d, 0, SRC_BG, bg, "w0");
    sweep(d, 0, SRC_BG, bg, "r0w1");
    sweep(d, 0, SRC_BG, bg, "r1w0");
    sweep(d, 1, SRC_BG, bg, "r0w1");
    sweep(d, 1, SRC_BG, bg, "r1w0");
    sweep(d, 0, SRC_BG, bg, "r0");
}

void mt_run(mt_dev *d)
{
    d->step = 0;
    d->steps = 3 + 4 * 6 + 3;
    fill_verify(d, "Address  ", SRC_ADDR);
    /* backgrounds and their inverses exercise every bit against its neighbours in the byte */
    march_c(d, "March 00 ", 0x00);
    march_c(d, "March 55 ", 0x55);
    march_c(d, "March 33 ", 0x33);
    march_c(d, "March 0F ", 0x0F);
    fill_verify(d, "Random   ", SRC_RAND);
}
