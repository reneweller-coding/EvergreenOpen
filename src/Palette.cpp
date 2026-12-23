/**
 * @file Palette.cpp
 * @brief The colour table (the colour-blind columns lean on Okabe and Ito's palette).
 * @author Rene Weller
 */
#include "Palette.h"

#include <algorithm>

namespace evergreen
{

namespace
{

VisionE g_vision = VisionE::NORMAL;   ///< see setVision()

/** @brief One meaning's three colours: as designed, red-green, blue-yellow. */
struct EntryS
{
    Color m_of[static_cast<int>( VisionE::COUNT )];
};

/// In PaletteE's order.
const EntryS Table[] = {
    { { { 80, 220, 120, 255 }, { 96, 186, 255, 255 }, { 40, 190, 170, 255 } } },      // GOOD
    { { { 250, 190, 50, 255 }, { 240, 228, 66, 255 }, { 232, 150, 190, 255 } } },     // WARN
    { { { 240, 80, 70, 255 }, { 236, 110, 20, 255 }, { 200, 40, 40, 255 } } },        // BAD
    { { { 255, 128, 40, 255 }, { 255, 150, 0, 255 }, { 235, 50, 60, 255 } } },        // SLOPE_HIGH
    { { { 40, 110, 255, 255 }, { 30, 90, 255, 255 }, { 0, 150, 170, 255 } } },        // SLOPE_LOW
    { { { 200, 120, 60, 255 }, { 190, 100, 0, 255 }, { 190, 40, 50, 255 } } },        // HEIGHT_UP
    { { { 70, 130, 190, 255 }, { 0, 90, 180, 255 }, { 0, 118, 132, 255 } } },         // HEIGHT_DOWN
    { { { 255, 252, 240, 255 }, { 255, 255, 255, 255 }, { 255, 255, 255, 255 } } },   // PREVIEW_BEAD
    { { { 255, 226, 150, 255 }, { 255, 236, 70, 255 }, { 255, 170, 190, 255 } } },    // PREVIEW_ROLL
    { { { 255, 244, 214, 255 }, { 255, 255, 255, 255 }, { 255, 255, 255, 255 } } },   // RING
    { { { 255, 236, 190, 255 }, { 30, 30, 30, 255 }, { 30, 30, 30, 255 } } },         // RING_GLOW
    { { { 196, 228, 255, 255 }, { 80, 170, 255, 255 }, { 255, 90, 170, 255 } } },     // WATER_RING
    { { { 150, 206, 255, 255 }, { 0, 80, 200, 255 }, { 170, 0, 90, 255 } } },         // WATER_GLOW
    { { { 72, 156, 226, 255 }, { 0, 100, 220, 255 }, { 200, 30, 110, 255 } } },       // WATER_MARK
    { { { 255, 246, 176, 255 }, { 255, 255, 255, 255 }, { 255, 255, 255, 255 } } },   // GUIDE_LINE
    { { { 255, 255, 255, 255 }, { 255, 255, 255, 255 }, { 255, 255, 255, 255 } } },   // PUTT_LINE
    { { { 110, 236, 224, 255 }, { 90, 170, 255, 255 }, { 255, 110, 180, 255 } } },    // AIM_POINT
    { { { 170, 214, 140, 255 }, { 196, 220, 240, 255 }, { 220, 220, 220, 255 } } },   // METER_LOW
    { { { 246, 170, 90, 255 }, { 240, 160, 40, 255 }, { 226, 140, 150, 255 } } },     // METER_FULL
    { { { 96, 168, 84, 255 }, { 0, 114, 178, 255 }, { 0, 128, 128, 255 } } },         // METER_WINDOW
    { { { 246, 186, 72, 255 }, { 240, 228, 66, 255 }, { 255, 255, 255, 255 } } },     // METER_PERFECT
    { { { 222, 98, 86, 255 }, { 190, 70, 0, 255 }, { 190, 20, 40, 255 } } },          // METER_SET
    { { { 60, 146, 66, 255 }, { 0, 100, 180, 255 }, { 0, 116, 110, 255 } } },         // READ_ON
    { { { 214, 108, 36, 255 }, { 184, 80, 0, 255 }, { 196, 30, 40, 255 } } },         // READ_OVER
    { { { 96, 124, 156, 255 }, { 130, 70, 140, 255 }, { 150, 60, 100, 255 } } },      // READ_UNDER
    { { { 60, 146, 66, 255 }, { 0, 114, 178, 255 }, { 0, 128, 128, 255 } } },         // ON_PIN
    { { { 214, 108, 36, 255 }, { 196, 90, 0, 255 }, { 200, 40, 40, 255 } } },         // OFF_PIN
    { { { 240, 130, 50, 255 }, { 255, 150, 0, 255 }, { 235, 50, 60, 255 } } },        // LEGEND_HIGH
    { { { 60, 120, 240, 255 }, { 30, 90, 255, 255 }, { 0, 150, 170, 255 } } },        // LEGEND_LOW
    { { { 255, 255, 255, 255 }, { 255, 255, 255, 255 }, { 255, 255, 255, 255 } } },   // TRAIL
};
static_assert( sizeof( Table ) / sizeof( Table[0] ) == static_cast<size_t>( PaletteE::COUNT ), "a colour for every meaning" );

/// The players' marks for red-green (blue, orange, white, black) and blue-yellow (red, teal, white, black).
const Color Marks[2][4] = {
    { { 0, 114, 178, 255 }, { 230, 159, 0, 255 }, { 250, 250, 250, 255 }, { 40, 40, 40, 255 } },
    { { 213, 50, 40, 255 }, { 0, 150, 160, 255 }, { 250, 250, 250, 255 }, { 40, 40, 40, 255 } },
};

}   // namespace

void setVision( VisionE v )
{
    g_vision = static_cast<VisionE>( std::clamp( static_cast<int>( v ), 0, static_cast<int>( VisionE::COUNT ) - 1 ) );
}

VisionE vision()
{
    return g_vision;
}

bool colourAid()
{
    return g_vision != VisionE::NORMAL;
}

Color paletteColor( PaletteE what, VisionE v )
{
    return Table[static_cast<int>( what )].m_of[static_cast<int>( v )];
}

Color paletteColor( PaletteE what )
{
    return paletteColor( what, g_vision );
}

Color playerMarkColor( int player, Color shirt )
{
    if ( !colourAid() ) return shirt;
    return Marks[g_vision == VisionE::RED_GREEN ? 0 : 1][std::clamp( player, 0, 3 )];
}

}   // namespace evergreen
