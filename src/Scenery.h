/**
 * @file Scenery.h
 * @brief The meshes of a hole, made from its Terrain: the ground in chunks (finer on and around the green), the
 *        water, the trees (a few prototypes drawn instanced), the flag and the cup, the tee markers, and the
 *        backdrop that closes the horizon (rising wooded hills with their own trees, far blue ridges).
 * @author Rene Weller
 */
#pragma once

#include "Foliage.h"
#include "Grass.h"
#include "Renderer.h"
#include "Season.h"
#include "Terrain.h"
#include "Weather.h"

#include <cmath>
#include <vector>

namespace evergreen
{

/** @brief A hole's meshes. */
class Scenery
{
public:
    /**
     * @brief Builds everything for a hole (needs the GPU).
     * @param[in] terrain  the hole
     * @param[in] quality  0 low .. 2 high (the ground's spacing, the backdrop's trees)
     */
    void build( const Terrain &terrain, int quality );

    /** @brief Frees the meshes. */
    void unload();

    /**
     * @brief Draws the hole.
     * @param[in,out] r       the renderer (inside begin()/end() or a shadow pass)
     * @param[in]     camera  where from (chunks behind it are skipped)
     */
    void draw( Renderer &r, const Camera3D &camera ) const;

    /**
     * @brief Draws the water (blended; after everything opaque).
     * @param[in,out] r  the renderer
     */
    void drawWater( Renderer &r ) const;

    /**
     * @brief The water's mirror for this frame (high quality): picks the pond nearest to what the camera looks at
     *        and has the renderer draw the hole turned over about its level. Call between the shadow pass and begin().
     * @param[in,out] r       the renderer
     * @param[in]     camera  the view
     * @param[in]     light   the light
     * @param[in]     time    seconds
     * @param[in]     wind    as Renderer::begin()
     */
    void reflect( Renderer &r, const Camera3D &camera, const LightS &light, float time, Vector3 wind ) const;

    /**
     * @brief The wind the flag blows in.
     * @param[in] wind  the air's velocity (m/s)
     */
    void setWind( Vector3 wind )
    {
        m_flagYaw = std::atan2( -wind.z, wind.x );
        weatherSetWind( wind );   // the weather's drifting things (Effects.cpp) blow with it
    }

    /** @return the backdrop's height at a point outside the hole's grid (for cameras) */
    float backdropHeight( float x, float z ) const;

    /**
     * @brief The course's mood for the next build(): the sun the tree shade is baked for, and the accent trees
     *        (morning: blossom, midday: golden robinias, afternoon: copper beeches, evening: autumn colours).
     * @param[in] mood  the mood
     */
    void setMood( MoodE mood ) { m_mood = mood; }

    /**
     * @brief The course's look for the next build(): the landscape (trees, ground, rough plants, backdrop, props) and
     *        the tints. Also makes it the active look (activeLook(): the effects read it).
     * @param[in] look  the look (resolveLook() of the course's)
     */
    void setLook( const CourseLookS &look );

    /**
     * @brief The season for the next build() (Season.h): the palette, the trees (bare and snowy in winter), the
     *        ground's snow and frost, the ice on the ponds. Also makes it the active season (activeSeason()). The hole's
     *        place in the course puts a clubhouse behind the first tee and the last green.
     * @param[in] season  the season
     * @param[in] hole    the hole's index on the course (0-based)
     * @param[in] holes   how many holes the course has
     */
    void setSeason( SeasonE season, int hole, int holes );

    /**
     * @brief Winter only: the mown grass lies under snow too. In a round it is cleared and frosted; the view from the
     *        clubhouse (nobody plays there) and the minigolf's garden keep their snow.
     * @param[in] on  the mown grass under snow
     */
    void setLawnSnow( bool on ) { m_lawnSnow = on; }

    /**
     * @param[out] at  where the clubhouse stands (the first and the last hole)
     * @return the hole has it
     */
    bool clubhouseAt( Vector3 &at ) const
    {
        at = m_clubAt;
        return m_club;
    }

    /** @return the season the scenery is built for */
    SeasonE season() const { return m_season; }

    /** @return the look the scenery is built for */
    const CourseLookS &look() const { return m_look; }

    /**
     * @brief The vertices of a tree or plant prototype as built for the look, mood and season set (makes no meshes,
     *        needs no window): for the checks that the ball meets the crowns as they are drawn.
     * @param[in] proto  ProtoE
     * @return its vertices (1 m tall, standing at the origin)
     */
    std::vector<Vector3> prototypeShape( int proto );

    /**
     * @param[in] t  a tree of the hole
     * @return the prototype it is drawn with (ProtoE; scaled by its m_scale, turned by its m_turn)
     */
    int prototypeOf( const TreeS &t ) const;

    /** @brief The tree and plant prototypes (index into the instance lists). */
    enum ProtoE : int
    {
        BROAD_A = 0, BROAD_B, BROAD_C, CONIFER_A, CONIFER_B, BIRCH, ACCENT, BUSH, TUFT, REED, BROAD_FAR, CONIFER_FAR,
        HEATHER, FLOWERS, BLOSSOM_FAR, HEDGE, VINE, WALL, VINE_FAR, PROTO_COUNT
    };

private:
    /** @brief A piece of ground. */
    struct ChunkS
    {
        Mesh        m_mesh = {};   ///< indexed
        BoundingBox m_box{};       ///< its extent
    };

    const Terrain      *m_terrain = nullptr;
    std::vector<ChunkS> m_chunks;
    Mesh                m_water = {};
    Mesh                m_backdrop = {};
    Mesh                m_trees[PROTO_COUNT] = {};      ///< see ProtoE
    Mesh                m_lod[PROTO_COUNT] = {};        ///< cheaper far versions (empty: the prototype has none)
    Mesh                m_shade[PROTO_COUNT] = {};      ///< what the shadow map gets of the trees of leaf clusters
    bool                m_leafy[PROTO_COUNT] = {};      ///< the prototype is a tree of leaf clusters (Foliage.h, Renderer::drawFoliage())
    bool                m_solidShade[PROTO_COUNT] = {}; ///< ... whose shadow has no gaps (foliageSolidShade())
    std::vector<Matrix> m_instances[PROTO_COUNT];       ///< per prototype (the build's; the trees then live in m_cells)
    /** @brief The trees of a patch of land (culled and given their far versions as a whole). */
    struct TreeCellS
    {
        Vector3             m_centre{};                  ///< the middle of what stands in it
        float               m_radius = 0.0f;             ///< a ball round all of it
        std::vector<Matrix> m_at[PROTO_COUNT];           ///< per prototype
    };
    std::vector<TreeCellS>      m_cells;
    mutable std::vector<Matrix> m_drawNear[PROTO_COUNT], m_drawFar[PROTO_COUNT];   ///< this pass's visible trees
    /** @brief Grass tufts of a patch of ground (drawn only near the camera). */
    struct TuftCellS
    {
        Vector2             m_centre{};
        std::vector<Matrix> m_at;        ///< grass tufts
        std::vector<Matrix> m_flowers;   ///< flower clumps
        std::vector<Matrix> m_heather;   ///< heather cushions
        GrassRunS           m_runs
            [Grass::
                 PlantKinds];   ///< with the new grass: where each kind lies in Grass's buffers (the lists are empty)
    };
    std::vector<TuftCellS> m_tufts;
    Grass                  m_grass;   ///< the ground's fields and the blades (Grass.h)
    /** @brief A sheet of water at one level (the mirror's choice). */
    struct PoolS
    {
        float   m_level = 0.0f;   ///< its level
        Vector2 m_centre{};       ///< its middle (x, z)
        float   m_area = 0.0f;    ///< m^2
    };
    std::vector<PoolS>  m_pools;
    Mesh                m_village = {};                 ///< houses and a church on the backdrop
    Mesh                m_lilies = {};                  ///< water lilies
    Mesh                m_props = {};                   ///< huts, fences, the lighthouse, sailboats, hedges' posts
    Mesh                m_sea = {};                     ///< the sea (LINKS) or a far lake (LAKES), drawn with the water
    Mesh                m_windows = {};                 ///< the houses' and the clubhouse's windows, the lanterns' lamps (lit at dusk)
    Mesh                m_lanterns = {};                ///< the lanterns' posts by the tee, the clubhouse
    std::vector<Vector3> m_glows;                       ///< where a warm halo shows at dusk (lanterns, lit windows)
    std::vector<float>  m_glowSize;                     ///< each halo's radius (m)
    SeasonE             m_season = SeasonE::SUMMER;     ///< the season
    Vector3             m_clubAt{};                     ///< where the clubhouse stands (m_club)
    bool                m_club = false;                 ///< the hole has the clubhouse (the first and the last)
    int                 m_hole = 0, m_holes = 18;       ///< the hole's index on the course and the course's length
    CourseLookS         m_look;                         ///< the landscape and its tints
    float               m_seaLevel = -1e9f;             ///< the sea's or far lake's level (-1e9: none)
    Texture2D           m_mask = {};                    ///< the ground's masks (Renderer::setGround)
    MoodE               m_mood = MoodE::AFTERNOON;
    int                 m_quality = 2;
    Mesh                m_pole = {}, m_flag = {}, m_cup = {}, m_marker = {};
    Matrix              m_flagAt{}, m_cupAt{};
    Matrix              m_markers[2]{};
    float               m_flagYaw = 0.0f;   ///< the flag turned to blow downwind
    bool                m_ready = false;
    bool                m_lawnSnow = false;   ///< winter: the mown grass under snow too (setLawnSnow())

    /** @brief Builds the ground chunks. */
    void buildGround( int quality );
    /** @brief Builds the water. */
    void buildWater();
    /** @brief Builds the backdrop and its trees. */
    void buildBackdrop( int quality );
    /** @brief Builds the tree prototypes. */
    void buildTrees();
    /**
     * @brief Whether a prototype grows leaf clusters here (the landscape, the season, the graphics), and how.
     * @param[in]  proto  ProtoE
     * @param[out] spec   the tree to build
     * @return it does
     */
    bool foliageOf( int proto, FoliageSpecS &spec ) const;
    /** @brief Builds the trees of leaf clusters in place of the plain ones (near, far and shadow versions). */
    void buildFoliageTrees();
    /** @brief Places bushes, grass tufts, reeds and water lilies. */
    void buildPlants();
    /** @brief Builds the theme's props (huts, fences, the lighthouse, sailboats) and the sea. */
    void buildProps( const std::vector<Vector3> &sites );
    /** @brief Finds the clubhouse's place (the first and the last hole): a clearing out of play behind the tee or the green. */
    void findClubhouse();
    /** @brief Builds the lanterns by the tee and the clubhouse (first and last hole). */
    void buildLanterns();
    /** @brief Builds the far versions of the trees and bushes (fewer, coarser blobs and tiers). */
    void buildLods();
    /** @brief Sorts the trees into cells (culling, far versions). */
    void buildCells();
    /**
     * @brief Draws the trees of the cells in view, near ones as they are, far ones in their far versions.
     * @param[in,out] r       the renderer
     * @param[in]     eye     where the distances count from
     * @param[in]     shadow  the shadow pass (no backdrop trees, reeds, hedges)
     * @param[in]     allFar  every tree in its far version (the water's mirror)
     */
    void drawTrees( Renderer &r, Vector3 eye, bool shadow, bool allFar ) const;
    /**
     * @brief Draws the grass tufts, the flowers and the heather near the camera.
     * @param[in,out] r       the renderer
     * @param[in]     camera  the view
     */
    void drawPlants( Renderer &r, const Camera3D &camera ) const;
    BoundingBox         m_seaBox{};                     ///< the sea's extent (the mirror's choice)
    Vector2             m_flowDir = { 0.0f, 1.0f };     ///< the river's current (the vineyard's valley; the water shader's drift)
    /** @brief Places the vine rows ("vines" spots), the dry-stone walls ("wall") and the extra heather ("heather"). */
    void buildSpots();
    Mesh                 m_barge = {}, m_bargeLit = {};   ///< the river barge and its wheelhouse's windows (lit at dusk)
    std::vector<Vector3> m_bargePath;                     ///< its way at the water's level: it glides up and down it
    float                m_bargeScale = 1.0f;             ///< its size (smaller on the hole's own river)
    /**
     * @brief Where the barge is: up the river, a slow turn at the end, down again, a turn.
     * @param[in] time  seconds
     * @return its transform
     */
    Matrix bargeAt( double time ) const;
    /** @return the prototype a tree is drawn with (the palette's vineyard flag and accent share given) */
    int protoOf( const TreeS &t, bool vineyard, float accentShare ) const;
    int                  m_capture = -1;                  ///< prototypeShape(): the prototype buildTrees() keeps as vertices (no meshes)
    std::vector<Vector3> m_captured;                      ///< ... its vertices
};

/**
 * @param[in] theme  a landscape
 * @return a look that shows it off (tints, conifer share, mist, leaf fall, sun height): the defaults the env
 *         override EVERGREEN_THEME uses
 */
CourseLookS themeLook( ThemeE theme );

/**
 * @brief The look a course is drawn with: its own, or with EVERGREEN_THEME=0..7 set, themeLook() of that theme (to
 *        judge every landscape on the holes there are).
 * @param[in] look  the course's look
 * @return the look to use
 */
CourseLookS resolveLook( const CourseLookS &look );

/** @return the look of the hole being shown (set by Scenery::setLook(); the effects read it) */
const CourseLookS &activeLook();

/**
 * @param[in] t  a broadleaf or a birch of the hole drawn now
 * @param[in] u  which of its leaves 0..1
 * @return a leaf's (or petal's) colour, as its crown has them: what the effects let fall
 */
Color leafColorOf( const TreeS &t, float u );

}   // namespace evergreen
