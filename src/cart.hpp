#pragma once
/**
 * @file cart.hpp
 * @brief Detection and set-up of the extended RAM cartridge.
 */
#include <stdint.h>

/** @brief The cartridge in the slot. */
struct Cart
{
    uint8_t id;             ///< Cartridge ID byte (0xFF: slot empty).
    uint32_t size;          ///< RAM bytes, 0 if the cartridge is not an extended RAM cartridge.
    volatile uint8_t *base; ///< Cache-through address of the first RAM byte (bank 0).
    uint32_t gap;           ///< Bytes between the end of bank 0 and the start of bank 1.
};

/** @brief Cache-through address of RAM bank 0; bank 1 starts 2 MB later. */
static const uint32_t CartBank0 = 0x22400000;

/**
 * @brief Read the cartridge ID and, for a RAM cartridge, enable its RAM.
 *
 * ID 0x5A is the 1 MB cartridge (two 512 KB banks at 0x22400000 and 0x22600000), 0x5C the 4 MB one
 * (two 2 MB banks, contiguous from 0x22400000).
 * @return The cartridge; size is 0 for any other ID.
 */
Cart detectCart();
