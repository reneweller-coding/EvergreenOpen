/**
 * @file Grass.h
 * @brief The grass of a hole: what its ground's shader and its blades read (edges as distance fields, the stripes, the
 *        wild grass's colour and height), the blades laid out round the camera, the places where the grass is pressed
 *        down. It only looks at the Terrain: where the ball lies and rolls stays the Terrain's.
 *
 * The blades are one tile of 4 m, drawn again and again over the ground in view (instanced); the vertex stage puts every
 * blade on the ground, gives it the height and the colour of the place and sinks the higher ranks as the distance grows
 * (GrassShaders.h). Nothing is worked out per blade on the CPU, and nothing is placed when a hole is built.
 *
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "MeshBuilder.h"
#include "Renderer.h"
#include "Rng.h"
#include "Season.h"
#include "Terrain.h"

#include <functional>
#include <vector>

namespace evergreen
{

/** @brief How a landscape's grass looks (grassLook()). */
struct GrassLookS
{
    bool    m_on = true;                       ///< the hole has this grass (else the older ground alone: the garden)
    Color   m_fairway{}, m_green{};            ///< the mown grass
    Color   m_semi{}, m_rough{}, m_forest{};   ///< the wild grass, from short to tall, and the woods' floor
    Color   m_bank{}, m_shore{};               ///< the ground under water and the pale strip beside it (the Scenery's)
    float   m_stripes = 1.0f;                  ///< the mowing stripes' contrast
    float   m_semiTall = 0.07f, m_roughTall = 0.17f, m_forestTall = 0.10f;   ///< the blades' height (m)
    Vector3 m_tip = { 1.3f, 1.25f, 1.05f };      ///< the wild blades' tips over the ground's colour
    float   m_tousled = 0.8f;                    ///< how much the wild ground shows its tufts from afar 0..1
    Vector3 m_straw = { 0.72f, 0.66f, 0.36f };   ///< a blade gone to straw
    float   m_strawShare = 0.05f;                ///< how many are 0..1
    Vector3 m_bloom = { 0.7f, 0.45f, 0.66f };    ///< the heather's spikes
    float   m_bloomShare = 0.0f;                 ///< how many of its sprigs are in flower 0..1
    float   m_heather = 0.0f;                    ///< how much heather stands in the rough 0..1
    bool    m_heatherPatches = false;            ///< ... only in big patches (the coast), not everywhere (the heath)
    Color   m_flower[3] = { { 250, 247, 235, 255 }, { 255, 219, 64, 255 }, { 219, 140, 199, 255 } };   ///< the blossoms
    float   m_blossoms = 0.05f;   ///< how many of the blades carry one where the landscape's flowers grow 0..1
    Color   m_leaf[3] = { { 219, 143, 41, 255 }, { 189, 77, 31, 255 }, { 230, 189, 77, 255 } };   ///< what lies in it
    float   m_leaves = 0.10f;   ///< how many of the blades are such a leaf (petal) where they lie thick 0..1
    Color   m_between = { 120, 104, 70, 255 };   ///< the ground between the clumps
    float   m_clumps = 0.0f;                     ///< how much the wild grass stands in clumps 0..1
    float   m_dew = 0.0f;                        ///< dew drops on the blades 0..1
    Color   m_sedge = { 78, 122, 52, 255 };      ///< the tall grass along the water
    float   m_sedgeTall = 0.0f;                  ///< ... its height (m; 0: none)
};

/** @brief What the Scenery knows of a place on the ground (Grass::build() asks for it). */
struct GrassSpotS
{
    float m_foot = 1.0f;    ///< the shade at the trees' feet 0..1
    float m_sun = 1.0f;     ///< the trees' baked sun shadow 0..1
    float m_shore = 0.0f;   ///< how much of the pale strip along the water lies there: no grass on it 0..1
    float m_damp = 0.0f;    ///< the damp ground beside it where tall grass stands 0..1
};

/**
 * @param[in] theme   a landscape
 * @param[in] season  the season shown
 * @return its grass
 */
GrassLookS grassLook( ThemeE theme, SeasonE season );

/**
 * @brief A tuft of broad bent blades one unit tall, among the shorter ones (single-sided: drawn with both sides on).
 * @param[in,out] mb   the builder
 * @param[in]     lo   the foot's colour
 * @param[in]     hi   the tips' colour
 * @param[in]     rng  jitter
 */
void grassTuft( MeshBuilder &mb, Color lo, Color hi, Rng &rng );

/** @brief Forgets the places pressed down (once a frame, before the first grassPress()). */
void grassRelease();

/**
 * @brief Presses the grass down along a line for this frame (at most GrassPresses lines; more are ignored).
 * @param[in] from    one end (y is not looked at)
 * @param[in] to      the other end (the same point: a round place)
 * @param[in] radius  how far to either side (m); the grass rises again over its outer half
 * @param[in] keep    the height that stays 0..1
 * @param[in] lean    how far the blades lean out of the way 0..1
 */
void grassPress( Vector3 from, Vector3 to, float radius, float keep, float lean );

/**
 * @brief Runs over rows (or blocks) on a few threads; they must not depend on each other.
 * @param[in] rows  how many
 * @param[in] row   does one
 */
void overRows( int rows, const std::function<void( int )> &row );

/**
 * @brief A ball's nest: the blades beside it lean out of the way, towards the camera they stay low, so it is found from
 *        wherever the camera stands. It opens as the ball comes down to the ground.
 * @param[in] terrain  the hole
 * @param[in] eye      the camera
 * @param[in] ball     the ball
 */
void grassNest( const Terrain &terrain, Vector3 eye, Vector3 ball );

/**
 * @brief The places a round presses down: the ball's nest and the calm ground round it (no blossoms, petals or leaves,
 *        less snow: nothing there looks like a ball), the golfer's feet, the line of a putt over short grass.
 * @param[in] terrain  the hole
 * @param[in] eye      the camera
 * @param[in] ball     the ball
 * @param[in] golfer   the golfer's place on the ground; nullptr: nobody stands there
 * @param[in] putting  a putt is being set up or runs
 */
void grassRound( const Terrain &terrain, Vector3 eye, Vector3 ball, const Vector3 *golfer, bool putting );

/** @brief The grass of the hole being shown. */
class Grass
{
public:
    static constexpr int PlantKinds = 3;   ///< tufts, flowers, heather

    /**
     * @brief Works out what the shaders read of a hole and puts it on the GPU.
     * @param[in] terrain  the hole
     * @param[in] look     the landscape's grass
     * @param[in] quality  0 low (no blades) .. 2 high
     * @param[in] spot     what the Scenery knows of a place (x, z)
     */
    void build( const Terrain &terrain, const GrassLookS &look, int quality,
                const std::function<GrassSpotS( float, float )> &spot );

    /**
     * @brief The lanterns that shine on the blades (after build(); the ground has its own pools of light, Night.cpp).
     * @param[in] lamps   their feet
     * @param[in] radius  how far their light reaches (m)
     */
    void setLamps( const std::vector<Vector3> &lamps, float radius );

    /** @brief Frees it. */
    void unload();

    /**
     * @param[in] x  x
     * @param[in] z  z
     * @return the mowing stripes' coordinate there: every whole number a new stripe along the hole (the tee's are narrower)
     */
    float stripeAt( float x, float z ) const;

    /** @return the hole has the new grass */
    bool on() const { return m_on; }

    /** @brief Hands the renderer what the ground, the blades and the plants read (before either is drawn). */
    void bind( Renderer &r ) const;

    /**
     * @brief Puts the plants of a kind on the GPU (after build(); they stay where they are).
     * @param[in] kind    which one (0 .. PlantKinds - 1)
     * @param[in] plants  one matrix a plant
     */
    void setPlants( int kind, const std::vector<Matrix> &plants );

    /**
     * @brief Draws some of the plants of a kind.
     * @param[in,out] r     the renderer
     * @param[in]     kind  which one
     * @param[in]     mesh  what one looks like
     * @param[in]     runs  which of them (setPlants()'s order)
     */
    void drawPlants( Renderer &r, int kind, const Mesh &mesh, const std::vector<GrassRunS> &runs ) const;

    /**
     * @brief Draws the blades round the camera (before the ground: what they hide is not shaded twice).
     * @param[in,out] r       the renderer
     * @param[in]     camera  the view
     */
    void draw( Renderer &r, const Camera3D &camera ) const;

private:
    const Terrain               *m_terrain = nullptr;                      ///< the hole
    bool                         m_on = false;                             ///< it has the new grass
    GrassLookS                   m_look;                                   ///< how it looks
    int                          m_quality = 2;                            ///< 0 low .. 2 high
    Texture2D                    m_grid = {}, m_tone = {}, m_field = {};   ///< see GrassShaders.h
    Mesh                         m_near = {}, m_far = {};   ///< the tile: bent blades, and plain ones for the distance
    std::vector<float>           m_gridData;                ///< grassGrid's values (setLamps() adds to them)
    std::vector<char>            m_bare;                    ///< per tile of the hole: what grows on it
    std::vector<Vector2>         m_line;                    ///< the hole's centre line, a point every metre
    float                        m_teeTo = 0.0f;            ///< the last tee ends here along the hole (m)
    int                          m_tilesX = 0, m_tilesZ = 0;   ///< how many tiles the hole has
    unsigned                     m_plants[PlantKinds] = {};    ///< the plants' instances
    unsigned                     m_tileBuf[3] = {};            ///< the tiles' instances: one buffer a frame, in turn
    mutable int                  m_frame = 0;                  ///< ... which one
    mutable std::vector<Vector4> m_draw[12], m_tiles;          ///< this frame's tiles by how much of the tile is drawn
};

}   // namespace evergreen
