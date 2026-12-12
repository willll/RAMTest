/* Native self-check of the pattern engine with injected faults. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

enum { F_NONE, F_STUCK, F_ALIAS, F_COUPLE };
static int fault;
static uint32_t victim, aggressor;

static uint32_t map_addr(uint32_t a, uint32_t size)
{
    return fault == F_ALIAS ? a & (size / 2 - 1) : a; /* top address line dead: upper half mirrors lower */
}

#define MT_RD(d, i) (MT_AT(d, map_addr((i), (d)->size)) | ((fault == F_STUCK && (i) == victim) ? 0x08 : 0))
#define MT_WR(d, i, v) do { \
        MT_AT(d, map_addr((i), (d)->size)) = (v); \
        if (fault == F_COUPLE && (i) == aggressor) MT_AT(d, victim) ^= 0x01; \
    } while (0)

#include "../src/memtest.c"

static int ticks;
static void tick(mt_dev *d) { (void)d; ticks++; }

static mt_dev run(int f, uint32_t size, uint32_t gap)
{
    mt_dev d;
    uint8_t *mem = malloc(size + gap);
    uint32_t k;
    fault = f;
    memset(mem, 0xA5, size + gap);
    ticks = 0;
    mt_init(&d, mem, size, gap, tick);
    mt_run(&d);
    assert(d.step == d.steps);
    for (k = 0; k < gap; k++) /* the hole between the banks is never touched */
        assert(mem[size / 2 + k] == 0xA5);
    free(mem);
    return d;
}

int main(void)
{
    const uint32_t size = 64 * 1024, gap = 192 * 1024; /* 1 MB cart in miniature: two banks, a hole between */
    mt_dev d;
    uint32_t c;

    d = run(F_NONE, size, 0);
    assert(d.errors == 0 && d.bad_cells == 0 && d.bad_bits == 0);
    assert(ticks == d.steps * (MT_CELLS / TICK_CELLS));
    d = run(F_NONE, size, gap);
    assert(d.errors == 0 && d.bad_cells == 0);

    victim = 1235; /* odd byte: D3 */
    d = run(F_STUCK, size, gap);
    assert(d.bad_cells == 1 && d.bad[victim / d.cell_size]);
    assert(d.bad_bits == 0x0008 && d.first == victim && (d.first_exp ^ d.first_got) == 0x08);
    victim = size / 2 + 100; /* even byte in the second bank: D11 */
    d = run(F_STUCK, size, gap);
    assert(d.bad_cells == 1 && d.bad[victim / d.cell_size] && d.bad_bits == 0x0800);
    assert(d.first == victim + gap); /* address offset, past the hole between the banks */

    victim = 40000;
    aggressor = 300; /* different cell than victim */
    d = run(F_COUPLE, size, 0);
    assert(d.bad_cells == 1 && d.bad[victim / d.cell_size]);

    d = run(F_ALIAS, size, gap);
    for (c = 0; c < MT_CELLS; c++)
        assert(d.bad[c]);

    puts("host_test: OK");
    return 0;
}
