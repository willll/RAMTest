#pragma once
/**
 * @file text.hpp
 * @brief Text-mode helpers: colours, pad, frames.
 */
#include <srl.hpp>

/** @brief Screen helpers. */
namespace Ui
{
    /**
     * @brief Text colours.
     *
     * SRL::Debug::Print draws with SRL's ASCII font, coloured by CRAM 16-colour palette 0..7 chosen with
     * ASCII::SetPalette (Debug::PrintColorSet only affects SGL's slPrint). Palette 0 is SRL's white;
     * initColors() fills the others.
     */
    enum Color : uint8_t
    {
        White = 0,  ///< Normal text.
        Red = 1,    ///< Errors, bad cells.
        Green = 2,  ///< Success, good cells.
        Yellow = 3, ///< Prompts.
        Grey = 4,   ///< Hints, inactive items.
    };

    /** @brief A pad button. */
    using Button = SRL::Input::Digital::Button;

    /** @brief Load the colour palettes. Call once after SRL::Core::Initialize. */
    void initColors();
    /** @brief RGB of a text colour, for VDP1 shapes drawn to match the text. @param color A Color. @return Its RGB. */
    SRL::Types::HighColor rgb(uint8_t color);
    /** @brief Colour of the next printed text. @param color A Color. */
    void setColor(uint8_t color);
    /** @brief Wait for the next frame; also updates the pad state. */
    void waitFrame();
    /** @brief Whether a button was pressed since the previous frame.
     *  @param button The button.
     *  @return True on the frame it went down. */
    bool pressed(Button button);
    /** @brief Wait until a button is pressed. @param button The button. */
    void waitFor(Button button);
    /** @brief Clear rows 3 and below. */
    void clearBody();
}
