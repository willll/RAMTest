/**
 * @file bench.cxx
 * @brief Throughput pages: copy speed between work RAM and the cartridge, by block size and access width,
 *        as a table and as curves.
 */
#include <srl.hpp>
#include <string.h>
#include "bench.hpp"
#include "ui/text.hpp"

using namespace Ui;

static const uint32_t Total = 512 * 1024; ///< Bytes copied for each figure, and the largest block: bank 0 of the 1 MB cartridge.
static const int Sizes = 16;              ///< Block sizes measured: 16 B << i, every power of two up to Total.
static const int TableSizes[] = {0, 4, 8, 12, 13, 14, 15}; ///< The sizes the table shows (16 rows would not fit).
static const int TableLines = sizeof TableSizes / sizeof TableSizes[0];
static const uint8_t TableRows = TableLines + 3; ///< Title, header, one line per size, a blank line.
static const uint8_t HintRow = 3 + 2 * TableRows + 1;
static const uint32_t NotYet = 0xFFFFFFFF; ///< Result not measured yet.
static uint32_t buffer[Total / 4]; ///< Work RAM side, in high work RAM: SCU DMA cannot reach low work RAM.

/// One way to copy a block; false if it failed.
using Copy = bool (*)(const volatile void *from, volatile void *to, uint32_t bytes);

/// CPU copy with T-sized accesses on both sides (volatile keeps GCC from turning it into memcpy).
template <typename T>
static bool cpuCopy(const volatile void *from, volatile void *to, uint32_t bytes)
{
    const volatile T *s = (const volatile T *)from;
    volatile T *d = (volatile T *)to;
    for (uint32_t n = bytes / sizeof(T); n; n--)
        *d++ = *s++;
    return true;
}

/// SCU DMA level 0 registers, as 32-bit word indexes from 0x25FE0000.
static volatile uint32_t *const Scu = (volatile uint32_t *)0x25FE0000;
enum { D0R = 0, D0W = 1, D0C = 2, D0AD = 3, D0EN = 4, D0MD = 5, DSTA = 0x7C / 4 };
static const uint32_t DmaPolls = 2000000; ///< Status reads before a transfer counts as hung.

/// SCU DMA level 0, started by register write, polled until done.
static bool dmaCopy(const volatile void *from, volatile void *to, uint32_t bytes)
{
    Scu[D0EN] = 0;
    Scu[D0R] = (uint32_t)from & 0x07FFFFFF; // the SCU takes physical addresses: drop the cache-through bits
    Scu[D0W] = (uint32_t)to & 0x07FFFFFF;
    Scu[D0C] = bytes;
    Scu[D0AD] = 0x102; // read +4, write +4: the A-bus and work RAM need +4 (+2 shifts the data by a word)
    Scu[D0MD] = 7;     // start factor: the D0EN write
    Scu[D0EN] = 0x101; // enable and start
    for (uint32_t t = 0; t < DmaPolls; t++)
        if (!(Scu[DSTA] & 0x10)) // level 0 idle
            return true;
    Scu[D0EN] = 0;
    return false;
}

static const int Methods = 4;
static const Copy Copies[Methods] = {cpuCopy<uint8_t>, cpuCopy<uint16_t>, cpuCopy<uint32_t>, dmaCopy};
static const char *const MethodNames[Methods] = {"8-bit", "16-bit", "32-bit", "DMA"};
static const uint8_t MethodColors[Methods] = {Red, Yellow, Green, White}; ///< Curve and legend colours.

/// MB/s x 100 for [read, write][size][method]; 0 = failed.
static uint32_t results[2][Sizes][Methods];

/// Ticks of SRL's timer as one number.
static uint64_t ticks(const SRL::Tickstamp &t)
{
    return ((uint64_t)t.High << 16) | (t.Low >> 16);
}

/// MB/s x 100 for Total bytes copied in blocks, or 0 if a copy failed.
static uint32_t measure(Copy copy, volatile uint8_t *cart, uint32_t block, bool write)
{
    volatile uint8_t *ram = (volatile uint8_t *)buffer;
    SRL::Tickstamp start = SRL::Timer::Capture();
    for (uint32_t off = 0; off < Total; off += block)
        if (!(write ? copy(ram, cart + off, block) : copy(cart + off, ram, block)))
            return 0;
    uint64_t t = ticks(SRL::Timer::Capture() - start);
    uint64_t perSecond = ticks(SRL::Tickstamp::FromSeconds<1.0f>());
    return t ? (uint32_t)((uint64_t)Total * perSecond * 100 / t / (1024 * 1024)) : 0;
}

/// Fill the work RAM side with a pattern that differs for every seed.
static void fill(uint32_t seed)
{
    for (uint32_t i = 0; i < sizeof buffer / 4; i++)
        buffer[i] = i * 0x9E3779B1u + seed;
}

/// Whether both sides hold the same data: every block after a write, the last one after a read.
static bool verify(const volatile uint8_t *cart, uint32_t block, bool write)
{
    // 32-bit reads: a quarter of the bus accesses of a byte compare. Cache-through: DMA bypasses the cache.
    const volatile uint32_t *ram = (const volatile uint32_t *)((uint32_t)buffer | 0x20000000);
    for (uint32_t off = write ? 0 : Total - block; off < Total; off += block)
        for (uint32_t i = 0; i < block / 4; i++)
            if (((const volatile uint32_t *)(cart + off))[i] != ram[i])
                return false;
    return true;
}

/// "16 B", "4 KB"...
static void sizeName(char *out, size_t n, int size)
{
    uint32_t bytes = 16u << size;
    if (bytes < 1024)
        snprintf(out, n, "%u B", (unsigned)bytes);
    else
        snprintf(out, n, "%u KB", (unsigned)(bytes / 1024));
}

/// The table: frames, then every result measured so far.
static void drawTable()
{
    char line[45];
    clearBody();
    for (int dir = 0; dir < 2; dir++)
    {
        uint8_t y = 3 + dir * TableRows;
        setColor(Yellow);
        SRL::Debug::Print(1, y, dir ? "Write: work RAM -> cartridge, MB/s" : "Read: cartridge -> work RAM, MB/s");
        setColor(Grey);
        snprintf(line, sizeof line, "%-8s%8s%8s%8s%8s", "Block", MethodNames[0], MethodNames[1], MethodNames[2], MethodNames[3]);
        SRL::Debug::Print(1, y + 1, line);
        setColor(White);
        for (int t = 0; t < TableLines; t++)
        {
            sizeName(line, sizeof line, TableSizes[t]);
            SRL::Debug::Print(1, y + 2 + t, line);
            for (int m = 0; m < Methods; m++)
            {
                uint32_t v = results[dir][TableSizes[t]][m];
                if (v == NotYet)
                    continue;
                if (v)
                    snprintf(line, sizeof line, "%5u.%02u", (unsigned)(v / 100), (unsigned)(v % 100));
                else
                {
                    setColor(Red);
                    snprintf(line, sizeof line, "%8s", "err");
                }
                SRL::Debug::Print(9 + m * 8, y + 2 + t, line);
                setColor(White);
            }
        }
    }
    setColor(Grey);
    SRL::Debug::Print(1, 3 + 2 * TableRows, "512 KB per figure, 1 MB = 1048576 bytes");
    setColor(White);
}

/// Pixel position of text column / row: VDP1 coordinates have their origin at the screen centre.
static int16_t px(int col) { return (int16_t)(col * 8 - (int)SRL::TV::Width / 2); }
static int16_t py(int row) { return (int16_t)(row * 8 - (int)SRL::TV::Height / 2); }

static void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
    using SRL::Math::Types::Fxp;
    using SRL::Math::Types::Vector2D;
    SRL::Scene2D::DrawLine(Vector2D(Fxp(x0), Fxp(y0)), Vector2D(Fxp(x1), Fxp(y1)), rgb(color), Fxp(500));
}

static const int PlotCol = 6;  ///< Text column of the y axis.
static const int16_t StepX = 18; ///< Pixels between two block sizes: 15 steps span columns 6 to 39.
static const int TickSizes[] = {0, 4, 8, 12, 15}; ///< Sizes labelled on the x axis.
static const char *const TickNames[] = {"16", "256", "4K", "64K", "512K"};

/// Text and axes of the curves page, which stay on screen; returns the y scale in MB/s.
static uint32_t drawCurveFrames()
{
    char text[12];
    uint32_t top = 1; // y axis top, whole MB/s above the fastest result
    for (int dir = 0; dir < 2; dir++)
        for (int s = 0; s < Sizes; s++)
            for (int m = 0; m < Methods; m++)
                if (results[dir][s][m] / 100 + 1 > top)
                    top = results[dir][s][m] / 100 + 1;

    clearBody();
    for (int dir = 0; dir < 2; dir++)
    {
        int row = 3 + dir * 12; // title row; plot rows row+1 .. row+8, x labels row+10
        setColor(Yellow);
        SRL::Debug::Print(1, row, dir ? "Write MB/s" : "Read MB/s");
        setColor(Grey);
        snprintf(text, sizeof text, "%u", (unsigned)top);
        SRL::Debug::Print(1, row + 1, text);
        SRL::Debug::Print(1, row + 8, "0");
        // labels centred under the points they name, placed by the same rule as drawCurves()
        for (int t = 0; t < 5; t++)
            SRL::Debug::Print((PlotCol * 8 + TickSizes[t] * StepX) / 8 - (int)strlen(TickNames[t]) / 2, row + 10, TickNames[t]);
    }
    SRL::Debug::Print(43 - 10, 26, "block size");
    int col = 1;
    for (int m = 0; m < Methods; m++)
    {
        setColor(MethodColors[m]);
        SRL::Debug::Print(col, 27, MethodNames[m]);
        col += 8;
    }
    setColor(Grey);
    SRL::Debug::Print(1, 28, "B = back to the table");
    setColor(White);
    return top;
}

/// One frame of axes and curves: VDP1 shapes are drawn again every frame.
static void drawCurves(uint32_t top)
{
    for (int dir = 0; dir < 2; dir++)
    {
        int row = 3 + dir * 12;
        int16_t x0 = px(PlotCol), y0 = py(row + 1), y1 = py(row + 9), h = y1 - y0;
        drawLine(x0, y0, x0, y1, Grey);
        drawLine(x0, y1, x0 + (Sizes - 1) * StepX, y1, Grey);
        for (int m = 0; m < Methods; m++)
            for (int s = 1; s < Sizes; s++)
            {
                uint32_t a = results[dir][s - 1][m], b = results[dir][s][m];
                if (!a || !b) // a failed measurement breaks the curve
                    continue;
                drawLine(x0 + (s - 1) * StepX, y1 - (int16_t)(a * h / (top * 100)),
                     x0 + s * StepX, y1 - (int16_t)(b * h / (top * 100)), MethodColors[m]);
            }
    }
}

static void showCurves()
{
    uint32_t top = drawCurveFrames();
    do
    {
        drawCurves(top);
        waitFrame();
    } while (!pressed(Button::B));
}

void runBenchmark(const Cart &cart)
{
    char text[45];
    for (int dir = 0; dir < 2; dir++)
        for (int s = 0; s < Sizes; s++)
            for (int m = 0; m < Methods; m++)
                results[dir][s][m] = NotYet;
    drawTable();

    // Cartridge data that no fill() seed below reproduces, so a read that copies nothing fails verify()
    fill(0xC0FFEE);
    cpuCopy<uint32_t>(buffer, cart.base, Total);

    for (int dir = 0; dir < 2; dir++)
        for (int s = 0; s < Sizes; s++)
        {
            sizeName(text, sizeof text, s);
            SRL::Debug::PrintClearLine(HintRow);
            SRL::Debug::Print(1, HintRow, "Measuring %s %s...", dir ? "write" : "read", text);
            waitFrame();
            for (int m = 0; m < Methods; m++)
            {
                bool write = dir == 1;
                uint32_t block = 16u << s;
                fill(s * Methods + m); // new data each time, so verify() can't pass on an earlier copy
                uint32_t v = measure(Copies[m], cart.base, block, write);
                results[dir][s][m] = v && verify(cart.base, block, write) ? v : 0;
            }
            drawTable();
        }

    while (true)
    {
        setColor(Yellow);
        SRL::Debug::PrintClearLine(HintRow);
        SRL::Debug::Print(1, HintRow, "C = curves   B = back");
        setColor(White);
        do
            waitFrame();
        while (!pressed(Button::C) && !pressed(Button::B));
        if (pressed(Button::B))
        {
            SRL::Debug::PrintClearLine(HintRow);
            return;
        }
        showCurves();
        drawTable();
    }
}
