/**
 * @file FishMesh.h
 * @brief The fishing's things to look at: the twelve catches (each one long along +z, the head in front, y up), the rod's
 *        pieces, the float, the fork the rod rests in, the bucket that marks a fishing place, the rings on the water.
 *        Made in code from lofts and Sculpts; drawn with the critters' toy shading (ToonList).
 * @author Rene Weller
 */
#pragma once

#include "Fishing.h"

#include <raylib.h>

namespace evergreen
{

/** @brief A catch's meshes. */
struct FishMeshS
{
    Mesh  m_body{};         ///< the body with its fins (ToonList part 0)
    Mesh  m_eyes{};         ///< the eyes (part 1; none for the finds)
    float m_under = 0.1f;   ///< how far it reaches below its middle, for a length of 1 (it lies on the hands there)
};

/** @brief The rod, the float and what stands on the bank. */
struct TackleS
{
    Mesh m_segment{};   ///< a piece of the blank: 1 m along +y, radius 1 at the bottom, 0.86 at the top (scaled to its place)
    Mesh m_grip{};      ///< the cork grip with its butt, along +y, the hands' place at 0
    Mesh m_reel{};      ///< the little reel under the grip
    Mesh m_crank{};     ///< ... its handle, turning about x
    Mesh m_line{};      ///< a piece of line: 1 m along +y, radius 1
    Mesh m_float{};     ///< the float, its waterline at 0
    Mesh m_fork{};      ///< a forked stick in the ground: the rod rests in it
    Mesh m_bucket{};    ///< the bucket of a fishing place, with a little fish painted on
    Mesh m_ring{};      ///< a ring on the water, radius 1
    Mesh m_drop{};      ///< a drop, radius 1
};

/**
 * @brief Makes a catch (main thread: it is uploaded).
 * @param[in] f  FishE as a number
 * @return its meshes
 */
FishMeshS makeFish( int f );

/** @return the tackle (main thread) */
TackleS makeTackle();

/**
 * @brief Frees them.
 * @param[in,out] m  a catch
 */
void freeFish( FishMeshS &m );

/**
 * @brief Frees them.
 * @param[in,out] t  the tackle
 */
void freeTackle( TackleS &t );

}   // namespace evergreen
