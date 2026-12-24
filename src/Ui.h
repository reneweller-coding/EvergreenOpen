/**
 * @file Ui.h
 * @brief Text and panels for the HUD and the menus (Barlow, built into the program), German number formatting.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>

namespace evergreen
{

/** @brief Horizontal alignment of a text. */
enum class AlignE
{
    LEFT,     ///< x is the left edge
    CENTER,   ///< x is the centre
    RIGHT     ///< x is the right edge
};

/** @return the colour of good (Palette.h) */
Color goodColor();

/** @return the colour of so-so (yellow) */
Color warnColor();

/** @return the colour of bad (red, or vermilion) */
Color badColor();

/** @brief Pixels at the screen's edges that the HUD and the menus keep free (camera cut-out; zero on the desktop). */
struct InsetS
{
    float m_left = 0.0f;
    float m_top = 0.0f;
    float m_right = 0.0f;
    float m_bottom = 0.0f;
};

/** @brief Draws text and panels. */
class Ui
{
public:
    /** @brief Loads the font. */
    void init();

    /** @brief Frees it. */
    void shutdown();

    /**
     * @brief Draws a text.
     * @param[in] text    UTF-8
     * @param[in] x       anchor (see align)
     * @param[in] y       top
     * @param[in] size    height in pixels
     * @param[in] color   colour
     * @param[in] align   alignment
     * @param[in] shadow  a soft dark shadow under it
     */
    void text( const std::string &text, float x, float y, float size, Color color, AlignE align = AlignE::LEFT,
               bool shadow = true ) const;

    /**
     * @brief The width of a text.
     * @param[in] text  UTF-8
     * @param[in] size  height in pixels
     * @return pixels
     */
    float width( const std::string &text, float size ) const;

    /**
     * @brief A rounded, translucent panel.
     * @param[in] r     where
     * @param[in] fill  colour (with alpha)
     */
    void panel( Rectangle r, Color fill ) const;

    /// The smallest text there is (design pixels): a capital of 10 pixels on the Deck, where Valve asks for 9 at least.
    static constexpr float LeastText = 18.0f;

    /** @return pixels per design pixel (the design is 1280 x 800, the Steam Deck's screen; the inner height times the user
     *          scale and the text size) */
    static float scale();

    /** @brief Sets the margin the layout keeps free (Game::draw does it every frame from the platform's safe area). */
    static void setInset( const InsetS &inset );

    /** @return that margin */
    static InsetS inset();

    /** @brief Sets the user scale (1 = the design; phones use more, see --ui-scale). */
    static void setUserScale( float k );

    /** @return the user scale */
    static float userScale();

    /** @brief The player's text size as a factor on the whole HUD and menus (textSizeFactor(); 1 = normal). */
    static void setTextScale( float k );

    /** @return that factor */
    static float textScale();

    /**
     * @param[in] size  SettingsS::m_textSize: 0 normal, 1 large, 2 very large
     * @return its factor
     */
    static float textSizeFactor( int size );

    /** @brief Says whether the touch layer is on (Game::draw does it every frame): texts then speak of taps, not of keys. */
    static void setTouch( bool on );

    /** @return played by touch (see setTouch()) */
    static bool touch();

    /** @return the mouse position in layout coordinates (the screen position minus the margin) */
    static Vector2 mouse();

    /** @return the width inside the margin: layouts use this instead of GetScreenWidth(); (0,0) of the layout is at inset().m_left, m_top */
    static float viewW();

    /** @return the height inside the margin */
    static float viewH();

private:
    Font m_font = {};        ///< Barlow
    bool m_loaded = false;   ///< loaded from the embedded file
};

/**
 * @brief A number with the language's decimal mark (a comma in German).
 * @param[in] v         the number
 * @param[in] decimals  digits after the comma
 * @param[in] sign      always show the sign
 * @return the text
 */
std::string number( float v, int decimals, bool sign = false );

}   // namespace evergreen
