/**
 * @file text.cxx
 * @brief Text-mode helpers.
 */
#include "text.hpp"

using SRL::Types::HighColor;

namespace Ui
{
    static SRL::Input::Digital pad(0);

    void initColors()
    {
        const HighColor colors[] = {HighColor(255, 80, 80), HighColor(80, 230, 80), HighColor(255, 230, 60), HighColor(140, 140, 140)};
        for (uint16_t i = 0; i < 4; i++)
        {
            HighColor data[16];
            for (int c = 0; c < 16; c++)
                data[c] = c ? colors[i] : HighColor::Colors::Black; // index 0 is transparent
            SRL::CRAM::SetBankUsedState(i + 1, SRL::CRAM::TextureColorMode::Paletted16, true);
            SRL::CRAM::Palette(SRL::CRAM::TextureColorMode::Paletted16, i + 1).Load(data, 16);
        }
    }

    void setColor(uint8_t color)
    {
        SRL::ASCII::SetPalette(color);
    }

    void waitFrame()
    {
        SRL::Core::Synchronize();
    }

    bool pressed(Button button)
    {
        return pad.WasPressed(button);
    }

    void waitFor(Button button)
    {
        do
            waitFrame();
        while (!pressed(button));
    }

    void clearBody()
    {
        for (uint8_t y = 3; y < 30; y++)
            SRL::Debug::PrintClearLine(y);
    }
}
