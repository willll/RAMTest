# RAMTest

<img src="images/seal_of_quality_derp.png" alt="Seal of Quality, Certified-ish, Grade D-" width="200">

A memtest-style checker for the Sega Saturn **extended RAM cartridges**: the 1 MB cartridge (ID `0x5A`) and the 4 MB cartridge (ID `0x5C`, which launched with X-Men vs. Street Fighter). It writes test patterns over every byte of the cartridge RAM, shows a map of good and bad zones, and says which data lines failed and where the first error is. A benchmark page measures how fast data moves between work RAM and the cartridge.

It is based on [BUPTester](https://github.com/willll/BUPTester), the backup memory tester: same test engine, same map, same build.

> The test overwrites the whole cartridge RAM. That is harmless: the RAM loses its content at power-off anyway.

![A finished test of a 1 MB cartridge](images/check.png)

*Screenshot taken in Mednafen.*

## Building

You need:

- [SaturnRingLib (SRL)](https://github.com/ReyeMe/SaturnRingLib), cloned with `--recurse-submodules`, plus its Linux dependencies (`make`, `xorriso`, ...).
- An SH2 GCC toolchain that includes the C++ standard library headers (`sh2eb-elf-gcc` or `sh-elf-gcc` on your `PATH`). SRL needs C++23, and a toolchain without libstdc++ fails with `fatal error: concepts: No such file or directory`.

Then build:

```sh
make SRL_INSTALL_ROOT=/path/to/SaturnRingLib
```

`SRL_INSTALL_ROOT` defaults to the path set in `makefile`. Change it there or pass it on the command line.

The build writes these files to `BuildDrop/`:

| File | Use |
|---|---|
| `RAMTEST.cue` + `RAMTEST.bin` | Burning a CD-R, optical drive emulators (Satiator, Rhea, Fenrir) |
| `RAMTEST.iso` | Emulators |

### Checking the logic on a PC

`host_test` runs the test patterns (`src/memtest.c`) against simulated memory with injected faults (a stuck bit in each bank, coupling between two cells, a dead bank select line, address line A1 stuck high), and checks that exactly the right cells, data lines and address lines are flagged and that the hole between the two banks of a 1 MB cartridge is never touched.

```sh
make -C tests
```

### Code layout

| File | Responsibility |
|---|---|
| `src/memtest.*` | Test patterns, the bad-cell map, failed data lines (plain C) |
| `src/cart.*` | Cartridge ID, RAM enable, bank layout |
| `src/ui/text.*` | Colours, pad, frame helpers |
| `src/bench.*` | Benchmark: CPU and SCU DMA copies, timing, verification, table and curves pages |
| `src/main.cxx` | Main screen: detection, memory test, result |

Run `doxygen` in the project folder to generate the HTML documentation in `docs/html/`.

## Running

### Mednafen

```sh
mednafen -ss.cart extram4 BuildDrop/RAMTEST.cue   # 4 MB cartridge
mednafen -ss.cart extram1 BuildDrop/RAMTEST.cue   # 1 MB cartridge
```

Mednafen stores settings passed on the command line in `mednafen.cfg`. To keep your usual `ss.cart` setting, point `MEDNAFEN_HOME` at a separate directory.

### Real hardware

Burn `RAMTEST.cue`/`.bin` to a CD-R, or copy them to an optical drive emulator. **Insert the cartridge before powering on**: it is detected at boot, and the Saturn's cartridge slot is not safe to use while the console is on.

## Usage

The first screen shows the cartridge found. Press **START** to run the memory test, or **A** for the benchmark. Both stay available afterwards, so you can repeat the test (useful for faults that come and go as the cartridge warms up).

### Memory test

While the test runs, the top lines show the current pattern, progress and the error count. The map has 512 cells, and each cell covers 1/512 of the RAM:

| Cell | Meaning |
|---|---|
| `.` grey | Not finished yet |
| `o` green | Good |
| `X` red | At least one byte failed |

The line under the map gives the size of one cell: 2 KB for the 1 MB cartridge, 8 KB for the 4 MB one. The top half of the map is bank 0 (`0x22400000`), the bottom half bank 1 (`0x22600000`).

At the end you get **PASS** or **FAIL**. On a failure more lines appear:

- `D15 ....X........... D0`: the data lines with at least one wrong bit. One or two lines failing all over the map hint at a connector pin or a trace; a whole byte lane (D15-D8 or D7-D0) failing hints at what drives that lane.
- `1st error at 22412345: wrote 55 read 57`: the address of the first failed read, what was written and what was read back.
- `Address lines bad: A1`: only when an address line is stuck or shorted to another one. The bit numbers are byte address bits from the start of the cartridge RAM; bit 1 is the lowest address line of the 16-bit bus, and on the 1 MB cartridge A21 selects bank 1. An address fault sends reads to the wrong cells, so most data comes back wrong and the data line row above shows nearly every line: trust this line instead.

Where the `X` cells are helps too: errors confined to one bank point at that bank's memory, errors everywhere at something shared, such as the connector.

> **Tip: clean the contacts first.** If every cell fails, and the error lines show nearly all data lines or an address line, the cartridge is often fine and its edge connector is just dirty. Power off, clean the cartridge contacts (isopropyl alcohol on a cotton swab, let it dry), reinsert the cartridge and run the test again. A 1 MB cartridge that failed this way on a real Saturn (every cell bad, `1st error at 22400000: wrote 00 read 02`) passed after cleaning.

The 1 MB cartridge takes under 2 minutes in Mednafen, and the 4 MB one about 4 times as long (about 6½ minutes, estimated from the 1 MB run). Real hardware may differ.

### Benchmark (A)

![Benchmark of a 1 MB cartridge in Mednafen](images/bench.png)

The benchmark copies data between high work RAM and the start of cartridge bank 0, and shows the throughput in MB/s (1 MB = 1048576 bytes):

- **Read**: cartridge to work RAM. **Write**: work RAM to cartridge.
- **Block sizes**: every power of two from 16 B to 512 KB, 16 sizes. Each figure copies 512 KB (all of bank 0 on a 1 MB cartridge) in blocks of that size, one block for 512 KB, so small blocks show the cost of starting each copy.
- **Rows**: the table shows 7 of the sizes: 16 B, 256 B, 4 KB, 64 KB, 128 KB, 256 KB and 512 KB. The curves show all 16.
- **Columns**: CPU loops with 8-, 16- and 32-bit accesses, and SCU DMA level 0 (one transfer per block, read and write address steps of 4 bytes). The cartridge bus is 16 bits wide, so a 32-bit access is split into two.

Every figure is checked: after a write, every block on the cartridge must match the work RAM data; after a read, the last block in work RAM must match the cartridge. Each copy uses new data, so a copy that does nothing can't pass. A failed check, or a DMA that never finishes, shows `err` in red.

When the measurements are done, **C** opens the curves: throughput against block size (logarithmic scale), one curve per access method, read above and write below, with the y axis scaled to the fastest result. **B** goes back to the table, and **B** again to the main screen. A failed figure breaks its curve.

![Benchmark curves of a 4 MB cartridge in Mednafen](images/curves.png)

Times come from the SH-2 free-running timer (SRL's `Timer::Capture`), with interrupts left on, so figures vary by a few percent between runs. The screenshots show Mednafen's timings; real hardware will differ, which is the point of measuring it. The benchmark takes about a minute (in Mednafen) and overwrites the first 512 KB of the cartridge RAM.

## What is tested

After a quick address line check, every pattern runs over the whole RAM, one byte at a time, so both byte lanes of the 16-bit bus are written separately. Most patterns are written in full first, then read back.

| Pattern | Catches |
|---|---|
| Address lines (walking ones: a write at 0 and at each power of two, looking for one landing on another) | An address line stuck high, stuck low, or shorted to another, named on the result screen |
| Address-in-address, then its inverse | Stuck or shorted address lines, aliasing (one bank mirrored onto the other, a chip answering at two addresses) |
| March C- with data backgrounds `00`, `55`, `33`, `0F` | Stuck bits, transition faults, coupling between cells and between bits of the same byte |
| Pseudo-random, then its inverse | Data-dependent faults the regular patterns miss |

The RAM is accessed through its cache-through address, so the SH-2 cache never hides a fault.

### Detection and set-up

The tester reads the cartridge ID byte at `0x24FFFFFF`: `0x5A` is 1 MB (two 512 KB banks at `0x22400000` and `0x22600000`), `0x5C` is 4 MB (two 2 MB banks, contiguous from `0x22400000`). Any other ID is reported as no RAM cartridge, with the ID read. At boot it enables the cartridge RAM the way libyaul's dram-cart driver does: `1` to `0x257EFFFE`, then A-bus refresh (`AREF = 0x13`) and timing (`ASR0 = 0x23301FF0`).

## Limitations

- The memory test has passed on a real Saturn with two 1 MB cartridges (one only after cleaning its contacts). The 4 MB cartridge and the benchmark have only run in Mednafen.
- Only the official 1 MB and 4 MB IDs are recognised; other RAM carts are not tested.
- Each run makes one pass; press START to run it again.
- The benchmark uses bank 0 only, and SCU DMA level 0 only.
- Bad cells are known per map cell; only the first failing address is shown.
