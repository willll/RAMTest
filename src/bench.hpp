#pragma once
/**
 * @file bench.hpp
 * @brief Throughput pages: copy speed between work RAM and the cartridge, by block size and access width.
 */
#include "cart.hpp"

/**
 * @brief Measure and show read and write throughput of the cartridge RAM. Overwrites the start of bank 0.
 *
 * Each figure copies 512 KB in blocks of every power of two from 16 B to 512 KB between high work RAM and the
 * cartridge, with CPU loops of 8-, 16- and 32-bit accesses and with SCU DMA level 0. A table shows 7 of the
 * sizes; C opens the curves of all 16, B returns.
 * @param cart The detected RAM cartridge.
 */
void runBenchmark(const Cart &cart);
