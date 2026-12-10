/**
 * @file Surface.cpp
 * @brief The surface table.
 * @author Rene Weller
 */
#include "Surface.h"

#include "Lang.h"

namespace evergreen
{

namespace
{

/// By SurfaceE. The rolling resistances make a green of roughly 10 on the stimpmeter (a ball at 1.83 m/s rolls 3 m).
const SurfacePropsS Props[static_cast<int>( SurfaceE::COUNT )] = {
    // restitution, impact grip, rolling, spin grip, window, power, colour
    { 0.34f, 0.38f, 1.80f, 0.70f, 1.00f, 1.00f, { 104, 172, 64, 255 } },    // TEE
    { 0.32f, 0.38f, 1.75f, 0.75f, 1.00f, 1.00f, { 102, 170, 60, 255 } },    // FAIRWAY
    { 0.26f, 0.48f, 2.80f, 0.50f, 0.90f, 0.95f, { 88, 150, 52, 255 } },     // SEMIROUGH
    { 0.20f, 0.55f, 4.20f, 0.25f, 0.75f, 0.85f, { 70, 124, 44, 255 } },     // ROUGH
    { 0.04f, 0.85f, 9.00f, 0.15f, 0.60f, 0.75f, { 230, 212, 168, 255 } },   // BUNKER
    { 0.28f, 0.36f, 1.10f, 0.85f, 0.95f, 0.98f, { 98, 172, 66, 255 } },     // FRINGE
    { 0.26f, 0.35f, 0.56f, 1.00f, 1.00f, 1.00f, { 104, 182, 72, 255 } },    // GREEN
    { 0.00f, 1.00f, 50.0f, 0.00f, 0.50f, 0.50f, { 60, 110, 120, 255 } },    // WATER
    { 0.55f, 0.15f, 0.70f, 0.30f, 0.90f, 0.95f, { 184, 170, 142, 255 } },   // PATH
    { 0.22f, 0.60f, 5.00f, 0.20f, 0.60f, 0.70f, { 74, 86, 44, 255 } },      // FOREST
    { 0.20f, 0.55f, 4.20f, 0.25f, 0.75f, 0.85f, { 66, 104, 44, 255 } } };   // OB

}   // namespace

const SurfacePropsS &surfaceProps( SurfaceE s )
{
    const int i = static_cast<int>( s );
    return Props[i >= 0 && i < static_cast<int>( SurfaceE::COUNT ) ? i : static_cast<int>( SurfaceE::ROUGH )];
}

const char *surfaceName( SurfaceE s )
{
    switch ( s )
    {
    case SurfaceE::TEE: return L( "Abschlag", "Tee" );
    case SurfaceE::FAIRWAY: return "Fairway";
    case SurfaceE::SEMIROUGH: return L( "Semirough", "First cut" );
    case SurfaceE::ROUGH: return "Rough";
    case SurfaceE::BUNKER: return "Bunker";
    case SurfaceE::FRINGE: return L( "Vorgrün", "Fringe" );
    case SurfaceE::PUTTING_GREEN: return L( "Grün", "Green" );
    case SurfaceE::WATER: return L( "Wasser", "Water" );
    case SurfaceE::PATH: return L( "Weg", "Path" );
    case SurfaceE::FOREST: return L( "Waldboden", "Forest" );
    case SurfaceE::OB: return L( "Aus", "Out of bounds" );
    default: return "?";
    }
}

}   // namespace evergreen
