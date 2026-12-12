/**
 * @file cart.cxx
 * @brief Detection and set-up of the extended RAM cartridge.
 */
#include "cart.hpp"

Cart detectCart()
{
    Cart cart = {*(volatile uint8_t *)0x24FFFFFF, 0, (volatile uint8_t *)CartBank0, 0};
    if (cart.id != 0x5A && cart.id != 0x5C)
        return cart;

    // Set-up from SEGA's extended RAM cartridge notes, as libyaul's dram-cart does it:
    *(volatile uint16_t *)0x257EFFFE = 1;          // enable the cartridge RAM
    *(volatile uint32_t *)0x25FE00B8 = 0x00000013; // SCU AREF: A-bus refresh on
    *(volatile uint32_t *)0x25FE00B0 = 0x23301FF0; // SCU ASR0: A-bus CS0/CS1 timing

    const uint32_t bank = cart.id == 0x5A ? 512 * 1024 : 2 * 1024 * 1024;
    cart.size = 2 * bank;
    cart.gap = 2 * 1024 * 1024 - bank; // bank 1 always starts at 0x22600000
    return cart;
}
