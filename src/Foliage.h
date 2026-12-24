/**
 * @file Foliage.h
 * @brief Trees with leaves: the leaf texture (drawn by the program itself: clusters of round leaves, birch twigs, fir
 *        boughs, bark) and the crowns built of it. They keep the outline of the plain crowns they stand in for, the one
 *        the ball meets (crownReach(), Terrain.h; the suite `physics` measures foliageShape() against it).
 *        The programs are in FoliageShaders.h, Renderer::drawFoliage() draws them, Scenery picks where they grow.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "MeshBuilder.h"

#include <vector>

namespace evergreen
{

/** @brief A kind of tree made of leaf clusters. */
enum class FoliageE : int
{
    BROAD,     ///< a round crown of leafy heaps on a trunk with limbs
    BIRCH,     ///< an airy crown of small hanging leaves on a white trunk
    FIR,       ///< layered, drooping boughs
    BUSH       ///< a low heap down to the ground
};

/** @brief How finely a tree is built. */
enum class FoliageDetailE : int
{
    NEAR_VIEW,   ///< near the camera
    FAR_VIEW,    ///< far away and in the water's mirror
    SHADOW       ///< what the shadow map gets: few big clusters, no dark core, so that light falls through
};

/** @brief A tree to build (1 m tall, standing at the origin; the instances scale it). */
struct FoliageSpecS
{
    FoliageE m_kind = FoliageE::BROAD;
    Vector3  m_crown = { 0.0f, 0.62f, 0.0f };   ///< the crown's middle
    float    m_radius = 0.3f;                   ///< its radius
    float    m_squash = 1.0f;                   ///< its height to width
    int      m_heaps = 7;                       ///< the heaps round it (a fir: its tiers)
    Color    m_lo{}, m_hi{};                    ///< the leaves low and high in the crown
    Color    m_bark = { 104, 80, 60, 255 };     ///< the trunk
    unsigned m_seed = 1;                        ///< variety
};

/**
 * @brief Builds a tree.
 * @param[in,out] mb      the builder
 * @param[in]     spec    the tree
 * @param[in]     detail  how finely
 */
void buildFoliage( MeshBuilder &mb, const FoliageSpecS &spec, FoliageDetailE detail );

/**
 * @param[in] mb  a builder that holds a tree of buildFoliage()
 * @return its outline as points: the clusters' cards with their corners turned outwards (as they are seen from the side)
 */
std::vector<Vector3> foliageShape( const MeshBuilder &mb );

/**
 * @brief Draws the leaf texture with all its smaller copies (needs the GPU).
 * @param[in] size  its width and height in pixels (a power of two, 512 or 1024)
 * @return the texture: r the leaves' shade, g towards yellow, b how thin, a the shape
 */
Texture2D makeLeafTexture( int size );

}   // namespace evergreen
