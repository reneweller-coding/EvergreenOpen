/**
 * @file Terrain.h
 * @brief A hole made solid: the height grid, the surface map, the water levels and the trees, built from a HoleSpecS.
 *
 * Physics, the computer player and the scenery all read the same grid (heightAt, normalAt, surfaceAt,
 * waterLevelAt), so what the ball does is what the player sees. Nothing here needs a window or the GPU: the sim checks
 * build it too. Scenery (src/Scenery.h) makes the meshes from it.
 *
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "MathUtil.h"
#include "Obstacles.h"
#include "Surface.h"

#include <vector>

namespace evergreen
{

/**
 * @brief How a tree is drawn, and so how its crown meets the ball: the scenery draws the prototype of the form scaled by
 *        TreeS::m_scale, and the crown the ball meets (crownReach()) is measured off that prototype.
 */
enum class TreeFormE : int
{
    BROAD = 0,   ///< a round crown (the broadleaves; the scenery picks among its three and the landscape's accent tree)
    BIRCH,       ///< an airy crown of small blobs, a little higher and wider than a broadleaf's
    CONIFER,     ///< a cone of drooping tiers
    POPLAR,      ///< a tall, narrow column (the vineyard)
    WILLOW,      ///< a low round crown with a curtain of hanging twigs (the vineyard's water)
    PINE,        ///< a Scots pine: a long bare trunk, a flat crown on top (the heath)
    SEAPINE,     ///< a wind-bent pine: a leaning trunk, a low flat crown pushed to one side (the coast)
    JUNIPER      ///< a dark, narrow column standing in the heath's rough, dense down to the ground
};

/** @brief One tree. */
struct TreeS
{
    Vector3   m_pos;        ///< foot of the trunk (on the ground)
    float     m_height;     ///< total height (m)
    float     m_crown;      ///< crown radius at its widest (m)
    float     m_trunk;      ///< trunk radius (m)
    bool      m_conifer;    ///< a conifer (no leaves to drop, no squirrels; the conifer forms and the juniper)
    float     m_turn;       ///< turned about y (rad, for variety)
    int       m_variant;    ///< which of the prototype meshes
    TreeFormE m_form = TreeFormE::BROAD;   ///< how it is drawn and met
    Vector2   m_scale{};    ///< the prototype's scale across and up (the prototypes are 1 m tall)
    float     m_crownLo = 0.0f;    ///< the crown's bottom above the foot (m)
    float     m_crownHi = 0.0f;    ///< its top (m)
    float     m_crownTop = 0.0f;   ///< a column's radius at its top (m; POPLAR, JUNIPER)
    Vector2   m_crownOff{};        ///< the crown's middle off the trunk (x, z; the leaning pines, the willow)
    float     m_trunkTop = 0.0f;   ///< the trunk is solid up to here (m)
};

/**
 * @brief How far the crown reaches out from its middle at a height: a ball (broadleaves, birch, willow, the pines), a
 *        cone (conifers) or a column narrowing upwards (poplar, juniper).
 * @param[in] t  the tree
 * @param[in] y  the height above the tree's foot (m)
 * @return the radius there (m), 0 above or below the crown
 */
float crownReach( const TreeS &t, float y );

/**
 * @param[in] t  the tree
 * @return the crown's middle (for the cameras' and the water hint's sight lines)
 */
inline Vector3 crownMiddle( const TreeS &t )
{
    return { t.m_pos.x + t.m_crownOff.x, t.m_pos.y + 0.5f * ( t.m_crownLo + t.m_crownHi ), t.m_pos.z + t.m_crownOff.y };
}

/**
 * @param[in] theme  a landscape
 * @return the share of its broadleaves that are birches (the drawing and the ball agree on them)
 */
float birchShare( ThemeE theme );

/** @brief A point of the dense centre line. */
struct CentreS
{
    Vector2 m_pos;      ///< x, z
    float   m_width;    ///< fairway width
    float   m_height;   ///< terrain height on the line
    float   m_along;    ///< metres from the tee
};

/** @brief The solid hole. */
class Terrain
{
public:
    /** @brief The level reported where there is no water. */
    static constexpr float NoWater = -1.0e9f;

    /**
     * @brief Builds everything from the hole's data.
     * @param[in] hole  the hole
     */
    void build( const HoleSpecS &hole );

    /**
     * @brief How many threads build() shares the grid's rows among (the result is the same to the bit). The game: a few; the
     *        checks without a window: one, they run side by side as processes.
     * @param[in] n  at least 1
     */
    static void buildThreads( int n );

    /** @return a number made of every height, water level, surface and tree: equal terrains have equal numbers */
    unsigned long long fingerprint() const;

    /**
     * @brief The ground's height (bilinear in the grid; outside it the border's height).
     * @param[in] x  x
     * @param[in] z  z
     * @return y (m)
     */
    float heightAt( float x, float z ) const;

    /**
     * @brief The ground's normal.
     * @param[in] x  x
     * @param[in] z  z
     * @return unit normal
     */
    Vector3 normalAt( float x, float z ) const;

    /**
     * @brief The surface at a point (the nearest sample; outside the grid out of bounds).
     * @param[in] x  x
     * @param[in] z  z
     * @return the surface
     */
    SurfaceE surfaceAt( float x, float z ) const;

    /**
     * @brief The water level at a point.
     * @param[in] x  x
     * @param[in] z  z
     * @return the level, or NoWater
     */
    float waterLevelAt( float x, float z ) const;

    /**
     * @brief Along the hole for the fairway's mowing stripes.
     * @param[in] x  x
     * @param[in] z  z
     * @return metres from the tee along the centre line
     */
    float alongAt( float x, float z ) const;

    /**
     * @brief How far a point lies outside the fairway's edge.
     * @param[in] x  x
     * @param[in] z  z
     * @return metres (negative inside the fairway)
     */
    float fairwayEdgeAt( float x, float z ) const;

    /**
     * @brief The green's outline measure at a point.
     * @param[in] x  x
     * @param[in] z  z
     * @return < 1 on the green, 1 on its edge
     */
    float greenMeasure( float x, float z ) const;

    /** @return the trees */
    const std::vector<TreeS> &trees() const { return m_trees; }

    /**
     * @brief The trees whose trunk stands within a distance of a point (in xz).
     * @param[in]  x       x
     * @param[in]  z       z
     * @param[in]  radius  m
     * @param[out] out     their indices into trees()
     */
    void treesNear( float x, float z, float radius, std::vector<int> &out ) const;

    /** @return the solid things standing on the hole for a while (Obstacles.h; none after build()) */
    const std::vector<ObstacleS> &obstacles() const { return m_obstacles; }

    /**
     * @brief Puts solid things on the hole (the game, after build(); every ball worked out on it meets them).
     * @param[in] list  their bodies
     */
    void setObstacles( std::vector<ObstacleS> list ) { m_obstacles = std::move( list ); }

    /** @return the hole */
    const HoleSpecS &hole() const { return m_hole; }

    /**
     * @brief The current of the water at a point (rivers and streams).
     * @param[in] x  x
     * @param[in] z  z
     * @return its direction (x, z) times its strength 0..1; zero on still water, the sea and dry land
     */
    Vector2 flowAt( float x, float z ) const;

    /**
     * @param[in] x  x
     * @param[in] z  z
     * @return the water there is the sea (surf on its shore)
     */
    bool seaAt( float x, float z ) const;

    /**
     * @brief How far a point lies from the shore of the nearest water band.
     * @param[in] x  x
     * @param[in] z  z
     * @return metres (negative in the water; 1e6 without bands)
     */
    float bandDistance( float x, float z ) const;

    /**
     * @param[in] b  a band of the hole (0 .. hole().m_bands.size() - 1)
     * @return its water level
     */
    float bandLevel( size_t b ) const { return b < m_bandLevel.size() ? m_bandLevel[b] : NoWater; }

    /** @return the tee's middle on the ground */
    Vector3 tee() const;

    /** @return the hole (cup) on the green */
    Vector3 pin() const;

    /** @return the dense centre line from the tee to the green (every 2 m) */
    const std::vector<CentreS> &centreLine() const { return m_centre; }

    /**
     * @brief The point of the centre line a distance from the tee.
     * @param[in] along  metres
     * @return x, z
     */
    Vector2 centreAt( float along ) const;

    /**
     * @brief Where a point lies along the centre line.
     * @param[in] p  x, z
     * @return metres from the tee of the nearest centre-line point
     */
    float alongOf( Vector2 p ) const;

    /** @return the grid's lower corner (x, z) */
    Vector2 gridMin() const { return m_min; }
    /** @return the grid's upper corner (x, z) */
    Vector2 gridMax() const { return { m_min.x + m_cell * ( m_nx - 1 ), m_min.y + m_cell * ( m_nz - 1 ) }; }
    /** @return the grid's spacing (m) */
    float cell() const { return m_cell; }
    /** @return samples across */
    int nx() const { return m_nx; }
    /** @return samples along */
    int nz() const { return m_nz; }
    /** @return the lowest and highest ground of the grid */
    Vector2 heightRange() const { return m_range; }

    /**
     * @brief A grid sample's surface.
     * @param[in] i  column
     * @param[in] j  row
     * @return the surface
     */
    SurfaceE surfaceSample( int i, int j ) const { return static_cast<SurfaceE>( m_surface[idx( i, j )] ); }

    /**
     * @brief A grid sample's height.
     * @param[in] i  column
     * @param[in] j  row
     * @return y
     */
    float heightSample( int i, int j ) const { return m_height[idx( i, j )]; }

    /**
     * @brief A grid sample's water level.
     * @param[in] i  column
     * @param[in] j  row
     * @return the level or NoWater
     */
    float waterSample( int i, int j ) const { return m_water[idx( i, j )]; }

private:
    /** @brief A sample of a coarse field (every CoarseCell metres). */
    struct CoarseS
    {
        float m_edge = 1e6f;      ///< distance outside the fairway's edge
        float m_dist = 1e6f;      ///< distance from the centre line
        float m_along = 0.0f;     ///< along the centre line
        float m_height = 0.0f;    ///< the centre line's height there
        float m_path = 1e6f;      ///< distance from the path
        float m_stream = 1e6f;    ///< distance from a stream's line minus its half width (negative: in the water)
        float m_streamLevel = 0.0f;   ///< that stream's water level there
        float m_forest = 0.0f;    ///< 1 inside a forest band
        float m_band = 1e6f;      ///< distance from the nearest water band's shore (negative: in the water)
        float m_bandLevel = 0.0f; ///< that band's level
        float m_bandDepth = 0.0f; ///< its bed's depth
        float m_bandBank = 0.0f;  ///< its banks' width
        float m_flowX = 0.0f;     ///< the nearest water's current (x; rivers and streams)
        float m_flowZ = 0.0f;     ///< ... (z)
        float m_sea = 0.0f;       ///< 1: the nearest band is the sea
    };

    HoleSpecS            m_hole;          ///< a copy of the data
    std::vector<CentreS> m_centre;        ///< dense centre line
    Vector2              m_min{};         ///< grid corner
    float                m_cell = 0.5f;   ///< grid spacing
    int                  m_nx = 0, m_nz = 0;   ///< grid size
    std::vector<float>   m_height;        ///< heights
    std::vector<float>   m_water;         ///< water levels (NoWater)
    std::vector<unsigned char> m_surface; ///< SurfaceE
    std::vector<CoarseS> m_coarse;        ///< coarse fields
    Vector2              m_cmin{};        ///< coarse grid corner
    int                  m_cnx = 0, m_cnz = 0;   ///< coarse grid size
    std::vector<TreeS>   m_trees;         ///< the trees
    std::vector<ObstacleS> m_obstacles;   ///< the solid things put on it (setObstacles())
    std::vector<std::vector<int>> m_buckets;   ///< trees by 8 m cell
    int                  m_bnx = 0, m_bnz = 0;  ///< bucket grid size
    Vector2              m_range{};       ///< lowest, highest ground
    float                m_greenBase = 0.0f;    ///< the green's middle height
    std::vector<float>   m_pondLevel;     ///< per pond
    std::vector<float>   m_teeLevel;      ///< per tee
    std::vector<float>   m_bandLevel;     ///< per water band

    /** @return a grid index */
    size_t idx( int i, int j ) const { return static_cast<size_t>( j ) * m_nx + i; }

    /** @brief The coarse fields, interpolated. */
    CoarseS coarseAt( float x, float z ) const;

    /** @brief The terrain before greens, tees, bunkers and water are cut in. */
    float baseHeight( float x, float z ) const;
    /** @overload with the coarse fields already read at the place */
    float baseHeight( float x, float z, const CoarseS &c ) const;

    /** @brief The final height at a point (computed, not from the grid). */
    float computeHeight( float x, float z, const CoarseS &c ) const;

    /** @brief The surface at a point (computed). */
    SurfaceE computeSurface( float x, float z, const CoarseS &c ) const;

    /** @brief Places the trees. */
    void plantTrees();

    /**
     * @brief Gives every tree its form from the landscape (what the scenery draws and the ball meets), thins the woods
     *        beyond out of bounds as the landscape wants, plants the heath's junipers and the vineyard's willows at the
     *        water.
     */
    void dressTrees();

    /**
     * @brief Thins the trees that stand in the sight line from the tee to water near the line of play (water hidden
     *        behind them reads badly from the tee).
     */
    void thinSightLines();

    /** @brief The water bands into the coarse fields: distances, levels, the current. */
    void buildBands();
};

/**
 * @brief The outline measure of an ellipse with lobes (green, bunker, pond): < 1 inside, 1 on the edge.
 * @param[in] p       the point (x, z)
 * @param[in] centre  the middle
 * @param[in] radii   half extents
 * @param[in] angle   turned about y (deg)
 * @param[in] lobe    wobble of the outline
 * @param[in] phase   where the lobes sit (deg)
 * @return the measure
 */
float outlineMeasure( Vector2 p, Vector2 centre, Vector2 radii, float angle, float lobe, float phase = 0.0f );

}   // namespace evergreen
