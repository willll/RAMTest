/**
 * @file main.cxx
 * @brief Detect the RAM cartridge, then test it as often as the user asks.
 */
#include <srl.hpp>
#include "bench.hpp"
#include "cart.hpp"
#include "ui/text.hpp"
extern "C" {
#include "memtest.h"
}

using namespace Ui;

static const uint8_t MapX = 6, MapY = 6;
static uint32_t drawnBadCells;
static mt_dev test;

static void drawMap(const mt_dev *d, bool done)
{
    for (uint32_t c = 0; c < MT_CELLS; c++)
    {
        bool bad = d->bad[c];
        setColor(bad ? Red : done ? Green : Grey);
        SRL::Debug::Print(MapX + c % 32, MapY + c / 32, bad ? "X" : done ? "o" : ".");
    }
    setColor(White);
    drawnBadCells = d->bad_cells;
}

static void tick(mt_dev *d)
{
    // SRL's Print has no field widths or %%, so format with snprintf
    char line[45];
    snprintf(line, sizeof line, "%s step %2d/%d  %3d%%", d->name, d->step, d->steps, (int)((uint64_t)d->pos * 100 / d->size));
    SRL::Debug::Print(1, 3, line);
    SRL::Debug::Print(1, 4, "Errors: %u  bad cells: %u   ", d->errors, d->bad_cells);
    if (d->bad_cells != drawnBadCells)
        drawMap(d, false);
    waitFrame();
}

static void runTest(const Cart &cart)
{
    char line[45];
    clearBody();
    mt_init(&test, cart.base, cart.size, cart.gap, tick);
    snprintf(line, sizeof line, "%u KB (ID %02X)  one cell = %u bytes", (unsigned)(cart.size / 1024), cart.id, (unsigned)test.cell_size);
    SRL::Debug::Print(1, 23, line);
    drawMap(&test, false);
    mt_run(&test);
    tick(&test);
    drawMap(&test, true);

    bool pass = test.errors == 0 && test.bad_lines == 0;
    setColor(pass ? Green : Red);
    SRL::Debug::Print(1, 3, pass ? "PASS                              " : "FAIL                              ");
    if (!pass)
    {
        // Data lines D15..D0, '.' good, 'X' failed: points at a chip, a trace or a connector pin
        char bits[17];
        for (int b = 0; b < 16; b++)
            bits[b] = test.bad_bits & (0x8000 >> b) ? 'X' : '.';
        bits[16] = 0;
        SRL::Debug::Print(1, 24, "D15 %s D0", bits);
        snprintf(line, sizeof line, "1st error at %08X: wrote %02X read %02X", (unsigned)(CartBank0 + test.first), test.first_exp, test.first_got);
        SRL::Debug::Print(1, 25, line);
        if (test.bad_lines)
        {
            // An address fault makes every data line look bad: this line names the real culprit
            int n = snprintf(line, sizeof line, "Address lines bad:");
            for (int a = 0; a < 32 && n < (int)sizeof line - 4; a++)
                if (test.bad_lines & (1u << a))
                    n += snprintf(line + n, sizeof line - n, " A%d", a);
            SRL::Debug::Print(1, 26, line);
        }
    }
    setColor(White);
}

/// Initialise SRL, detect the cartridge, then run the test on START and the benchmark on A.
/// @return Never returns.
int main()
{
    SRL::Core::Initialize(SRL::Types::HighColor::Colors::Black, SRL::TV::Resolutions::Normal352x240); // 44 text columns
    initColors();
    SRL::Debug::Print(1, 1, "Saturn RAM cartridge tester");
    Cart cart = detectCart();
    char line[45];
    if (!cart.size)
    {
        snprintf(line, sizeof line, "No extended RAM cartridge (ID %02X)", cart.id);
        setColor(Red);
        SRL::Debug::Print(1, 3, line);
        setColor(White);
        SRL::Debug::Print(1, 5, "Insert a 1 MB or 4 MB cartridge");
        SRL::Debug::Print(1, 6, "with the console off, then power on.");
        while (true)
            waitFrame();
    }
    snprintf(line, sizeof line, "%u MB RAM cartridge (ID %02X)", cart.size >> 20, cart.id);
    SRL::Debug::Print(1, 3, line);
    setColor(Yellow);
    SRL::Debug::Print(1, 5, "START = memory test   A = benchmark");
    SRL::Debug::Print(1, 6, "(both erase the cartridge RAM)");
    setColor(White);
    while (true)
    {
        waitFrame();
        if (pressed(Button::START))
            runTest(cart);
        else if (pressed(Button::A))
            runBenchmark(cart);
        else
            continue;
        setColor(Yellow);
        SRL::Debug::Print(1, 27, "START = memory test   A = benchmark");
        setColor(White);
    }
}
