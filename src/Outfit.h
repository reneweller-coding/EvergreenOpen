/**
 * @file Outfit.h
 * @brief The golfers' extra meshes, built in the base body's rest space (they ride on a bone through its skin matrix,
 *        so they grow with the comic proportions): cartoon eyes and brows, caps, visors, hats, glasses, a ponytail, a
 *        skirt. Vertex colours; drawn by Golfer with the figure shaders.
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"

#include <raylib.h>

namespace evergreen
{

/** @brief A body's head, measured from its meshes (rest space, metres). */
struct HeadShapeS
{
    Vector3 m_eye{};             ///< the left (+x) eye's middle, on the face's surface
    float   m_mouth = 0.0f;      ///< the mouth's height
    float   m_top = 0.0f;        ///< the top of the head (or of the hair)
    float   m_halfWidth = 0.0f;  ///< half the head's width at the brim (or the hair's)
    float   m_back = 0.0f;       ///< the back of the head at the brim (z)
    float   m_front = 0.0f;      ///< the forehead at the brim (z)
    float   m_brim = 0.0f;       ///< where a cap's brim sits (y)
    float   m_flat = 0.0f;       ///< the face is pressed flat in front of this (z; the nose, the lips)
};

/**
 * @param[in] h     the head
 * @param[in] iris  the eyes' colour
 * @return both eyes: big ovals with iris, pupil and a highlight
 */
Mesh buildEyes( const HeadShapeS &h, Color iris );

/**
 * @param[in]  h       the head
 * @param[in]  side    0 left (+x), 1 right
 * @param[in]  hair    the colour
 * @param[out] centre  the brow's middle (to turn it about)
 * @return a brow over the eye
 */
Mesh buildBrow( const HeadShapeS &h, int side, Color hair, Vector3 &centre );

/**
 * @param[in] h       the head (with the hair's extent)
 * @param[in] kind    what
 * @param[in] main    its colour
 * @param[in] second  the peak's, the band's, the bobble's colour
 * @return the headwear (empty for NONE)
 */
Mesh buildHeadwear( const HeadShapeS &h, HeadwearE kind, Color main, Color second );

/**
 * @param[in] h  the head
 * @return round glasses
 */
Mesh buildGlasses( const HeadShapeS &h );

/**
 * @param[in] h     the head
 * @param[in] hair  the hair's colour
 * @param[in] tie   the hair tie's colour
 * @return a ponytail at the back of the head
 */
Mesh buildPonytail( const HeadShapeS &h, Color hair, Color tie );

/**
 * @param[in] legs   the legs' length factor (the hem sits above the knee)
 * @param[in] build  the girth factor
 * @param[in] c      the colour
 * @return a flared, pleated skirt round the pelvis
 */
Mesh buildSkirt( float legs, float build, Color c );

}   // namespace evergreen
