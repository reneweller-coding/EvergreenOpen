/**
 * @file XmasProps.h
 * @brief The Christmas things of the courses (XmasDecor.cpp) and the terrace (ClubhouseXmas.cpp): the snowman with his
 *        putter, presents, a sled, strings of warm lights, red and green pennants, fir garlands, a wreath, and the
 *        ornaments a decorated fir wears. They only add triangles to MeshBuilders (safe on a worker with
 *        MeshBuilder::deferUploads()); nothing here is drawn or placed.
 *
 * Which mesh: "soft" things are sculpted and get the toy outline (ToonList), "thin" ones are plain cloth, wire and wood,
 * "bulbs" are drawn unlit (they are lights). The lights' glow is a list of points for one batch of soft dots.
 *
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <vector>

namespace evergreen
{

/**
 * @param[in] i  a bulb's number along its string
 * @return its colour: warm whites and ambers, now and then a soft red
 */
Color xmasBulb( int i );

/**
 * @brief A snowman: three balls of snow, a carrot, twig arms, a scarf; a putter in his hand.
 * @param[in,out] soft   sculpted
 * @param[in,out] thin   the twigs and the putter's shaft
 * @param[in]     at     the ground under him
 * @param[in]     yaw    which way he looks (0: +z)
 * @param[in]     scale  1: 1.6 m without the cap
 * @param[in]     kind   0 red pointed cap and a putter, 1 green pointed cap, 2 a little one with a bobble hat
 */
void xmasSnowman( MeshBuilder &soft, MeshBuilder &thin, Vector3 at, float yaw, float scale, int kind );

/**
 * @brief A present: a box with a ribbon round it and a bow.
 * @param[in,out] soft    sculpted
 * @param[in]     at      the ground under it
 * @param[in]     yaw     turned
 * @param[in]     size    its width (m)
 * @param[in]     colour  which paper (any number)
 */
void xmasGift( MeshBuilder &soft, Vector3 at, float yaw, float size, int colour );

/** @brief A little wooden sled with two presents on it (at, yaw as xmasGift()). */
void xmasSled( MeshBuilder &soft, Vector3 at, float yaw );

/**
 * @brief A string of lights from a to b.
 * @param[in,out] thin     the wire
 * @param[in,out] bulbs    the bulbs
 * @param[in,out] glow     their places are added (null: not wanted)
 * @param[in]     a        one end
 * @param[in]     b        the other
 * @param[in]     sag      how far it hangs through (m)
 * @param[in]     spacing  between two bulbs (m)
 * @param[in]     bulb     a bulb's radius (m)
 */
void xmasLights( MeshBuilder &thin, MeshBuilder &bulbs, std::vector<Vector3> *glow, Vector3 a, Vector3 b, float sag, float spacing, float bulb );

/** @brief Red, cream and green pennants on a cord from a to b (size: a pennant's height). */
void xmasPennants( MeshBuilder &thin, Vector3 a, Vector3 b, float sag, float size );

/** @brief A garland of fir twigs from a to b, a red bow at its first end (radius: its thickness). */
void xmasGarland( MeshBuilder &thin, Vector3 a, Vector3 b, float sag, float radius );

/** @brief A fir wreath with red berries and a bow, facing the way yaw says (0: +z). */
void xmasWreath( MeshBuilder &soft, Vector3 at, float yaw, float radius );

/** @return how high the topmost tier of Scenery's conifer reaches (its prototype is 1 m tall; tiers: how many it has) */
constexpr float coniferTip( int tiers )
{
    const float f = static_cast<float>( tiers - 1 ) / static_cast<float>( tiers );
    return 0.13f + 0.7f * f + 0.27f - 0.09f * f;
}

/**
 * @brief What a decorated fir wears, in its prototype's frame (1 m tall, Scenery's conifer): drawn instanced with the
 *        tree's own transform it sways with the tree.
 * @param[in,out] balls  the baubles and the star
 * @param[in,out] bulbs  the lights along the rims
 * @param[out]    glow   a few of the lights (for the soft dots)
 * @param[in]     tiers  the prototype's tiers (6 or 7)
 */
void xmasTreeOrnaments( MeshBuilder &balls, MeshBuilder &bulbs, std::vector<Vector3> &glow, int tiers );

/** @brief Lights wound round a trunk from y0 to y1 above its foot (r0, r1: the trunk's radius there). */
void xmasTrunkLights( MeshBuilder &thin, MeshBuilder &bulbs, std::vector<Vector3> *glow, Vector3 foot, float r0, float r1, float y0, float y1 );

}   // namespace evergreen
