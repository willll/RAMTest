/* Native self-check of the pattern engine with injected faults. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

enum { F_NONE, F_STUCK, F_ALIAS, F_COUPLE, F_LINE };
static int fault;
static uint32_t victim, aggressor;

static uint32_t map_addr(uint32_t a, uint32_t size)
{
    if (fault == F_ALIAS)
        return a & (size / 2 - 1); /* top address line dead: upper half mirrors lower */
    return fault == F_LINE ? a | 2 : a; /* address line A1 stuck high */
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
    const uint32_t size = 64 * 1024, gap = 96 * 1024; /* 1 MB cart in miniature: bank 1 at 128 KB, a hole between */
    mt_dev d;
    uint32_t c;

    d = run(F_NONE, size, 0);
    assert(d.errors == 0 && d.bad_cells == 0 && d.bad_bits == 0 && d.bad_lines == 0);
    assert(ticks == (d.steps - 1) * (MT_CELLS / TICK_CELLS)); /* the address line step is too short to tick */
    d = run(F_NONE, size, gap);
    assert(d.errors == 0 && d.bad_cells == 0 && d.bad_lines == 0);

    victim = 1235; /* odd byte: D3 */
    d = run(F_STUCK, size, gap);
    assert(d.bad_cells == 1 && d.bad[victim / d.cell_size]);
    assert(d.bad_bits == 0x0008 && d.first == victim && (d.first_exp ^ d.first_got) == 0x08 && d.bad_lines == 0);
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
    assert(d.bad_lines == 1u << 17); /* the bank select line: bank 1 starts at 128 KB */

    /* the broken 1 MB cart seen on a real Saturn: byte 0 read back what was written at byte 2 */
    d = run(F_LINE, size, gap);
    assert(d.bad_lines == 1u << 1 && d.first == 0 && d.first_exp == 0x00 && d.first_got == 0x02);

    puts("host_test: OK");
    return 0;
}
