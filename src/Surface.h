/**
 * @file Surface.h
 * @brief The kinds of ground and how a ball and a swing behave on them.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

namespace evergreen
{

/** @brief What the ground is at a point. */
enum class SurfaceE : unsigned char
{
    TEE = 0,         ///< tee box
    FAIRWAY,         ///< fairway
    SEMIROUGH,       ///< first cut
    ROUGH,           ///< rough
    BUNKER,          ///< sand
    FRINGE,          ///< apron round the green
    PUTTING_GREEN,   ///< green (GREEN itself is a raylib colour macro)
    WATER,           ///< pond, stream (penalty)
    PATH,            ///< gravel path
    FOREST,          ///< forest floor under the trees (playable, heavy)
    OB,              ///< out of bounds (penalty)
    COUNT            ///< how many
};

/** @brief How a surface plays. */
struct SurfacePropsS
{
    float m_restitution;   ///< bounce: the normal speed kept on impact
    float m_impactGrip;    ///< share of the tangential speed lost on impact
    float m_rolling;       ///< rolling resistance (m/s^2)
    float m_spinGrip;      ///< how much backspin bites on impact (0..1)
    float m_window;        ///< the swing meter's accuracy window from this lie (1 = full width)
    float m_power;         ///< distance from this lie (1 = full)
    Color m_color;         ///< base colour (scenery, minimap)
};

/**
 * @param[in] s  a surface
 * @return how it plays
 */
const SurfacePropsS &surfaceProps( SurfaceE s );

/**
 * @param[in] s  a surface
 * @return its name in the language in use ("Fairway", "Rough" ...)
 */
const char *surfaceName( SurfaceE s );

/** @return the surface is a penalty (water, out of bounds) */
inline bool isPenalty( SurfaceE s )
{
    return s == SurfaceE::WATER || s == SurfaceE::OB;
}

}   // namespace evergreen
