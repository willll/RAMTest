/**
 * @file memtest.h
 * @brief Memory test patterns and the bad-cell map (plain C, no Saturn dependency).
 *
 * The device is split into #MT_CELLS cells of equal size; a cell is bad when any of its bytes fails.
 * Every test is destructive: it overwrites the whole device.
 */
#ifndef MEMTEST_H
#define MEMTEST_H

#include <stdint.h>

/** @brief Number of map cells: always 32 x 16. */
#define MT_CELLS 512

/** @brief A device under test, its results and its progress. */
typedef struct mt_dev
{
    volatile uint8_t *base; /**< First byte. */
    uint32_t size;          /**< Bytes, a multiple of #MT_CELLS times a power of two. */
    uint32_t half;          /**< size / 2. */
    uint32_t gap;           /**< Bytes skipped between the two halves (0: contiguous). */
    uint32_t cell_size;     /**< Bytes per map cell: size / #MT_CELLS. */
    uint32_t errors;        /**< Failed reads. */
    uint32_t bad_cells;     /**< Number of cells set in bad. */
    uint8_t bad[MT_CELLS];  /**< Non-zero for each cell where a byte failed. */
    uint16_t bad_bits;      /**< Failed data lines, D15..D0: even bytes are D15-D8, odd bytes D7-D0. */
    uint32_t first;         /**< Offset from base of the first failed read, bank gap included (valid when errors > 0). */
    uint8_t first_exp;      /**< Value expected at the first failed read. */
    uint8_t first_got;      /**< Value read there. */
    uint32_t bad_lines;     /**< Address lines found stuck or shorted: bit n = address bit n of the offset from base. */

    const char *name;       /**< Progress: name of the running pattern. */
    int step;               /**< Progress: steps done. */
    int steps;              /**< Progress: total steps of the test. */
    uint32_t pos;           /**< Progress: bytes done in the running step. */
    void (*tick)(struct mt_dev *d); /**< Progress callback, called regularly; may be NULL. */
} mt_dev;

/**
 * @brief Prepare a test: clear the results and compute the cell size.
 * @param d    Test state to initialise.
 * @param base First byte of the device.
 * @param size Number of bytes.
 * @param gap  Bytes between the end of the first half and the start of the second (0 if contiguous).
 * @param tick Progress callback, or NULL.
 */
void mt_init(mt_dev *d, volatile uint8_t *base, uint32_t size, uint32_t gap, void (*tick)(mt_dev *));

/**
 * @brief Test a RAM device: address lines, address-in-address, March C- with 4 data backgrounds, pseudo-random.
 *
 * Destructive, with many writes per byte.
 * @param d Test prepared with mt_init().
 */
void mt_run(mt_dev *d);

#endif
