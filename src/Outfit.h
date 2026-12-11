/**
 * @file Outfit.h
 * @brief What the golfers wear on their round heads: caps, visors, bobble hats, flat caps, round glasses. Built into
 *        the figure's skinned mesh on the head bone, fitted to the head's ball and the hair on it.
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "FigureMesh.h"

namespace evergreen
{

/**
 * @brief Adds the headwear.
 * @param[in,out] sb      the builder
 * @param[in]     h       the head (with the hair's scale)
 * @param[in]     bone    the head bone
 * @param[in]     kind    what
 * @param[in]     main    its colour
 * @param[in]     second  the peak's, the band's, the bobble's colour
 */
void addHeadwear( fig::SkinMeshBuilder &sb, const HeadBallS &h, int bone, HeadwearE kind, Color main, Color second );

/**
 * @brief Adds round glasses in front of the painted eyes, the temples to the ears.
 * @param[in,out] sb    the builder
 * @param[in]     h     the head
 * @param[in]     bone  the head bone
 */
void addGlasses( fig::SkinMeshBuilder &sb, const HeadBallS &h, int bone );

}   // namespace evergreen
