# RAMTest

A memtest-style checker for the Sega Saturn **extended RAM cartridges**: the 1 MB cartridge (ID `0x5A`, sold with X-Men vs. Street Fighter and other Capcom games) and the 4 MB cartridge (ID `0x5C`, sold with The King of Fighters '97 and Marvel Super Heroes vs. Street Fighter, also found in some 4-in-1 Action Replay carts). It writes test patterns over every byte of the cartridge RAM, shows a map of good and bad zones, and says which data lines failed and where the first error is.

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

`host_test` runs the test patterns (`src/memtest.c`) against simulated memory with injected faults (a stuck bit in each bank, coupling between two cells, a dead address line), and checks that exactly the right cells and data lines are flagged and that the hole between the two banks of a 1 MB cartridge is never touched.

```sh
make -C tests
```

### Code layout

| File | Responsibility |
|---|---|
| `src/memtest.*` | Test patterns, the bad-cell map, failed data lines (plain C) |
| `src/cart.*` | Cartridge ID, RAM enable, bank layout |
| `src/ui/text.*` | Colours, pad, frame helpers |
| `src/main.cxx` | The screen: detection, test, result |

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

The first screen shows the cartridge found. Press **START** to run the test, and **START** again after it to repeat it (useful for faults that come and go as the cartridge warms up).

While the test runs, the top lines show the current pattern, progress and the error count. The map has 512 cells, and each cell covers 1/512 of the RAM:

| Cell | Meaning |
|---|---|
| `.` grey | Not finished yet |
| `o` green | Good |
| `X` red | At least one byte failed |

The line under the map gives the size of one cell: 2 KB for the 1 MB cartridge, 8 KB for the 4 MB one. The top half of the map is bank 0 (`0x22400000`), the bottom half bank 1 (`0x22600000`).

At the end you get **PASS** or **FAIL**. On a failure two more lines appear:

- `D15 ....X........... D0`: the data lines with at least one wrong bit. One or two lines failing everywhere points at a connector pin or a trace; one byte lane (D15-D8 or D7-D0) failing points at one chip.
- `1st error at 22412345: wrote 55 read 57`: the address of the first failed read, what was written and what was read back.

A whole bank of `X` usually means a dead chip or a bad address line; the whole map in `X` on a cartridge that should work, a dirty connector.

The 1 MB cartridge takes about 2 minutes and the 4 MB about 9 (measured in Mednafen; real hardware may differ).

## What is tested

Every pattern runs over the whole RAM, one byte at a time, so both byte lanes of the 16-bit bus are written separately. Most patterns are written in full first, then read back.

| Pattern | Catches |
|---|---|
| Address-in-address, then its inverse | Stuck or shorted address lines, aliasing (one bank mirrored onto the other, a chip answering at two addresses) |
| March C- with data backgrounds `00`, `55`, `33`, `0F` | Stuck bits, transition faults, coupling between cells and between bits of the same byte |
| Pseudo-random, then its inverse | Data-dependent faults the regular patterns miss |

The RAM is accessed through its cache-through address, so the SH-2 cache never hides a fault.

### Detection and set-up

The tester reads the cartridge ID byte at `0x24FFFFFF`: `0x5A` is 1 MB (two 512 KB banks at `0x22400000` and `0x22600000`), `0x5C` is 4 MB (two 2 MB banks, contiguous from `0x22400000`). Any other ID is reported as no RAM cartridge, with the ID read. Before testing it enables the cartridge RAM the way SEGA documents it: `1` to `0x257EFFFE`, then A-bus refresh (`AREF = 0x13`) and timing (`ASR0 = 0x23301FF0`).

## Limitations

- Only the official 1 MB and 4 MB IDs are recognised; other RAM carts are not tested.
- Each run makes one pass; press START to run it again.
- Bad cells are known per map cell; only the first failing address is shown.
