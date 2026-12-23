/**
 * @file MenuUtil.h
 * @brief Small helpers the menu's two files share: scaling, cycling a choice, wrapping text, bars, the veil.
 * @author Rene Weller
 */
#pragma once

#include "Ui.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace evergreen
{
namespace menu
{

const Color Ink = { 52, 46, 40, 255 };         ///< dark warm text
const Color Soft = { 120, 108, 96, 255 };      ///< secondary text
const Color Leaf = { 96, 168, 84, 255 };       ///< friendly green
const Color Sun = { 246, 186, 72, 255 };       ///< warm gold
const Color Paper = { 252, 247, 236, 238 };    ///< the panels
const Color Pick = { 214, 236, 200, 255 };     ///< the selected row
const Color White = { 255, 252, 240, 255 };    ///< text on the scene

/**
 * @param[in] v  design pixels (the design is 1280 x 800)
 * @return pixels
 */
inline float S( float v )
{
    return v * Ui::scale();
}

/**
 * @brief The room the touch layer's Back circle takes at the left of the pages.
 * @return a reference to it: pixels from the layout's left edge, 0 where there is no such circle (the menu sets it every frame)
 */
inline float &touchGutter()
{
    static float gutter = 0.0f;
    return gutter;
}

/**
 * @brief The arithmetic of pageSpan(): centred, and right of the gutter.
 * @param[in]  W       the layout's width
 * @param[in]  margin  what the width leaves free in all
 * @param[in]  maxW    the widest the content gets
 * @param[in]  right   what stays free at the right when the gutter pushed the content right
 * @param[in]  gutter  the room at the left that stays free (0: none)
 * @param[out] x0      the left edge
 * @param[out] cw      the width
 */
inline void spanOf( float W, float margin, float maxW, float right, float gutter, float &x0, float &cw )
{
    cw = std::min( W - margin, maxW );
    x0 = W * 0.5f - cw * 0.5f;
    if ( x0 < gutter )
    {
        x0 = gutter;
        cw = std::min( cw, W - x0 - right );
    }
}

/**
 * @brief Where a wide page's content lies: centred, at most 1180 design pixels wide, and right of the touch layer's Back circle.
 * @param[in]  W   the layout's width
 * @param[out] x0  the left edge
 * @param[out] cw  the width
 */
inline void pageSpan( float W, float &x0, float &cw )
{
    spanOf( W, S( 80 ), S( 1180 ), S( 24 ), touchGutter(), x0, cw );
}

/**
 * @brief With large text (Ui::textScale()) a panel's content only as large as still fits, never below the normal size:
 *        S() is smaller until the object goes. With normal text it does nothing.
 */
class TextFit
{
public:
    /**
     * @param[in] panel   the panel (pixels)
     * @param[in] width   the width its content is laid out for (design units)
     * @param[in] height  the height
     */
    TextFit( const Rectangle &panel, float width, float height ) : m_before( Ui::textScale() )
    {
        const float room = std::min( panel.width / S( width ), panel.height / S( height ) );
        if ( m_before > 1.0f ) Ui::setTextScale( m_before * std::clamp( room, 1.0f / m_before, 1.0f ) );
    }
    ~TextFit() { Ui::setTextScale( m_before ); }
    TextFit( const TextFit & ) = delete;
    TextFit &operator=( const TextFit & ) = delete;

private:
    float m_before;   ///< the page's own scale
};

/**
 * @brief The width of a list with a panel beside it: with large text it gives way, down to its width at normal size.
 * @param[in] want   the list's width (design units)
 * @param[in] cw     the page's width (pixels)
 * @param[in] panel  the width the panel's content is laid out for (design units)
 * @return pixels
 */
inline float listWidthBeside( float want, float cw, float panel )
{
    return std::clamp( cw - S( 20 + panel ), S( want ) / std::max( 1.0f, Ui::textScale() ), S( want ) );
}

/**
 * @brief The height of a list row on a touch screen: a finger wants about 8 mm, but not more than 11.5 % of the screen's
 *        height (a phone's rows are otherwise 5 mm); never less than the design's height.
 * @param[in] base    the row's height in the design (pixels)
 * @param[in] viewH   the layout's height (pixels)
 * @param[in] dpi     pixels per inch
 * @return pixels
 */
inline float touchRowHeight( float base, float viewH, float dpi )
{
    return std::max( base, std::min( 8.0f * dpi / 25.4f, 0.115f * viewH ) );
}

/**
 * @param[in] v  the value
 * @param[in] d  -1, 0 (= +1) or +1
 * @param[in] n  how many choices
 * @return the next choice, wrapping
 */
inline int cyc( int v, int d, int n )
{
    n = std::max( 1, n );
    return ( ( v + ( d == 0 ? 1 : d ) ) % n + n ) % n;
}

/**
 * @param[in] ui    text
 * @param[in] text  UTF-8
 * @param[in] size  height in pixels
 * @param[in] maxW  width in pixels
 * @return the text broken into lines
 */
inline std::vector<std::string> wrap( const Ui &ui, const std::string &text, float size, float maxW )
{
    std::vector<std::string> lines;
    std::string              line, word;
    auto                     flush = [&]()
    {
        if ( word.empty() ) return;
        const std::string t = line.empty() ? word : line + " " + word;
        if ( !line.empty() && ui.width( t, size ) > maxW )
        {
            lines.push_back( line );
            line = word;
        }
        else
            line = t;
        word.clear();
    };
    for ( char c : text )
    {
        if ( c == ' ' ) flush();
        else word += c;
    }
    flush();
    if ( !line.empty() ) lines.push_back( line );
    return lines;
}

/**
 * @brief Draws a bar.
 * @param[in] x  left
 * @param[in] y  top
 * @param[in] w  width
 * @param[in] h  height
 * @param[in] v  0..1
 * @param[in] c  colour
 */
inline void bar( float x, float y, float w, float h, float v, Color c )
{
    DrawRectangleRounded( { x, y, w, h }, 0.5f, 6, { 226, 216, 198, 255 } );
    if ( v > 0.0f ) DrawRectangleRounded( { x, y, std::max( h, w * std::clamp( v, 0.0f, 1.0f ) ), h }, 0.5f, 6, c );
}

/**
 * @brief A soft dark veil over the scene behind a page.
 * @param[in] a  0..1
 */
inline void veil( float a )
{
    DrawRectangle( static_cast<int>( -Ui::inset().m_left ), static_cast<int>( -Ui::inset().m_top ), GetScreenWidth(), GetScreenHeight(), { 20, 30, 20, static_cast<unsigned char>( 255 * a ) } );
}

/**
 * @param[in] d  strokes relative to par
 * @return "E", "+2", "−1"
 */
inline std::string relText( int d )
{
    return d == 0 ? "E" : TextFormat( "%+d", d );
}

}   // namespace menu
}   // namespace evergreen
