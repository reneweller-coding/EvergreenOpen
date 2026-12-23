/**
 * @file Night.h
 * @brief The night (the tee time "Nacht", a darker step of the evening round) and what lights it: lanterns along the
 *        paths and behind the green with a pool of light each, the glow of the ball and of the flag. Nothing here has
 *        a collision, and no lantern is a light source of the shader: a pool is one additive fan on the ground.
 * @author Rene Weller
 */
#pragma once

#include "Terrain.h"

#include <raylib.h>

#include <vector>

namespace evergreen
{

class Renderer;

/** @brief SettingsS::m_teeMood of the night (0..3 are MoodE's tee times). */
constexpr int TeeMoodNight = 4;

/**
 * @brief Where a hole's lanterns stand: along its path (else beside the fairway) and behind the green; never on a
 *        tee, fairway, green, fringe, in sand or water.
 * @param[in] terrain  the hole
 * @param[in] count    how many at most
 * @return their feet
 */
std::vector<Vector3> nightLanternSpots( const Terrain &terrain, int count = 18 );

/**
 * @brief The night's marks over the scene (colour pass): a halo round the ball and at the flag so both read in the
 *        dark; the glow ball shines from dusk on (and faintly by day).
 * @param[in,out] r      the renderer
 * @param[in]     ball   where the ball is drawn
 * @param[in]     scale  the size it is drawn at
 * @param[in]     glow   the player's ball is the glow ball
 */
void nightBallGlow( Renderer &r, Vector3 ball, float scale, bool glow );

/**
 * @brief A glowing streak behind a flying ball in the dark.
 * @param[in,out] r       the renderer
 * @param[in]     points  the path, oldest first
 * @param[in]     count   how many
 * @param[in]     glow    the player's ball is the glow ball
 */
void nightBallTrail( Renderer &r, const Vector3 *points, int count, bool glow );

/**
 * @brief The flag's light in the dark: a soft lamp over the pennant and a ring round the cup.
 * @param[in,out] r        the renderer
 * @param[in]     terrain  the hole
 */
void nightPinGlow( Renderer &r, const Terrain &terrain );

}   // namespace evergreen
