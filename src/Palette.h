/**
 * @file Palette.h
 * @brief Every colour that carries a meaning, in one table with three columns: as designed, for red-green (protan and
 *        deutan) and for blue-yellow (tritan) colour blindness. Aim lines, trails, the green's slope map, the water
 *        hint, the swing meter and the players' marks take their colours from here. With the mode off the first column
 *        is the game's own colours, so the picture is the same as without this file. No GPU.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

namespace evergreen
{

/** @brief Whom the colours are for (settings key color_blind; append only). */
enum class VisionE : int
{
    NORMAL = 0,        ///< as designed
    RED_GREEN = 1,     ///< protanopia and deuteranopia
    BLUE_YELLOW = 2,   ///< tritanopia
    COUNT = 3
};

/** @brief The colours with a meaning. */
enum class PaletteE : int
{
    GOOD = 0,       ///< good (general)
    WARN,           ///< so-so
    BAD,            ///< bad
    SLOPE_HIGH,     ///< the slope map and its legend: higher than the hole
    SLOPE_LOW,      ///< ... lower
    HEIGHT_UP,      ///< the height to the pin: uphill
    HEIGHT_DOWN,    ///< ... downhill
    PREVIEW_BEAD,   ///< the trajectory preview's beads
    PREVIEW_ROLL,   ///< its roll after landing
    RING,           ///< the landing circle
    RING_GLOW,      ///< its soft outer ring
    WATER_RING,     ///< the landing circle while hidden water is in reach
    WATER_GLOW,     ///< ... its outer ring
    WATER_MARK,     ///< the water drop over hidden water
    GUIDE_LINE,     ///< the dashes to the pin
    PUTT_LINE,      ///< the putt preview
    AIM_POINT,      ///< the putt aim point's ring
    METER_LOW,      ///< the meter's gradient at no power
    METER_FULL,     ///< ... at full power
    METER_WINDOW,   ///< the accuracy window
    METER_PERFECT,  ///< its perfect middle
    METER_SET,      ///< the power that was set
    READ_ON,        ///< the read-out: on the pin
    READ_OVER,      ///< ... too far
    READ_UNDER,     ///< ... too short
    ON_PIN,         ///< the aim offset's tick: on the pin
    OFF_PIN,        ///< ... beside it
    LEGEND_HIGH,    ///< the slope map's legend: higher
    LEGEND_LOW,     ///< ... lower
    TRAIL,          ///< the ball's ribbon trail
    COUNT
};

/** @param[in] v  whom the colours are for from now on */
void setVision( VisionE v );

/** @return whom the colours are for */
VisionE vision();

/** @return a colour-blind mode is on: draw the extra patterns and shapes too */
bool colourAid();

/**
 * @param[in] what  a meaning
 * @param[in] v     whom for
 * @return its colour
 */
Color paletteColor( PaletteE what, VisionE v );

/**
 * @param[in] what  a meaning
 * @return its colour for the current mode
 */
Color paletteColor( PaletteE what );

/**
 * @param[in] c  a colour
 * @param[in] a  an alpha
 * @return the colour with that alpha
 */
inline Color withAlpha( Color c, int a )
{
    c.a = static_cast<unsigned char>( a < 0 ? 0 : a > 255 ? 255 : a );
    return c;
}

/**
 * @param[in] what    a meaning
 * @param[in] normal  what the drawing code paints with the mode off (its own shade and alpha)
 * @return that colour; in a colour-blind mode the palette's colour with the same alpha
 */
inline Color paletteOr( PaletteE what, Color normal )
{
    return colourAid() ? withAlpha( paletteColor( what ), normal.a ) : normal;
}

/**
 * @brief A player's mark colour in a colour-blind mode (on the map and over the waiting balls); with the mode off the
 *        golfer's own shirt, as before.
 * @param[in] player  0..3
 * @param[in] shirt   the golfer's shirt
 * @return the colour
 */
Color playerMarkColor( int player, Color shirt );

}   // namespace evergreen
