/**
 * @file CritterSculpt.h
 * @brief Soft, toy-like shapes for the critters and their decor: a part is "sculpted" from a few primitives
 *        (ellipsoids, tapered round cones, curved tubes, rounded boxes) that melt into each other by a smooth union
 *        of their distance fields, painted by soft colour regions (a lighter belly, a face mask, blush), and turned
 *        into a smooth-shaded mesh by surface nets. No visible sphere clumps: one surface, one set of normals.
 *
 * All sizes in metres in the part's own frame (models face +z, y up, x the animal's left).
 *
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <vector>

namespace evergreen
{

/** @brief A part's shape and colours, made into a mesh by build(). */
class Sculpt
{
public:
    /**
     * @brief An ellipsoid.
     * @param[in] c      centre
     * @param[in] r      radii
     * @param[in] col    colour
     * @param[in] blend  how softly it melts into what is there (m)
     * @param[in] rot    turned about x, y, z (rad, in this order)
     */
    void ellipsoid( Vector3 c, Vector3 r, Color col, float blend = 0.01f, Vector3 rot = {} );

    /**
     * @brief A round cone: a sphere at a, one at b, the skin round both (a tapered limb, a neck, a beak).
     * @param[in] a      one end
     * @param[in] b      the other
     * @param[in] ra     radius at a
     * @param[in] rb     radius at b
     * @param[in] col    colour
     * @param[in] blend  how softly it melts in (m)
     */
    void cone( Vector3 a, Vector3 b, float ra, float rb, Color col, float blend = 0.01f );

    /**
     * @brief A curved tube through a quadratic Bezier (a tail, a swan's neck), its radius going from r0 to r1 with a
     *        bulge in the middle.
     * @param[in] p0     start
     * @param[in] p1     control point
     * @param[in] p2     end
     * @param[in] r0     radius at the start
     * @param[in] r1     radius at the end
     * @param[in] bulge  extra radius in the middle
     * @param[in] col    colour at the start
     * @param[in] col2   colour at the end
     * @param[in] steps  segments
     * @param[in] blend  how softly it melts in (m)
     */
    void tube( Vector3 p0, Vector3 p1, Vector3 p2, float r0, float r1, float bulge, Color col, Color col2, int steps = 8,
               float blend = 0.01f );

    /**
     * @brief A box with rounded edges.
     * @param[in] c      centre
     * @param[in] half   half extents (the rounding included)
     * @param[in] round  the edges' radius
     * @param[in] col    colour
     * @param[in] blend  how softly it melts in (m)
     * @param[in] rot    turned about x, y, z (rad)
     */
    void box( Vector3 c, Vector3 half, float round, Color col, float blend = 0.0f, Vector3 rot = {} );

    /**
     * @brief Cuts an ellipsoid away (a smooth hollow: an ear's inside, a mouth).
     * @param[in] c      centre
     * @param[in] r      radii
     * @param[in] blend  softness
     * @param[in] rot    turned
     */
    void carve( Vector3 c, Vector3 r, float blend = 0.005f, Vector3 rot = {} );

    /** @brief Cuts a box away (everything added before it). */
    void carveBox( Vector3 c, Vector3 half, float blend = 0.0f, Vector3 rot = {} );

    /**
     * @brief Paints a soft colour region onto the surface (does not change the shape).
     * @param[in] c     centre
     * @param[in] r     radii
     * @param[in] col   colour
     * @param[in] soft  edge softness (0..1 of the radii)
     * @param[in] rot   turned
     */
    void paint( Vector3 c, Vector3 r, Color col, float soft = 0.35f, Vector3 rot = {} );

    /** @brief Paints everything below a height (seen in the part's frame) with a colour, softly (a belly, a sole). */
    void paintBelow( float y, float soft, Color col, float zMin = -1e9f, float zMax = 1e9f );

    /**
     * @brief Turns the shape into triangles.
     * @param[in,out] mb     the builder
     * @param[in]     cells  grid cells along the longest side (the detail)
     * @param[in]     at     moved by this (the part's place in the builder)
     * @param[in]     yaw    turned about y by this first (rad)
     */
    void build( MeshBuilder &mb, int cells = 30, Vector3 at = {}, float yaw = 0.0f ) const;

    /** @return nothing added */
    bool empty() const { return m_prims.empty(); }

    /**
     * @brief The signed distance at a point (negative inside).
     * @param[in]  p    the point
     * @param[out] col  the colour there (may be null)
     * @return the distance (m)
     */
    float field( Vector3 p, Color *col = nullptr ) const;

private:
    /** @brief One primitive. */
    struct PrimS
    {
        int     m_type;        ///< 0 ellipsoid, 1 round cone, 2 box, 3 carved ellipsoid, 4 carved box
        Vector3 m_a, m_b;      ///< centre / ends
        Vector3 m_r;           ///< radii / (ra, rb, 0) / half extents (round in z of m_b)
        Matrix  m_inv;         ///< world to the primitive's frame (rotated ones)
        bool    m_rot;         ///< turned
        float   m_blend;       ///< smooth union
        Color   m_col;         ///< colour
        Vector3 m_lo, m_hi;    ///< bounds
    };
    /** @brief A paint. */
    struct PaintS
    {
        int     m_type;        ///< 0 ellipsoid, 1 below a height
        Vector3 m_c, m_r;      ///< region
        Matrix  m_inv;         ///< world to the region's frame
        float   m_soft;        ///< softness
        Color   m_col;         ///< colour
        float   m_zMin, m_zMax;   ///< the z range of a paintBelow
    };
    std::vector<PrimS>  m_prims;
    std::vector<PaintS> m_paints;

    /** @return a primitive's distance */
    static float primDist( const PrimS &q, Vector3 p );
};

/**
 * @brief A soft, unlit disc for the contact shadows (uv 0..1 across a unit square, LitModeE::DECAL).
 * @return the mesh
 */
Mesh makeShadowDisc();

}   // namespace evergreen
