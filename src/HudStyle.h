/**
 * @file HudStyle.h
 * @brief The slim display's handwriting: one glass, one set of text colours, one margin, so that everything drawn over
 *        the landscape looks like one piece. The glass is a dark green that lets the ground through; light text on it is
 *        easy to read over snow and sand as well as at night.
 *
 * All sizes are design pixels through hud::px() (1280 x 800 at scale 1), all text sizes through hud::pt(): nothing is
 * written smaller than LeastText. That is a capital of 10 pixels on the Deck (Valve asks for 9 at least), and on a phone
 * hudTextScale() makes the whole display large enough for the same text to be two millimetres high there.
 *
 * @author Rene Weller
 */
#pragma once

#include "Clubs.h"
#include "GameHud.h"
#include "MathUtil.h"
#include "Ui.h"

#include <raylib.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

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
constexpr float LeastText = Ui::LeastText;   ///< the smallest text there is
constexpr float MapHeight = 172.0f;  ///< the hole's map, small
constexpr float PlateHeight = 76.0f; ///< the flyover's name plate in the lower left corner
constexpr float ClubWidth = 360.0f;  ///< the club's piece (with touch buttons, which show the rest themselves, 236)

/** @return pixels for design pixels */
inline float px( float v )
{
    return v * Ui::scale();
}

/** @return pixels for a text's size in design pixels: never under the smallest */
inline float pt( float v )
{
    return px( std::max( v, LeastText ) );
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

/** @brief A small lightning (the power shot; HudSlim.cpp). @param[in] c its middle @param[in] s its height @param[in] col its colour */
void bolt( Vector2 c, float s, Color col );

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

/**
 * @param[in] h  the snapshot
 * @return those pieces' places; with touch buttons between the two thumbs (HudContextS::m_thumbs), whatever they press
 */
inline StripS strip( const HudContextS &h )
{
    StripS      s;
    const bool  putt = h.m_setup && h.m_setup->m_type == ShotTypeE::PUTT;   // the green's colours need more words
    const float y = Ui::viewH() - px( Edge + BarHeight ), club = px( h.m_touch ? ( putt ? 292.0f : 236.0f ) : putt ? ClubWidth + 40.0f : ClubWidth ),
                left = std::max( px( Edge ), h.m_thumbs.x ), right = Ui::viewW() - std::max( px( Edge ), h.m_thumbs.y );
    s.m_club = { left, y, club, px( BarHeight ) };
    s.m_bar = { left + club + px( Gap ), y, right - left - club - px( Gap ), px( BarHeight ) };
    s.m_x0 = s.m_bar.x + px( 18 );
    s.m_w = s.m_bar.width - px( 36 );
    s.m_y = y + px( 10 );
    s.m_h = px( 17 );
    return s;
}

/** @brief The power bar's scale: from the late side of the impact line to full power. */
struct BarScaleS
{
    float m_x0 = 0.0f;   ///< the bar's left end (pixels)
    float m_w = 0.0f;    ///< its length
    /** @return where a power stands on it @param[in] v the power (0: the impact line, 1: full) */
    float operator()( float v ) const { return m_x0 + ( v + 0.3f ) / 1.3f * m_w; }
};

/**
 * @brief The flat power bar on its glass: from the impact line to full power, the accuracy window with its perfect middle
 *        (HudSlim.cpp; the minigolf's too). While the meter runs, what is reached shines and the rest waits.
 * @param[in] s  its place
 * @param[in] m  the meter
 */
void powerBar( const StripS &s, const SwingMeter &m );

/** @brief The power set, a dark mark on the bar. @param[in] s its place @param[in] m the meter (falling or done) */
void powerSet( const StripS &s, const SwingMeter &m );

/** @brief The running marker on the bar. @param[in] s its place @param[in] m the meter */
void powerMarker( const StripS &s, const SwingMeter &m );

/** @brief A key and what it does. */
using KeyRowS = std::pair<std::string, std::string>;

/**
 * @brief The small card with the keys: caps at the left, words at the right.
 * @param[in] ui     text
 * @param[in] rows   the lines (an empty key: the line goes on with the one before)
 * @param[in] side   its right edge, or with `left` its left one (pixels)
 * @param[in] bottom its lower edge (pixels)
 * @param[in] left   it hangs on its left edge
 * @param[in] a      how much of it shows
 * @return its place
 */
Rectangle keyCard( const Ui &ui, const std::vector<KeyRowS> &rows, float side, float bottom, bool left, float a );

/** @brief A panel outside the round (minigolf, the walk, the fishing, the best shots): dark glass or, with the detailed
 *         display, the paper it always had. */
struct PanelLookS
{
    bool  m_glass = true;       ///< the slim display
    Color m_ink = Cream;        ///< the text that counts
    Color m_soft = Mist;        ///< the text beside it
    Color m_good = Meadow;      ///< friendly
    Color m_paper = Glass;      ///< the panel

    /** @brief Draws the panel. @param[in] ui text @param[in] r where @param[in] a how much of it shows */
    void panel( const Ui &ui, Rectangle r, float a = 1.0f ) const;
};

/** @return the look for the chosen display @param[in] settings the player's settings */
PanelLookS panelLook( const SettingsS &settings );

/** @brief Starts the column under the hole's line anew (drawHud() does it itself; the modes outside the round call it). */
void beginColumn();

/** @brief One line of a slip. */
struct SlipRowS
{
    std::string m_text;            ///< UTF-8
    Color       m_color = Cream;   ///< its colour
    float       m_size = 19.0f;    ///< its height (design pixels)
};

/**
 * @brief The next free place in the column under the hole's line, where everything goes that says something for a while
 *        (a match, a drill, a note, a discovery): one under the other, clear of the pin's flag and of the touch buttons.
 * @param[in] h       the snapshot
 * @param[in] width   its width (pixels)
 * @param[in] height  its height (pixels)
 * @return the rectangle (pixels), taken from now on
 */
Rectangle underHole( const HudContextS &h, float width, float height );

/** @return what that column took in the last picture (pixels; height 0: nothing) */
Rectangle underHoleTaken();

/**
 * @brief A slip in that column: glass with a few lines.
 * @param[in] h     the snapshot
 * @param[in] rows  the lines
 * @param[in] icon  the room kept at the left for a picture (design pixels; 0: none)
 * @param[in] a     how much of it shows
 * @return its place
 */
Rectangle slip( const HudContextS &h, const std::vector<SlipRowS> &rows, float icon = 0.0f, float a = 1.0f );

/** @return a text cut into lines of a width, all in one colour and size (width in pixels) */
std::vector<SlipRowS> slipRows( const Ui &ui, const std::string &text, float size, float width, Color c );

/** @return the middle of the favourite shot's star in the club's piece (SwingHud.cpp draws it) */
Vector2 starPlace( const HudContextS &h );

/** @return the card with the keys as last drawn (HudSlim.cpp; width 0: none shows), for the marks that keep clear of it */
Rectangle keysPlace();

/** @return the hole's map (HudSlim.cpp): its picture's place without the frame @param[in] h the snapshot */
Rectangle mapPlace( const HudContextS &h );

/** @return the map's place as last drawn (width 0: none shows), for the finger that taps it */
Rectangle mapDrawn();

/** @return the drop over hidden water with its word (HudWater.cpp), empty when it is not shown */
Rectangle waterDrawn();

}   // namespace evergreen::hud
