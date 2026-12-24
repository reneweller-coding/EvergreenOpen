/**
 * @file Course.h
 * @brief The data of a course and its holes, and the course registry.
 *
 * A hole is data only (HoleSpecS): tees, a fairway centre line with widths and heights, the green's outline and its
 * undulation, bunkers, ponds and streams, tree groups and forest edges, gentle hills, a path, wind and par. Terrain
 * builds the height grid, the surface map and the trees from it; Scenery makes the meshes.
 *
 * Hole coordinates: metres, x across the hole (+x is the player's LEFT when looking from the tee towards the green),
 * z along it (+z from the tee towards the green), heights in y. The tee is usually near (0, 0).
 *
 * Adding a course: write src/Holes_<Name>.cpp with a function that returns a CourseSpecS and register it there with a
 * static CourseRegistrarS (see src/Holes_Lindenhain.cpp). Nothing else needs to change.
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>
#include <vector>

namespace evergreen
{

/** @brief A point of the fairway's centre line. */
struct FairwayPointS
{
    Vector2 m_pos;          ///< x, z (m)
    float   m_width;        ///< the fairway's full width here (m; 0: rough only, e.g. over a pond)
    float   m_height;       ///< the terrain's height on the centre line here (m)
};

/** @brief A tee box. */
struct TeeS
{
    Vector2 m_pos;               ///< its middle (x, z)
    float   m_raise = 0.4f;      ///< how far it stands above the terrain around (m)
    Vector2 m_size = { 6, 8 };   ///< width, length (m)
};

/** @brief A bump or a dip on the green (or anywhere on the terrain). */
struct BumpS
{
    Vector2 m_pos;      ///< centre (x, z)
    float   m_radius;   ///< its reach (m, Gaussian sigma times two)
    float   m_height;   ///< up (+) or down (-) (m)
};

/** @brief The green. */
struct GreenS
{
    Vector2            m_centre;                  ///< middle (x, z)
    Vector2            m_radii = { 13, 15 };      ///< half width (x) and half length (z) before the turn (m)
    float              m_angle = 0.0f;            ///< turned about y (deg)
    float              m_lobe = 0.0f;             ///< 0 an ellipse .. 0.25 a kidney/peanut outline
    float              m_lobePhase = 0.0f;        ///< where the lobes sit (deg)
    Vector2            m_pin;                     ///< the hole's position (x, z)
    Vector2            m_tilt = { 0.0f, -0.012f };   ///< slope of the green's plane (rise per metre in x, z)
    std::vector<BumpS> m_bumps;                   ///< undulations
    float              m_stripeAngle = 0.0f;      ///< the mowing stripes' direction (deg)
};

/** @brief A bunker: an outline like the green's, dug in. */
struct BunkerS
{
    Vector2 m_centre;            ///< middle (x, z)
    Vector2 m_radii;             ///< half extents (m)
    float   m_angle = 0.0f;      ///< turned about y (deg)
    float   m_lobe = 0.0f;       ///< outline wobble 0 .. 0.25
    float   m_depth = 0.7f;      ///< how deep (m)
};

/** @brief A pond: an elliptic hollow filled to a level. */
struct PondS
{
    Vector2 m_centre;          ///< middle (x, z)
    Vector2 m_radii;           ///< half extents (m)
    float   m_angle = 0.0f;    ///< turned about y (deg)
    float   m_lobe = 0.1f;     ///< outline wobble 0 .. 0.25
    float   m_depth = 1.6f;    ///< below the water level at the middle (m)
    float   m_inner = 0.0f;    ///< > 0: an island: inside this outline measure (0..1) the ground stays dry (island greens)
};

/** @brief A stream: a channel along a line, its water following the terrain down. */
struct StreamS
{
    std::vector<Vector2> m_path;          ///< the line (x, z)
    float                m_width = 5.0f;  ///< water width (m)
    float                m_depth = 0.9f;  ///< the channel's depth below the banks (m)
};

/** @brief A point of a water band's centre line. */
struct BandPointS
{
    Vector2 m_pos;      ///< x, z
    float   m_width;    ///< the water's full width here (m)
};

/**
 * @brief A river or the sea as one sheet of water: a band along a line with its widths and ONE level, a continuous
 *        shoreline (swaying a little), its bed dug below the level and its banks shaped into the terrain around
 *        (lowered or raised to the level over a width that grows with the height to make up). The ball reads it like
 *        a pond (penalty, drop). A river's current flows from the first point to the last (the water's ripples and
 *        glitter drift with it); the sea has surf at its shore instead.
 */
struct WaterBandS
{
    static constexpr float FromTerrain = -1.0e9f;   ///< m_level: take it from the terrain along the band

    std::vector<BandPointS> m_path;                 ///< the centre line, in the current's direction
    float                   m_level = FromTerrain;  ///< the water level (m); FromTerrain: the low quarter of the ground along both shores, less 0.35 m
    float                   m_depth = 2.4f;         ///< the bed below the level in the middle (m)
    float                   m_bank = 6.0f;          ///< the banks blend into the terrain over this much (m), plus 2.5 m per metre to make up
    float                   m_sway = 2.0f;          ///< the shoreline sways in and out by this much (m)
    float                   m_flow = 0.6f;          ///< the current, 0 still .. 1 brisk (the shader's drift; a river is gentle)
    bool                    m_sea = false;          ///< the sea: surf on the shore, no current
};

/** @brief Trees standing together. */
struct TreeGroupS
{
    Vector2 m_centre;            ///< middle (x, z)
    float   m_radius;            ///< reach (m)
    int     m_count;             ///< how many
    float   m_conifers = 0.2f;   ///< share of conifers 0..1
    float   m_height = 14.0f;    ///< typical height (m)
};

/** @brief A forest edge: a band of trees along a line, thick towards the outside. */
struct ForestEdgeS
{
    std::vector<Vector2> m_path;             ///< the edge's inner line (x, z)
    float                m_depth = 25.0f;    ///< how deep the band is (m), towards the side given by m_side
    float                m_side = 1.0f;      ///< +1: the band lies to the left of the path's direction, -1 right
    float                m_spacing = 6.0f;   ///< typical distance between trees (m)
    float                m_conifers = 0.3f;  ///< share of conifers
    float                m_height = 17.0f;   ///< typical height (m)
};

/**
 * @brief A spot for decoration or critters (benches, a bird house, a heron's bank, a squirrel's tree ...). The hole
 *        data only says where and what kind; the decor layers (src/Decor.h) decide what to put there.
 */
struct DecorSpotS
{
    Vector2     m_pos;              ///< x, z
    std::string m_kind;             ///< free tag, e.g. "bench", "birdhouse", "pond_bank", "picnic", "squirrels"
    float       m_angle = 0.0f;     ///< facing (deg about y, 0 towards +z)
};

/** @brief The hole's wind. */
struct HoleWindS
{
    float m_direction = 0.0f;   ///< where it blows TO, degrees from +z (the hole's direction) towards +x (left)
    float m_speed = 3.0f;       ///< mean speed (m/s)
    float m_gusts = 0.3f;       ///< 0 steady .. 1 very gusty
};

/** @brief Level ground at its own height with steep faces: a vineyard's terrace, a castle's rock (a rounded box). */
struct PlateauS
{
    Vector2 m_centre;             ///< middle (x, z)
    Vector2 m_half;               ///< half extents (m)
    float   m_angle = 0.0f;       ///< turned about y (deg)
    float   m_level = 0.0f;       ///< the ground's height (m, like the waypoints')
    Vector2 m_tilt{};             ///< its slope (rise per metre in x, z)
    float   m_face = 4.0f;        ///< the face blends into the ground around over this much (m)
    float   m_corner = 8.0f;      ///< the corners' radius (m)
};

/** @brief A round place without trees: a view, the ground a landmark stands on. */
struct ClearingS
{
    Vector2 m_centre;   ///< middle (x, z)
    float   m_radius;   ///< reach (m)
};

/**
 * @brief What makes a hole a master hole (one a course; Master.h): two ways to play it, the landmark one sees from the
 *        tee. The ways are the landing spots between the tee and the green; the map, the flyover, the sign at the tee
 *        and the measuring computer golfers (suite "master") all read them here.
 */
struct MasterS
{
    bool                   m_on = false;       ///< this is a master hole
    std::vector<Vector2>   m_safe;             ///< the safe way's landing spots
    std::vector<Vector2>   m_bold;             ///< the bold way's (the green's middle: straight at it)
    Vector2                m_gateA{};          ///< the bold stroke flies over the line from here ...
    Vector2                m_gateB{};          ///< ... to here (the water, the wood, the terrace's face)
    std::string            m_hintDe;           ///< the choice in a sentence (German)
    std::string            m_hintEn;           ///< ... (English)
    std::string            m_mark;             ///< the landmark ("temple", "boathouse" ...; MasterMarks.cpp)
    Vector2                m_markPos{};        ///< where it stands (x, z)
    float                  m_markAngle = 0.0f; ///< which way it faces (deg about y)
    std::vector<ClearingS> m_clear;            ///< no trees here
};

enum class ThemeE : int;

/** @brief One hole. */
struct HoleSpecS
{
    std::string                m_nameDe;          ///< its name (German)
    std::string                m_nameEn;          ///< ... (English)
    int                        m_par = 4;         ///< par
    std::vector<TeeS>          m_tees;            ///< tee boxes (the first is played)
    std::vector<FairwayPointS> m_fairway;         ///< the centre line from the tee to the green (heights too)
    std::vector<std::vector<FairwayPointS>> m_altFairways;   ///< more fairway strips (split fairways): their widths count, their heights do not
    GreenS                     m_green;           ///< the green
    std::vector<BunkerS>       m_bunkers;         ///< bunkers
    std::vector<PondS>         m_ponds;           ///< ponds
    std::vector<StreamS>       m_streams;         ///< streams
    std::vector<WaterBandS>    m_bands;           ///< rivers and the sea (one level each)
    std::vector<TreeGroupS>    m_treeGroups;      ///< groups of trees
    std::vector<ForestEdgeS>   m_forests;         ///< forest edges
    std::vector<BumpS>         m_hills;           ///< hills and hollows of the terrain
    std::vector<PlateauS>      m_plateaus;        ///< level ground with steep faces, over the hills (terraces)
    std::vector<Vector2>       m_path;            ///< a gravel path (x, z), empty: none
    std::vector<DecorSpotS>    m_decor;           ///< spots for decoration and critters (src/Decor.h)
    HoleWindS                  m_wind;            ///< wind
    float                      m_bounds = 60.0f;  ///< out of bounds this far from the centre line (m)
    float                      m_banks = 0.05f;   ///< the terrain rises this much per metre away from the fairway
    float                      m_roughness = 1.0f;   ///< how wavy the rough is (scales the terrain noise)
    unsigned                   m_seed = 1;        ///< trees' and terrain noise's seed
    ThemeE                     m_theme{};         ///< the course's landscape (the registry sets it): the trees' forms (Terrain)
    float                      m_woodConifers = 0.25f;   ///< the course's conifer share in the woods beyond out of bounds (the registry sets it)
    bool                       m_garden = false;   ///< the minigolf's clubhouse garden (its lawn lies under snow in winter)
    MasterS                    m_master;           ///< the course's master hole: its two ways and its landmark
};

/** @brief Light and mood of a course. */
enum class MoodE : int
{
    MORNING = 0,     ///< low cool sun, mist
    MIDDAY = 1,      ///< high bright sun
    AFTERNOON = 2,   ///< warm, golden, long shadows
    EVENING = 3      ///< low golden sun, pink horizon
};

/** @brief The landscape a course lies in: the graphics pick trees, ground, backdrop and small things from it. */
enum class ThemeE : int
{
    PARKLAND = 0,   ///< old broadleaf woods, meadows, ponds (Lindenhain)
    LAKES = 1,      ///< lakes in a conifer forest (Silbersee)
    LINKS = 2,      ///< dunes and heather by the sea, few trees, the sea as the backdrop (Duenenkamm)
    AUTUMN = 3,     ///< hilly beech woods in autumn colours (Goldbuche)
    ALPINE = 4,     ///< a mountain valley: flower meadows, a mountain brook, huts, peaks behind (Almwiese)
    ORCHARD = 5,    ///< an orchard in spring: cherry blossom, hedges, ponds with jetties (Kirschgarten)
    HEATH = 6,      ///< open heathland: purple heather, sandy paths, juniper, birch and pine groves, a moor pond (Heidekamp)
    VINEYARD = 7    ///< vine terraces above a river valley: rows of vines, dry-stone walls, a wine village, the river (Rebenhang)
};

/** @brief The look of a course, for the graphics (palette tints are multipliers; 1 leaves the default). */
struct CourseLookS
{
    ThemeE m_theme = ThemeE::PARKLAND;             ///< the landscape
    Color m_grassTint = { 255, 255, 255, 255 };    ///< multiplies the grass colours
    Color m_foliageTint = { 255, 255, 255, 255 }; ///< multiplies the trees' leaves
    Color m_skyTint = { 255, 255, 255, 255 };     ///< multiplies the sky
    Color m_waterTint = { 255, 255, 255, 255 };   ///< multiplies the water
    float m_conifers = 0.25f;                      ///< the share of conifers in the course's woods (0..1)
    float m_mist = 0.0f;                           ///< ground mist, 0 none .. 1 thick
    float m_leafFall = 0.0f;                       ///< falling leaves or petals, 0 .. 1
    float m_sunHeight = 0.5f;                      ///< 0 low .. 1 high (overrides the mood's when >= 0; < 0 unused)
};

/** @brief A course. */
struct CourseSpecS
{
    std::string            m_id;                        ///< short id ("lindenhain"; settings keys)
    std::string            m_nameDe;                    ///< shown name (German)
    std::string            m_nameEn;                    ///< ... (English)
    std::string            m_blurbDe;                   ///< a line about it (German)
    std::string            m_blurbEn;                   ///< ... (English)
    MoodE                  m_mood = MoodE::AFTERNOON;   ///< light
    CourseLookS            m_look;                      ///< palette, tree mix, mist for the graphics
    int                    m_order = 0;                 ///< sorts the registry (0 first)
    std::vector<HoleSpecS> m_holes;                     ///< the holes
};

/** @brief Registers a course from a static object in the course's own file. */
struct CourseRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] make  builds the course (called once, the first time the registry is used)
     */
    explicit CourseRegistrarS( CourseSpecS ( *make )() );
};

/** @return how many courses there are */
int courseCount();

/**
 * @param[in] i  0 .. courseCount() - 1 (clamped)
 * @return the course
 */
const CourseSpecS &course( int i );

/**
 * @param[in] hole  a hole
 * @return its name in the language in use
 */
const char *holeName( const HoleSpecS &hole );

/**
 * @param[in] c  a course
 * @return its name in the language in use
 */
const char *courseName( const CourseSpecS &c );

/**
 * @param[in] hole  a hole
 * @return its length along the centre line from the first tee to the pin (m)
 */
float holeLength( const HoleSpecS &hole );

}   // namespace evergreen
