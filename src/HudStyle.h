/**
 * @file HudStyle.h
 * @brief The slim display's handwriting: one glass, one set of text colours, one margin, so that everything drawn over
 *        the landscape looks like one piece. The glass is a dark green that lets the ground through; light text on it is
 *        easy to read over snow and sand as well as at night.
 *
 * All sizes are design pixels through hud::px() (1280 x 800 at scale 1).
 *
 * @author Rene Weller
 */
#pragma once

#include "Clubs.h"
#include "GameHud.h"
#include "MathUtil.h"
#include "Surface.h"
#include "Ui.h"

#include <raylib.h>

#include <algorithm>
#include <string>

namespace evergreen::hud
{

constexpr Color Glass = { 22, 34, 29, 178 };       ///< what lies under a text
constexpr Color Cream = { 255, 250, 238, 255 };    ///< the text that counts
constexpr Color Mist = { 204, 215, 202, 255 };     ///< the text beside it
constexpr Color Meadow = { 158, 224, 132, 255 };   ///< good, chosen
constexpr Color Amber = { 255, 196, 104, 255 };    ///< worth a look
constexpr Color FlagRed = { 238, 96, 82, 255 };    ///< the pin

constexpr float Edge = 20.0f;        ///< from the screen's edges (design pixels)
constexpr float Gap = 8.0f;          ///< between two pieces
constexpr float TopHeight = 38.0f;   ///< the pieces along the upper edge
constexpr float BarHeight = 54.0f;   ///< the pieces along the lower edge
constexpr float BubbleRow = 38.0f;   ///< the row of bubbles over the power bar, with its gap

/** @return pixels for design pixels */
inline float px( float v )
{
    return v * Ui::scale();
}

/** @return a colour with its alpha scaled */
inline Color faded( Color c, float a )
{
    c.a = static_cast<unsigned char>( clampf( static_cast<float>( c.a ) * a, 0.0f, 255.0f ) );
    return c;
}

/** @return a colour with a meaning (Palette.h) as light as text on the glass has to be */
inline Color onGlass( Color c )
{
    return mixColor( c, WHITE, 0.42f );
}

/**
 * @brief A piece of glass: rounded, with a breath of light along its rim (it stays a shape over dark ground).
 * @param[in] r       where
 * @param[in] a       how much of it shows (0 .. 1)
 * @param[in] radius  its corners (pixels; 0: the usual ones)
 * @param[in] fill    its colour
 */
inline void glass( Rectangle r, float a = 1.0f, float radius = 0.0f, Color fill = Glass )
{
    if ( a <= 0.0f || r.width <= 0.0f || r.height <= 0.0f ) return;
    const float least = std::min( r.width, r.height ),
                round = clampf( 2.0f * ( radius > 0.0f ? radius : px( 13 ) ) / least, 0.0f, 1.0f );
    DrawRectangleRounded( r, round, 12, faded( fill, a ) );
    DrawRectangleRoundedLinesEx( r, round, 12, std::max( 1.0f, px( 1.2f ) ), faded( { 255, 255, 255, 34 }, a ) );
}

/**
 * @brief A text on a middle line.
 * @param[in] ui     text
 * @param[in] t      UTF-8
 * @param[in] x      anchor (see align)
 * @param[in] cy     its middle line
 * @param[in] size   its height (pixels)
 * @param[in] c      its colour
 * @param[in] align  its alignment
 */
inline void textAt( const Ui &ui, const std::string &t, float x, float cy, float size, Color c,
                    AlignE align = AlignE::LEFT )
{
    ui.text( t, x, cy - size * 0.53f, size, c, align, false );
}

/** @brief A hairline between two parts of a piece. */
inline void divider( float x, float cy, float height, float a = 1.0f )
{
    DrawRectangleRec( { x - std::max( 1.0f, px( 1 ) ) * 0.5f, cy - height * 0.5f, std::max( 1.0f, px( 1 ) ), height },
                      faded( { 255, 255, 255, 62 }, a ) );
}

/**
 * @brief The pin's flag on a light pole.
 * @param[in] foot  the pole's foot
 * @param[in] size  its height
 * @param[in] a     how much of it shows
 * @param[in] dirn  which way the cloth flies (1 right, -1 left)
 */
inline void flag( Vector2 foot, float size, float a = 1.0f, float dirn = 1.0f )
{
    const Vector2 tip = { foot.x, foot.y - size };
    DrawLineEx( foot, tip, std::max( 1.5f, size * 0.09f ), faded( Cream, a ) );
    const Vector2 p1 = { tip.x, tip.y + size * 0.54f }, p2 = { tip.x + dirn * size * 0.66f, tip.y + size * 0.27f };
    DrawTriangle( tip, p1, p2, faded( FlagRed, a ) );
    DrawTriangle( tip, p2, p1, faded( FlagRed, a ) );
}

/** @brief The club's silhouette (GameHud.cpp). @param[in] c its middle @param[in] s its size @param[in] kind which @param[in] col its colour */
void clubPicture( Vector2 c, float s, ClubKindE kind, Color col );

/** @brief The lie as a little picture (GameHud.cpp). @param[in] c its middle @param[in] s its size @param[in] lie which */
void liePicture( Vector2 c, float s, SurfaceE lie );

/** @brief The slim display's pieces along the lower edge (pixels). */
struct StripS
{
    Rectangle m_club{};      ///< club, shot, lie, spin
    Rectangle m_bar{};       ///< the power bar with its scale
    float     m_x0 = 0.0f;   ///< the bar's own left end
    float     m_w = 0.0f;    ///< its length
    float     m_y = 0.0f;    ///< its upper edge
    float     m_h = 0.0f;    ///< its height
};

/** @return those pieces' places */
inline StripS strip()
{
    StripS      s;
    const float W = Ui::viewW(), H = Ui::viewH(), y = H - px( Edge + BarHeight ), club = px( 318 );
    s.m_club = { px( Edge ), y, club, px( BarHeight ) };
    s.m_bar = { px( Edge ) + club + px( Gap ), y, W - px( 2.0f * Edge ) - club - px( Gap ), px( BarHeight ) };
    s.m_x0 = s.m_bar.x + px( 18 );
    s.m_w = s.m_bar.width - px( 36 );
    s.m_y = y + px( 10 );
    s.m_h = px( 17 );
    return s;
}

/** @return the card with the keys as last drawn (HudSlim.cpp; width 0: none shows), for the marks that keep clear of it */
Rectangle keysPlace();

/** @return the hole's map (HudSlim.cpp): its picture's place without the frame @param[in] h the snapshot */
Rectangle mapPlace( const HudContextS &h );

}   // namespace evergreen::hud
