/**
 * @file Scenery.cpp
 * @brief Meshes of a hole.
 * @author Rene Weller
 */
#include "Scenery.h"

#include "Ball.h"
#include "Fishing.h"
#include "MeshBuilder.h"
#include "Night.h"
#include "Rng.h"
#include "WaterHint.h"
#include "Xmas.h"
#include "XmasProps.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>

namespace evergreen
{

namespace
{

/** @brief Vertices and indices of an indexed mesh being built. */
struct IndexedS
{
    std::vector<float>          m_pos, m_nrm, m_uv, m_uv2;
    std::vector<unsigned char>  m_col;
    std::vector<unsigned short> m_idx;

    /** @return the mesh on the GPU */
    Mesh upload() const
    {
        Mesh m = {};
        m.vertexCount = static_cast<int>( m_pos.size() / 3 );
        m.triangleCount = static_cast<int>( m_idx.size() / 3 );
        if ( m.vertexCount == 0 ) return m;
        auto copy = []( const auto &v )
        {
            using T = typename std::decay_t<decltype( v )>::value_type;
            T *p = static_cast<T *>( MemAlloc( static_cast<unsigned>( v.size() * sizeof( T ) ) ) );
            std::memcpy( p, v.data(), v.size() * sizeof( T ) );
            return p;
        };
        m.vertices = copy( m_pos );
        m.normals = copy( m_nrm );
        m.texcoords = copy( m_uv );
        m.texcoords2 = copy( m_uv2 );
        m.colors = copy( m_col );
        m.indices = copy( m_idx );
        UploadMesh( &m, false );
        return m;
    }
};

/**
 * @brief Adds a rough sphere (a crown's blob) with normals bent towards the crown's middle (soft, round light).
 *        Alpha carries how far out on the crown a point lies (the shader's ambient occlusion).
 * @param[in,out] mb      the builder
 * @param[in]     c       its centre
 * @param[in]     r       radius
 * @param[in]     squash  vertical scale
 * @param[in]     crown   the crown's middle
 * @param[in]     radius  the crown's radius (for the colour ramp and the occlusion)
 * @param[in]     lo      colour at the bottom
 * @param[in]     hi      colour at the top
 * @param[in]     rng     jitter
 * @param[in]     rings   rings
 * @param[in]     segs    segments
 */
void blob( MeshBuilder &mb, Vector3 c, float r, float squash, Vector3 crown, float radius, Color lo, Color hi, Rng &rng,
           int rings = 7, int segs = 10 )
{
    std::vector<Vector3> p( ( rings + 1 ) * ( segs + 1 ) );
    for ( int i = 0; i <= rings; ++i )
        for ( int j = 0; j <= segs; ++j )
        {
            const float th = Pi * i / rings, ph = 2.0f * Pi * ( j % segs ) / segs;
            const float k = ( i == 0 || i == rings ) ? 1.0f : 1.0f + rng.range( -0.07f, 0.07f );
            p[i * ( segs + 1 ) + j] = c + Vector3{ std::sin( th ) * std::cos( ph ) * r * k, std::cos( th ) * r * squash * k,
                                                   std::sin( th ) * std::sin( ph ) * r * k };
        }
    for ( int j = 0; j < segs; ++j ) p[0 * ( segs + 1 ) + j] = p[0], p[rings * ( segs + 1 ) + j] = p[rings * ( segs + 1 )];
    for ( int i = 0; i <= rings; ++i ) p[i * ( segs + 1 ) + segs] = p[i * ( segs + 1 )];
    auto vtx = [&]( Vector3 q )
    {
        const Vector3 n = Vector3Normalize( Vector3Normalize( q - c ) * 0.35f + Vector3Normalize( q - crown + Vector3{ 0, 0.02f, 0 } ) * 0.65f );
        const float   t = clampf( ( q.y - ( crown.y - radius * 0.8f ) ) / ( radius * 1.6f ), 0.0f, 1.0f );
        Color         col = mixColor( lo, hi, 0.15f + 0.7f * t );
        col.a = static_cast<unsigned char>( 255.0f * clampf( ( Vector3Distance( q, crown ) / radius - 0.35f ) / 0.65f, 0.0f, 1.0f ) );
        mb.vertex( q, n, col );
    };
    for ( int i = 0; i < rings; ++i )
        for ( int j = 0; j < segs; ++j )
        {
            const Vector3 a = p[i * ( segs + 1 ) + j], b = p[i * ( segs + 1 ) + j + 1];
            const Vector3 d = p[( i + 1 ) * ( segs + 1 ) + j], e = p[( i + 1 ) * ( segs + 1 ) + j + 1];
            vtx( a ), vtx( b ), vtx( e );
            vtx( a ), vtx( e ), vtx( d );
        }
}

/** @brief A round broadleaf crown: a core, a ring of blobs, a few on top. */
void broadCrown( MeshBuilder &mb, Vector3 crown, float radius, float squash, int ring, Color lo, Color hi, Rng &rng, bool far )
{
    const int rings = far ? 4 : 7, segs = far ? 6 : 10;
    blob( mb, crown, radius * 0.72f, squash, crown, radius, lo, hi, rng, rings, segs );
    for ( int k = 0; k < ring; ++k )
    {
        const float   a = 2.0f * Pi * k / ring + rng.range( -0.25f, 0.25f );
        const float   r = radius * rng.range( 0.42f, 0.55f );
        const Vector3 c = crown + Vector3{ std::cos( a ) * radius * 0.55f, rng.range( -0.25f, 0.25f ) * radius * squash, std::sin( a ) * radius * 0.55f };
        blob( mb, c, r, squash, crown, radius, lo, hi, rng, rings, segs );
    }
    if ( far ) return;
    for ( int k = 0; k < 3; ++k )
    {
        const float   a = 2.0f * Pi * k / 3 + rng.range( 0.0f, 1.0f );
        const Vector3 c = crown + Vector3{ std::cos( a ) * radius * 0.25f, radius * squash * 0.5f, std::sin( a ) * radius * 0.25f };
        blob( mb, c, radius * rng.range( 0.38f, 0.48f ), squash, crown, radius, lo, hi, rng, rings, segs );
    }
}

/**
 * @brief A conifer's tier: a cone with a jagged, drooping rim of branch tips. The flanks bulge out through a middle
 *        ring (no big flat faces up close) and each branch tip droops on its own.
 */
void conTier( MeshBuilder &mb, float y0, float height, float r, int sides, Color lo, Color hi, Color under, Rng &rng )
{
    const Vector3 tip = { 0, y0 + height, 0 };
    std::vector<Vector3> rimP( sides + 1 ), midP( sides + 1 );
    for ( int i = 0; i <= sides; ++i )
    {
        const int   k = i % sides;
        const float a = 2.0f * Pi * k / sides + ( k % 2 ) * 0.04f;
        const float tipOut = k % 2 == 0 ? rng.range( 0.92f, 1.08f ) : rng.range( 0.66f, 0.8f );
        const float droop = ( k % 2 == 0 ? rng.range( 0.08f, 0.16f ) : 0.0f ) * r;
        rimP[i] = { std::cos( a ) * r * tipOut, y0 - droop, std::sin( a ) * r * tipOut };
        const float am = a + Pi / sides;
        const float mr = r * 0.56f * rng.range( 0.95f, 1.12f );
        midP[i] = { std::cos( am ) * mr, y0 + height * 0.46f, std::sin( am ) * mr };
        if ( i == sides ) rimP[i] = rimP[0], midP[i] = midP[0];
    }
    auto nrm = [&]( Vector3 q ) { return Vector3Normalize( Vector3{ q.x, r * 0.7f, q.z } ); };
    Color l = lo, h = hi, m = mixColor( lo, hi, 0.55f );
    l.a = 190, m.a = 225, h.a = 255;
    for ( int i = 0; i < sides; ++i )
    {
        const Vector3 a = rimP[i], b = rimP[i + 1], ma = midP[i], mb2 = midP[( i + sides - 1 ) % sides];
        // The flank: rim edge to the middle ring, the middle ring to the tip.
        mb.vertex( ma, nrm( ma ), m ), mb.vertex( b, nrm( b ), l ), mb.vertex( a, nrm( a ), l );
        mb.vertex( mb2, nrm( mb2 ), m ), mb.vertex( ma, nrm( ma ), m ), mb.vertex( a, nrm( a ), l );
        mb.vertex( tip, { 0, 1, 0 }, h ), mb.vertex( ma, nrm( ma ), m ), mb.vertex( mb2, nrm( mb2 ), m );
        Color u = under;
        u.a = 90;
        mb.vertex( a, { 0, -1, 0 }, u );
        mb.vertex( b, { 0, -1, 0 }, u );
        mb.vertex( { 0, y0 + height * 0.15f, 0 }, { 0, -1, 0 }, u );
    }
}

/** @brief A tuft of grass blades (or reeds) one unit tall, seen from both sides. */
void blades( MeshBuilder &mb, int count, float width, float lean, Color lo, Color hi, Rng &rng, Vector3 up = { 0, 1, 0 } )
{
    for ( int k = 0; k < count; ++k )
    {
        const float   a = 2.0f * Pi * k / count + rng.range( -0.4f, 0.4f );
        const Vector2 d = { std::cos( a ), std::sin( a ) };
        const float   r0 = rng.range( 0.0f, 0.12f ), h = rng.range( 0.6f, 1.0f ), l = rng.range( 0.4f, 1.0f ) * lean;
        const Vector3 base = { d.x * r0, 0, d.y * r0 };
        const Vector3 side = { -d.y * width, 0, d.x * width };
        const Vector3 tip = base + Vector3{ d.x * l, h, d.y * l };
        const Vector3 n = Vector3Normalize( up );
        mb.vertex( base - side, n, lo ), mb.vertex( base + side, n, lo ), mb.vertex( tip, n, hi );
        mb.vertex( base + side, n, lo ), mb.vertex( base - side, n, lo ), mb.vertex( tip, n, hi );
    }
}

/**
 * @brief A heather clump (about 1 m wide and 0.5 m tall at scale 1): a low soft dome of fine foliage (no underside: it
 *        sits on the ground) with thin sprigs standing out of it all round, the upper half of each a spike of flower
 *        dots. The colours lighten to the tips and the normals lean up, so it never reads as a dark stone; the sprigs
 *        make its outline feathery. The spikes face up most (winter's snow shader frosts them white), the stems and
 *        the dome's flanks less.
 * @param[in,out] mb      the builder
 * @param[in]     lo      the stems' foot and the dome's rim
 * @param[in]     hi      the foliage's light top
 * @param[in]     bloom   the flower spikes (spring's new shoots, autumn's russet, winter's frost)
 * @param[in]     sprigs  how many sprigs
 * @param[in]     rng     jitter
 */
void heatherClump( MeshBuilder &mb, Color lo, Color hi, Color bloom, int sprigs, Rng &rng )
{
    // The dome: an upper half ellipsoid, three rings from the crown to the ground.
    const int   rings = 3, segs = 8;
    const float rx = 0.27f, ry = 0.24f;
    std::vector<Vector3> p( ( rings + 1 ) * ( segs + 1 ) );
    for ( int i = 0; i <= rings; ++i )
        for ( int j = 0; j <= segs; ++j )
        {
            const float th = 0.5f * Pi * i / rings, ph = 2.0f * Pi * ( j % segs ) / segs + ( i % 2 ) * 0.3f;
            const float k = i == 0 ? 1.0f : 1.0f + 0.12f * std::sin( ph * 3.0f + i * 1.7f );
            p[i * ( segs + 1 ) + j] = { std::sin( th ) * std::cos( ph ) * rx * k, std::cos( th ) * ry * ( i == rings ? 0.0f : k ) - 0.01f,
                                        std::sin( th ) * std::sin( ph ) * rx * k };
        }
    auto speck = []( Vector3 q )
    {
        const float v = std::sin( q.x * 437.0f + q.z * 781.0f + q.y * 291.0f ) * 43758.5453f;
        return v - std::floor( v );
    };
    auto domeVtx = [&]( Vector3 q )
    {
        const float t = clampf( q.y / ry, 0.0f, 1.0f );
        const Vector3 n = Vector3Normalize( { q.x * 1.4f, 0.55f + 0.5f * t, q.z * 1.4f } );
        Color c = mixColor( mixColor( lo, hi, 0.4f + 0.5f * t ), bloom, 0.45f * t * speck( q ) );   // flowers in the foliage
        c.a = static_cast<unsigned char>( 190 + 65 * t );
        mb.vertex( q, n, c );
    };
    for ( int i = 0; i < rings; ++i )
        for ( int j = 0; j < segs; ++j )
        {
            const Vector3 a = p[i * ( segs + 1 ) + j], b = p[i * ( segs + 1 ) + j + 1];
            const Vector3 d = p[( i + 1 ) * ( segs + 1 ) + j], e = p[( i + 1 ) * ( segs + 1 ) + j + 1];
            if ( i > 0 ) domeVtx( a ), domeVtx( b ), domeVtx( e );
            domeVtx( a ), domeVtx( e ), domeVtx( d );
        }
    // The sprigs: thin spikes out of the dome all over (the low ones lean out, the high ones stand up), each a narrow
    // diamond from a stem at its foot to the flowers along its upper half; both sides drawn.
    for ( int k = 0; k < sprigs; ++k )
    {
        const float   a = 2.0f * Pi * ( k * 0.618034f ) + rng.range( -0.2f, 0.2f );
        const float   e = std::asin( rng.range( 0.08f, 1.0f ) );   // the elevation on the dome, denser low down
        const Vector3 on = { std::cos( e ) * std::cos( a ), std::sin( e ), std::cos( e ) * std::sin( a ) };
        const Vector3 base = { on.x * rx * 0.9f, on.y * ry * 0.9f, on.z * rx * 0.9f };
        const Vector3 dir = Vector3Normalize( Vector3{ on.x, on.y * 0.5f, on.z } * 0.7f + Vector3{ 0.0f, 1.0f, 0.0f } );
        const float   len = rng.range( 0.17f, 0.3f ) * ( 0.8f + 0.4f * on.y );
        const Vector3 mid = base + dir * ( len * 0.55f ), tip = base + dir * len;
        const float   turn = a + 0.5f * Pi + rng.range( -0.8f, 0.8f );
        const Vector3 side = Vector3{ std::cos( turn ), 0.0f, std::sin( turn ) } * rng.range( 0.022f, 0.032f );
        const Vector3 out = { on.x, 0.0f, on.z };
        const Vector3 nb = Vector3Normalize( out * 0.8f + Vector3{ 0.0f, 0.6f, 0.0f } ), nt = Vector3Normalize( out * 0.3f + Vector3{ 0.0f, 1.0f, 0.0f } );
        Color foot = mixColor( lo, hi, 0.3f + 0.4f * on.y ), fl = mixColor( bloom, hi, rng.range( 0.0f, 0.3f ) ), flTip = mixColor( bloom, { 255, 255, 255, 255 }, 0.2f );
        foot.a = static_cast<unsigned char>( 200 + 40 * on.y ), fl.a = 255, flTip.a = 255;
        mb.vertex( base, nb, foot ), mb.vertex( mid + side, nt, fl ), mb.vertex( tip, nt, flTip );
        mb.vertex( base, nb, foot ), mb.vertex( tip, nt, flTip ), mb.vertex( mid - side, nt, fl );
        mb.vertex( base, nb, foot ), mb.vertex( tip, nt, flTip ), mb.vertex( mid + side, nt, fl );
        mb.vertex( base, nb, foot ), mb.vertex( mid - side, nt, fl ), mb.vertex( tip, nt, flTip );
    }
}

/**
 * @brief A bare winter broadleaf (1 m tall; scaled per tree): a trunk, limbs forking out to the crown's shape, tufts of
 *        fine twigs at their ends. Snow lies along the limbs and on the tufts' tops.
 * @param[in,out] mb      the builder
 * @param[in]     crown   the crown's middle
 * @param[in]     radius  the crown's radius
 * @param[in]     squash  its height to width
 * @param[in]     limbs   main limbs
 * @param[in]     bark    the bark
 * @param[in]     twigLo  the twigs low in the crown
 * @param[in]     twigHi  ... high (dusted with snow)
 * @param[in]     snow    the snow on the limbs
 * @param[in]     rng     jitter
 * @param[in]     far     the far version (no forks, no snow lines, coarse tufts)
 * @param[in]     trunkTop where the trunk ends and the limbs begin
 */
void bareTree( MeshBuilder &mb, Vector3 crown, float radius, float squash, int limbs, Color bark, Color twigLo, Color twigHi, Color snow,
               Rng &rng, bool far, float trunkTop )
{
    const Vector3 top = { crown.x * 0.5f, trunkTop, crown.z * 0.5f };
    for ( int k = 0; k < limbs; ++k )
    {
        const float   a = 2.0f * Pi * k / limbs + rng.range( -0.3f, 0.3f );
        const float   rise = rng.range( 0.15f, 0.85f );
        const Vector3 dir = Vector3Normalize( { std::cos( a ) * ( 1.0f - rise * 0.6f ), rise * squash * 1.2f, std::sin( a ) * ( 1.0f - rise * 0.6f ) } );
        const Vector3 from = top + Vector3{ 0, rng.range( -0.06f, 0.04f ), 0 };
        const Vector3 end = crown + Vector3{ dir.x * radius * 0.82f, dir.y * radius * squash * 0.8f, dir.z * radius * 0.82f };
        const float   r0 = far ? 0.014f : 0.011f;
        mb.tube( from, end, r0, far ? 4 : 5, bark );
        if ( !far ) mb.tube( from + Vector3{ 0, r0 * 0.9f, 0 }, end + Vector3{ 0, r0 * 0.7f, 0 }, r0 * 0.55f, 4, snow );   // snow along the limb
        // Forks off the limb's outer half, then tufts of twigs where they end.
        const int forks = far ? 1 : 3;
        for ( int f = 0; f < forks; ++f )
        {
            const Vector3 at = Vector3Lerp( from, end, rng.range( 0.45f, 0.8f ) );
            const float   b = a + rng.range( -0.9f, 0.9f );
            const Vector3 tip = at + Vector3{ std::cos( b ) * radius * 0.42f, rng.range( 0.02f, 0.2f ) * squash, std::sin( b ) * radius * 0.42f };
            if ( !far ) mb.tube( at, tip, r0 * 0.55f, 4, bark );
            blob( mb, far ? end : tip, radius * ( far ? 0.34f : 0.2f ), 0.75f, crown, radius * 1.1f, twigLo, twigHi, rng, far ? 3 : 4, far ? 5 : 6 );
        }
        blob( mb, end, radius * ( far ? 0.3f : 0.24f ), 0.8f, crown, radius * 1.1f, twigLo, twigHi, rng, far ? 3 : 4, far ? 5 : 7 );
    }
}

/// The vine row's and the wall's meshes hang below their origin (the instance stands them on the ground): the
/// instanced shader then leaves them still in the wind (it sways only what lies above the origin).
constexpr float VineTop = 1.75f, WallTop = 0.9f, VineSeg = 3.2f;

/** @brief What closes the horizon. */
enum class BackdropE
{
    HILLS,       ///< wooded hills, fields, villages
    LAKESHORE,   ///< hills round a big lake
    SEA,         ///< dunes falling to the sea
    MOUNTAINS,   ///< a valley under rocky, snowy peaks
    HEATH,       ///< gently rolling heath, pine woods, a thatched farmstead
    VALLEY       ///< down to a broad river, steep vineyards on the far bank, a wine village, a castle ruin
};

/** @brief The colours and the mix of a landscape (from the course's look). */
struct PaletteS
{
    Color     m_broadLo[3], m_broadHi[3];   ///< the three broadleaves' crowns (bottom, top)
    float     m_broadSquash[3];             ///< their crowns' height to width
    Color     m_accentLo, m_accentHi;       ///< the accent tree
    float     m_accentShare = 0.07f;        ///< share of the broadleaves that are accent trees (the birches: birchShare(), Terrain.h)
    Color     m_birchLo, m_birchHi;         ///< the birch's crown
    Color     m_conLo, m_conHi;             ///< the conifers
    Color     m_farLo, m_farHi;             ///< the far broadleaves
    Color     m_bushLo, m_bushHi;           ///< bushes and hedges
    Color     m_rough, m_semi, m_forest, m_bank;   ///< the rough family on the ground
    Color     m_tuftLo, m_tuftHi;           ///< grass tufts
    float     m_tuftHeight = 1.0f;          ///< their size
    float     m_flowerPlants = 0.04f;       ///< share of the rough's tufts that are flower clumps
    Color     m_meadow[4];                  ///< the backdrop's fields
    Color     m_wood;                       ///< the backdrop's woods
    BackdropE m_backdrop = BackdropE::HILLS;
    bool      m_pines = false;              ///< the conifers are wind-shaped pines (the coast)
    bool      m_cherries = false;           ///< the broadleaves are wide, low orchard trees
    float     m_backTrees = 1.0f;           ///< density of the backdrop's woods
    GroundLookS m_ground;                   ///< the shader's colours
    bool      m_bare = false;               ///< winter: the broadleaves stand bare (twigs and snow)
    Color     m_twigLo{}, m_twigHi{};       ///< their twig tufts (bottom, top)
    Color     m_snow = { 236, 240, 246, 255 };   ///< snow on the limbs, the roofs
    bool      m_scots = false;              ///< the conifers are Scots pines: orange-red upper trunks, flat crowns (the heath)
    bool      m_vineyard = false;           ///< walnuts, poplars and fruit trees, willows at the water, vine rows and walls
    Color     m_heathLo = { 92, 88, 62, 255 }, m_heathHi = { 140, 100, 120, 255 }, m_heathBloom = { 176, 116, 168, 255 };   ///< heather cushions
    float     m_heatherShare = 0.0f;        ///< share of the rough's tufts that are heather cushions everywhere (the heath)
    Color     m_vineLo = { 54, 96, 40, 255 }, m_vineHi = { 120, 162, 62, 255 }, m_vineRed = { 120, 162, 62, 255 };   ///< the vines' leaves (bottom, top, the autumn's red ones)
    Color     m_grape = { 78, 44, 92, 0 };  ///< grape clusters (alpha 0: none)
    bool      m_vineLeaves = true;          ///< the vines are in leaf (winter: bare stocks)
    float     m_vineLeaf = 1.0f;            ///< how full the vines' leaves are (spring: young and small)
};

/** @return a colour times a tint */
Color tint( Color c, Color t )
{
    return { static_cast<unsigned char>( c.r * t.r / 255 ), static_cast<unsigned char>( c.g * t.g / 255 ),
             static_cast<unsigned char>( c.b * t.b / 255 ), c.a };
}

/** @return a colour as 0..1 times a tint */
Vector3 lin( float r, float g, float b, Color t )
{
    return { r * t.r / 255.0f, g * t.g / 255.0f, b * t.b / 255.0f };
}

/**
 * @return the look's tints and leaf fall in a season other than its own (a look made for its season, the beech woods'
 *         orange or the orchard's pink, lets go of most of its tint)
 */
CourseLookS seasonLook( const CourseLookS &look, SeasonE season )
{
    CourseLookS l = look;
    if ( season == nativeSeason( look.m_theme ) ) return l;
    if ( look.m_theme == ThemeE::AUTUMN || look.m_theme == ThemeE::ORCHARD )
    {
        l.m_foliageTint = mixColor( l.m_foliageTint, WHITE, 0.8f );
        l.m_grassTint = mixColor( l.m_grassTint, WHITE, 0.5f );
        l.m_skyTint = mixColor( l.m_skyTint, WHITE, 0.6f );
    }
    switch ( season )
    {
    case SeasonE::SPRING: l.m_leafFall = 0.3f; break;   // petals from the blossoming trees
    case SeasonE::SUMMER: l.m_leafFall = 0.1f; break;
    case SeasonE::AUTUMN:
        l.m_leafFall = 0.8f;
        l.m_mist = std::max( l.m_mist, 0.15f );
        break;
    case SeasonE::WINTER:
        l.m_leafFall = 0.0f;
        l.m_mist = std::max( l.m_mist, 0.2f );
        break;
    default: break;
    }
    return l;
}

/** @brief A palette shifted to a season other than the look's own. */
void seasonPalette( PaletteS &p, ThemeE theme, SeasonE season )
{
    const Color g0 = { 50, 98, 42, 255 }, g1 = { 118, 170, 64, 255 };
    if ( theme == ThemeE::AUTUMN )
    {
        // The beech woods in leaf again.
        p.m_broadLo[0] = g0, p.m_broadHi[0] = g1;
        p.m_broadLo[1] = g0, p.m_broadHi[1] = { 136, 182, 70, 255 };
        p.m_broadLo[2] = { 60, 104, 40, 255 }, p.m_broadHi[2] = g1;
        p.m_accentLo = { 100, 44, 42, 255 }, p.m_accentHi = { 168, 84, 64, 255 };   // a copper beech
        p.m_birchLo = { 92, 140, 54, 255 }, p.m_birchHi = { 172, 204, 92, 255 };
        p.m_farLo = { 56, 100, 42, 255 }, p.m_farHi = { 116, 166, 62, 255 };
        p.m_bushLo = { 44, 86, 38, 255 }, p.m_bushHi = { 104, 152, 60, 255 };
        p.m_wood = { 52, 86, 42, 255 };
        p.m_rough = { 74, 126, 46, 255 }, p.m_semi = { 86, 146, 52, 255 }, p.m_forest = { 80, 98, 46, 255 };
        p.m_tuftLo = { 46, 84, 34, 255 }, p.m_tuftHi = { 118, 162, 70, 255 };
        p.m_meadow[0] = { 92, 148, 56, 255 }, p.m_meadow[1] = { 118, 160, 66, 255 }, p.m_meadow[2] = { 150, 160, 80, 255 };
        p.m_meadow[3] = { 196, 176, 96, 255 };
        p.m_ground.m_litter = 0.1f;
        p.m_ground.m_flowers = 1.0f;
    }
    if ( theme == ThemeE::ORCHARD )
    {
        // The cherry trees in leaf.
        p.m_broadLo[0] = { 56, 104, 42, 255 }, p.m_broadHi[0] = { 128, 178, 70, 255 };
        p.m_broadLo[1] = { 50, 96, 40, 255 }, p.m_broadHi[1] = { 116, 168, 64, 255 };
        p.m_broadLo[2] = { 62, 110, 44, 255 }, p.m_broadHi[2] = { 140, 186, 76, 255 };
        p.m_farLo = { 58, 102, 44, 255 }, p.m_farHi = { 122, 170, 66, 255 };
        p.m_ground.m_litter = 0.1f;
    }
    auto mul = []( Vector3 c, Vector3 k ) { return Vector3{ c.x * k.x, c.y * k.y, c.z * k.z }; };
    switch ( season )
    {
    case SeasonE::SPRING:
        // Fresh, light young leaves; blossoming accent trees; spring flowers; a rapeseed field on the hills.
        for ( int v = 0; v < 3; ++v )
            p.m_broadHi[v] = mixColor( p.m_broadHi[v], { 160, 210, 92, 255 }, 0.45f ), p.m_broadLo[v] = mixColor( p.m_broadLo[v], { 72, 124, 50, 255 }, 0.35f );
        p.m_birchHi = { 188, 220, 106, 255 };
        if ( theme != ThemeE::LINKS )
        {
            p.m_accentLo = { 226, 160, 186, 255 }, p.m_accentHi = { 255, 234, 242, 255 };
            p.m_accentShare = std::max( p.m_accentShare, 0.12f );
        }
        p.m_farHi = mixColor( p.m_farHi, { 152, 202, 88, 255 }, 0.4f );
        p.m_rough = mixColor( p.m_rough, { 88, 152, 54, 255 }, 0.35f ), p.m_semi = mixColor( p.m_semi, { 98, 166, 60, 255 }, 0.35f );
        p.m_tuftHi = mixColor( p.m_tuftHi, { 152, 202, 86, 255 }, 0.4f );
        p.m_meadow[2] = { 150, 186, 76, 255 }, p.m_meadow[3] = { 226, 204, 72, 255 };
        p.m_ground.m_fairway = mul( p.m_ground.m_fairway, { 1.04f, 1.07f, 0.96f } );
        p.m_ground.m_green = mul( p.m_ground.m_green, { 1.03f, 1.06f, 0.97f } );
        p.m_ground.m_flowers *= 1.4f;
        p.m_ground.m_fresh = 1.0f;
        p.m_flowerPlants += 0.05f;
        break;
    case SeasonE::AUTUMN:
        // Gold, orange and red woods (one in three still half green), golden birches, a red maple, warm rough.
        p.m_broadLo[0] = { 150, 96, 26, 255 }, p.m_broadHi[0] = { 238, 188, 68, 255 };
        p.m_broadLo[1] = { 152, 66, 24, 255 }, p.m_broadHi[1] = { 232, 132, 50, 255 };
        p.m_broadLo[2] = { 104, 104, 38, 255 }, p.m_broadHi[2] = { 196, 172, 70, 255 };
        p.m_accentLo = { 140, 34, 28, 255 }, p.m_accentHi = { 214, 70, 46, 255 };
        if ( theme == ThemeE::ALPINE ) p.m_accentLo = { 168, 126, 40, 255 }, p.m_accentHi = { 232, 192, 74, 255 };   // golden larches
        if ( theme == ThemeE::LINKS ) p.m_accentLo = { 110, 100, 50, 255 }, p.m_accentHi = { 170, 150, 80, 255 };    // gorse gone over
        p.m_birchLo = { 170, 136, 40, 255 }, p.m_birchHi = { 246, 218, 96, 255 };
        p.m_farLo = { 140, 84, 30, 255 }, p.m_farHi = { 222, 160, 62, 255 };
        p.m_bushLo = { 116, 70, 32, 255 }, p.m_bushHi = { 190, 134, 58, 255 };
        p.m_wood = mixColor( p.m_wood, { 146, 92, 40, 255 }, theme == ThemeE::LAKES || theme == ThemeE::ALPINE ? 0.35f : 0.7f );
        p.m_rough = mixColor( p.m_rough, { 118, 128, 58, 255 }, 0.5f ), p.m_semi = mixColor( p.m_semi, { 112, 142, 58, 255 }, 0.4f );
        p.m_forest = mixColor( p.m_forest, { 110, 88, 50, 255 }, 0.6f );
        p.m_tuftHi = mixColor( p.m_tuftHi, { 196, 176, 96, 255 }, 0.6f );
        p.m_meadow[2] = { 186, 166, 96, 255 }, p.m_meadow[3] = { 140, 108, 72, 255 };   // stubble, ploughed earth
        p.m_ground.m_fairway = mul( p.m_ground.m_fairway, { 1.08f, 0.98f, 0.95f } );
        p.m_ground.m_litter = std::max( p.m_ground.m_litter, 0.9f );
        p.m_ground.m_flowers *= 0.35f;
        break;
    case SeasonE::WINTER:
        // Bare broadleaves, holly the one green among them, conifers and bushes dark under their snow, frosted straw,
        // snowy fields; the fairways and greens cleared (the ground's snow and frost are the shader's: m_snow, m_frost).
        p.m_bare = true;
        p.m_vineLeaves = false;
        p.m_twigLo = { 92, 80, 76, 255 }, p.m_twigHi = { 168, 160, 158, 255 };
        p.m_accentLo = { 26, 64, 40, 255 }, p.m_accentHi = { 56, 102, 58, 255 };
        p.m_accentShare = 0.06f;
        p.m_conLo = { 28, 60, 46, 255 }, p.m_conHi = mixColor( p.m_conHi, { 186, 200, 204, 255 }, 0.2f );
        p.m_bushLo = { 34, 64, 40, 255 }, p.m_bushHi = { 72, 108, 66, 255 };
        p.m_farLo = { 100, 90, 88, 255 }, p.m_farHi = { 196, 196, 204, 255 };
        p.m_wood = mixColor( p.m_wood, { 150, 152, 156, 255 }, 0.55f );
        p.m_rough = { 112, 124, 82, 255 }, p.m_semi = { 102, 128, 74, 255 }, p.m_forest = { 112, 108, 88, 255 }, p.m_bank = { 132, 126, 106, 255 };
        p.m_tuftLo = { 100, 96, 80, 255 }, p.m_tuftHi = { 168, 164, 152, 255 };
        p.m_flowerPlants = 0.0f;
        p.m_meadow[0] = { 228, 232, 238, 255 }, p.m_meadow[1] = { 216, 222, 230, 255 }, p.m_meadow[2] = { 236, 238, 242, 255 };
        p.m_meadow[3] = { 206, 212, 220, 255 };
        p.m_ground.m_fairway = { 0.31f, 0.50f, 0.25f };
        p.m_ground.m_green = { 0.31f, 0.54f, 0.27f };
        p.m_ground.m_flowers = 0.0f;
        p.m_ground.m_litter = std::min( p.m_ground.m_litter, 0.15f );
        p.m_ground.m_heather *= 0.6f;
        p.m_ground.m_calm = std::max( p.m_ground.m_calm, 0.6f );
        p.m_ground.m_snow = 1.0f;
        p.m_ground.m_frost = 1.0f;
        p.m_ground.m_ice = 1.0f;
        break;
    default: break;
    }
}

/** @return the palette of a look in a season */
PaletteS paletteFor( const CourseLookS &courseLook, MoodE mood, SeasonE season )
{
    const CourseLookS look = seasonLook( courseLook, season );
    PaletteS p;
    const Color green0 = { 50, 98, 42, 255 }, green1 = { 118, 170, 64, 255 };
    p.m_broadLo[0] = green0, p.m_broadHi[0] = green1;
    p.m_broadLo[1] = green0, p.m_broadHi[1] = { 136, 182, 70, 255 };
    p.m_broadLo[2] = { 60, 104, 40, 255 }, p.m_broadHi[2] = green1;
    p.m_broadSquash[0] = 1.05f, p.m_broadSquash[1] = 1.25f, p.m_broadSquash[2] = 0.9f;
    // The mood's accent tree (parkland): morning blossom, midday golden robinias, afternoon copper beeches,
    // evening autumn colours.
    p.m_accentLo = { 100, 44, 42, 255 }, p.m_accentHi = { 168, 84, 64, 255 };
    if ( mood == MoodE::MORNING ) p.m_accentLo = { 214, 150, 172, 255 }, p.m_accentHi = { 252, 228, 238, 255 };
    if ( mood == MoodE::MIDDAY ) p.m_accentLo = { 130, 160, 48, 255 }, p.m_accentHi = { 214, 214, 92, 255 };
    if ( mood == MoodE::EVENING ) p.m_accentLo = { 184, 84, 30, 255 }, p.m_accentHi = { 244, 176, 62, 255 };
    p.m_birchLo = { 92, 140, 54, 255 }, p.m_birchHi = { 172, 204, 92, 255 };
    p.m_conLo = { 30, 74, 46, 255 }, p.m_conHi = { 66, 118, 62, 255 };
    p.m_farLo = { 56, 100, 42, 255 }, p.m_farHi = { 116, 166, 62, 255 };
    p.m_bushLo = { 44, 86, 38, 255 }, p.m_bushHi = { 104, 152, 60, 255 };
    p.m_rough = { 70, 124, 44, 255 }, p.m_semi = { 84, 146, 52, 255 }, p.m_forest = { 80, 98, 46, 255 }, p.m_bank = { 84, 100, 56, 255 };
    p.m_tuftLo = { 46, 84, 34, 255 }, p.m_tuftHi = { 118, 162, 70, 255 };
    p.m_meadow[0] = { 92, 148, 56, 255 }, p.m_meadow[1] = { 118, 160, 66, 255 }, p.m_meadow[2] = { 150, 160, 80, 255 },
    p.m_meadow[3] = { 196, 176, 96, 255 };
    p.m_wood = { 52, 86, 42, 255 };
    p.m_ground.m_fairway = { 0.33f, 0.58f, 0.21f };
    p.m_ground.m_green = { 0.34f, 0.62f, 0.23f };
    p.m_ground.m_flowers = 1.0f;
    switch ( look.m_theme )
    {
    case ThemeE::LAKES:
        p.m_broadLo[0] = { 42, 86, 46, 255 }, p.m_broadHi[0] = { 100, 152, 70, 255 };
        p.m_broadLo[1] = { 46, 92, 44, 255 }, p.m_broadHi[1] = { 116, 164, 76, 255 };
        p.m_broadLo[2] = { 40, 80, 44, 255 }, p.m_broadHi[2] = { 96, 146, 66, 255 };
        p.m_accentLo = { 150, 60, 40, 255 }, p.m_accentHi = { 214, 120, 64, 255 };   // a rowan turning
        p.m_accentShare = 0.03f;
        p.m_conLo = { 24, 64, 48, 255 }, p.m_conHi = { 56, 106, 72, 255 };
        p.m_rough = { 62, 114, 54, 255 }, p.m_semi = { 78, 138, 58, 255 }, p.m_forest = { 64, 84, 52, 255 }, p.m_bank = { 74, 96, 58, 255 };
        p.m_meadow[0] = { 80, 136, 60, 255 }, p.m_meadow[1] = { 100, 148, 68, 255 }, p.m_meadow[2] = { 120, 150, 78, 255 },
        p.m_meadow[3] = { 150, 156, 90, 255 };
        p.m_wood = { 36, 70, 48, 255 };
        p.m_farLo = { 48, 92, 50, 255 }, p.m_farHi = { 104, 150, 70, 255 };
        p.m_backdrop = BackdropE::LAKESHORE;
        p.m_ground.m_flowers = 0.6f;
        p.m_ground.m_litter = 0.2f;
        p.m_ground.m_calm = 0.85f;
        break;
    case ThemeE::LINKS:
        for ( int v = 0; v < 3; ++v ) p.m_broadSquash[v] = 0.62f + 0.08f * v;
        p.m_broadLo[0] = { 56, 76, 40, 255 }, p.m_broadHi[0] = { 118, 130, 70, 255 };
        p.m_broadLo[1] = { 62, 80, 44, 255 }, p.m_broadHi[1] = { 128, 140, 76, 255 };
        p.m_broadLo[2] = { 52, 70, 38, 255 }, p.m_broadHi[2] = { 110, 124, 66, 255 };
        p.m_accentLo = { 132, 120, 30, 255 }, p.m_accentHi = { 236, 204, 58, 255 };   // gorse in bloom
        p.m_accentShare = 0.22f;
        p.m_conLo = { 40, 70, 46, 255 }, p.m_conHi = { 92, 116, 68, 255 };
        p.m_bushLo = { 64, 80, 40, 255 }, p.m_bushHi = { 150, 146, 70, 255 };
        p.m_rough = { 140, 142, 92, 255 }, p.m_semi = { 112, 136, 66, 255 }, p.m_forest = { 124, 116, 76, 255 }, p.m_bank = { 120, 124, 74, 255 };
        p.m_tuftLo = { 112, 116, 64, 255 }, p.m_tuftHi = { 214, 204, 146, 255 };
        p.m_tuftHeight = 1.8f;
        p.m_meadow[0] = { 168, 164, 108, 255 }, p.m_meadow[1] = { 150, 150, 92, 255 }, p.m_meadow[2] = { 190, 180, 128, 255 },
        p.m_meadow[3] = { 120, 136, 72, 255 };
        p.m_wood = { 70, 88, 52, 255 };
        p.m_backdrop = BackdropE::SEA;
        p.m_pines = true;
        p.m_backTrees = 0.035f;
        p.m_ground.m_fairway = { 0.44f, 0.56f, 0.24f };
        p.m_ground.m_green = { 0.36f, 0.58f, 0.25f };
        p.m_ground.m_flowers = 0.5f;
        p.m_ground.m_heather = 0.7f;
        break;
    case ThemeE::AUTUMN:
        p.m_broadLo[0] = { 150, 92, 22, 255 }, p.m_broadHi[0] = { 244, 192, 70, 255 };   // beech gold
        p.m_broadLo[1] = { 156, 60, 22, 255 }, p.m_broadHi[1] = { 238, 134, 48, 255 };   // orange
        p.m_broadLo[2] = { 118, 38, 30, 255 }, p.m_broadHi[2] = { 206, 82, 50, 255 };    // red
        p.m_accentLo = { 74, 104, 40, 255 }, p.m_accentHi = { 164, 168, 66, 255 };       // still green
        p.m_accentShare = 0.14f;
        p.m_birchLo = { 170, 136, 40, 255 }, p.m_birchHi = { 246, 218, 96, 255 };
        p.m_farLo = { 140, 76, 26, 255 }, p.m_farHi = { 226, 156, 58, 255 };
        p.m_bushLo = { 120, 66, 30, 255 }, p.m_bushHi = { 196, 136, 56, 255 };
        p.m_rough = { 116, 128, 56, 255 }, p.m_semi = { 112, 144, 58, 255 }, p.m_forest = { 112, 88, 50, 255 }, p.m_bank = { 100, 104, 58, 255 };
        p.m_ground.m_fairway = { 0.42f, 0.56f, 0.22f };   // a warmer, lighter mown grass: it reads in the long shade
        p.m_tuftLo = { 90, 98, 44, 255 }, p.m_tuftHi = { 196, 176, 96, 255 };
        p.m_meadow[0] = { 124, 140, 62, 255 }, p.m_meadow[1] = { 146, 150, 70, 255 }, p.m_meadow[2] = { 172, 148, 82, 255 },
        p.m_meadow[3] = { 150, 110, 70, 255 };
        p.m_wood = { 150, 86, 34, 255 };
        p.m_ground.m_fairway = { 0.35f, 0.56f, 0.20f };
        p.m_ground.m_flowers = 0.35f;
        p.m_ground.m_litter = 1.0f;
        break;
    case ThemeE::ALPINE:
        p.m_broadLo[0] = { 52, 104, 40, 255 }, p.m_broadHi[0] = { 130, 188, 72, 255 };
        p.m_accentLo = { 110, 150, 60, 255 }, p.m_accentHi = { 196, 214, 112, 255 };     // larch
        p.m_accentShare = 0.1f;
        p.m_conLo = { 22, 60, 40, 255 }, p.m_conHi = { 52, 98, 58, 255 };
        p.m_rough = { 84, 132, 54, 255 }, p.m_semi = { 96, 148, 60, 255 }, p.m_forest = { 74, 96, 54, 255 }, p.m_bank = { 84, 110, 60, 255 };
        p.m_meadow[0] = { 100, 162, 58, 255 }, p.m_meadow[1] = { 122, 172, 66, 255 }, p.m_meadow[2] = { 140, 170, 74, 255 },
        p.m_meadow[3] = { 112, 156, 60, 255 };
        p.m_wood = { 50, 90, 52, 255 };   // the slopes' spruce, painted: a soft green, not a dark wall
        p.m_backdrop = BackdropE::MOUNTAINS;
        p.m_ground.m_fairway = { 0.35f, 0.58f, 0.24f };
        p.m_ground.m_green = { 0.34f, 0.60f, 0.25f };
        p.m_ground.m_flowers = 3.0f;
        p.m_ground.m_litter = 0.1f;
        p.m_ground.m_calm = 0.4f;
        p.m_ground.m_backFog = 0.5f;    // crisp mountain air: the peaks stand clear
        p.m_flowerPlants = 0.55f;        // open flower meadows
        break;
    case ThemeE::ORCHARD:
        p.m_broadLo[0] = { 244, 230, 234, 255 }, p.m_broadHi[0] = { 255, 255, 255, 255 };   // white cherry
        p.m_broadLo[1] = { 240, 170, 196, 255 }, p.m_broadHi[1] = { 255, 228, 238, 255 };   // pink cherry
        p.m_broadLo[2] = { 248, 206, 220, 255 }, p.m_broadHi[2] = { 255, 246, 250, 255 };   // pale pink
        for ( int v = 0; v < 3; ++v ) p.m_broadSquash[v] = 0.78f + 0.06f * v;
        p.m_accentLo = { 220, 190, 200, 255 }, p.m_accentHi = { 255, 250, 252, 255 };
        p.m_accentShare = 0.0f;
        p.m_birchLo = { 110, 160, 60, 255 }, p.m_birchHi = { 190, 220, 110, 255 };
        p.m_farLo = { 240, 200, 214, 255 }, p.m_farHi = { 255, 244, 248, 255 };
        p.m_bushLo = { 50, 98, 40, 255 }, p.m_bushHi = { 120, 170, 66, 255 };
        p.m_rough = { 86, 148, 48, 255 }, p.m_semi = { 100, 168, 58, 255 }, p.m_forest = { 88, 118, 50, 255 }, p.m_bank = { 92, 120, 60, 255 };
        p.m_tuftLo = { 60, 104, 40, 255 }, p.m_tuftHi = { 150, 196, 84, 255 };
        p.m_flowerPlants = 0.1f;
        p.m_meadow[0] = { 108, 168, 62, 255 }, p.m_meadow[1] = { 132, 180, 72, 255 }, p.m_meadow[2] = { 196, 196, 90, 255 },
        p.m_meadow[3] = { 90, 150, 56, 255 };
        p.m_wood = { 60, 106, 46, 255 };
        p.m_cherries = true;
        p.m_ground.m_fairway = { 0.36f, 0.62f, 0.22f };
        p.m_ground.m_green = { 0.36f, 0.65f, 0.24f };
        p.m_ground.m_flowers = 1.8f;
        p.m_ground.m_litter = 0.55f;
        break;
    case ThemeE::HEATH:
        // Open heathland: heather cushions over the rough and the semirough, birches and Scots pines, dark junipers.
        p.m_broadLo[0] = { 52, 86, 40, 255 }, p.m_broadHi[0] = { 118, 150, 64, 255 };   // oaks
        p.m_broadLo[1] = { 58, 92, 42, 255 }, p.m_broadHi[1] = { 128, 158, 70, 255 };
        p.m_broadLo[2] = { 50, 82, 40, 255 }, p.m_broadHi[2] = { 112, 144, 62, 255 };
        p.m_accentLo = { 70, 100, 44, 255 }, p.m_accentHi = { 168, 150, 72, 255 };       // a rowan, its berries colouring
        p.m_accentShare = 0.05f;
        p.m_birchLo = { 100, 140, 56, 255 }, p.m_birchHi = { 186, 206, 98, 255 };
        p.m_conLo = { 32, 66, 46, 255 }, p.m_conHi = { 76, 112, 70, 255 };
        p.m_scots = true;
        p.m_farLo = { 50, 84, 44, 255 }, p.m_farHi = { 110, 140, 66, 255 };
        p.m_bushLo = { 28, 52, 40, 255 }, p.m_bushHi = { 64, 92, 68, 255 };              // the bushes are dark junipers
        p.m_rough = { 100, 82, 80, 255 }, p.m_semi = { 106, 116, 66, 255 }, p.m_forest = { 96, 86, 62, 255 }, p.m_bank = { 92, 96, 62, 255 };
        p.m_tuftLo = { 92, 92, 54, 255 }, p.m_tuftHi = { 184, 172, 110, 255 };   // wavy hair-grass, gone straw-coloured
        p.m_tuftHeight = 1.15f;
        p.m_flowerPlants = 0.0f;                                                 // the flower clumps are cotton grass at the water
        p.m_heatherShare = 0.4f;
        p.m_heathLo = { 86, 82, 54, 255 }, p.m_heathHi = { 146, 98, 136, 255 }, p.m_heathBloom = { 198, 122, 186, 255 };
        p.m_meadow[0] = { 134, 96, 120, 255 }, p.m_meadow[1] = { 116, 118, 70, 255 }, p.m_meadow[2] = { 152, 112, 132, 255 },
        p.m_meadow[3] = { 196, 176, 128, 255 };
        p.m_wood = { 42, 70, 48, 255 };
        p.m_backdrop = BackdropE::HEATH;
        p.m_backTrees = 0.5f;   // pine and birch groups, open heath to the horizon
        p.m_ground.m_fairway = { 0.38f, 0.56f, 0.22f };
        p.m_ground.m_green = { 0.34f, 0.60f, 0.24f };
        p.m_ground.m_flowers = 0.4f;
        p.m_ground.m_litter = 0.05f;
        p.m_ground.m_heather = 1.0f;
        p.m_ground.m_bloom = 1.0f;
        p.m_ground.m_sandy = 1.0f;
        p.m_ground.m_calm = 0.7f;   // the moor ponds lie still
        break;
    case ThemeE::VINEYARD:
        // Vine terraces above a river: walnuts, tall poplars and fruit trees, willows at the water, vines in rows.
        p.m_broadLo[0] = { 50, 90, 40, 255 }, p.m_broadHi[0] = { 118, 158, 62, 255 };   // walnut
        p.m_broadLo[1] = { 62, 102, 48, 255 }, p.m_broadHi[1] = { 146, 180, 80, 255 };  // poplar, silvery
        p.m_broadLo[2] = { 56, 100, 42, 255 }, p.m_broadHi[2] = { 128, 170, 66, 255 };  // fruit tree
        p.m_broadSquash[0] = 0.92f, p.m_broadSquash[2] = 0.8f;
        p.m_accentLo = { 100, 122, 80, 255 }, p.m_accentHi = { 182, 196, 138, 255 };    // willow, silvery
        p.m_accentShare = 0.05f;
        p.m_vineyard = true;
        p.m_rough = { 110, 134, 58, 255 }, p.m_semi = { 96, 146, 56, 255 }, p.m_forest = { 102, 98, 58, 255 }, p.m_bank = { 90, 110, 60, 255 };
        p.m_tuftLo = { 80, 100, 44, 255 }, p.m_tuftHi = { 172, 170, 92, 255 };
        p.m_flowerPlants = 0.05f;
        p.m_meadow[0] = { 104, 132, 52, 255 }, p.m_meadow[1] = { 126, 142, 62, 255 }, p.m_meadow[2] = { 152, 150, 84, 255 },
        p.m_meadow[3] = { 178, 160, 104, 255 };
        p.m_wood = { 58, 92, 46, 255 };
        p.m_backdrop = BackdropE::VALLEY;
        p.m_backTrees = 0.45f;
        p.m_vineLo = { 54, 96, 40, 255 }, p.m_vineHi = { 120, 162, 62, 255 }, p.m_vineRed = p.m_vineHi;
        p.m_grape = { 78, 44, 92, 255 };   // late summer: the grapes ripen
        p.m_ground.m_fairway = { 0.36f, 0.57f, 0.21f };
        p.m_ground.m_flowers = 0.8f;
        p.m_ground.m_litter = 0.1f;
        p.m_ground.m_calm = 0.5f;
        p.m_ground.m_flow = 1.0f;
        if ( season == SeasonE::AUTUMN )
        {
            // The vintage (the course's own season): the vines gold and red with ripe grapes, golden poplars, walnuts
            // turning, stubble and the harvest on the hills.
            p.m_broadLo[0] = { 120, 112, 44, 255 }, p.m_broadHi[0] = { 202, 180, 76, 255 };
            p.m_broadLo[1] = { 168, 132, 36, 255 }, p.m_broadHi[1] = { 246, 214, 88, 255 };
            p.m_broadLo[2] = { 156, 86, 30, 255 }, p.m_broadHi[2] = { 230, 146, 56, 255 };
            p.m_accentLo = { 136, 140, 74, 255 }, p.m_accentHi = { 210, 206, 120, 255 };
            p.m_birchLo = { 170, 136, 40, 255 }, p.m_birchHi = { 246, 218, 96, 255 };
            p.m_farLo = { 132, 104, 40, 255 }, p.m_farHi = { 214, 172, 70, 255 };
            p.m_bushLo = { 110, 78, 34, 255 }, p.m_bushHi = { 188, 140, 60, 255 };
            p.m_rough = { 124, 134, 60, 255 }, p.m_semi = { 110, 144, 56, 255 }, p.m_forest = { 116, 94, 54, 255 };
            p.m_tuftHi = { 200, 182, 104, 255 };
            p.m_meadow[0] = { 150, 140, 58, 255 }, p.m_meadow[1] = { 176, 140, 60, 255 }, p.m_meadow[2] = { 190, 170, 100, 255 },
            p.m_meadow[3] = { 150, 112, 76, 255 };
            p.m_wood = { 132, 100, 44, 255 };
            p.m_vineLo = { 70, 78, 30, 255 }, p.m_vineHi = { 206, 172, 64, 255 }, p.m_vineRed = { 182, 66, 42, 255 };
            p.m_grape = { 70, 36, 84, 255 };
            p.m_ground.m_fairway = { 0.38f, 0.56f, 0.21f };
            p.m_ground.m_litter = 0.45f;
            p.m_ground.m_flowers = 0.35f;
        }
        break;
    default: p.m_ground.m_litter = 0.1f; break;
    }
    if ( season != nativeSeason( courseLook.m_theme ) ) seasonPalette( p, look.m_theme, season );
    if ( look.m_theme == ThemeE::HEATH )
    {
        // The heather through the year: green-brown in spring, in full purple bloom in late summer, russet in autumn,
        // frosted in winter (the shader's snow lies on it).
        switch ( season )
        {
        case SeasonE::SPRING:
            p.m_ground.m_bloom = 0.0f;
            p.m_heathLo = { 78, 90, 52, 255 }, p.m_heathHi = { 122, 138, 78, 255 }, p.m_heathBloom = { 152, 166, 98, 255 };
            p.m_rough = { 92, 96, 66, 255 };
            break;
        case SeasonE::AUTUMN:
            p.m_ground.m_bloom = 0.2f, p.m_ground.m_russet = 1.0f;
            p.m_heathLo = { 112, 86, 60, 255 }, p.m_heathHi = { 166, 108, 80, 255 }, p.m_heathBloom = { 198, 118, 74, 255 };
            p.m_rough = { 112, 82, 64, 255 }, p.m_semi = { 118, 120, 64, 255 };
            p.m_birchLo = { 170, 136, 40, 255 }, p.m_birchHi = { 246, 218, 96, 255 };
            break;
        case SeasonE::WINTER:
            p.m_ground.m_bloom = 0.0f, p.m_ground.m_russet = 0.6f;
            p.m_heathLo = { 98, 80, 84, 255 }, p.m_heathHi = { 146, 116, 126, 255 }, p.m_heathBloom = { 214, 204, 220, 255 };   // frosted (the snow whitens the tips)
            p.m_ground.m_heather = 1.0f;
            break;
        default: break;
        }
        p.m_bushLo = { 28, 52, 40, 255 }, p.m_bushHi = { 64, 92, 68, 255 };   // the junipers stay dark all year
    }
    if ( look.m_theme == ThemeE::VINEYARD )
    {
        // The vines through the year: young light leaves in spring, bare stocks under snow in winter.
        if ( season == SeasonE::SPRING )
            p.m_vineLo = { 80, 130, 50, 255 }, p.m_vineHi = { 164, 210, 96, 255 }, p.m_vineRed = p.m_vineHi, p.m_vineLeaf = 0.6f, p.m_grape.a = 0;
        if ( season == SeasonE::WINTER ) p.m_vineLeaves = false, p.m_grape.a = 0;
    }
    // The new grass's own colours (Grass.h): the mown grass light, the semirough and the rough each a clear step darker.
    if ( const GrassLookS g = grassLook( look.m_theme, season ); g.m_on )
    {
        p.m_semi = g.m_semi, p.m_rough = g.m_rough, p.m_forest = g.m_forest;
        if ( look.m_theme == ThemeE::LINKS ) p.m_ground.m_litter = 0.0f;   // no woods, no fallen leaves
        p.m_ground.m_fairway = lin( g.m_fairway.r / 255.0f, g.m_fairway.g / 255.0f, g.m_fairway.b / 255.0f, WHITE );
        p.m_ground.m_green = lin( g.m_green.r / 255.0f, g.m_green.g / 255.0f, g.m_green.b / 255.0f, WHITE );
    }
    // The course's tints.
    const Color fol = look.m_foliageTint, gr = look.m_grassTint;
    for ( int v = 0; v < 3; ++v ) p.m_broadLo[v] = tint( p.m_broadLo[v], fol ), p.m_broadHi[v] = tint( p.m_broadHi[v], fol );
    for ( Color *c : { &p.m_accentLo, &p.m_accentHi, &p.m_birchLo, &p.m_birchHi, &p.m_conLo, &p.m_conHi, &p.m_farLo, &p.m_farHi,
                       &p.m_bushLo, &p.m_bushHi, &p.m_wood } )
        *c = tint( *c, fol );
    for ( Color *c : { &p.m_rough, &p.m_semi, &p.m_forest, &p.m_bank, &p.m_tuftLo, &p.m_tuftHi, &p.m_meadow[0], &p.m_meadow[1],
                       &p.m_meadow[2], &p.m_meadow[3] } )
        *c = tint( *c, gr );
    p.m_ground.m_fairway = lin( p.m_ground.m_fairway.x, p.m_ground.m_fairway.y, p.m_ground.m_fairway.z, gr );
    p.m_ground.m_green = lin( p.m_ground.m_green.x, p.m_ground.m_green.y, p.m_ground.m_green.z, gr );
    p.m_ground.m_water = lin( 1.0f, 1.0f, 1.0f, look.m_waterTint );
    // The moor's ponds dark and peat-brown; the river a calm green-blue.
    if ( look.m_theme == ThemeE::HEATH ) p.m_ground.m_water = { p.m_ground.m_water.x * 0.84f, p.m_ground.m_water.y * 0.72f, p.m_ground.m_water.z * 0.52f };
    if ( look.m_theme == ThemeE::VINEYARD ) p.m_ground.m_water = { p.m_ground.m_water.x * 0.86f, p.m_ground.m_water.y * 1.02f, p.m_ground.m_water.z * 0.98f };
    if ( p.m_ground.m_ice > 0.0f ) p.m_ground.m_water = { p.m_ground.m_water.x * 0.86f, p.m_ground.m_water.y * 0.94f, p.m_ground.m_water.z * 1.04f };   // cold, dark winter water
    p.m_ground.m_theme = static_cast<float>( look.m_theme );
    p.m_ground.m_litter = std::max( p.m_ground.m_litter, look.m_leafFall * ( look.m_theme == ThemeE::ORCHARD ? 0.7f : 0.9f ) );
    return p;
}

/** @return the rough family's colour under a surface (the masked surfaces lie over semirough) */
Color groundColor( SurfaceE s, const PaletteS &p )
{
    switch ( s )
    {
    case SurfaceE::ROUGH: return p.m_rough;
    case SurfaceE::OB: return scaleColor( p.m_rough, 0.95f );
    case SurfaceE::FOREST: return p.m_forest;
    case SurfaceE::WATER: return p.m_bank;
    default: return p.m_semi;
    }
}

/** @brief The look being shown. */
CourseLookS g_activeLook;
Color       g_crownLo[4] = {}, g_crownHi[4] = {};   // leafColorOf(): the broadleaves' three crowns, the birch's

/** @brief The hole's windows and lamps being built (LitModeE::LAMP; Scenery::m_windows). */
MeshBuilder g_glass;

/** @return how wild (long) the grass of a surface is */
float wildness( SurfaceE s )
{
    switch ( s )
    {
    case SurfaceE::ROUGH:
    case SurfaceE::OB: return 1.0f;
    case SurfaceE::FOREST: return 0.8f;
    case SurfaceE::SEMIROUGH: return 0.45f;
    case SurfaceE::WATER: return 0.7f;
    default: return 0.3f;
    }
}

/** @return a hash of a position in [0, 1) */
float hash2( float x, float z )
{
    const float v = std::sin( x * 12.9898f + z * 78.233f ) * 43758.5453f;
    return v - std::floor( v );
}

/** @return the spacings of a tensor grid between lo and hi: fine inside [fineLo, fineHi], coarse elsewhere */
std::vector<float> axisSteps( float lo, float hi, float fineLo, float fineHi, float coarse, float fine )
{
    std::vector<float> v;
    float              x = lo;
    while ( x < hi )
    {
        v.push_back( x );
        const bool in = x >= fineLo - coarse && x < fineHi;
        x += in ? fine : coarse;
    }
    v.push_back( hi );
    return v;
}

}   // namespace

CourseLookS themeLook( ThemeE theme )
{
    CourseLookS l;
    l.m_theme = theme;
    switch ( theme )
    {
    case ThemeE::LAKES:
        l.m_grassTint = { 232, 244, 238, 255 }, l.m_foliageTint = { 214, 238, 232, 255 };
        l.m_skyTint = { 226, 238, 250, 255 }, l.m_waterTint = { 215, 235, 245, 255 };
        l.m_conifers = 0.85f, l.m_mist = 0.6f, l.m_leafFall = 0.05f, l.m_sunHeight = 0.4f;
        break;
    case ThemeE::LINKS:
        l.m_grassTint = { 248, 242, 222, 255 }, l.m_foliageTint = { 236, 240, 224, 255 };
        l.m_skyTint = { 240, 248, 255, 255 }, l.m_waterTint = { 210, 236, 246, 255 };
        l.m_conifers = 0.7f, l.m_mist = 0.0f, l.m_leafFall = 0.0f, l.m_sunHeight = 0.6f;
        break;
    case ThemeE::AUTUMN:
        l.m_grassTint = { 250, 240, 212, 255 }, l.m_skyTint = { 255, 246, 232, 255 }, l.m_waterTint = { 236, 230, 210, 255 };
        l.m_conifers = 0.12f, l.m_mist = 0.35f, l.m_leafFall = 0.8f, l.m_sunHeight = 0.3f;
        break;
    case ThemeE::ALPINE:
        l.m_grassTint = { 240, 255, 232, 255 }, l.m_waterTint = { 205, 240, 240, 255 };
        l.m_conifers = 0.75f, l.m_mist = 0.05f, l.m_leafFall = 0.0f, l.m_sunHeight = 0.7f;
        break;
    case ThemeE::ORCHARD:
        l.m_grassTint = { 244, 255, 226, 255 }, l.m_skyTint = { 250, 246, 252, 255 };
        l.m_conifers = 0.05f, l.m_mist = 0.15f, l.m_leafFall = 0.6f, l.m_sunHeight = 0.45f;
        break;
    case ThemeE::HEATH:
        l.m_grassTint = { 248, 244, 236, 255 }, l.m_foliageTint = { 238, 242, 230, 255 }, l.m_skyTint = { 238, 246, 255, 255 };
        l.m_conifers = 0.6f, l.m_mist = 0.05f, l.m_leafFall = 0.05f, l.m_sunHeight = 0.5f;
        break;
    case ThemeE::VINEYARD:
        l.m_grassTint = { 252, 248, 228, 255 }, l.m_skyTint = { 255, 248, 236, 255 }, l.m_waterTint = { 214, 238, 230, 255 };
        l.m_conifers = 0.06f, l.m_mist = 0.05f, l.m_leafFall = 0.45f, l.m_sunHeight = 0.35f;
        break;
    default: l.m_leafFall = 0.1f; break;
    }
    return l;
}

CourseLookS resolveLook( const CourseLookS &look )
{
    const char *env = std::getenv( "EVERGREEN_THEME" );
    if ( !env || !*env ) return look;
    return themeLook( static_cast<ThemeE>( std::clamp( std::atoi( env ), 0, 7 ) ) );
}

Color leafColorOf( const TreeS &t, float u )
{
    const int k = t.m_form == TreeFormE::BIRCH ? 3 : t.m_variant % 3;
    // As the crowns' clusters are coloured (Foliage.cpp leafColor()), a little lighter: a falling leaf catches the sun.
    Color c = mixColor( g_crownLo[k], g_crownHi[k], 0.45f + 0.55f * clampf( u, 0.0f, 1.0f ) );
    c.a = 240;
    return c;
}

const CourseLookS &activeLook()
{
    return g_activeLook;
}

void Scenery::setLook( const CourseLookS &look )
{
    m_look = look;
    g_activeLook = seasonLook( look, m_season );
}

void Scenery::setSeason( SeasonE season, int hole, int holes )
{
    m_season = season;
    m_hole = hole;
    m_holes = holes;
    setActiveSeason( season );
    g_activeLook = seasonLook( m_look, season );
}

void Scenery::build( const Terrain &terrain, int quality )
{
    unload();
    m_terrain = &terrain;
    m_quality = quality;
    g_glass = MeshBuilder{};
    m_glows.clear();
    m_glowSize.clear();
    const PaletteS pal = paletteFor( m_look, m_mood, m_season );
    for ( int v = 0; v < 3; ++v ) g_crownLo[v] = pal.m_broadLo[v], g_crownHi[v] = pal.m_broadHi[v];
    g_crownLo[3] = pal.m_birchLo, g_crownHi[3] = pal.m_birchHi;
    buildTrees();
    buildGround( quality );
    buildWater();
    findClubhouse();
    buildBackdrop( quality );

    // The trees of the hole as the Terrain made them (their forms and scales: what is drawn is what the ball meets;
    // the woods beyond out of bounds are thinned there too): broadleaves, conifers, birches, the landscape's accent
    // trees, the vineyard's poplars and willows, the pines of the heath and the coast, the heath's junipers.
    for ( const TreeS &t : terrain.trees() )
    {
        const int    proto = protoOf( t, pal.m_vineyard, pal.m_accentShare );
        const float  sxz = t.m_scale.x, sy = t.m_scale.y;
        const Matrix m = MatrixMultiply( MatrixMultiply( MatrixScale( sxz, sy, sxz ), MatrixRotateY( t.m_turn ) ),
                                         MatrixTranslate( t.m_pos.x, t.m_pos.y - 0.05f, t.m_pos.z ) );
        m_instances[proto].push_back( m );
    }
    buildPlants();
    buildLods();
    buildFoliageTrees();
    buildCells();
    buildLanterns();
    if ( m_mood == MoodE::EVENING && quality > 0 )
    {
        // What shines on the blades: the lanterns of the dusk (Night.cpp) and the two beside the tee.
        std::vector<Vector3> lamps = nightLanternSpots( terrain );
        for ( size_t k = 0; k < m_glows.size(); ++k )
            if ( m_glowSize[k] < 2.0f ) lamps.push_back( m_glows[k] );
        m_grass.setLamps( lamps, 4.2f );
    }
    m_seaBox = m_sea.vertexCount > 0 ? GetMeshBoundingBox( m_sea ) : BoundingBox{};

    // The flag, the cup, the tee markers.
    MeshBuilder pole;
    pole.tube( { 0, 0, 0 }, { 0, FlagHeight, 0 }, 0.0125f, 8, { 250, 250, 245, 255 } );
    for ( int k = 0; k < 6; ++k )
        pole.tube( { 0, 0.15f + k * 0.38f, 0 }, { 0, 0.15f + k * 0.38f + 0.19f, 0 }, 0.0135f, 8, { 230, 70, 60, 255 } );
    pole.frustum( { 0, FlagHeight, 0 }, 0.03f, 0.02f, 0.0f, 8, { 250, 200, 60, 255 }, { 250, 200, 60, 255 } );
    m_pole = pole.build();
    MeshBuilder cloth;
    const int   cu = 8, cv = 4;
    const float fw = 0.55f, fh = 0.36f;
    for ( int i = 0; i < cu; ++i )
        for ( int j = 0; j < cv; ++j )
        {
            const float   u0 = static_cast<float>( i ) / cu, u1 = static_cast<float>( i + 1 ) / cu;
            const float   v0 = static_cast<float>( j ) / cv, v1 = static_cast<float>( j + 1 ) / cv;
            const Color   c = { 236, 84, 70, 255 };
            const Vector3 a = { u0 * fw, -v0 * fh, 0 }, b = { u1 * fw, -v0 * fh, 0 }, d = { u0 * fw, -v1 * fh, 0 },
                          e = { u1 * fw, -v1 * fh, 0 };
            for ( float side : { 1.0f, -1.0f } )
            {
                const Vector3 n = { 0, 0, side };
                auto          v = [&]( Vector3 p, float uu, float vv ) { cloth.vertex( p, n, c, { uu, vv } ); };
                if ( side > 0 )
                {
                    v( a, u0, v0 ), v( d, u0, v1 ), v( e, u1, v1 );
                    v( a, u0, v0 ), v( e, u1, v1 ), v( b, u1, v0 );
                }
                else
                {
                    v( a, u0, v0 ), v( e, u1, v1 ), v( d, u0, v1 );
                    v( a, u0, v0 ), v( b, u1, v0 ), v( e, u1, v1 );
                }
            }
        }
    m_flag = cloth.build();
    const Vector3 pin = terrain.pin();
    m_flagAt = MatrixTranslate( pin.x, pin.y, pin.z );
    MeshBuilder cup;
    for ( int k = 0; k < 20; ++k )
    {
        const float a0 = 2.0f * Pi * k / 20, a1 = 2.0f * Pi * ( k + 1 ) / 20;
        const Vector3 p0 = { std::cos( a0 ), 0, std::sin( a0 ) }, p1 = { std::cos( a1 ), 0, std::sin( a1 ) };
        cup.triangle( { 0, 0.006f, 0 }, p1 * CupRadius + Vector3{ 0, 0.006f, 0 }, p0 * CupRadius + Vector3{ 0, 0.006f, 0 },
                      { 24, 26, 22, 255 } );
        cup.quad( p0 * CupRadius + Vector3{ 0, 0.007f, 0 }, p1 * CupRadius + Vector3{ 0, 0.007f, 0 },
                  p1 * ( CupRadius + 0.012f ) + Vector3{ 0, 0.007f, 0 }, p0 * ( CupRadius + 0.012f ) + Vector3{ 0, 0.007f, 0 },
                  { 245, 245, 240, 255 } );
    }
    m_cup = cup.build();
    m_cupAt = MatrixTranslate( pin.x, pin.y, pin.z );
    MeshBuilder marker;
    marker.frustum( { 0, 0, 0 }, 0.10f, 0.11f, 0.11f, 10, { 250, 240, 225, 255 }, { 250, 240, 225, 255 } );
    marker.frustum( { 0, 0.10f, 0 }, 0.08f, 0.11f, 0.0f, 10, { 236, 96, 70, 255 }, { 250, 140, 100, 255 } );
    m_marker = marker.build();
    const Vector3 tee = terrain.tee();
    const std::vector<CentreS> &line = terrain.centreLine();
    const Vector2 dir = line.size() > 4 ? Vector2Normalize( line[4].m_pos - line[0].m_pos ) : Vector2{ 0, 1 };
    const Vector2 left = { dir.y, -dir.x };
    for ( int k = 0; k < 2; ++k )
    {
        const Vector2 p = Vector2{ tee.x, tee.z } + left * ( k == 0 ? 2.6f : -2.6f ) + dir * 1.5f;
        m_markers[k] = MatrixTranslate( p.x, terrain.heightAt( p.x, p.y ) - 0.01f, p.y );
    }
    m_ready = true;
}

void Scenery::buildGround( int quality )
{
    const Terrain &t = *m_terrain;
    const PaletteS pal = paletteFor( m_look, m_mood, m_season );
    const GreenS  &g = t.hole().m_green;
    const float    gr = std::max( g.m_radii.x, g.m_radii.y ) + 14.0f;
    const float    coarse = quality >= 2 ? 1.0f : quality == 1 ? 1.5f : 2.0f;
    const Vector2  lo = t.gridMin(), hi = t.gridMax();

    // The masks at the terrain's grid, softened once.
    {
        const int                  nx = t.nx(), nz = t.nz();
        std::vector<unsigned char> raw( static_cast<size_t>( nx ) * nz * 4 ), px( raw.size() );
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
            {
                const SurfaceE s = t.surfaceSample( i, j );
                unsigned char *q = &raw[( static_cast<size_t>( j ) * nx + i ) * 4];
                q[0] = s == SurfaceE::FAIRWAY || s == SurfaceE::TEE ? 255 : 0;
                q[1] = s == SurfaceE::PUTTING_GREEN ? 255 : s == SurfaceE::FRINGE ? 128 : 0;
                q[2] = s == SurfaceE::BUNKER ? 255 : 0;
                q[3] = s == SurfaceE::PATH ? 255 : 0;
            }
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
                for ( int c = 0; c < 4; ++c )
                {
                    int sum = 0, w = 0;
                    for ( int dj = -1; dj <= 1; ++dj )
                        for ( int di = -1; di <= 1; ++di )
                        {
                            const int ii = std::clamp( i + di, 0, nx - 1 ), jj = std::clamp( j + dj, 0, nz - 1 );
                            const int k = ( di == 0 ? 2 : 1 ) * ( dj == 0 ? 2 : 1 );
                            sum += raw[( static_cast<size_t>( jj ) * nx + ii ) * 4 + c] * k;
                            w += k;
                        }
                    px[( static_cast<size_t>( j ) * nx + i ) * 4 + c] = static_cast<unsigned char>( sum / w );
                }
        Image img = { px.data(), nx, nz, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        m_mask = LoadTextureFromImage( img );
        SetTextureFilter( m_mask, TEXTURE_FILTER_BILINEAR );
        SetTextureWrap( m_mask, TEXTURE_WRAP_CLAMP );
    }

    // The trees' shade baked at 1 m: ambient occlusion round the trunks, the crowns' sun shadow (where the shadow
    // map does not reach).
    const Vector3 sun = Vector3Normalize( lightFor( m_mood ).m_sunDir );
    const int     bw = static_cast<int>( hi.x - lo.x ) + 2, bh = static_cast<int>( hi.y - lo.y ) + 2;
    std::vector<float> aoMap( static_cast<size_t>( bw ) * bh, 1.0f ), sunMap( aoMap.size(), 1.0f );
    {
        const Vector2 sh = Vector2Normalize( { sun.x, sun.z } );
        const float   along = 1.0f / std::max( sun.y, 0.2f );
        for ( const TreeS &tr : t.trees() )
        {
            const float   cr = tr.m_crown;
            const float   cy = tr.m_height * ( tr.m_conifer ? 0.5f : 0.62f );
            const Vector2 c = { tr.m_pos.x - sun.x / std::max( sun.y, 0.2f ) * cy, tr.m_pos.z - sun.z / std::max( sun.y, 0.2f ) * cy };
            const float   reach = cr * along + 2.0f;
            for ( int j = static_cast<int>( std::min( c.y, tr.m_pos.z ) - reach - lo.y ); j <= static_cast<int>( std::max( c.y, tr.m_pos.z ) + reach - lo.y ) + 1; ++j )
                for ( int i = static_cast<int>( std::min( c.x, tr.m_pos.x ) - reach - lo.x ); i <= static_cast<int>( std::max( c.x, tr.m_pos.x ) + reach - lo.x ) + 1; ++i )
                {
                    if ( i < 0 || j < 0 || i >= bw || j >= bh ) continue;
                    const Vector2 p = { lo.x + i, lo.y + j };
                    const size_t  k = static_cast<size_t>( j ) * bw + i;
                    // The shadow: an ellipse stretched along the sun.
                    const Vector2 d = p - c;
                    const float   a = Vector2DotProduct( d, sh ) / along, b = Vector2DotProduct( d, { -sh.y, sh.x } );
                    const float   e = std::sqrt( a * a + b * b ) / ( cr * ( tr.m_conifer ? 0.85f : 1.0f ) );
                    sunMap[k] *= 1.0f - ( pal.m_bare && !tr.m_conifer ? 0.3f : 0.78f ) * ( 1.0f - smooth01( ( e - 0.55f ) / 0.5f ) );
                    const float r = Vector2Distance( p, { tr.m_pos.x, tr.m_pos.z } ) / cr;
                    aoMap[k] *= 1.0f - 0.32f * ( 1.0f - smooth01( ( r - 0.15f ) / 1.2f ) );
                }
        }
    }
    auto baked = [&]( const std::vector<float> &m, float x, float z )
    {
        const float fx = clampf( x - lo.x, 0.0f, bw - 1.001f ), fz = clampf( z - lo.y, 0.0f, bh - 1.001f );
        const int   i = static_cast<int>( fx ), j = static_cast<int>( fz );
        const float u = fx - i, v = fz - j;
        auto at = [&]( int a, int b ) { return m[static_cast<size_t>( std::min( b, bh - 1 ) ) * bw + std::min( a, bw - 1 )]; };
        return lerpf( lerpf( at( i, j ), at( i + 1, j ), u ), lerpf( at( i, j + 1 ), at( i + 1, j + 1 ), u ), v );
    };

    // The distance to open water (m, up to a few metres; chamfered over the terrain's grid): near the line of play a
    // pale band of gravel and dried mud runs along the banks, so the water's outline reads from the tee even where the
    // water itself lies low or behind a rise (the coast has its beach instead).
    const int          snx = t.nx(), snz = t.nz();
    std::vector<float> shoreDist( static_cast<size_t>( snx ) * snz, 99.0f );
    const bool         coast = m_look.m_theme == ThemeE::LINKS;
    {
        for ( int j = 0; j < snz; ++j )
            for ( int i = 0; i < snx; ++i )
                if ( t.waterSample( i, j ) > t.heightSample( i, j ) ) shoreDist[static_cast<size_t>( j ) * snx + i] = 0.0f;
        const float c1 = t.cell(), c2 = t.cell() * 1.4142f;
        auto        relax = [&]( int i, int j, int di, int dj, float c )
        {
            const int ii = i + di, jj = j + dj;
            if ( ii < 0 || jj < 0 || ii >= snx || jj >= snz ) return;
            float &d = shoreDist[static_cast<size_t>( j ) * snx + i];
            d = std::min( d, shoreDist[static_cast<size_t>( jj ) * snx + ii] + c );
        };
        for ( int j = 0; j < snz; ++j )
            for ( int i = 0; i < snx; ++i ) relax( i, j, -1, 0, c1 ), relax( i, j, 0, -1, c1 ), relax( i, j, -1, -1, c2 ), relax( i, j, 1, -1, c2 );
        for ( int j = snz - 1; j >= 0; --j )
            for ( int i = snx - 1; i >= 0; --i ) relax( i, j, 1, 0, c1 ), relax( i, j, 0, 1, c1 ), relax( i, j, 1, 1, c2 ), relax( i, j, -1, 1, c2 );
    }
    const Color shoreCol = coast                             ? Color{ 226, 210, 166, 255 }
                           : m_look.m_theme == ThemeE::HEATH ? Color{ 150, 128, 96, 255 }
                                                             : Color{ 188, 178, 144, 255 };
    auto        shoreBand = [&]( float x, float z )
    {
        const int i = std::clamp( static_cast<int>( std::lround( ( x - lo.x ) / t.cell() ) ), 0, snx - 1 );
        const int j = std::clamp( static_cast<int>( std::lround( ( z - lo.y ) / t.cell() ) ), 0, snz - 1 );
        const float d = shoreDist[static_cast<size_t>( j ) * snx + i];
        // The coast has its beach instead: sand up into the first marram, in tongues.
        if ( coast )
            return d > 13.0f ? 0.0f
                             : 1.0f - smooth01( ( d - 1.0f - 5.0f * fbm( x * 0.16f + 4.0f, z * 0.16f ) ) / 5.0f );
        if ( d <= 0.0f || d > 4.0f ) return 0.0f;
        const float nearPlay = 1.0f - smooth01( ( t.fairwayEdgeAt( x, z ) - 15.0f ) / 35.0f );
        const float ragged = 0.75f + 0.5f * fbm( x * 0.35f + 4.0f, z * 0.35f );
        return ( 1.0f - smooth01( ( d - 0.6f * ragged ) / ( 2.4f * ragged ) ) ) * nearPlay;
    };

    // Tall sedge on the damp ground behind it, in stretches with gaps.
    auto dampBand = [&]( float x, float z )
    {
        if ( coast ) return 0.0f;
        const int   i = std::clamp( static_cast<int>( std::lround( ( x - lo.x ) / t.cell() ) ), 0, snx - 1 );
        const int   j = std::clamp( static_cast<int>( std::lround( ( z - lo.y ) / t.cell() ) ), 0, snz - 1 );
        const float d = shoreDist[static_cast<size_t>( j ) * snx + i];
        if ( d <= 0.0f || d > 6.0f ) return 0.0f;
        return smooth01( ( d - 1.0f ) / 1.0f ) * ( 1.0f - smooth01( ( d - 3.0f ) / 2.5f ) ) *
               smooth01( ( fbm( x * 0.09f + 13.0f, z * 0.09f ) - 0.42f ) / 0.14f );
    };

    {
        // The grass: its colours with the course's tint, the trees' shade and the shore band as the ground has them.
        GrassLookS  look = grassLook( m_look.m_theme, m_season );
        const Color gt = m_look.m_grassTint;
        for ( Color *c :
              { &look.m_fairway, &look.m_green, &look.m_semi, &look.m_rough, &look.m_forest, &look.m_sedge } )
            *c = tint( *c, gt );
        if ( m_mood != MoodE::MORNING ) look.m_dew *= 0.3f;   // the sun dries it
        look.m_bank = pal.m_bank, look.m_shore = shoreCol;
        look.m_on = look.m_on && !t.hole().m_garden;
        m_grass.build( t, look, quality,
                       [&]( float x, float z )
                       {
                           return GrassSpotS{ std::max( baked( aoMap, x, z ), 0.45f ), baked( sunMap, x, z ),
                                              shoreBand( x, z ), dampBand( x, z ) };
                       } );
    }

    const std::vector<float> xs = axisSteps( lo.x, hi.x, g.m_centre.x - gr, g.m_centre.x + gr, coarse, 0.5f );
    const std::vector<float> zs = axisSteps( lo.y, hi.y, g.m_centre.y - gr, g.m_centre.y + gr, coarse, 0.5f );
    const int   block = 120;
    // The blocks are worked out side by side (they only read the terrain), then go up one after the other.
    struct BlockS
    {
        size_t   m_x0, m_z0;        ///< its first corner
        IndexedS m_mesh{};          ///< its vertices and triangles
        Vector3  m_min{}, m_max{};  ///< its box
    };
    std::vector<BlockS> blocks;
    for ( size_t z0 = 0; z0 + 1 < zs.size(); z0 += block )
        for ( size_t x0 = 0; x0 + 1 < xs.size(); x0 += block ) blocks.push_back( { x0, z0 } );
    overRows( static_cast<int>( blocks.size() ),
        [&]( int at )
        {
            const size_t x0 = blocks[at].m_x0, z0 = blocks[at].m_z0;
            const size_t z1 = std::min( z0 + block, zs.size() - 1 ), x1 = std::min( x0 + block, xs.size() - 1 );
            IndexedS     m;
            const int    w = static_cast<int>( x1 - x0 + 1 );
            Vector3      bmin = { 1e9f, 1e9f, 1e9f }, bmax = { -1e9f, -1e9f, -1e9f };
            for ( size_t j = z0; j <= z1; ++j )
                for ( size_t i = x0; i <= x1; ++i )
                {
                    const float x = xs[i], z = zs[j];
                    const float h = t.heightAt( x, z );
                    const Vector3 n = t.normalAt( x, z );
                    // The rough family's colour and wildness round the point, averaged so edges are soft.
                    float r = 0, gg = 0, b = 0, wild = 0;
                    int   cnt = 0;
                    for ( float dz = -1.0f; dz <= 1.0f; dz += 1.0f )
                        for ( float dx = -1.0f; dx <= 1.0f; dx += 1.0f )
                        {
                            const SurfaceE s = t.surfaceAt( x + dx, z + dz );
                            const Color    c = groundColor( s, pal );
                            r += c.r, gg += c.g, b += c.b;
                            wild += wildness( s );
                            ++cnt;
                        }
                    // On the coast a sandy beach round the water: pale sand, no wild grass.
                    if ( coast && !m_grass.on() )
                    {
                        int wet = 0;
                        for ( float rr : { 2.5f, 5.0f, 8.0f } )
                            for ( int a = 0; a < 8; ++a )
                                wet += t.surfaceAt( x + std::cos( a * 0.785f ) * rr, z + std::sin( a * 0.785f ) * rr ) == SurfaceE::WATER ? 1 : 0;
                        const float beach = smooth01( wet / 7.0f );
                        r = lerpf( r, 222.0f * cnt, beach ), gg = lerpf( gg, 206.0f * cnt, beach ), b = lerpf( b, 162.0f * cnt, beach );
                        wild *= 1.0f - beach;
                    }
                    // The pale shore band near the line of play.
                    if ( const float sb = coast && !m_grass.on() ? 0.0f : shoreBand( x, z ); sb > 0.0f )
                    {
                        const float k = 0.8f * sb;
                        r = lerpf( r, shoreCol.r * static_cast<float>( cnt ), k ), gg = lerpf( gg, shoreCol.g * static_cast<float>( cnt ), k );
                        b = lerpf( b, shoreCol.b * static_cast<float>( cnt ), k );
                        wild *= 1.0f - 0.85f * sb;
                    }
                    // Large, soft patches of a different green.
                    // (The new grass has its colours in Grass's own textures.)
                    const float var = m_grass.on() ? 0.0f : ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 0.3f * ( wild / cnt );
                    const float k = 1.0f / cnt;
                    m.m_pos.insert( m.m_pos.end(), { x, h, z } );
                    m.m_nrm.insert( m.m_nrm.end(), { n.x, n.y, n.z } );
                    auto ch = [&]( float v, float f ) { return static_cast<unsigned char>( clampf( v * k * f, 0.0f, 255.0f ) ); };
                    const float sunVis = baked( sunMap, x, z ), ao = baked( aoMap, x, z );
                    m.m_col.insert( m.m_col.end(), { ch( r, 1.0f + var * 0.7f ), ch( gg, 1.0f + var ), ch( b, 1.0f - var * 0.4f ),
                                                     static_cast<unsigned char>( 255.0f * clampf( sunVis, 0.0f, 1.0f ) ) } );
                    m.m_uv.insert( m.m_uv.end(), { t.alongAt( x, z ) / ( t.surfaceAt( x, z ) == SurfaceE::TEE ? 1.6f : 7.5f ), wild * k } );
                    m.m_uv2.insert( m.m_uv2.end(),
                                    { std::max( ao, 0.45f ), m_grass.on() ? m_grass.stripeAt( x, z ) : 0.0f } );
                    bmin = Vector3Min( bmin, { x, h, z } );
                    bmax = Vector3Max( bmax, { x, h, z } );
                }
            for ( int j = 0; j < static_cast<int>( z1 - z0 ); ++j )
                for ( int i = 0; i < w - 1; ++i )
                {
                    const unsigned short a = static_cast<unsigned short>( j * w + i ), b = static_cast<unsigned short>( a + 1 );
                    const unsigned short c = static_cast<unsigned short>( a + w ), d = static_cast<unsigned short>( c + 1 );
                    m.m_idx.insert( m.m_idx.end(), { a, c, d, a, d, b } );
                }
            blocks[at].m_mesh = std::move( m ), blocks[at].m_min = bmin, blocks[at].m_max = bmax;
        } );
    for ( const BlockS &b : blocks )
    {
        ChunkS chunk;
        chunk.m_mesh = b.m_mesh.upload();
        chunk.m_box = { b.m_min, b.m_max };
        m_chunks.push_back( chunk );
    }
}

void Scenery::buildWater()
{
    const Terrain &t = *m_terrain;
    const int      step = 2;   // every metre
    // The sea has surf on its beach (a hole with a sea band: only that band; the older links holes: all their water).
    bool           seaBands = false;
    for ( const WaterBandS &b : t.hole().m_bands ) seaBands = seaBands || b.m_sea;
    const bool     coast = m_look.m_theme == ThemeE::LINKS && !seaBands;
    const int      nx = t.nx() / step, nz = t.nz() / step;
    std::vector<float> level( static_cast<size_t>( nx ) * nz, Terrain::NoWater );
    for ( int j = 0; j < nz; ++j )
        for ( int i = 0; i < nx; ++i )
        {
            float l = Terrain::NoWater;
            for ( int dj = -3; dj <= 3; ++dj )
                for ( int di = -3; di <= 3; ++di )
                {
                    const int si = i * step + di, sj = j * step + dj;
                    if ( si < 0 || sj < 0 || si >= t.nx() || sj >= t.nz() ) continue;
                    l = std::max( l, t.waterSample( si, sj ) );
                }
            level[static_cast<size_t>( j ) * nx + i] = l;
        }
    MeshBuilder mb;
    const Vector2 lo = t.gridMin();
    const float   c = t.cell() * step;
    m_pools.clear();
    for ( int j = 0; j + 1 < nz; ++j )
        for ( int i = 0; i + 1 < nx; ++i )
        {
            const float l[4] = { level[static_cast<size_t>( j ) * nx + i], level[static_cast<size_t>( j ) * nx + i + 1],
                                 level[static_cast<size_t>( j + 1 ) * nx + i], level[static_cast<size_t>( j + 1 ) * nx + i + 1] };
            if ( l[0] <= Terrain::NoWater || l[1] <= Terrain::NoWater || l[2] <= Terrain::NoWater || l[3] <= Terrain::NoWater ) continue;
            {
                // The sheets of water by their level (the mirror picks one).
                const Vector2 at = { lo.x + ( i + 0.5f ) * c, lo.y + ( j + 0.5f ) * c };
                PoolS *pool = nullptr;
                for ( PoolS &q : m_pools )
                    if ( std::fabs( q.m_level - l[0] ) < 0.05f && Vector2Distance( q.m_centre, at ) < 160.0f ) pool = &q;
                if ( !pool ) m_pools.push_back( { l[0], at, 0.0f } ), pool = &m_pools.back();
                const float a = c * c;
                pool->m_centre = ( pool->m_centre * pool->m_area + at * a ) / ( pool->m_area + a );
                pool->m_area += a;
            }
            auto v = [&]( int di, int dj, float lv )
            {
                // uv: the depth and the surf; uv2: the current here (rivers and brooks; zero: the landscape's own).
                const float x = lo.x + ( i + di ) * c, z = lo.y + ( j + dj ) * c;
                const bool  surf = coast || ( seaBands && t.seaAt( x, z ) );
                mb.vertex2( { x, lv, z }, { 0, 1, 0 }, WHITE, { lv - t.heightAt( x, z ), surf ? 1.0f : 0.0f }, t.flowAt( x, z ) );
            };
            v( 0, 0, l[0] ), v( 0, 1, l[2] ), v( 1, 1, l[3] );
            v( 0, 0, l[0] ), v( 1, 1, l[3] ), v( 1, 0, l[1] );
        }
    m_water = mb.build();
}

namespace
{

/** @brief The backdrop's shape: distance outside the hole's grid, the height there, by the landscape. */
struct BackdropS
{
    const Terrain *m_t = nullptr;
    Vector2        m_lo{}, m_hi{}, m_mid{};
    BackdropE      m_kind = BackdropE::HILLS;
    Vector2        m_waterDir[2] = {};   ///< towards the sea or the lake
    float          m_halfExt[2] = {};    ///< the grid's half extent along them
    int            m_waterDirs = 0;      ///< 0 .. 2
    float          m_near = 160.0f;      ///< the shore this far beyond the grid
    float          m_width = 1e9f;       ///< the lake's width (the sea: endless)
    float          m_level = -1e9f;      ///< the water's level
    float          m_base = 0.0f;        ///< the hole's lowest ground (mountains rise from it)

    float outside( float x, float z ) const
    {
        const float dx = std::max( { m_lo.x - x, 0.0f, x - m_hi.x } ), dz = std::max( { m_lo.y - z, 0.0f, z - m_hi.y } );
        return std::sqrt( dx * dx + dz * dz );
    }
    /** @return how far beyond the shore a point lies along water direction k (negative: on land) */
    float beyondShore( float x, float z, int k ) const
    {
        const Vector2 d = { x - m_mid.x, z - m_mid.y };
        const Vector2 w = m_waterDir[k];
        const float   along = d.x * -w.y + d.y * w.x;
        return d.x * w.x + d.y * w.y - m_halfExt[k] - m_near + ( fbm( along * 0.004f + 7.0f * k, 3.0f ) - 0.5f ) * ( m_kind == BackdropE::VALLEY ? 70.0f : 220.0f );
    }
    float height( float x, float z ) const
    {
        const float cx = clampf( x, m_lo.x, m_hi.x ), cz = clampf( z, m_lo.y, m_hi.y );
        const float edge = m_t->heightAt( cx, cz );
        const float d = outside( x, z );
        if ( d <= 0.0f ) return edge - 1.0f;
        float hills = ( 0.5f + fbm( x * 0.0022f + 3.0f, z * 0.0022f ) ) * 140.0f;
        if ( m_kind == BackdropE::SEA ) hills *= 0.35f;
        if ( m_kind == BackdropE::HEATH ) hills *= 0.3f;   // gently rolling
        float h = edge - 1.0f + d * 0.035f + smooth01( ( d - 150.0f ) / 1100.0f ) * hills +
                  ( fbm( x * 0.012f, z * 0.012f ) - 0.5f ) * 8.0f * smooth01( d / 60.0f );
        if ( m_kind == BackdropE::HEATH ) h += ( fbm( x * 0.005f + 6.0f, z * 0.005f ) - 0.5f ) * 22.0f * smooth01( d / 120.0f );   // long low swells
        if ( m_kind == BackdropE::SEA ) h += ( fbm( x * 0.009f + 1.0f, z * 0.009f ) - 0.35f ) * 26.0f * smooth01( d / 90.0f );   // dunes
        if ( m_kind == BackdropE::MOUNTAINS )
        {
            // Ridges and peaks round the valley: rising behind the near hills, highest far out.
            const float ridge = std::pow( clampf( 1.0f - std::fabs( fbm( x * 0.00055f + 5.0f, z * 0.00055f ) * 2.0f - 1.0f ) * 1.7f, 0.0f, 1.0f ), 1.4f );
            const float jag = fbm( x * 0.0035f, z * 0.0035f ) - 0.5f;
            // Sharp crests and horns on the ridges: a ridged noise of its own, cubed (crisp peaks, not soft domes).
            const float crest = std::pow( clampf( 1.0f - std::fabs( fbm( x * 0.0013f + 2.0f, z * 0.0013f - 3.0f ) * 2.0f - 1.0f ) * 1.4f, 0.0f, 1.0f ), 3.0f );
            const float rise = smooth01( ( d - 650.0f ) / 2300.0f );
            h = std::max( h, m_base + rise * ( 170.0f + 780.0f * ridge + 430.0f * crest * ( 0.4f + ridge ) + jag * 240.0f ) + d * 0.015f );
        }
        for ( int k = 0; k < m_waterDirs; ++k )
        {
            const float sd = beyondShore( x, z, k );
            if ( sd < -260.0f ) continue;
            float hw;
            if ( m_kind == BackdropE::VALLEY )
            {
                // The river valley: the near bank down to the water, the broad river, the far bank rising steep to the
                // vineyards' hills (higher than the hills round it: it closes the view).
                if ( sd < 0.0f ) hw = lerpf( h, m_level + 1.0f, smooth01( ( sd + 220.0f ) / 220.0f ) );
                else if ( sd < m_width ) hw = m_level - 0.4f - 3.5f * smooth01( sd / 40.0f ) * ( 1.0f - smooth01( ( sd - m_width + 40.0f ) / 40.0f ) );
                else
                {
                    const float up = sd - m_width;
                    hw = m_level + 0.6f + 24.0f * smooth01( up / 70.0f ) + 230.0f * smooth01( ( up - 30.0f ) / 720.0f ) +
                         ( fbm( x * 0.004f + 3.0f, z * 0.004f ) - 0.5f ) * 110.0f * smooth01( ( up - 250.0f ) / 400.0f );
                }
                h = sd > 0.0f ? hw : std::min( h, hw );
                continue;
            }
            if ( m_width > 1e8f )
            {
                // The coast: down to the beach, then the sea floor.
                hw = lerpf( h, m_level + 1.2f, smooth01( ( sd + 220.0f ) / 220.0f ) );
                if ( sd > 0.0f ) hw = m_level + 1.2f - smooth01( sd / 70.0f ) * 2.4f - std::min( sd, 2000.0f ) * 0.012f;
            }
            else
            {
                // A lake: a shore, the water, the far shore rising back to the hills.
                const Vector2 dd = { x - m_mid.x, z - m_mid.y };
                const float   lat = std::fabs( dd.x * -m_waterDir[k].y + dd.y * m_waterDir[k].x );
                const float   inLake = smooth01( ( sd + 140.0f ) / 140.0f ) * ( 1.0f - smooth01( ( sd - m_width ) / 260.0f ) ) *
                                     ( 1.0f - smooth01( ( lat - 700.0f ) / 260.0f ) );
                const float deep = smooth01( sd / 60.0f ) * ( 1.0f - smooth01( ( sd - m_width + 60.0f ) / 60.0f ) ) * ( 1.0f - smooth01( ( lat - 660.0f ) / 60.0f ) );
                hw = lerpf( h, m_level + 0.8f, inLake ) - deep * 4.0f;
            }
            h = std::min( h, hw );
        }
        return h;
    }
};

/** @return the backdrop of a hole in a landscape */
BackdropS backdropFor( const Terrain &t, const CourseLookS &look, BackdropE kind )
{
    BackdropS b;
    b.m_t = &t;
    b.m_lo = t.gridMin();
    b.m_hi = t.gridMax();
    b.m_mid = ( b.m_lo + b.m_hi ) * 0.5f;
    b.m_kind = kind;
    b.m_base = t.heightRange().x;
    const Vector2 fwd = Vector2Normalize( t.centreLine().size() > 2 ? t.centreLine().back().m_pos - t.centreLine().front().m_pos : Vector2{ 0, 1 } );
    const Vector2 side = { fwd.y, -fwd.x };
    const unsigned seed = t.hole().m_seed;
    auto ext = [&]( Vector2 d ) { return std::fabs( d.x ) * ( b.m_hi.x - b.m_lo.x ) * 0.5f + std::fabs( d.y ) * ( b.m_hi.y - b.m_lo.y ) * 0.5f; };
    if ( kind == BackdropE::SEA )
    {
        b.m_waterDir[0] = side * ( seed % 2 ? 1.0f : -1.0f );
        b.m_waterDirs = 1;
        if ( seed % 3 == 0 ) b.m_waterDir[1] = fwd, b.m_waterDirs = 2;   // the sea behind the green too
        b.m_near = 150.0f;
        b.m_level = t.heightRange().x - 1.5f;
    }
    if ( kind == BackdropE::VALLEY )
    {
        // The river runs along the hole on one side, beyond a strip of meadow.
        b.m_waterDir[0] = side * ( seed % 2 ? 1.0f : -1.0f );
        b.m_waterDirs = 1;
        b.m_near = 110.0f;
        b.m_width = 210.0f;
        b.m_level = t.heightRange().x - 2.5f;
    }
    if ( kind == BackdropE::LAKESHORE )
    {
        b.m_waterDir[0] = Vector2Normalize( side * ( seed % 2 ? 1.0f : -1.0f ) + fwd * 0.6f );
        b.m_waterDirs = 1;
        b.m_near = 90.0f;
        b.m_width = 900.0f;
        b.m_level = t.heightRange().x - 1.0f;
    }
    for ( int k = 0; k < b.m_waterDirs; ++k ) b.m_halfExt[k] = ext( b.m_waterDir[k] );
    (void)look;
    return b;
}

/** @brief The vineyard's frame on the backdrop: the rows run down towards the river, the parcels lie along it. */
struct VineFrameS
{
    Vector2 m_down{ 1.0f, 0.0f };   ///< towards the river
    Vector2 m_along{ 0.0f, 1.0f };  ///< along it
    Vector2 m_mid{};                ///< the frame's origin

    /** @return the row coordinate (one per 2.6 m across the rows) and whether vines grow here (0..1, the parcels) */
    Vector2 at( float x, float z ) const
    {
        const Vector2 d = { x - m_mid.x, z - m_mid.y };
        const float   along = d.x * m_along.x + d.y * m_along.y, across = d.x * m_down.x + d.y * m_down.y;
        const float   fa = along / 70.0f - std::floor( along / 70.0f ), fc = across / 110.0f - std::floor( across / 110.0f );
        const bool    vines = hash2( std::floor( along / 70.0f ) + 0.5f, std::floor( across / 110.0f ) + 0.25f ) < 0.72f;
        const float   paths = smooth01( std::min( fa, 1.0f - fa ) * 70.0f / 3.0f ) * smooth01( std::min( fc, 1.0f - fc ) * 110.0f / 3.0f );   // tracks between the parcels
        return { along / 2.6f, vines ? paths : 0.0f };
    }
};

/** @return the vine frame of a backdrop (VALLEY) */
VineFrameS vineFrame( const BackdropS &b )
{
    VineFrameS f;
    f.m_mid = b.m_mid;
    if ( b.m_waterDirs > 0 ) f.m_down = b.m_waterDir[0];
    f.m_along = { -f.m_down.y, f.m_down.x };
    return f;
}

}   // namespace

float Scenery::backdropHeight( float x, float z ) const
{
    if ( !m_terrain ) return 0.0f;
    const BackdropS b = backdropFor( *m_terrain, m_look, paletteFor( m_look, m_mood, m_season ).m_backdrop );
    return b.height( x, z );
}

namespace
{

/**
 * @brief Adds a house: walls, a gable roof along its depth (eaves overhang).
 * @param[in,out] vb     the builder
 * @param[in]     c      the middle of its floor
 * @param[in]     yaw    turned about y
 * @param[in]     w      width
 * @param[in]     d      depth
 * @param[in]     hw     wall height
 * @param[in]     roof   roof height
 * @param[in]     wall   wall colour
 * @param[in]     tile   roof colour
 * @param[in]     eave   the eaves' overhang
 */
void house( MeshBuilder &vb, Vector3 c, float yaw, float w, float d, float hw, float roof, Color wall, Color tile, float eave = 0.5f,
            MeshBuilder *glass = nullptr )
{
    const Vector3 ax = { std::cos( yaw ), 0, -std::sin( yaw ) }, az = { std::sin( yaw ), 0, std::cos( yaw ) };
    vb.box( c + Vector3{ 0, hw * 0.5f, 0 }, ax * ( w * 0.5f ), { 0, hw * 0.5f, 0 }, az * ( d * 0.5f ), wall );
    const Vector3 e0 = c + Vector3{ 0, hw, 0 } - az * ( d * 0.5f + eave * 0.8f ), e1 = c + Vector3{ 0, hw, 0 } + az * ( d * 0.5f + eave * 0.8f );
    const Vector3 ridge = { 0, roof, 0 }, ev = ax * ( w * 0.5f + eave ) - Vector3{ 0, eave * 0.35f, 0 };
    vb.quad( e0 + ev, e1 + ev, e1 + ridge, e0 + ridge, tile );
    vb.quad( e1 - ev + Vector3{ 0, -eave * 0.7f, 0 } * 0.0f, e0 - ev, e0 + ridge, e1 + ridge, tile );
    const Vector3 g0 = e0 + az * ( eave * 0.8f ), g1 = e1 - az * ( eave * 0.8f ), wx = ax * ( w * 0.5f );
    vb.triangle( g0 - wx, g0 + wx, g0 + ridge, wall );
    vb.triangle( g1 + wx, g1 - wx, g1 + ridge, wall );
    // A window or two on the long sides (dark), so the house reads as a house from afar; with a glass builder they
    // go there (LitModeE::LAMP: dark by day, lit warm at dusk).
    const Color win = { 60, 58, 62, 255 };
    for ( float sgn : { 1.0f, -1.0f } )
        for ( float t : { -0.25f, 0.25f } )
        {
            const Vector3 p = c + ax * ( sgn * ( w * 0.5f + 0.02f ) ) + az * ( t * d ) + Vector3{ 0, hw * 0.55f, 0 };
            if ( glass ) glass->box( p, ax * 0.04f, { 0, hw * 0.16f, 0 }, az * ( d * 0.07f ), { 255, 204, 124, 250 } );
            else vb.box( p, ax * 0.03f, { 0, hw * 0.16f, 0 }, az * ( d * 0.07f ), win );
        }
}

}   // namespace

void Scenery::buildBackdrop( int quality )
{
    const Terrain  &t = *m_terrain;
    const PaletteS  pal = paletteFor( m_look, m_mood, m_season );
    const BackdropS b = backdropFor( t, m_look, pal.m_backdrop );
    const Vector2   mid = b.m_mid;
    const bool      mountains = pal.m_backdrop == BackdropE::MOUNTAINS;
    const float     reach = mountains ? 4200.0f : 2600.0f, cell = mountains ? 60.0f : 40.0f;
    Rng             rng( t.hole().m_seed * 31u + 9u );
    m_seaLevel = b.m_level;
    // The river runs along the hole; its current flows one way or the other.
    m_flowDir = b.m_waterDirs > 0 ? Vector2{ -b.m_waterDir[0].y, b.m_waterDir[0].x } * ( t.hole().m_seed % 4 < 2 ? 1.0f : -1.0f ) : Vector2{ 0.0f, 1.0f };

    // Villages on the hills: a few clusters of houses, one with a church (not in the mountains or on the water).
    std::vector<Vector3> villages;
    if ( !mountains )
    {
        const Vector2 fwd = Vector2Normalize( t.centreLine().size() > 2 ? t.centreLine().back().m_pos - t.centreLine().front().m_pos : Vector2{ 0, 1 } );
        const Vector2 side = { fwd.y, -fwd.x };
        const Vector2 sites[3] = { fwd * 1.0f + side * rng.range( -0.4f, 0.4f ), side * 1.0f + fwd * rng.range( -0.2f, 0.6f ),
                                   side * -1.0f + fwd * rng.range( -0.2f, 0.6f ) };
        MeshBuilder   vb;
        MeshBuilder  &glass = g_glass;
        const bool    lakes = m_look.m_theme == ThemeE::LAKES, sea = pal.m_backdrop == BackdropE::SEA;
        const bool    valley = pal.m_backdrop == BackdropE::VALLEY, heathland = pal.m_backdrop == BackdropE::HEATH;
        for ( int v = 0; v < 3; ++v )
        {
            const Vector2 dir = Vector2Normalize( sites[v] );
            const float   ext = std::fabs( dir.x ) * ( t.gridMax().x - t.gridMin().x ) * 0.5f + std::fabs( dir.y ) * ( t.gridMax().y - t.gridMin().y ) * 0.5f;
            Vector2       far = mid + dir * ( ext + rng.range( 230.0f, 380.0f ) );
            Vector2       spread = { 1.0f, 1.0f };   // the village's extent (x: along the river in the valley)
            if ( valley && v == 0 )
            {
                // The wine village on the far bank: along the river at the foot of the vineyards, a church in the middle.
                const Vector2 w = b.m_waterDir[0], perp = { -w.y, w.x };
                far = mid + w * ( b.m_halfExt[0] + b.m_near + b.m_width + 70.0f ) + perp * rng.range( -220.0f, 220.0f );
                spread = { 1.8f, 0.45f };
            }
            if ( heathland && v == 2 ) continue;   // the heath: two farmsteads, no village
            if ( b.m_level > -1e8f && b.height( far.x, far.y ) < b.m_level + 3.0f ) continue;   // under water or on the beach
            villages.push_back( { far.x, b.height( far.x, far.y ), far.y } );
            const int houses = heathland ? 2 : 9 + rng.below( 7 );
            for ( int k = 0; k <= houses; ++k )
            {
                const bool    church = k == houses && v != 2 && !heathland;
                const float   ang = rng.range( 0.0f, 6.28f ), dist = church ? 0.0f : rng.range( 14.0f, 80.0f );
                Vector2       p = far + Vector2{ std::cos( ang ), std::sin( ang ) } * dist;
                if ( valley && v == 0 )
                {
                    const Vector2 w = b.m_waterDir[0], perp = { -w.y, w.x };
                    p = far + perp * ( std::cos( ang ) * dist * spread.x ) + w * ( std::fabs( std::sin( ang ) ) * dist * spread.y );
                }
                if ( heathland )
                {
                    // A thatched farmstead: the house, a long sheepfold, a small barn, round a yard.
                    const float   yaw = std::atan2( dir.x, dir.y ) + rng.range( -0.3f, 0.3f );
                    const Vector3 ax = { std::cos( yaw ), 0, -std::sin( yaw ) }, az = { std::sin( yaw ), 0, std::cos( yaw ) };
                    const Vector3 c0 = { far.x, b.height( far.x, far.y ) - 0.4f, far.y };
                    const Vector3 c = k == 0 ? c0 : k == 1 ? c0 + ax * 22.0f + az * 6.0f : c0 - ax * 18.0f + az * 12.0f;
                    const Color   thatch = pal.m_bare ? mixColor( { 132, 112, 82, 255 }, pal.m_snow, 0.8f ) : Color{ 136, 116, 84, 255 };
                    const Color   wall = k == 0 ? Color{ 160, 78, 58, 255 } : k == 1 ? Color{ 104, 78, 58, 255 } : Color{ 150, 112, 80, 255 };
                    const float   w = k == 0 ? 10.0f : k == 1 ? 8.0f : 6.0f, d = k == 0 ? 17.0f : k == 1 ? 22.0f : 8.0f;
                    const float   y = std::min( c.y, b.height( c.x, c.z ) - 0.4f );
                    house( vb, { c.x, y, c.z }, yaw, w, d, k == 1 ? 2.2f : 2.8f, k == 1 ? 5.2f : 6.4f, wall, thatch, 1.3f, k == 0 ? &glass : nullptr );
                    if ( k == 0 )
                    {
                        // the ridge's dark turf
                        vb.box( Vector3{ c.x, y, c.z } + Vector3{ 0, 2.8f + 6.4f, 0 }, ax * 0.35f, { 0, 0.3f, 0 }, az * ( d * 0.5f + 0.6f ), scaleColor( thatch, 0.7f ) );
                        m_glows.push_back( Vector3{ c.x, y, c.z } + Vector3{ 0, 1.8f, 0 } );
                        m_glowSize.push_back( 6.0f );
                    }
                    continue;
                }
                const float   yaw = std::atan2( dir.x, dir.y ) + ( rng.uniform() < 0.5f ? 0.0f : Pi * 0.5f ) + rng.range( -0.15f, 0.15f );
                const float   sc = 1.35f;
                const float   w = ( church ? 7.0f : rng.range( 6.0f, 9.0f ) ) * sc, d = ( church ? 16.0f : rng.range( 5.0f, 7.0f ) ) * sc;
                const float   hw = ( church ? 8.0f : rng.range( 3.5f, 4.8f ) ) * sc, roof = ( church ? 6.0f : rng.range( 3.0f, 4.2f ) ) * sc;
                const float   y0 = std::min( { b.height( p.x - 6, p.y - 6 ), b.height( p.x + 6, p.y - 6 ), b.height( p.x - 6, p.y + 6 ),
                                               b.height( p.x + 6, p.y + 6 ) } ) - 0.5f;
                Color wall = rng.uniform() < 0.7f ? Color{ 238, 230, 214, 255 } : Color{ 236, 214, 176, 255 };
                Color tile = rng.uniform() < 0.75f ? Color{ 172, 74, 52, 255 } : Color{ 110, 84, 74, 255 };
                if ( valley && !church && rng.uniform() < 0.6f ) tile = { 80, 84, 96, 255 };   // slate roofs of the wine villages
                if ( lakes && !church ) wall = rng.uniform() < 0.7f ? Color{ 158, 52, 40, 255 } : Color{ 232, 220, 190, 255 }, tile = { 72, 70, 70, 255 };
                if ( sea && !church ) wall = { 242, 240, 232, 255 }, tile = rng.uniform() < 0.5f ? Color{ 128, 108, 76, 255 } : Color{ 84, 92, 104, 255 };
                const Vector3 c = { p.x, y0, p.y };
                if ( pal.m_bare ) tile = mixColor( tile, pal.m_snow, 0.85f );   // snow on the roofs
                house( vb, c, yaw, w, d, hw, roof, wall, tile, 0.5f, &glass );
                if ( k % 3 == 0 )
                {
                    // A warm glow round a lit house at dusk.
                    m_glows.push_back( c + Vector3{ 0, hw * 0.6f, 0 } );
                    m_glowSize.push_back( 6.0f );
                }
                if ( church )
                {
                    const Vector3 az = { std::sin( yaw ), 0, std::cos( yaw ) }, ax = { std::cos( yaw ), 0, -std::sin( yaw ) };
                    const Vector3 tc = c + az * ( d * 0.5f + 3.0f );
                    vb.box( tc + Vector3{ 0, 12.0f, 0 }, ax * 3.0f, { 0, 12.0f, 0 }, az * 3.0f, wall );
                    const Color spire = pal.m_bare ? Color{ 196, 204, 208, 255 } : valley ? Color{ 74, 80, 94, 255 } : Color{ 80, 92, 84, 255 };
                    vb.frustum( tc + Vector3{ 0, 24.0f, 0 }, valley ? 20.0f : 12.0f, valley ? 3.8f : 4.2f, 0.0f, valley ? 8 : 4, spire, spire );   // the valley's slender slate spire
                }
            }
        }
        m_village = vb.build();
    }

    MeshBuilder mb;
    const int   n = static_cast<int>( 2.0f * reach / cell );
    auto        nrm = [&]( float x, float z )
    {
        const float e = 6.0f;
        return Vector3Normalize( { b.height( x - e, z ) - b.height( x + e, z ), 2.0f * e, b.height( x, z - e ) - b.height( x, z + e ) } );
    };
    const bool       valley = pal.m_backdrop == BackdropE::VALLEY;
    const VineFrameS vines = vineFrame( b );
    // How much vine grows at a point of the valley: the parcels, on land above the river, not on the steepest faces or
    // the wooded tops.
    auto vineAt = [&]( float x, float z )
    {
        if ( !valley ) return 0.0f;
        const float h = b.height( x, z ) - b.m_level;
        return vines.at( x, z ).y * smooth01( ( h - 5.0f ) / 6.0f ) * ( 1.0f - smooth01( ( h - 215.0f ) / 30.0f ) ) *
               ( 1.0f - smooth01( ( 0.62f - nrm( x, z ).y ) / 0.1f ) ) * smooth01( ( b.outside( x, z ) - 6.0f ) / 10.0f );
    };
    auto col = [&]( float x, float z )
    {
        const float d = b.outside( x, z );
        const float f = fbm( x * 0.01f, z * 0.01f );
        const float h = b.height( x, z );
        // Patchwork fields: meadows, a lighter hay field, now and then ripe corn.
        const float u = x * 0.8f + z * 0.6f, v = -x * 0.6f + z * 0.8f;
        const float field = hash2( std::floor( u / 110.0f ), std::floor( v / 75.0f ) );
        Color meadow = field < 0.45f ? pal.m_meadow[0] : field < 0.7f ? pal.m_meadow[1] : field < 0.85f ? pal.m_meadow[2] : pal.m_meadow[3];
        if ( pal.m_backdrop == BackdropE::HEATH )
        {
            // The heath: wide soft patches of heather and grass, sandy blow-outs here and there (no field pattern).
            const float hp = fbm( x * 0.006f + 5.0f, z * 0.006f );
            meadow = mixColor( mixColor( pal.m_meadow[1], pal.m_meadow[0], smooth01( ( hp - 0.38f ) / 0.2f ) ), pal.m_meadow[2], smooth01( ( fbm( x * 0.02f, z * 0.02f + 3.0f ) - 0.6f ) / 0.1f ) * 0.6f );
            meadow = mixColor( meadow, pal.m_meadow[3], smooth01( ( fbm( x * 0.015f + 9.0f, z * 0.015f ) - 0.7f ) / 0.08f ) * 0.8f );
        }
        Color c = mixColor( mixColor( meadow, pal.m_wood, clampf( f * 1.6f - 0.3f, 0.0f, 1.0f ) ), pal.m_wood, smooth01( d / 500.0f ) * 0.45f );
        if ( pal.m_backdrop == BackdropE::VALLEY )
        {
            // The vineyards: the parcels' rows (the shader draws them from the uv), woods on the tops, meadows below.
            const float vine = vineAt( x, z );
            const Color rows = pal.m_vineLeaves ? mixColor( pal.m_vineLo, mixColor( pal.m_vineHi, pal.m_vineRed, 0.3f ), 0.6f ) : Color{ 150, 132, 112, 255 };
            c = mixColor( mixColor( meadow, pal.m_wood, smooth01( ( h - b.m_level - 200.0f ) / 60.0f ) * 0.8f ), rows, vine * 0.85f );
            if ( pal.m_bare ) c = mixColor( c, Color{ 232, 236, 242, 255 }, 0.6f );   // snow between the bare rows
        }
        if ( pal.m_backdrop == BackdropE::SEA )
        {
            // Dunes: marram over sand, a pale beach, wet sand, the sea floor.
            const Color sand = { 226, 212, 170, 255 };
            c = mixColor( meadow, sand, clampf( ( fbm( x * 0.03f, z * 0.03f ) - 0.45f ) * 3.0f, 0.0f, 0.8f ) );
            c = mixColor( c, sand, smooth01( ( b.m_level + 3.5f - h ) / 2.0f ) );
            c = mixColor( c, Color{ 186, 172, 136, 255 }, smooth01( ( b.m_level + 0.6f - h ) / 1.0f ) );
            if ( pal.m_bare ) c = mixColor( c, Color{ 232, 236, 242, 255 }, 0.55f * smooth01( ( h - b.m_level - 3.0f ) / 4.0f ) );   // a dusting of snow
        }
        else if ( b.m_level > -1e8f )
        {
            // A lake's shore: a band of pale stones and reeds, the lake bed.
            c = mixColor( c, Color{ 150, 146, 112, 255 }, smooth01( ( b.m_level + 1.6f - h ) / 1.2f ) );
            c = mixColor( c, Color{ 90, 92, 70, 255 }, smooth01( ( b.m_level - h ) / 2.0f ) );
        }
        if ( mountains )
        {
            // Meadows and dark spruce up the slopes, then rock, then snow on the tops.
            const float rel = h - b.m_base, slope = 1.0f - nrm( x, z ).y;
            const float wobble = ( fbm( x * 0.004f, z * 0.004f ) - 0.5f ) * 260.0f;
            c = mixColor( c, pal.m_wood, smooth01( ( rel - 120.0f - wobble * 0.5f ) / 80.0f ) * ( 1.0f - smooth01( ( rel - 520.0f - wobble ) / 80.0f ) ) * 0.6f *
                                    ( 0.55f + 0.45f * smooth01( ( fbm( x * 0.006f + 7.0f, z * 0.006f ) - 0.4f ) / 0.2f ) ) );
            const Color rock = scaleColor( { 132, 132, 142, 255 }, 0.78f + 0.4f * fbm( x * 0.02f, z * 0.02f ) );
            c = mixColor( c, rock, clampf( smooth01( ( rel - 380.0f - wobble ) / 110.0f ) + smooth01( ( slope - 0.42f ) / 0.15f ) * smooth01( ( rel - 150.0f ) / 100.0f ), 0.0f, 1.0f ) );
            // Snow on the tops and in the gentler hollows high up; the steep faces stay rock (crisp contrast).
            c = mixColor( c, Color{ 250, 252, 255, 255 }, smooth01( ( rel - 470.0f - wobble ) / 70.0f ) * ( 1.0f - smooth01( ( slope - 0.66f ) / 0.1f ) ) );
            // Winter: snow down to the valley, only the steepest faces stay grey.
            if ( pal.m_bare ) c = mixColor( c, Color{ 240, 244, 250, 255 }, smooth01( ( rel - 40.0f - wobble * 0.3f ) / 120.0f ) * ( 1.0f - 0.7f * smooth01( ( slope - 0.6f ) / 0.15f ) ) );
        }
        return c;
    };
    for ( int j = 0; j < n; ++j )
        for ( int i = 0; i < n; ++i )
        {
            const float x0 = mid.x - reach + i * cell, z0 = mid.y - reach + j * cell, x1 = x0 + cell, z1 = z0 + cell;
            // Quads wholly inside the hole's grid are covered by it.
            if ( x0 > t.gridMin().x + 2.0f && x1 < t.gridMax().x - 2.0f && z0 > t.gridMin().y + 2.0f && z1 < t.gridMax().y - 2.0f )
                continue;
            // Near the grid finer quads (the shore and the dunes are seen up close).
            const bool  fine = b.outside( ( x0 + x1 ) * 0.5f, ( z0 + z1 ) * 0.5f ) < 420.0f && b.m_level > -1e8f;
            const int   sub = fine ? 4 : 1;
            const float c = cell / sub;
            for ( int jj = 0; jj < sub; ++jj )
                for ( int ii = 0; ii < sub; ++ii )
                {
                    const float a0 = x0 + ii * c, b0 = z0 + jj * c, a1 = a0 + c, b1 = b0 + c;
                    if ( a0 > t.gridMin().x + 2.0f && a1 < t.gridMax().x - 2.0f && b0 > t.gridMin().y + 2.0f && b1 < t.gridMax().y - 2.0f )
                        continue;
                    auto v = [&]( float x, float z )
                    {
                        // The vineyards' rows: uv.x counts them, uv.y says how much (the shader draws them, TERRAIN).
                        const Vector2 uv = valley ? Vector2{ vines.at( x, z ).x, vineAt( x, z ) } : Vector2{ 0, 0 };
                        mb.vertex( { x, b.height( x, z ), z }, nrm( x, z ), col( x, z ), uv );
                    };
                    v( a0, b0 ), v( a0, b1 ), v( a1, b1 );
                    v( a0, b0 ), v( a1, b1 ), v( a1, b0 );
                }
        }
    m_backdrop = mb.build();

    // Woods on the near hills: thick at first, thinner further out; detailed trees near, simple ones far.
    const float far = quality >= 2 ? 420.0f : quality == 1 ? 300.0f : 180.0f;
    for ( float z = t.gridMin().y - far; z < t.gridMax().y + far; z += 9.0f )
        for ( float x = t.gridMin().x - far; x < t.gridMax().x + far; x += 9.0f )
        {
            const float px = x + rng.range( 0.0f, 9.0f ), pz = z + rng.range( 0.0f, 9.0f );
            const float d = b.outside( px, pz );
            if ( d < 3.0f || d > far ) continue;
            bool nearVillage = false;
            for ( const Vector3 &v : villages ) nearVillage = nearVillage || Vector2Distance( { px, pz }, { v.x, v.z } ) < 120.0f;
            if ( nearVillage || ( m_club && Vector2Distance( { px, pz }, { m_clubAt.x, m_clubAt.z } ) < 26.0f ) ) continue;
            const float gy = b.height( px, pz );
            if ( valley && gy > b.m_level + 0.9f && gy < b.m_level + 4.5f && rng.uniform() < 0.35f )
            {
                // Willows along the river's banks.
                const float h = rng.range( 8.0f, 12.0f );
                m_instances[ACCENT].push_back( MatrixMultiply( MatrixMultiply( MatrixScale( h, h, h ), MatrixRotateY( rng.range( 0.0f, 6.28f ) ) ),
                                                               MatrixTranslate( px, gy - 0.2f, pz ) ) );
                continue;
            }
            if ( b.m_level > -1e8f && gy < b.m_level + 1.8f ) continue;
            if ( valley && vineAt( px, pz ) > 0.3f && rng.uniform() < 0.95f ) continue;   // the vineyards, open
            if ( mountains && ( gy - b.m_base > 480.0f || nrm( px, pz ).y < 0.6f ) ) continue;
            const float dens = fbm( px * 0.008f, pz * 0.008f );
            // The mountains: spruce in sparse groups on the meadows, never a closed dark band along the horizon.
            const float groups = mountains || pal.m_backdrop == BackdropE::HEATH ? 0.4f * smooth01( ( dens - 0.52f ) / 0.12f ) : smooth01( ( dens - 0.25f ) / 0.25f );
            if ( rng.uniform() > 0.85f * pal.m_backTrees * groups * ( 1.0f - 0.5f * d / far ) ) continue;
            const bool  conifer = rng.uniform() < ( pal.m_scots ? std::max( m_look.m_conifers, 0.7f ) : m_look.m_conifers );   // the heath's pine woods
            const float h = rng.range( 13.0f, 22.0f ) * ( pal.m_pines ? 0.5f : 1.0f ), crown = h * ( conifer ? 0.22f : 0.32f );
            const bool  close = d < 60.0f;
            int         proto = conifer ? ( close ? CONIFER_A + rng.below( 2 ) : CONIFER_FAR ) : ( close ? BROAD_A + rng.below( 3 ) : BROAD_FAR );
            if ( conifer && pal.m_pines ) proto = CONIFER_A + rng.below( 2 );
            if ( !conifer && pal.m_cherries && !close ) proto = rng.uniform() < 0.6f ? BLOSSOM_FAR : BROAD_FAR;
            const float sxz = crown / ( conifer ? 0.24f : 0.32f );
            m_instances[proto].push_back(
                MatrixMultiply( MatrixMultiply( MatrixScale( sxz, h, sxz ), MatrixRotateY( rng.range( 0.0f, 6.28f ) ) ),
                                MatrixTranslate( px, gy - 0.3f, pz ) ) );
        }
    buildProps( villages );
    (void)b;
}

void Scenery::buildProps( const std::vector<Vector3> &sites )
{
    const Terrain  &t = *m_terrain;
    const PaletteS  pal = paletteFor( m_look, m_mood, m_season );
    const BackdropS b = backdropFor( t, m_look, pal.m_backdrop );
    Rng             rng( t.hole().m_seed * 53u + 11u );
    MeshBuilder     pb;
    const Vector2   mid = b.m_mid;
    (void)sites;

    // Fences of posts and two rails along the hole's edge (the mountain pastures, the orchard's meadows).
    if ( pal.m_backdrop == BackdropE::MOUNTAINS || pal.m_cherries )
    {
        const Color wood = { 132, 100, 70, 255 };
        for ( int side = 0; side < 4; ++side )
        {
            const float off = rng.range( 10.0f, 22.0f );
            const Vector2 a = side == 0 ? Vector2{ t.gridMin().x - off, t.gridMin().y } : side == 1 ? Vector2{ t.gridMax().x + off, t.gridMin().y }
                            : side == 2 ? Vector2{ t.gridMin().x, t.gridMin().y - off } : Vector2{ t.gridMin().x, t.gridMax().y + off };
            const Vector2 dir = side < 2 ? Vector2{ 0, 1 } : Vector2{ 1, 0 };
            const float   len = side < 2 ? t.gridMax().y - t.gridMin().y : t.gridMax().x - t.gridMin().x;
            for ( float s0 = rng.range( 0.0f, 40.0f ); s0 < len; s0 += rng.range( 90.0f, 160.0f ) )
            {
                const float run = rng.range( 40.0f, 80.0f );
                Vector3     prev{};
                for ( float u = 0; u <= run && s0 + u <= len; u += 2.6f )
                {
                    const Vector2 p = a + dir * ( s0 + u );
                    const Vector3 q = { p.x, b.height( p.x, p.y ), p.y };
                    pb.box( q + Vector3{ 0, 0.55f, 0 }, { 0.06f, 0, 0 }, { 0, 0.6f, 0 }, { 0, 0, 0.06f }, wood );
                    if ( u > 0 )
                        for ( float y : { 0.45f, 0.95f } ) pb.tube( prev + Vector3{ 0, y, 0 }, q + Vector3{ 0, y, 0 }, 0.035f, 4, wood );
                    prev = q;
                }
            }
        }
    }
    // Mountain huts and hay barns over the pastures.
    if ( pal.m_backdrop == BackdropE::MOUNTAINS )
    {
        for ( int k = 0; k < 26; ++k )
        {
            const float   ang = rng.range( 0.0f, 6.28f ), dist = rng.range( 90.0f, 1400.0f );
            const Vector2 p = mid + Vector2{ std::cos( ang ), std::sin( ang ) } * ( dist + 0.5f * ( t.gridMax().y - t.gridMin().y ) * std::fabs( std::sin( ang ) ) );
            if ( b.outside( p.x, p.y ) < 25.0f ) continue;
            const float y0 = std::min( { b.height( p.x - 6, p.y - 6 ), b.height( p.x + 6, p.y - 6 ), b.height( p.x - 6, p.y + 6 ), b.height( p.x + 6, p.y + 6 ) } );
            if ( y0 - b.m_base > 420.0f ) continue;
            const bool  barn = k % 3 == 0;
            const float sc = 1.0f + dist / 1400.0f;
            const Color wall = barn ? Color{ 104, 72, 48, 255 } : Color{ 142, 98, 60, 255 };
            const Color roof = pal.m_bare ? Color{ 232, 236, 242, 255 } : Color{ 96, 92, 90, 255 };
            house( pb, { p.x, y0 - 0.3f, p.y }, rng.range( 0.0f, 6.28f ), rng.range( 7.0f, 10.0f ) * sc, rng.range( 8.0f, 12.0f ) * sc, ( barn ? 3.2f : 4.2f ) * sc,
                   2.6f * sc, wall, roof, 1.2f * sc, barn ? nullptr : &g_glass );
            if ( !barn && k % 2 == 1 )
            {
                m_glows.push_back( { p.x, y0 + 2.5f * sc, p.y } );
                m_glowSize.push_back( 5.0f * sc );
            }
            if ( !barn ) pb.box( { p.x, y0 + 0.4f * sc, p.y }, { 4.0f * sc, 0, 0 }, { 0, 0.9f * sc, 0 }, { 0, 0, 5.0f * sc }, { 210, 206, 196, 255 } );   // stone base
        }
    }
    // The coast: a lighthouse on the shore, sailboats far out.
    if ( pal.m_backdrop == BackdropE::SEA )
    {
        const Vector2 w = b.m_waterDir[0], perp = { -w.y, w.x };
        Vector2       lp = mid + w * ( b.m_halfExt[0] + b.m_near - 30.0f ) + perp * ( ( t.hole().m_seed % 2 ? 1.0f : -1.0f ) * rng.range( 260.0f, 420.0f ) );
        for ( int k = 0; k < 40 && b.height( lp.x, lp.y ) < b.m_level + 2.5f; ++k ) lp = lp - w * 8.0f;   // onto dry land
        const float   y0 = b.height( lp.x, lp.y ) - 1.0f;
        const Vector3 base = { lp.x, y0, lp.y };
        for ( int k = 0; k < 5; ++k )
            pb.box( base + Vector3{ rng.range( -6.0f, 6.0f ), 0.5f, rng.range( -6.0f, 6.0f ) }, { rng.range( 2.0f, 4.0f ), 0, 0 }, { 0, rng.range( 1.0f, 2.5f ), 0 },
                    { 0, 0, rng.range( 2.0f, 4.0f ) }, { 120, 116, 108, 255 } );
        const float tower = 30.0f;
        for ( int k = 0; k < 5; ++k )
        {
            const float f0 = k / 5.0f, f1 = ( k + 1 ) / 5.0f;
            const Color c = k % 2 ? Color{ 246, 244, 238, 255 } : Color{ 196, 52, 44, 255 };
            pb.frustum( base + Vector3{ 0, f0 * tower, 0 }, tower / 5.0f, lerpf( 3.6f, 2.5f, f0 ), lerpf( 3.6f, 2.5f, f1 ), 14, c, c );
        }
        pb.frustum( base + Vector3{ 0, tower, 0 }, 0.6f, 3.4f, 3.4f, 14, { 60, 60, 64, 255 }, { 60, 60, 64, 255 } );
        g_glass.frustum( base + Vector3{ 0, tower + 0.6f, 0 }, 3.0f, 1.9f, 1.9f, 10, { 255, 236, 170, 255 }, { 255, 236, 170, 255 } );   // the lamp
        m_glows.push_back( base + Vector3{ 0, tower + 2.1f, 0 } );
        m_glowSize.push_back( 9.0f );
        pb.frustum( base + Vector3{ 0, tower + 3.6f, 0 }, 2.4f, 2.3f, 0.2f, 10, { 196, 52, 44, 255 }, { 196, 52, 44, 255 } );
        house( pb, base + Vector3{ 7.0f, 0, 3.0f }, std::atan2( w.x, w.y ), 6.0f, 8.0f, 3.4f, 3.0f, { 246, 244, 238, 255 },
               pal.m_bare ? Color{ 232, 236, 242, 255 } : Color{ 70, 78, 90, 255 }, 0.5f, &g_glass );
        // Sailboats: white hulls and sails, a coloured one or two, scattered far out.
        for ( int k = 0; k < 7; ++k )
        {
            const Vector2 sp = mid + w * ( b.m_halfExt[0] + b.m_near + rng.range( 350.0f, 2600.0f ) ) + perp * rng.range( -1800.0f, 1800.0f );
            if ( b.height( sp.x, sp.y ) > b.m_level - 1.0f ) continue;
            const float   yaw = rng.range( 0.0f, 6.28f ), sc = rng.range( 1.6f, 2.4f );
            const Vector3 ax = { std::cos( yaw ), 0, -std::sin( yaw ) }, az = { std::sin( yaw ), 0, std::cos( yaw ) };
            const Vector3 c = { sp.x, b.m_level, sp.y };
            const Color   hull = k % 3 == 0 ? Color{ 40, 70, 120, 255 } : Color{ 240, 238, 232, 255 };
            pb.box( c + Vector3{ 0, 0.3f * sc, 0 }, ax * ( 0.9f * sc ), { 0, 0.5f * sc, 0 }, az * ( 3.4f * sc ), hull );
            const Color sail = k == 4 ? Color{ 232, 120, 80, 255 } : Color{ 250, 250, 246, 255 };
            const Vector3 mast = c + Vector3{ 0, 0.8f * sc, 0 } + az * ( 0.6f * sc );
            const Vector3 top = mast + Vector3{ 0, 9.0f * sc, 0 }, aft = mast - az * ( 3.4f * sc ) + Vector3{ 0, 0.4f * sc, 0 }, fore = c + az * ( 3.3f * sc ) + Vector3{ 0, 0.8f * sc, 0 };
            pb.triangle( mast, top, aft, sail ), pb.triangle( mast, aft, top, sail );
            pb.triangle( mast, fore, top, mixColor( sail, WHITE, 0.3f ) ), pb.triangle( mast, top, fore, mixColor( sail, WHITE, 0.3f ) );
        }
    }
    if ( pal.m_backdrop == BackdropE::VALLEY )
    {
        const Vector2 w = b.m_waterDir[0], perp = { -w.y, w.x };
        const float   sgn = t.hole().m_seed % 2 ? 1.0f : -1.0f;
        // A castle ruin high on the far bank: a broken keep, curtain walls with gaps, two round towers.
        {
            const Vector2 cp = mid + w * ( b.m_halfExt[0] + b.m_near + b.m_width + 470.0f ) + perp * ( sgn * rng.range( 220.0f, 420.0f ) );
            const float   y0 = b.height( cp.x, cp.y ) - 1.5f;
            const Vector3 base = { cp.x, y0, cp.y };
            const Color   stone = { 178, 170, 156, 255 }, dark = { 146, 138, 126, 255 };
            pb.box( base + Vector3{ 0, 10.0f, 0 }, { 5.0f, 0, 0 }, { 0, 10.0f, 0 }, { 0, 0, 5.0f }, stone );   // the keep
            pb.box( base + Vector3{ -3.2f, 21.5f, -3.2f }, { 1.8f, 0, 0 }, { 0, 1.5f, 0 }, { 0, 0, 1.8f }, stone );   // its broken top
            pb.box( base + Vector3{ 3.0f, 21.0f, -2.0f }, { 2.0f, 0, 0 }, { 0, 1.0f, 0 }, { 0, 0, 3.0f }, dark );
            pb.box( base + Vector3{ 0.0f, 13.0f, 5.05f }, { 0.6f, 0, 0 }, { 0, 1.2f, 0 }, { 0, 0, 0.1f }, { 60, 56, 54, 255 } );   // a window hole
            const int ring = 9;
            for ( int k = 0; k < ring; ++k )
            {
                if ( k == 2 || k == 6 ) continue;   // fallen
                const float   a0 = 2.0f * Pi * k / ring, a1 = 2.0f * Pi * ( k + 1 ) / ring, r = 24.0f;
                const Vector3 p0 = base + Vector3{ std::cos( a0 ) * r, 0, std::sin( a0 ) * r }, p1 = base + Vector3{ std::cos( a1 ) * r, 0, std::sin( a1 ) * r };
                const Vector3 c = ( p0 + p1 ) * 0.5f, along = ( p1 - p0 ) * 0.5f;
                const float   hgt = rng.range( 3.0f, 4.5f ) * ( k % 3 == 0 ? 0.6f : 1.0f );
                const float   gy = std::min( b.height( p0.x, p0.z ), b.height( p1.x, p1.z ) ) - 1.0f;
                pb.box( { c.x, gy + hgt, c.z }, along, { 0, hgt + 1.0f, 0 }, Vector3Normalize( { -along.z, 0, along.x } ) * 1.1f, k % 2 ? stone : dark );
                if ( k % 3 == 1 )
                    for ( float u : { -0.5f, 0.0f, 0.5f } )   // crenels
                        pb.box( Vector3{ c.x, gy + 2.0f * hgt + 1.5f, c.z } + along * u, { 0.8f, 0, 0 }, { 0, 0.6f, 0 }, { 0, 0, 0.8f }, stone );
            }
            for ( int k : { 0, 5 } )
            {
                const float   a = 2.0f * Pi * k / ring;
                const Vector3 tp = base + Vector3{ std::cos( a ) * 24.0f, 0, std::sin( a ) * 24.0f };
                const float   gy = b.height( tp.x, tp.z ) - 1.0f;
                pb.frustum( { tp.x, gy, tp.z }, k == 0 ? 13.0f : 9.0f, 3.8f, 3.4f, 10, dark, stone );
            }
        }
        // A river barge gliding slowly up and down the river: on the hole's own river when it has one (smaller there),
        // now and then on the broad river below the valley.
        size_t river = t.hole().m_bands.size();
        float  riverLen = 0.0f;
        for ( size_t k = 0; k < t.hole().m_bands.size(); ++k )
        {
            const WaterBandS &band = t.hole().m_bands[k];
            float             len = 0.0f;
            for ( size_t q = 1; q < band.m_path.size(); ++q ) len += Vector2Distance( band.m_path[q - 1].m_pos, band.m_path[q].m_pos );
            if ( !band.m_sea && len > riverLen ) river = k, riverLen = len;
        }
        if ( river < t.hole().m_bands.size() && riverLen > 120.0f )
        {
            for ( const BandPointS &q : t.hole().m_bands[river].m_path ) m_bargePath.push_back( { q.m_pos.x, t.bandLevel( river ), q.m_pos.y } );
            m_bargeScale = 0.6f;
        }
        else if ( t.hole().m_seed % 3 != 0 )
        {
            const Vector2 bp = mid + w * ( b.m_halfExt[0] + b.m_near + b.m_width * rng.range( 0.35f, 0.65f ) ) + perp * rng.range( -500.0f, 500.0f );
            m_bargePath = { { bp.x - perp.x * 600.0f, b.m_level, bp.y - perp.y * 600.0f }, { bp.x + perp.x * 600.0f, b.m_level, bp.y + perp.y * 600.0f } };
            m_bargeScale = 1.0f;
        }
        if ( !m_bargePath.empty() )
        {
            // Built along +z about its middle at the water line; drawn where it is (bargeAt()).
            MeshBuilder   hull, lit;
            const Vector3 c = { 0, 0, 0 }, ax = { 1, 0, 0 }, az = { 0, 0, 1 };
            hull.box( c + Vector3{ 0, 0.6f, 0 }, ax * 3.2f, { 0, 1.1f, 0 }, az * 22.0f, { 54, 62, 78, 255 } );   // the hull
            hull.box( c + Vector3{ 0, 1.75f, 0 }, ax * 3.25f, { 0, 0.08f, 0 }, az * 22.05f, { 196, 60, 50, 255 } );   // its red stripe
            hull.box( c + Vector3{ 0, 2.2f, 0 } + az * 4.0f, ax * 2.8f, { 0, 0.5f, 0 }, az * 13.0f, { 110, 92, 64, 255 } );   // the covered hold
            hull.box( c + Vector3{ 0, 3.4f, 0 } - az * 18.5f, ax * 2.6f, { 0, 1.7f, 0 }, az * 2.4f, { 244, 242, 236, 255 } );   // the wheelhouse
            lit.box( c + Vector3{ 0, 4.3f, 0 } - az * 18.5f, ax * 2.65f, { 0, 0.45f, 0 }, az * 2.0f, { 255, 214, 140, 250 } );
            m_barge = hull.build();
            m_bargeLit = lit.build();
        }
    }
    m_props = pb.build();

    // The vineyards' rows on the hills round the hole (the shader draws them further out as stripes).
    if ( pal.m_backdrop == BackdropE::VALLEY && m_quality > 0 )
    {
        const VineFrameS vf = vineFrame( b );
        const float      R = m_quality >= 2 ? 240.0f : 150.0f, yaw = std::atan2( vf.m_down.x, vf.m_down.y );
        const Vector2    lo = t.gridMin() - Vector2{ R, R }, hi = t.gridMax() + Vector2{ R, R };
        float            a0 = 1e9f, a1 = -1e9f, c0 = 1e9f, c1 = -1e9f;
        for ( Vector2 q : { lo, hi, Vector2{ lo.x, hi.y }, Vector2{ hi.x, lo.y } } )
        {
            const Vector2 d = q - vf.m_mid;
            a0 = std::min( a0, Vector2DotProduct( d, vf.m_along ) ), a1 = std::max( a1, Vector2DotProduct( d, vf.m_along ) );
            c0 = std::min( c0, Vector2DotProduct( d, vf.m_down ) ), c1 = std::max( c1, Vector2DotProduct( d, vf.m_down ) );
        }
        for ( float along = std::floor( a0 / 2.6f ) * 2.6f + 1.3f; along < a1; along += 2.6f )
            for ( float across = c0; across < c1; across += 12.4f )
            {
                const Vector2 p = vf.m_mid + vf.m_along * along + vf.m_down * across;
                const float   d = b.outside( p.x, p.y );
                if ( d > R || vf.at( p.x, p.y ).y < 0.5f ) continue;
                if ( d < 10.0f )
                {
                    // Inside the hole's ground: only beyond out of bounds, well clear of the trees and the water.
                    bool ok = true;
                    for ( float u : { -6.0f, 0.0f, 6.0f } )
                    {
                        const float qx = p.x + vf.m_down.x * u, qz = p.y + vf.m_down.y * u;
                        ok = ok && t.surfaceAt( qx, qz ) == SurfaceE::OB && t.waterLevelAt( qx, qz ) == Terrain::NoWater && t.fairwayEdgeAt( qx, qz ) > 20.0f;
                    }
                    if ( !ok ) continue;
                }
                auto        ground = [&]( float x, float z ) { return b.outside( x, z ) > 0.0f ? b.height( x, z ) : t.heightAt( x, z ); };
                const float gy = ground( p.x, p.y );
                if ( gy < b.m_level + 5.0f || gy > b.m_level + 215.0f ) continue;
                if ( m_club && Vector2Distance( p, { m_clubAt.x, m_clubAt.z } ) < 30.0f ) continue;
                const float ga = ground( p.x - vf.m_down.x * 6.0f, p.y - vf.m_down.y * 6.0f ), gb = ground( p.x + vf.m_down.x * 6.0f, p.y + vf.m_down.y * 6.0f );
                if ( std::fabs( ga - gb ) > 7.0f ) continue;   // too steep for a row
                // The row follows the slope down (sheared, its posts stay upright).
                Matrix shear = MatrixIdentity();
                shear.m9 = ( gb - ga ) / 12.0f;
                const float y = std::min( ( ga + gb ) * 0.5f, gy ) + VineTop - 0.12f;
                m_instances[VINE_FAR].push_back( MatrixMultiply( shear, MatrixMultiply( MatrixRotateY( yaw ), MatrixTranslate( p.x, y, p.y ) ) ) );
            }
    }

    // Hedges between the orchard's meadows.
    if ( pal.m_cherries )
        for ( float z = t.gridMin().y - 200.0f; z < t.gridMax().y + 200.0f; z += 2.8f )
            for ( float x = t.gridMin().x - 200.0f; x < t.gridMax().x + 200.0f; x += 2.8f )
            {
                const float d = b.outside( x, z );
                if ( d < 6.0f || d > 200.0f ) continue;
                const float u = x * 0.8f + z * 0.6f, v = -x * 0.6f + z * 0.8f;
                const float fu = u / 110.0f - std::floor( u / 110.0f ), fv = v / 75.0f - std::floor( v / 75.0f );
                if ( std::min( fu, 1.0f - fu ) * 110.0f > 1.4f && std::min( fv, 1.0f - fv ) * 75.0f > 1.4f ) continue;
                if ( hash2( std::floor( u / 330.0f ) + 0.3f, std::floor( v / 225.0f ) ) < 0.3f ) continue;   // a gap now and then
                const float h = rng.range( 1.4f, 2.0f );
                m_instances[HEDGE].push_back( MatrixMultiply( MatrixMultiply( MatrixScale( h * 1.4f, h, h * 1.4f ), MatrixRotateY( rng.range( 0.0f, 6.28f ) ) ),
                                                              MatrixTranslate( x, b.height( x, z ) - 0.2f, z ) ) );
            }

    // The sea or the far lake: one flat sheet at the water's level (finer near the hole, coarse to the horizon).
    if ( b.m_level > -1e8f )
    {
        const bool  sea = pal.m_backdrop == BackdropE::SEA;
        MeshBuilder wb;
        auto        sheet = [&]( float half, float cellSize, float skipHalf )
        {
            const int cells = static_cast<int>( 2.0f * half / cellSize );
            for ( int j = 0; j < cells; ++j )
                for ( int i = 0; i < cells; ++i )
                {
                    const float x0 = mid.x - half + i * cellSize, z0 = mid.y - half + j * cellSize, x1 = x0 + cellSize, z1 = z0 + cellSize;
                    if ( skipHalf > 0.0f && x0 >= mid.x - skipHalf && x1 <= mid.x + skipHalf && z0 >= mid.y - skipHalf && z1 <= mid.y + skipHalf ) continue;
                    if ( b.outside( x0, z0 ) <= 0.0f && b.outside( x1, z1 ) <= 0.0f ) continue;
                    const float h[4] = { b.height( x0, z0 ), b.height( x1, z0 ), b.height( x0, z1 ), b.height( x1, z1 ) };
                    if ( std::min( { h[0], h[1], h[2], h[3] } ) > b.m_level ) continue;
                    auto v = [&]( float x, float z, float hh )
                    { wb.vertex( { x, b.m_level, z }, { 0, 1, 0 }, WHITE, { clampf( b.m_level - hh, -0.5f, 40.0f ), sea ? 1.0f : 0.0f } ); };
                    v( x0, z0, h[0] ), v( x0, z1, h[2] ), v( x1, z1, h[3] );
                    v( x0, z0, h[0] ), v( x1, z1, h[3] ), v( x1, z0, h[1] );
                }
        };
        const float fineHalf = std::max( t.gridMax().x - t.gridMin().x, t.gridMax().y - t.gridMin().y ) * 0.5f + 600.0f;
        sheet( fineHalf, 10.0f, 0.0f );
        if ( sea ) sheet( 5600.0f, 200.0f, fineHalf );
        else sheet( 2600.0f, 40.0f, fineHalf );
        m_sea = wb.build();
    }
}

void Scenery::findClubhouse()
{
    const Terrain &t = *m_terrain;
    m_club = false;
    const bool first = m_hole == 0, last = m_holes > 1 && m_hole == m_holes - 1;
    if ( !first && !last ) return;
    const PaletteS  pal = paletteFor( m_look, m_mood, m_season );
    const BackdropS b = backdropFor( t, m_look, pal.m_backdrop );
    const std::vector<CentreS> &line = t.centreLine();
    const Vector2   fwd = Vector2Normalize( line.size() > 2 ? line.back().m_pos - line.front().m_pos : Vector2{ 0, 1 } );
    const Vector2   side = { fwd.y, -fwd.x };
    const Vector2   go = last ? fwd : fwd * -1.0f;
    const Vector2   from = last ? t.hole().m_green.m_centre : Vector2{ t.tee().x, t.tee().z };
    // A clearing out of play: behind the green (the tee), a little to either side; no tree, no water, fairly level.
    auto fits = [&]( Vector2 p )
    {
        const bool outside = b.outside( p.x, p.y ) > 0.0f;
        if ( !outside && t.surfaceAt( p.x, p.y ) != SurfaceE::OB ) return false;
        if ( b.m_level > -1e8f && b.height( p.x, p.y ) < b.m_level + 1.5f ) return false;
        float lo = 1e9f, hi = -1e9f;
        for ( int k = 0; k < 8; ++k )
        {
            const Vector2 q = p + Vector2{ std::cos( k * 0.785f ), std::sin( k * 0.785f ) } * 12.0f;
            const float   h = b.outside( q.x, q.y ) > 0.0f ? b.height( q.x, q.y ) : t.heightAt( q.x, q.y );
            if ( b.outside( q.x, q.y ) <= 0.0f && ( t.surfaceAt( q.x, q.y ) == SurfaceE::WATER || t.waterLevelAt( q.x, q.y ) > Terrain::NoWater * 0.5f ) ) return false;
            lo = std::min( lo, h ), hi = std::max( hi, h );
        }
        if ( hi - lo > 3.0f ) return false;
        for ( const TreeS &tr : t.trees() )
            if ( Vector2Distance( { tr.m_pos.x, tr.m_pos.z }, p ) < 14.0f + tr.m_crown ) return false;
        return true;
    };
    for ( float d = 30.0f; d <= 150.0f && !m_club; d += 6.0f )
        for ( float s : { 0.0f, 22.0f, -22.0f, 44.0f, -44.0f } )
        {
            const Vector2 p = from + go * d + side * ( s + ( first ? 16.0f : 0.0f ) );
            if ( !fits( p ) ) continue;
            const float y = b.outside( p.x, p.y ) > 0.0f ? b.height( p.x, p.y ) : t.heightAt( p.x, p.y );
            m_clubAt = { p.x, y, p.y };
            m_club = true;
            break;
        }
}

void Scenery::buildLanterns()
{
    const Terrain &t = *m_terrain;
    const PaletteS pal = paletteFor( m_look, m_mood, m_season );
    MeshBuilder    posts;
    const Vector3  tee = t.tee();
    const std::vector<CentreS> &line = t.centreLine();
    const Vector2  dir = line.size() > 4 ? Vector2Normalize( line[4].m_pos - line[0].m_pos ) : Vector2{ 0, 1 };
    const Vector2  left = { dir.y, -dir.x };
    // Two lanterns by the tee on an evening round: a wooden post, a little lamp with a roof (lit at dusk).
    if ( m_mood == MoodE::EVENING )
        for ( float side : { 1.0f, -1.0f } )
        {
            const Vector2 p = Vector2{ tee.x, tee.z } + left * ( side * 4.6f ) - dir * 1.2f;
            const float   y = t.heightAt( p.x, p.y ) - 0.02f, h = 1.45f;
            const Color   wood = { 76, 60, 48, 255 }, metal = { 44, 42, 44, 255 };
            posts.tube( { p.x, y, p.y }, { p.x, y + h, p.y }, 0.045f, 6, wood );
            posts.box( { p.x, y + h + 0.02f, p.y }, { 0.12f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.12f }, metal );
            posts.frustum( { p.x, y + h + 0.33f, p.y }, 0.12f, 0.17f, 0.02f, 4, metal, metal );
            g_glass.box( { p.x, y + h + 0.18f, p.y }, { 0.085f, 0, 0 }, { 0, 0.14f, 0 }, { 0, 0, 0.085f }, { 255, 206, 122, 255 } );
            m_glows.push_back( { p.x, y + h + 0.18f, p.y } );
            m_glowSize.push_back( 1.4f );
        }
    // The clubhouse behind the first tee and the last green, just beyond the hole's ground (never in play): cream walls,
    // a long row of windows towards the course, a porch, a chimney; lit warm at dusk, snow on the roof in winter.
    if ( m_club )
    {
        const BackdropS b = backdropFor( t, m_look, pal.m_backdrop );
        const Vector2   at = { m_clubAt.x, m_clubAt.z };
        const Vector2   from = m_hole == 0 ? Vector2{ tee.x, tee.z } : t.hole().m_green.m_centre;
        const Vector2   go = Vector2Normalize( at - from );
        auto            ground = [&]( float x, float z ) { return b.outside( x, z ) > 0.0f ? b.height( x, z ) : t.heightAt( x, z ); };
        {
            const float   w = 11.0f, d = 22.0f, hw = 4.4f;
            const float   y0 = std::min( { ground( at.x - 9, at.y - 9 ), ground( at.x + 9, at.y - 9 ), ground( at.x - 9, at.y + 9 ), ground( at.x + 9, at.y + 9 ) } ) - 0.4f;
            const float   yaw = std::atan2( go.y, -go.x );   // the long side with the windows faces the course
            const Vector3 ax = { std::cos( yaw ), 0, -std::sin( yaw ) }, az = { std::sin( yaw ), 0, std::cos( yaw ) };
            const Vector3 c = { at.x, y0, at.y };
            const Color   wall = { 240, 232, 212, 255 }, timber = { 104, 76, 56, 255 };
            const Color   roof = pal.m_bare ? Color{ 234, 238, 244, 255 } : Color{ 92, 104, 92, 255 };
            house( posts, c, yaw, w, d, hw, 4.2f, wall, roof, 0.8f, &g_glass );
            posts.box( c + Vector3{ 0, 0.25f, 0 }, ax * ( w * 0.5f + 0.1f ), { 0, 0.3f, 0 }, az * ( d * 0.5f + 0.1f ), { 170, 160, 148, 255 } );   // the plinth
            for ( float u = -0.4f; u <= 0.41f; u += 0.1f )
            {
                const Vector3 p = c + ax * ( w * 0.5f + 0.03f ) + az * ( u * d ) + Vector3{ 0, hw * 0.5f, 0 };
                g_glass.box( p, ax * 0.04f, { 0, hw * 0.2f, 0 }, az * ( d * 0.03f ), { 255, 208, 130, 250 } );
                posts.box( p - ax * 0.01f, ax * 0.05f, { 0, hw * 0.24f, 0 }, az * ( d * 0.036f ), timber );   // the frame
            }
            // The porch: a flat roof on four posts before the middle of the front.
            const Vector3 front = c + ax * ( w * 0.5f + 1.6f );
            for ( float u : { -0.2f, -0.07f, 0.07f, 0.2f } ) posts.tube( front + az * ( u * d ), front + az * ( u * d ) + Vector3{ 0, 3.0f, 0 }, 0.1f, 6, timber );
            posts.box( front + Vector3{ 0, 3.1f, 0 } - ax * 0.5f, ax * 2.2f, { 0, 0.12f, 0 }, az * ( d * 0.24f ), roof );
            posts.box( c - ax * ( w * 0.2f ) + az * ( d * 0.3f ) + Vector3{ 0, hw + 3.4f, 0 }, ax * 0.5f, { 0, 1.3f, 0 }, az * 0.5f, { 150, 92, 70, 255 } );   // the chimney
            // Christmas: warm lights along the porch's edge, the eaves and up the porch posts (lit by day too).
            if ( xmasActive() )
            {
                auto bulb = [&]( Vector3 p, int i ) { const Color k = xmasBulb( i ); g_glass.box( p, ax * 0.055f, { 0, 0.075f, 0 }, az * 0.055f, { k.r, k.g, k.b, 255 } ); };
                int  n = 0;
                for ( float u = -0.235f; u <= 0.236f; u += 0.0235f ) bulb( front + ax * 1.74f + az * ( u * d ) + Vector3{ 0, 2.9f, 0 }, n++ );
                for ( float u = -0.5f; u <= 0.501f; u += 0.032f ) bulb( c + ax * ( w * 0.5f + 0.62f ) + az * ( u * d ) + Vector3{ 0, hw - 0.12f, 0 }, n++ );
                for ( float u : { -0.2f, 0.2f } )
                    for ( float h = 0.5f; h < 2.8f; h += 0.38f ) bulb( front + az * ( u * d ) + ax * 0.13f + Vector3{ 0, h, 0 }, n++ );
            }
            for ( float u : { -0.25f, 0.0f, 0.25f } )
            {
                m_glows.push_back( c + ax * ( w * 0.5f + 0.8f ) + az * ( u * d ) + Vector3{ 0, hw * 0.5f, 0 } );
                m_glowSize.push_back( 4.0f );
            }
        }
    }
    m_lanterns = posts.build();
    m_windows = g_glass.build();
}

namespace
{

/**
 * @brief A Scots pine (1 m tall; scaled per tree): a straight trunk, grey-brown below and orange-red above, a few bare
 *        limbs, a flat, umbrella-like crown of dark clumps.
 */
void scotsPine( MeshBuilder &mb, const PaletteS &pal, int v, Rng &rng, bool far )
{
    const Color   barkLo = { 104, 84, 70, 255 }, barkHi = { 204, 116, 66, 255 };
    const Vector3 mid = { 0.012f, 0.46f, 0.0f }, top = { 0.03f + 0.02f * v, 0.8f, 0.01f };
    mb.tube( { 0, 0, 0 }, mid, 0.027f, far ? 5 : 7, barkLo );
    mb.tube( mid, top, 0.019f, far ? 5 : 7, barkHi );
    const Vector3 c = top + Vector3{ 0.0f, 0.02f, 0.0f };
    blob( mb, c, 0.16f, 0.42f, c, 0.3f, pal.m_conLo, pal.m_conHi, rng, far ? 3 : 5, far ? 6 : 9 );
    const int ring = far ? 3 : 5 + v;
    for ( int k = 0; k < ring; ++k )
    {
        const float   a = 2.0f * Pi * k / ring + rng.range( -0.3f, 0.3f ), r = rng.range( 0.12f, 0.17f );
        const Vector3 q = c + Vector3{ std::cos( a ) * r, rng.range( -0.09f, 0.0f ), std::sin( a ) * r };
        if ( !far ) mb.tube( Vector3Lerp( mid, top, 0.6f ), q, 0.007f, 4, barkHi );
        blob( mb, q, rng.range( 0.08f, 0.12f ), 0.5f, c, 0.3f, pal.m_conLo, pal.m_conHi, rng, far ? 3 : 4, far ? 5 : 8 );
    }
    if ( !far )
    {
        // A lower clump on a limb of its own, as old pines have.
        const float   a = rng.range( 0.0f, 6.28f );
        const Vector3 q = { std::cos( a ) * 0.15f, 0.62f, std::sin( a ) * 0.15f };
        mb.tube( { 0.01f, 0.56f, 0.0f }, q, 0.008f, 4, barkHi );
        blob( mb, q, 0.08f, 0.5f, q, 0.12f, pal.m_conLo, pal.m_conHi, rng, 4, 7 );
    }
}

/** @brief A poplar (1 m tall): a slim trunk, a tall narrow column of leafy blobs (or bare, slim and twiggy in winter). */
void poplar( MeshBuilder &mb, const PaletteS &pal, Rng &rng, bool far )
{
    const Color bark = { 120, 112, 100, 255 };
    mb.frustum( { 0, 0, 0 }, 0.4f, 0.028f, 0.016f, far ? 5 : 7, bark, bark );
    if ( pal.m_bare )
    {
        bareTree( mb, { 0, 0.6f, 0 }, 0.15f, 2.6f, far ? 4 : 7, bark, pal.m_twigLo, pal.m_twigHi, pal.m_snow, rng, far, 0.3f );
        return;
    }
    const int levels = far ? 5 : 9;
    for ( int k = 0; k < levels; ++k )
    {
        const float f = static_cast<float>( k ) / ( levels - 1 );
        const float y = 0.24f + f * 0.66f, r = 0.15f * ( 1.0f - 0.6f * f );
        for ( int j = 0; j < ( far ? 1 : 2 ); ++j )
        {
            const float a = rng.range( 0.0f, 6.28f ), o = far ? 0.0f : r * 0.35f;
            blob( mb, { std::cos( a ) * o, y + rng.range( -0.03f, 0.03f ), std::sin( a ) * o }, r * ( far ? 1.05f : 0.8f ), 1.6f, { 0, 0.55f, 0 }, 0.45f,
                  pal.m_broadLo[1], pal.m_broadHi[1], rng, far ? 3 : 5, far ? 6 : 8 );
        }
    }
}

/** @brief A juniper (1 m tall at scale 1): a dark, narrow column of soft blobs. */
void juniper( MeshBuilder &mb, const PaletteS &pal, Rng &rng, bool far )
{
    const Vector3 c = { 0, 0.5f, 0 };
    const int     levels = far ? 3 : 5;
    for ( int k = 0; k < levels; ++k )
    {
        const float f = static_cast<float>( k ) / ( levels - 1 );
        const float y = 0.18f + f * 0.66f, r = 0.2f - 0.1f * f;
        blob( mb, { rng.range( -0.02f, 0.02f ), y, rng.range( -0.02f, 0.02f ) }, r, 1.5f, c, 0.55f, pal.m_bushLo, pal.m_bushHi, rng, far ? 3 : 5, far ? 6 : 8 );
        if ( !far && k < 3 )
        {
            const float a = rng.range( 0.0f, 6.28f );
            blob( mb, { std::cos( a ) * r * 0.6f, y + 0.05f, std::sin( a ) * r * 0.6f }, r * 0.7f, 1.4f, c, 0.55f, pal.m_bushLo, pal.m_bushHi, rng, 4, 6 );
        }
    }
}

/** @brief A willow at the water (1 m tall): a leaning trunk, a round silvery crown, a curtain of hanging twigs. */
void willow( MeshBuilder &mb, const PaletteS &pal, Rng &rng, bool far )
{
    const Color bark = { 104, 92, 76, 255 };
    mb.tube( { 0, 0, 0 }, { 0.06f, 0.46f, 0.02f }, 0.045f, far ? 5 : 7, bark );
    if ( pal.m_bare )
    {
        // Winter: the willow's golden twigs.
        bareTree( mb, { 0.04f, 0.6f, 0 }, 0.3f, 0.8f, far ? 5 : 7, bark, { 150, 120, 52, 255 }, { 214, 186, 96, 255 }, pal.m_snow, rng, far, 0.46f );
        return;
    }
    const Vector3 crown = { 0.04f, 0.62f, 0 };
    broadCrown( mb, crown, 0.3f, 0.8f, far ? 5 : 7, pal.m_accentLo, pal.m_accentHi, rng, far );
    const int n = far ? 6 : 14;
    for ( int k = 0; k < n; ++k )
    {
        const float a = 2.0f * Pi * k / n + rng.range( -0.2f, 0.2f ), r = rng.range( 0.27f, 0.33f );
        blob( mb, crown + Vector3{ std::cos( a ) * r, -0.17f, std::sin( a ) * r }, far ? 0.08f : 0.06f, 3.0f, crown, 0.4f, pal.m_accentLo, pal.m_accentHi, rng,
              far ? 3 : 4, far ? 5 : 6 );
    }
}

/**
 * @brief A vine row's segment, 2.4 m along z, hanging below its origin by VineTop: a post, two wires, two gnarled stocks,
 *        the leafy hedge along the wires (gold and red in autumn, young and light in spring), grape clusters; in winter
 *        only the bare stocks and canes with snow on them.
 */
void vineSegment( MeshBuilder &mb, const PaletteS &pal, Rng &rng )
{
    // 3.2 m long (VineSeg), cheap: a vineyard course has thousands of them.
    const float   y0 = -VineTop, h = VineSeg * 0.5f;
    const Color   post = { 132, 108, 82, 255 }, wire = { 150, 150, 146, 255 }, stock = { 92, 70, 54, 255 }, cane = { 122, 90, 62, 255 };
    auto          at = [&]( float x, float y, float z ) { return Vector3{ x, y0 + y, z }; };
    mb.box( at( 0.0f, 0.82f, -h ), { 0.045f, 0, 0 }, { 0, 0.82f, 0 }, { 0, 0, 0.045f }, post );
    for ( float y : { 0.62f, 1.38f } ) mb.tube( at( 0.0f, y, -h ), at( 0.0f, y, h ), 0.006f, 3, wire );
    for ( float z : { -0.8f, 0.8f } )
    {
        const float lean = rng.range( -0.03f, 0.03f );
        mb.tube( at( 0.0f, 0.0f, z ), at( lean, 0.36f, z + 0.03f ), 0.034f, 4, stock );
        mb.tube( at( lean, 0.36f, z + 0.03f ), at( 0.0f, 0.6f, z - 0.02f ), 0.03f, 4, stock );
        for ( float s : { -1.0f, 1.0f } ) mb.tube( at( 0.0f, 0.6f, z ), at( 0.02f * s, 0.63f, z + 0.75f * s ), 0.014f, 3, cane );   // the canes along the wire
        if ( !pal.m_vineLeaves )
        {
            // winter: the pruned canes standing up, snow on the arms
            for ( int k = 0; k < 3; ++k )
            {
                const float dz = rng.range( -0.5f, 0.5f );
                mb.tube( at( 0.0f, 0.62f, z + dz ), at( rng.range( -0.08f, 0.08f ), rng.range( 1.0f, 1.3f ), z + dz + rng.range( -0.1f, 0.1f ) ), 0.009f, 3, cane );
            }
            for ( float s : { -1.0f, 1.0f } ) mb.tube( at( 0.0f, 0.65f, z ), at( 0.02f * s, 0.67f, z + 0.7f * s ), 0.011f, 3, pal.m_snow );
        }
    }
    if ( !pal.m_vineLeaves ) return;
    // The hedge of leaves along the wires, some reddening in autumn.
    const float full = pal.m_vineLeaf;
    for ( int k = 0; k < 5; ++k )
    {
        const float   z = -1.28f + 0.64f * k + rng.range( -0.06f, 0.06f );
        const bool    red = ( k + rng.below( 3 ) ) % 3 == 0;
        const Color   hi = red ? pal.m_vineRed : pal.m_vineHi;
        const Vector3 c = at( rng.range( -0.03f, 0.03f ), 1.06f + rng.range( -0.05f, 0.06f ), z );
        blob( mb, c, 0.4f * ( 0.65f + 0.35f * full ), 1.25f * ( 0.8f + 0.2f * full ), c + Vector3{ 0, 0.05f, 0 }, 0.6f, pal.m_vineLo, hi, rng, 4, 8 );
    }
    if ( pal.m_grape.a == 0 ) return;
    // Grape clusters under the leaves on both sides.
    const Color g0 = pal.m_grape, g1 = mixColor( pal.m_grape, { 150, 120, 170, 255 }, 0.45f );
    for ( int k = 0; k < 6; ++k )
    {
        const float   z = -1.3f + 0.52f * k + rng.range( -0.08f, 0.08f ), x = ( k % 2 ? 1.0f : -1.0f ) * rng.range( 0.24f, 0.3f );
        const Vector3 c = at( x, rng.range( 0.72f, 0.82f ), z );
        blob( mb, c, 0.075f, 1.8f, c + Vector3{ 0, 0.06f, 0 }, 0.14f, g0, g1, rng, 3, 5 );
    }
}

/** @brief A vine row strip hanging below its origin by VineTop: one leafy box (winter: the bare stocks' line), len along z. */
void vineFar( MeshBuilder &mb, const PaletteS &pal, float len = 12.0f )
{
    const Color leaf = pal.m_vineLeaves ? mixColor( pal.m_vineLo, mixColor( pal.m_vineHi, pal.m_vineRed, 0.3f ), 0.55f ) : Color{ 118, 96, 76, 255 };
    if ( pal.m_vineLeaves ) mb.box( { 0, -VineTop + 1.0f, 0 }, { 0.3f, 0, 0 }, { 0, 0.48f, 0 }, { 0, 0, len * 0.5f }, leaf );
    else mb.box( { 0, -VineTop + 0.55f, 0 }, { 0.05f, 0, 0 }, { 0, 0.55f, 0 }, { 0, 0, len * 0.5f }, leaf );
}

/** @brief A dry-stone wall's segment, 2 m along z, hanging below its origin by WallTop (stones in rows, cap stones). */
void stoneWall( MeshBuilder &mb, const PaletteS &pal, Rng &rng )
{
    const float y0 = -WallTop;
    const Color core = { 140, 132, 116, 255 };
    mb.box( { 0, y0 + 0.4f, 0 }, { 0.25f, 0, 0 }, { 0, 0.42f, 0 }, { 0, 0, 1.0f }, core );
    for ( float s : { -1.0f, 1.0f } )
        for ( int row = 0; row < 3; ++row )
        {
            float z = -1.0f + ( row % 2 ? 0.15f : 0.0f );
            while ( z < 0.98f )
            {
                const float l = std::min( rng.range( 0.22f, 0.4f ), 1.0f - z ), hgt = rng.range( 0.11f, 0.14f );
                const float k = rng.range( 0.0f, 1.0f );
                const Color c = mixColor( mixColor( { 176, 166, 144, 255 }, { 124, 118, 106, 255 }, k ), { 190, 168, 120, 255 }, rng.range( 0.0f, 0.3f ) );
                mb.box( { s * ( 0.25f + rng.range( 0.0f, 0.03f ) ), y0 + 0.13f + row * 0.26f + rng.range( -0.02f, 0.02f ), z + l * 0.5f },
                        { 0.035f, 0, 0 }, { 0, hgt, 0 }, { 0, 0, l * 0.5f - 0.015f }, c );
                z += l;
            }
        }
    for ( int k = 0; k < 6; ++k )
    {
        const float   z = -0.84f + k * 0.335f, tilt = rng.range( -0.25f, 0.25f );
        const Vector3 ax = { 0.3f, 0, 0 }, ay = { 0, 0.06f * std::cos( tilt ), 0.06f * std::sin( tilt ) }, az = { 0, -0.15f * std::sin( tilt ), 0.15f * std::cos( tilt ) };
        mb.box( { 0, y0 + 0.88f, z }, ax, ay, az, mixColor( { 160, 152, 136, 255 }, { 120, 114, 104, 255 }, rng.uniform() ) );
    }
    if ( pal.m_bare ) mb.box( { 0, y0 + 0.97f, 0 }, { 0.3f, 0, 0 }, { 0, 0.035f, 0 }, { 0, 0, 1.0f }, pal.m_snow );   // snow on the wall
}

}   // namespace

void Scenery::buildTrees()
{
    // Each prototype made into a mesh, or (prototypeShape()) only the one asked for kept as vertices.
    auto keepProto = [&]( int proto, const MeshBuilder &mb )
    {
        if ( m_capture < 0 ) m_trees[proto] = mb.build();
        else if ( proto == m_capture )
        {
            const std::vector<float> &v = mb.positions();
            for ( size_t k = 0; k + 2 < v.size(); k += 3 ) m_captured.push_back( { v[k], v[k + 1], v[k + 2] } );
        }
    };
    Rng            rng( 4242 );
    const PaletteS pal = paletteFor( m_look, m_mood, m_season );
    const Color    bark = { 96, 74, 56, 255 }, barkTop = { 84, 66, 50, 255 };
    for ( int v = 0; v < 3; ++v )
    {
        MeshBuilder mb;
        if ( pal.m_bare )
        {
            // Winter: the same trees bare, snow along their limbs (an orchard tree low and wide).
            if ( pal.m_cherries || ( pal.m_vineyard && v == 2 ) )
            {
                mb.frustum( { 0, 0, 0 }, 0.36f, 0.045f, 0.03f, 8, { 92, 66, 54, 255 }, { 80, 58, 48, 255 } );
                bareTree( mb, { 0, 0.58f, 0 }, 0.36f, pal.m_broadSquash[v], 6 + v, { 80, 58, 48, 255 }, pal.m_twigLo, pal.m_twigHi, pal.m_snow, rng, false, 0.33f );
            }
            else
            {
                mb.frustum( { 0, 0, 0 }, 0.55f, 0.04f, 0.022f, 8, bark, barkTop );
                const float   squash = pal.m_broadSquash[v];
                const Vector3 crown = { m_look.m_theme == ThemeE::LINKS ? 0.08f : 0.0f, ( v == 1 ? 0.66f : 0.62f ) - ( squash < 0.8f ? 0.08f : 0.0f ), 0 };
                bareTree( mb, crown, v == 2 ? 0.33f : 0.3f, squash, 6 + v, barkTop, pal.m_twigLo, pal.m_twigHi, pal.m_snow, rng, false, 0.48f );
            }
        }
        else if ( pal.m_cherries || ( pal.m_vineyard && v == 2 ) )
        {
            // An orchard tree (the vineyard's fruit trees too): a short trunk, limbs spreading wide, a low broad crown.
            mb.frustum( { 0, 0, 0 }, 0.36f, 0.045f, 0.03f, 8, { 92, 66, 54, 255 }, { 80, 58, 48, 255 } );
            for ( int k = 0; k < 4; ++k )
            {
                const float a = 2.0f * Pi * k / 4 + v;
                mb.tube( { 0, 0.32f, 0 }, { std::cos( a ) * 0.2f, 0.5f, std::sin( a ) * 0.2f }, 0.014f, 5, { 80, 58, 48, 255 } );
            }
            broadCrown( mb, { 0, 0.6f, 0 }, 0.36f, pal.m_broadSquash[v], 8 + v, pal.m_broadLo[v], pal.m_broadHi[v], rng, false );
        }
        else
        {
            // A broadleaf: a trunk with two limbs, a round crown of soft blobs (1 m tall; scaled per tree).
            mb.frustum( { 0, 0, 0 }, 0.55f, 0.04f, 0.022f, 8, bark, barkTop );
            mb.tube( { 0, 0.32f, 0 }, { 0.12f, 0.52f, 0.04f }, 0.012f, 5, barkTop );
            mb.tube( { 0, 0.36f, 0 }, { -0.10f, 0.55f, -0.05f }, 0.011f, 5, barkTop );
            const float   radius = v == 2 ? 0.33f : 0.3f;
            const float   squash = pal.m_broadSquash[v];
            // Wind-shorn on the coast: the crown low and pushed to one side.
            const Vector3 crown = { m_look.m_theme == ThemeE::LINKS ? 0.08f : 0.0f, ( v == 1 ? 0.66f : 0.62f ) - ( squash < 0.8f ? 0.08f : 0.0f ), 0 };
            broadCrown( mb, crown, radius, squash, 7 + v, pal.m_broadLo[v], pal.m_broadHi[v], rng, false );
        }
        keepProto( BROAD_A + v, mb );
    }
    {
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.5f, 0.04f, 0.024f, 6, bark, barkTop );
        broadCrown( mb, { 0, 0.62f, 0 }, 0.3f, 1.05f, 5, pal.m_farLo, pal.m_farHi, rng, true );
        keepProto( BROAD_FAR, mb );
    }
    {
        // A far blossoming tree (orchard rows on the backdrop).
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.4f, 0.045f, 0.03f, 6, { 92, 66, 54, 255 }, { 80, 58, 48, 255 } );
        broadCrown( mb, { 0, 0.58f, 0 }, 0.36f, 0.8f, 5, pal.m_bare ? pal.m_farLo : pal.m_broadLo[0], pal.m_bare ? pal.m_farHi : pal.m_broadHi[0], rng, true );
        keepProto( BLOSSOM_FAR, mb );
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder mb;
        if ( pal.m_pines )
        {
            // A wind-bent pine: a long reddish trunk leaning off the sea wind, a flat crown of dark clumps.
            const Vector3 top = { 0.09f + 0.03f * v, 0.46f, 0.0f };
            mb.tube( { 0, 0, 0 }, top, 0.03f, 7, { 128, 84, 60, 255 } );
            mb.tube( top * 0.7f, top + Vector3{ -0.14f, 0.05f, 0.08f }, 0.012f, 5, { 120, 80, 58, 255 } );
            const Vector3 c = top + Vector3{ 0.04f, 0.1f, 0 };
            blob( mb, c, 0.22f, 0.6f, c, 0.32f, pal.m_conLo, pal.m_conHi, rng, 6, 10 );
            blob( mb, c + Vector3{ -0.06f, -0.14f, 0.02f }, 0.17f, 0.6f, c, 0.32f, pal.m_conLo, pal.m_conHi, rng, 5, 8 );
            for ( int k = 0; k < 5 + v; ++k )
            {
                const float a = 2.0f * Pi * k / ( 5 + v ) + rng.range( -0.3f, 0.3f );
                blob( mb, c + Vector3{ std::cos( a ) * 0.16f + 0.04f, rng.range( -0.05f, 0.05f ), std::sin( a ) * 0.14f }, rng.range( 0.1f, 0.14f ), 0.5f, c, 0.3f,
                      pal.m_conLo, pal.m_conHi, rng, 5, 8 );
            }
        }
        else if ( pal.m_scots )
            scotsPine( mb, pal, v, rng, false );
        else if ( pal.m_vineyard && v == 0 )
            poplar( mb, pal, rng, false );
        else
        {
            // A conifer: a short trunk and stacked, drooping tiers with jagged rims.
            mb.frustum( { 0, 0, 0 }, 0.3f, 0.028f, 0.02f, 7, bark, barkTop );
            const int tiers = 6 + v;
            for ( int k = 0; k < tiers; ++k )
            {
                const float f = static_cast<float>( k ) / tiers;
                const float y0 = 0.13f + f * 0.7f, hgt = 0.27f - f * 0.09f;
                const float r = 0.25f * ( 1.0f - f * 0.8f );
                conTier( mb, y0, hgt, r, 16, pal.m_conLo, pal.m_conHi, Color{ 22, 46, 30, 255 }, rng );
            }
        }
        keepProto( CONIFER_A + v, mb );
    }
    if ( pal.m_scots || pal.m_vineyard )
    {
        // The far pine woods of the heath; the vineyard's far "conifers" are poplars.
        MeshBuilder mb;
        if ( pal.m_scots ) scotsPine( mb, pal, 0, rng, true );
        else poplar( mb, pal, rng, true );
        keepProto( CONIFER_FAR, mb );
    }
    else
    {
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.3f, 0.028f, 0.02f, 5, bark, barkTop );
        for ( int k = 0; k < 3; ++k )
        {
            const float f = k / 3.0f;
            const Vector3 tip = { 0, 0.16f + f * 0.62f + 0.34f - f * 0.1f, 0 };
            const float   r = 0.25f * ( 1.0f - f * 0.75f ), y0 = 0.16f + f * 0.62f;
            for ( int i = 0; i < 8; ++i )
            {
                const float a0 = 2.0f * Pi * i / 8, a1 = 2.0f * Pi * ( i + 1 ) / 8;
                const Vector3 p0 = { std::cos( a0 ) * r, y0, std::sin( a0 ) * r }, p1 = { std::cos( a1 ) * r, y0, std::sin( a1 ) * r };
                Color lo = pal.m_conLo, hi = pal.m_conHi;
                lo.a = 200;
                mb.vertex( tip, { 0, 1, 0 }, hi ), mb.vertex( p1, Vector3Normalize( { p1.x, r, p1.z } ), lo ), mb.vertex( p0, Vector3Normalize( { p0.x, r, p0.z } ), lo );
            }
        }
        keepProto( CONIFER_FAR, mb );
    }
    {
        // A birch: a slender white trunk with dark marks, an airy crown of small light blobs.
        MeshBuilder mb;
        for ( int k = 0; k < 12; ++k )
        {
            const float y = k * 0.055f, r0 = 0.03f - k * 0.0015f;
            mb.frustum( { 0, y, 0 }, 0.045f, r0, r0 - 0.0015f, 7, { 236, 232, 222, 255 }, { 232, 228, 218, 255 } );
            if ( k % 3 == 1 ) mb.frustum( { 0, y + 0.045f, 0 }, 0.01f, r0 + 0.001f, r0 - 0.001f, 7, { 50, 46, 42, 255 }, { 50, 46, 42, 255 } );
            else mb.frustum( { 0, y + 0.045f, 0 }, 0.01f, r0 - 0.0015f, r0 - 0.0015f, 7, { 236, 232, 222, 255 }, { 236, 232, 222, 255 } );
        }
        const Vector3 crown = { 0, 0.68f, 0 };
        if ( pal.m_bare )
            bareTree( mb, crown, 0.2f, 1.4f, 6, { 210, 204, 196, 255 }, { 82, 64, 68, 255 }, { 150, 138, 144, 255 }, pal.m_snow, rng, false, 0.5f );
        else
            for ( int k = 0; k < 11; ++k )
            {
                const float   a = 2.0f * Pi * k / 11 + rng.range( -0.3f, 0.3f ), rr = k == 0 ? 0.0f : rng.range( 0.08f, 0.2f );
                const Vector3 c = crown + Vector3{ std::cos( a ) * rr, rng.range( -0.2f, 0.22f ), std::sin( a ) * rr };
                blob( mb, c, rng.range( 0.08f, 0.12f ), 1.35f, crown, 0.3f, pal.m_birchLo, pal.m_birchHi, rng, 6, 8 );
            }
        keepProto( BIRCH, mb );
    }
    {
        // The landscape's accent tree (winter: a holly, dark green with red berries; the vineyard's willows).
        MeshBuilder mb;
        if ( pal.m_vineyard )
        {
            willow( mb, pal, rng, false );
            keepProto( ACCENT, mb );
        }
        else
        {
        mb.frustum( { 0, 0, 0 }, 0.55f, 0.04f, 0.022f, 8, bark, barkTop );
        broadCrown( mb, { 0, 0.62f, 0 }, 0.3f, m_look.m_theme == ThemeE::LINKS ? 0.7f : 1.0f, 8, pal.m_accentLo, pal.m_accentHi, rng, false );
        if ( pal.m_bare )
            for ( int k = 0; k < 26; ++k )
            {
                const float   a = rng.range( 0.0f, 6.28f ), e = rng.range( -0.5f, 0.9f );
                const Vector3 q = Vector3{ 0, 0.62f, 0 } + Vector3{ std::cos( a ) * std::cos( e ), std::sin( e ), std::sin( a ) * std::cos( e ) } * 0.33f;
                blob( mb, q, 0.022f, 1.0f, q, 0.03f, { 196, 30, 34, 255 }, { 232, 60, 56, 255 }, rng, 3, 5 );
            }
        keepProto( ACCENT, mb );
        }
    }
    {
        // A bush: a low heap of blobs (1 m tall, 1 m wide at scale 1); on the heath a dark juniper column.
        MeshBuilder   mb;
        const Vector3 c = { 0, 0.45f, 0 };
        if ( pal.m_scots ) juniper( mb, pal, rng, false );
        else blob( mb, c, 0.34f, 1.0f, c, 0.5f, pal.m_bushLo, pal.m_bushHi, rng, 6, 9 );
        for ( int k = 0; k < ( pal.m_scots ? 0 : 5 ); ++k )
        {
            const float a = 2.0f * Pi * k / 5 + rng.range( -0.3f, 0.3f );
            blob( mb, c + Vector3{ std::cos( a ) * 0.26f, rng.range( -0.15f, 0.08f ), std::sin( a ) * 0.26f }, rng.range( 0.2f, 0.27f ), 1.0f, c, 0.5f,
                  pal.m_bushLo, pal.m_bushHi, rng, 5, 8 );
        }
        keepProto( BUSH, mb );
    }
    {
        MeshBuilder mb;
        const bool  marram = m_look.m_theme == ThemeE::LINKS;
        if ( m_grass.on() )
            grassTuft( mb, pal.m_tuftLo, pal.m_tuftHi, rng );
        else
            blades( mb, marram ? 22 : 18, marram ? 0.03f : 0.045f, marram ? 0.55f : 0.4f, pal.m_tuftLo, pal.m_tuftHi,
                    rng, pal.m_bare ? Vector3{ 0.5f, 0.45f, 0.5f } : Vector3{ 0, 1, 0 } );
        keepProto( TUFT, mb );
    }
    {
        MeshBuilder mb;
        // Reeds (winter: straw-coloured, frosted).
        blades( mb, 16, 0.03f, 0.2f, pal.m_bare ? Color{ 140, 124, 90, 255 } : Color{ 54, 90, 42, 255 },
                pal.m_bare ? Color{ 214, 202, 170, 255 } : Color{ 128, 156, 78, 255 }, rng, pal.m_bare ? Vector3{ 0.5f, 0.45f, 0.5f } : Vector3{ 0, 1, 0 } );
        for ( int k = 0; k < 2; ++k )
        {
            const Vector3 b = { rng.range( -0.06f, 0.06f ), 0, rng.range( -0.06f, 0.06f ) };
            mb.tube( b, b + Vector3{ 0, 0.95f, 0 }, 0.006f, 4, pal.m_bare ? Color{ 150, 132, 96, 255 } : Color{ 96, 120, 60, 255 } );
            mb.frustum( b + Vector3{ 0, 0.78f, 0 }, 0.12f, 0.022f, 0.02f, 6, { 98, 66, 40, 255 }, { 110, 74, 44, 255 }, true );
        }
        keepProto( REED, mb );
    }
    {
        // Heather: a soft clump of fine sprigs with flower spikes (heatherClump()). The heath's in the season's
        // colours; elsewhere a few purple patches in the rough (frosted in winter).
        MeshBuilder mb;
        if ( pal.m_heatherShare > 0.0f ) heatherClump( mb, pal.m_heathLo, pal.m_heathHi, pal.m_heathBloom, 36, rng );
        else if ( pal.m_bare ) heatherClump( mb, { 98, 80, 84, 255 }, { 146, 116, 126, 255 }, { 214, 204, 220, 255 }, 26, rng );
        else heatherClump( mb, pal.m_heathLo, pal.m_heathHi, pal.m_heathBloom, 26, rng );
        keepProto( HEATHER, mb );
    }
    {
        // A clump of meadow flowers: thin stems, small round heads in the landscape's colours (1 m at scale 1).
        MeshBuilder mb;
        Color       heads[5] = { { 250, 248, 236, 255 }, { 255, 214, 50, 255 }, { 170, 100, 220, 255 }, { 90, 130, 240, 255 }, { 248, 110, 130, 255 } };
        if ( m_look.m_theme == ThemeE::ORCHARD ) heads[2] = heads[0], heads[3] = heads[1], heads[4] = { 250, 240, 245, 255 };
        if ( m_look.m_theme == ThemeE::PARKLAND ) heads[3] = heads[0], heads[4] = { 220, 150, 200, 255 };
        if ( pal.m_vineyard ) heads[2] = { 226, 52, 42, 255 }, heads[4] = { 232, 64, 50, 255 };   // poppies and cornflowers between the vines
        const bool cotton = pal.m_heatherShare > 0.0f;   // the heath's "flowers" are cotton grass by the moor ponds
        if ( cotton ) for ( Color &h : heads ) h = { 250, 250, 246, 255 };
        blades( mb, 8, 0.03f, 0.25f, cotton ? Color{ 74, 84, 46, 255 } : Color{ 50, 92, 36, 255 }, cotton ? Color{ 150, 150, 84, 255 } : Color{ 110, 156, 64, 255 }, rng );
        for ( int k = 0; k < 7; ++k )
        {
            const float   a = rng.range( 0.0f, 6.28f ), r = rng.range( 0.0f, 0.18f ), h = rng.range( 0.6f, 1.0f );
            const Vector3 b = { std::cos( a ) * r * 0.4f, 0, std::sin( a ) * r * 0.4f }, top = { std::cos( a ) * r, h, std::sin( a ) * r };
            mb.tube( b, top, 0.008f, 3, { 70, 112, 46, 255 } );
            const Color hc = heads[rng.below( 5 )];
            if ( cotton ) blob( mb, top, 0.065f, 1.3f, top, 0.07f, { 226, 226, 220, 255 }, hc, rng, 3, 6 );   // a white tuft of wool
            else blob( mb, top, 0.06f, 0.6f, top, 0.06f, hc, hc, rng, 3, 6 );
        }
        keepProto( FLOWERS, mb );
    }
    {
        // A cheap hedge segment for the backdrop (a few coarse blobs).
        MeshBuilder   mb;
        const Vector3 c = { 0, 0.5f, 0 };
        for ( int k = 0; k < 3; ++k )
            blob( mb, c + Vector3{ ( k - 1 ) * 0.28f, rng.range( -0.05f, 0.05f ), 0 }, 0.36f, 1.2f, c, 0.6f, pal.m_bushLo, pal.m_bushHi, rng, 4, 6 );
        keepProto( HEDGE, mb );
    }
    {
        // The vineyard's rows and dry-stone walls (from the hole's "vines" and "wall" spots, the far rows on the hills).
        MeshBuilder vine, wall, far;
        vineSegment( vine, pal, rng );
        stoneWall( wall, pal, rng );
        vineFar( far, pal );
        keepProto( VINE, vine );
        MeshBuilder vineLod;
        vineFar( vineLod, pal, VineSeg );
        vineLod.box( { 0, -VineTop + 0.8f, -VineSeg * 0.5f }, { 0.045f, 0, 0 }, { 0, 0.8f, 0 }, { 0, 0, 0.045f }, { 132, 108, 82, 255 } );   // the post
        if ( m_capture < 0 ) m_lod[VINE] = vineLod.build();
        keepProto( WALL, wall );
        keepProto( VINE_FAR, far );
    }
}

bool Scenery::foliageOf( int proto, FoliageSpecS &spec ) const
{
    if ( m_quality < 1 || renderProfile().m_leaves <= 0.0f ) return false;
    const PaletteS pal = paletteFor( m_look, m_mood, m_season );
    spec = {};
    spec.m_seed = static_cast<unsigned>( proto ) + 1u;
    spec.m_bare = pal.m_bare;
    spec.m_twigLo = pal.m_twigLo, spec.m_twigHi = pal.m_twigHi, spec.m_snow = pal.m_snow;
    auto       colors = [&]( Color lo, Color hi ) { spec.m_lo = lo, spec.m_hi = hi; };
    const bool links = m_look.m_theme == ThemeE::LINKS;
    // The orchard's trees blossom in their own season only.
    const bool blossom = pal.m_cherries && !pal.m_bare && m_season == nativeSeason( m_look.m_theme );
    switch ( proto )
    {
    case BROAD_A:
    case BROAD_B:
    case BROAD_C:
    {
        // The same crowns as the plain ones (buildTrees()): the ball meets those.
        const int   v = proto - BROAD_A;
        const float squash = pal.m_broadSquash[v];
        spec.m_low = pal.m_cherries || ( pal.m_vineyard && v == 2 );
        spec.m_blossom = blossom;
        if ( spec.m_low )
        {
            spec.m_crown = { 0.0f, pal.m_bare ? 0.58f : 0.6f, 0.0f };
            spec.m_radius = 0.36f;
            spec.m_heaps = 8 + v % 2;
            spec.m_bark = { 92, 66, 54, 255 };
        }
        else
        {
            spec.m_crown = { links ? 0.08f : 0.0f, ( v == 1 ? 0.66f : 0.62f ) - ( squash < 0.8f ? 0.08f : 0.0f ), 0.0f };
            spec.m_radius = v == 2 ? 0.33f : 0.3f;
            spec.m_heaps = 7 + v % 2;
        }
        spec.m_squash = squash;
        colors( pal.m_broadLo[v], pal.m_broadHi[v] );
        return true;
    }
    case ACCENT:
        colors( pal.m_accentLo, pal.m_accentHi );
        if ( pal.m_vineyard )
        {
            spec.m_kind = FoliageE::WILLOW;
            if ( pal.m_bare ) colors( { 150, 120, 52, 255 }, { 214, 186, 96, 255 } );   // its golden twigs
            return true;
        }
        spec.m_heaps = 8;
        spec.m_squash = links ? 0.7f : 1.0f;
        spec.m_berries = pal.m_bare;   // winter: a holly, green
        spec.m_blossom = !pal.m_bare && std::min( { pal.m_accentHi.r, pal.m_accentHi.g, pal.m_accentHi.b } ) > 185;   // spring: a cherry in blossom
        spec.m_bare = false;
        return true;
    case BROAD_FAR:
        spec.m_squash = 1.05f;
        colors( pal.m_farLo, pal.m_farHi );
        return true;
    case BLOSSOM_FAR:
        spec.m_low = true;
        spec.m_blossom = blossom;
        spec.m_crown = { 0.0f, 0.58f, 0.0f };
        spec.m_radius = 0.36f;
        spec.m_squash = 0.8f;
        spec.m_bark = { 92, 66, 54, 255 };
        colors( pal.m_broadLo[0], pal.m_broadHi[0] );
        return true;
    case BIRCH:
        spec.m_kind = FoliageE::BIRCH;
        spec.m_crown = { 0.0f, 0.68f, 0.0f };
        spec.m_radius = 0.28f;
        spec.m_twigLo = { 82, 64, 68, 255 }, spec.m_twigHi = { 150, 138, 144, 255 };
        // The sun adds the yellow (an autumn birch is gold already).
        colors( pal.m_birchLo, pal.m_birchHi.r > 215 ? pal.m_birchHi : mixColor( pal.m_birchHi, { 124, 182, 84, 255 }, 0.6f ) );
        return true;
    case CONIFER_A:
    case CONIFER_B:
    case CONIFER_FAR:
        colors( pal.m_conLo, pal.m_conHi );
        spec.m_kind = pal.m_scots ? FoliageE::SCOTS : pal.m_pines ? FoliageE::SEAPINE : FoliageE::FIR;
        spec.m_radius = 0.25f;
        if ( spec.m_kind != FoliageE::FIR )
            spec.m_heaps = proto == CONIFER_B ? 1 : 0;
        else if ( pal.m_vineyard && proto != CONIFER_B )
        {
            spec.m_kind = FoliageE::POPLAR;
            spec.m_bark = { 120, 112, 100, 255 };
            colors( pal.m_broadLo[1], pal.m_broadHi[1] );
        }
        else
            spec.m_heaps = proto == CONIFER_B ? 7 : 6;
        return true;
    case BUSH:
        spec.m_kind = pal.m_scots ? FoliageE::JUNIPER : FoliageE::BUSH;
        spec.m_crown = { 0.0f, 0.45f, 0.0f };
        spec.m_radius = 0.5f;
        colors( pal.m_bushLo, pal.m_bushHi );
        return true;
    case HEDGE:
        spec.m_kind = FoliageE::HEDGE;
        colors( pal.m_bushLo, pal.m_bushHi );
        return true;
    case VINE:
    case VINE_FAR:
        if ( proto == VINE_FAR && !pal.m_vineLeaves ) return false;   // winter: bare rows, a plain strip says it
        spec.m_kind = FoliageE::VINE;
        spec.m_long = proto == VINE_FAR ? 12.0f : 0.0f;
        spec.m_bare = !pal.m_vineLeaves;
        spec.m_third = pal.m_vineRed;
        spec.m_grape = pal.m_grape;
        spec.m_full = pal.m_vineLeaf;
        colors( pal.m_vineLo, pal.m_vineHi );
        return true;
    default: return false;
    }
}

void Scenery::buildFoliageTrees()
{
    for ( int k = 0; k < PROTO_COUNT; ++k )
    {
        FoliageSpecS spec;
        m_leafy[k] = foliageOf( k, spec );
        m_solidShade[k] = m_leafy[k] && foliageSolidShade( spec.m_kind );
        if ( !m_leafy[k] ) continue;
        for ( Mesh *m : { &m_trees[k], &m_lod[k] } )
            if ( m->vertexCount > 0 ) UnloadMesh( *m ), *m = {};
        MeshBuilder nearMesh, farMesh, shade;
        buildFoliage( farMesh, spec, FoliageDetailE::FAR_VIEW );
        if ( k == BROAD_FAR || k == CONIFER_FAR || k == BLOSSOM_FAR || k == HEDGE || k == VINE_FAR )   // the backdrop's: far versions only, without shadows
        {
            m_trees[k] = farMesh.build();
            continue;
        }
        buildFoliage( nearMesh, spec, FoliageDetailE::NEAR_VIEW );
        buildFoliage( shade, spec, FoliageDetailE::SHADOW );
        m_trees[k] = nearMesh.build();
        m_lod[k] = farMesh.build();
        m_shade[k] = shade.build();
    }
}

void Scenery::buildPlants()
{
    const Terrain &t = *m_terrain;
    Rng            rng( t.hole().m_seed * 77u + 5u );
    const PaletteS pal = paletteFor( m_look, m_mood, m_season );
    const float    heath = pal.m_ground.m_heather;
    auto place = [&]( int proto, float x, float z, float h, float wide, float y )
    {
        m_instances[proto].push_back( MatrixMultiply( MatrixMultiply( MatrixScale( wide, h, wide ), MatrixRotateY( rng.range( 0.0f, 6.28f ) ) ),
                                                      MatrixTranslate( x, y, z ) ) );
    };
    auto wildGround = [&]( float x, float z )
    {
        const SurfaceE s = t.surfaceAt( x, z );
        return s == SurfaceE::ROUGH || s == SurfaceE::FOREST || s == SurfaceE::OB;
    };
    // Bushes at the trees' feet and along the forest edge.
    for ( const TreeS &tr : t.trees() )
    {
        const int count = rng.uniform() < 0.55f && tr.m_form != TreeFormE::JUNIPER ? 1 + rng.below( 2 ) : 0;
        for ( int k = 0; k < count; ++k )
        {
            const float a = rng.range( 0.0f, 6.28f ), d = tr.m_crown * rng.range( 0.5f, 1.2f );
            const float x = tr.m_pos.x + std::cos( a ) * d, z = tr.m_pos.z + std::sin( a ) * d;
            if ( !wildGround( x, z ) || t.fairwayEdgeAt( x, z ) < 4.0f ) continue;
            const float h = rng.range( 0.7f, 1.6f );
            place( BUSH, x, z, h, h * rng.range( 1.0f, 1.5f ), t.heightAt( x, z ) - 0.08f );
        }
        for ( int k = 0; k < 3 && m_quality > 0; ++k )
        {
            const float a = rng.range( 0.0f, 6.28f ), d = rng.range( 0.4f, 2.5f );
            const float x = tr.m_pos.x + std::cos( a ) * d, z = tr.m_pos.z + std::sin( a ) * d;
            if ( wildGround( x, z ) ) place( TUFT, x, z, rng.range( 0.3f, 0.5f ), rng.range( 0.3f, 0.45f ), t.heightAt( x, z ) - 0.02f );
        }
    }
    // Grass tufts in the rough (more on high), in cells of 16 m that are drawn only near the camera.
    if ( m_quality > 0 )
    {
        const float   step = m_quality >= 2 ? 0.75f : 1.2f;
        const Vector2 lo = t.gridMin(), hi = t.gridMax();
        for ( float z = lo.y; z < hi.y; z += step )
            for ( float x = lo.x; x < hi.x; x += step )
            {
                const float    px = x + rng.range( 0.0f, step ), pz = z + rng.range( 0.0f, step );
                const SurfaceE s = t.surfaceAt( px, pz );
                float          dens = s == SurfaceE::ROUGH ? 0.55f : s == SurfaceE::FOREST ? 0.3f : s == SurfaceE::OB ? 0.35f : s == SurfaceE::SEMIROUGH ? 0.05f : 0.0f;
                const bool     heathland = pal.m_heatherShare > 0.0f;
                if ( heathland && s == SurfaceE::SEMIROUGH ) dens = 0.2f;   // the heath's semirough is low heather too
                if ( dens <= 0.0f ) continue;
                if ( heath > 0.0f )
                {
                    // No grass or heather on the beach round the water.
                    bool wet = false;
                    for ( int k = 0; k < 6 && !wet; ++k ) wet = t.surfaceAt( px + std::cos( k * 1.047f ) * 6.0f, pz + std::sin( k * 1.047f ) * 6.0f ) == SurfaceE::WATER;
                    if ( wet ) continue;
                }
                dens *= 1.0f - 0.7f * smooth01( ( t.fairwayEdgeAt( px, pz ) - 20.0f ) / 30.0f );
                dens *= 0.4f + 0.9f * fbm( px * 0.15f, pz * 0.15f );
                if ( pal.m_bare ) dens *= 0.55f;   // winter: fewer tufts poke through the snow
                if ( rng.uniform() > dens ) continue;
                const float h = rng.range( 0.22f, 0.42f ) * ( s == SurfaceE::SEMIROUGH ? 0.6f : pal.m_tuftHeight );
                if ( heathland && rng.uniform() < ( s == SurfaceE::SEMIROUGH ? 0.5f : pal.m_heatherShare ) )
                {
                    // Heather cushions in patches with the grass between; low in the semirough.
                    const float k = s == SurfaceE::SEMIROUGH ? 0.55f : 1.0f;
                    place( HEATHER, px, pz, rng.range( 0.55f, 0.9f ) * k, rng.range( 0.7f, 1.15f ) * ( 0.8f + 0.2f * k ), t.heightAt( px, pz ) - 0.06f );
                }
                else if ( !heathland && s != SurfaceE::SEMIROUGH && heath > 0.0f && fbm( px * 0.05f + 31.0f, pz * 0.05f ) > 0.6f && rng.uniform() < 0.6f )
                    place( HEATHER, px, pz, rng.range( 0.35f, 0.6f ), rng.range( 0.7f, 1.2f ), t.heightAt( px, pz ) - 0.08f );
                else if ( s != SurfaceE::SEMIROUGH && rng.uniform() < pal.m_flowerPlants )
                    place( FLOWERS, px, pz, rng.range( 0.25f, 0.45f ), rng.range( 0.8f, 1.3f ), t.heightAt( px, pz ) - 0.02f );
                else
                    place( TUFT, px, pz, h, h * rng.range( 0.9f, 1.3f ) / std::sqrt( pal.m_tuftHeight ), t.heightAt( px, pz ) - 0.02f );
            }
    }
    // (The heath's junipers are trees of the Terrain now: the ball meets them.)
    // The moor ponds' cotton grass on the wet banks (not in winter).
    if ( pal.m_heatherShare > 0.0f && m_season != SeasonE::WINTER )
        for ( int j = 0; j < t.nz(); j += 2 )
            for ( int i = 0; i < t.nx(); i += 2 )
            {
                const float l = t.waterSample( i, j );
                if ( l <= Terrain::NoWater ) continue;
                const float depth = l - t.heightSample( i, j );
                if ( depth < -0.9f || depth > 0.02f || rng.uniform() > 0.3f ) continue;
                const float x = t.gridMin().x + i * t.cell() + rng.range( -0.8f, 0.8f ), z = t.gridMin().y + j * t.cell() + rng.range( -0.8f, 0.8f );
                place( FLOWERS, x, z, rng.range( 0.35f, 0.55f ), rng.range( 0.7f, 1.1f ), t.heightAt( x, z ) - 0.02f );
            }
    buildSpots();
    // Sort the tufts into cells.
    {
        const float cell = 16.0f;
        const int   cx = static_cast<int>( ( t.gridMax().x - t.gridMin().x ) / cell ) + 1;
        const int   cz = static_cast<int>( ( t.gridMax().y - t.gridMin().y ) / cell ) + 1;
        m_tufts.assign( static_cast<size_t>( cx ) * cz, {} );
        for ( int j = 0; j < cz; ++j )
            for ( int i = 0; i < cx; ++i )
                m_tufts[static_cast<size_t>( j ) * cx + i].m_centre = t.gridMin() + Vector2{ ( i + 0.5f ) * cell, ( j + 0.5f ) * cell };
        for ( int proto : { TUFT, FLOWERS, HEATHER } )
        {
            const bool  blades = m_grass.on() && renderProfile().m_grass > 0.0f;   // they stand between the tufts
            const float keep = proto == TUFT ? renderProfile().m_tuftDensity * ( blades ? 0.5f : 1.0f )
                                             : 1.0f;   // the plain grass thinned on cheaper profiles
            for ( const Matrix &m : m_instances[proto] )
            {
                if ( keep < 1.0f && hash2( m.m12 * 3.1f, m.m14 * 2.7f ) >= keep ) continue;
                const int  i = std::clamp( static_cast<int>( ( m.m12 - t.gridMin().x ) / cell ), 0, cx - 1 );
                const int  j = std::clamp( static_cast<int>( ( m.m14 - t.gridMin().y ) / cell ), 0, cz - 1 );
                TuftCellS &c = m_tufts[static_cast<size_t>( j ) * cx + i];
                ( proto == TUFT ? c.m_at : proto == FLOWERS ? c.m_flowers : c.m_heather ).push_back( m );
            }
            m_instances[proto].clear();
        }
        std::erase_if( m_tufts, []( const TuftCellS &c ) { return c.m_at.empty() && c.m_flowers.empty() && c.m_heather.empty(); } );
        if ( m_grass.on() )
            for ( int kind = 0; kind < Grass::PlantKinds; ++kind )
            {
                // One buffer a kind for the whole hole, cell after cell: nothing is gathered or sent in a frame.
                std::vector<Matrix> all;
                for ( TuftCellS &c : m_tufts )
                {
                    std::vector<Matrix> &from = kind == 0 ? c.m_at : kind == 1 ? c.m_flowers : c.m_heather;
                    c.m_runs[kind] = { static_cast<int>( all.size() ), static_cast<int>( from.size() ), 0 };
                    all.insert( all.end(), from.begin(), from.end() );
                    std::vector<Matrix>().swap( from );
                }
                m_grass.setPlants( kind, all );
            }
    }
    // Reeds along the banks, water lilies on the deeper water.
    MeshBuilder lil;
    int         pads = 0;
    const std::vector<FishSpotS> fishing = fishPlaces( t );   // the water before a fishing place stays clear (Fishing.h)
    for ( int j = 0; j < t.nz(); j += 2 )
        for ( int i = 0; i < t.nx(); i += 2 )
        {
            const float l = t.waterSample( i, j );
            if ( l <= Terrain::NoWater ) continue;
            const float x = t.gridMin().x + i * t.cell(), z = t.gridMin().y + j * t.cell();
            const float depth = l - t.heightSample( i, j );
            const float patch = fbm( x * 0.08f + 3.0f, z * 0.08f );
            // Near the line of play the banks carry more and taller reeds, in clumps with gaps: they stand up over the
            // grass, so the water's edge reads from the tee and the approach even where the water itself is hidden.
            const float play = depth > -0.1f && depth < 0.25f ? 1.0f - smooth01( ( t.fairwayEdgeAt( x, z ) - 8.0f ) / 30.0f ) : 0.0f;
            const float clump = smooth01( ( fbm( x * 0.22f + 9.0f, z * 0.22f ) - 0.42f ) / 0.12f );
            if ( depth > -0.1f && depth < 0.25f && rng.uniform() < std::max( 0.45f * smooth01( ( patch - 0.35f ) / 0.2f ), 0.6f * play * clump ) )
            {
                const float h = rng.range( 0.9f, 1.6f ) * ( 1.0f + 0.3f * play );
                const float rx = x + rng.range( -0.5f, 0.5f ), rz = z + rng.range( -0.5f, 0.5f ), wide = h * rng.range( 0.4f, 0.6f );
                if ( !fishLane( fishing, rx, rz ) ) place( REED, rx, rz, h, wide, t.heightSample( i, j ) - 0.05f );
            }
            // (The willows at the river are trees of the Terrain now: real obstacles.)
            if ( m_season == SeasonE::WINTER ) continue;   // no water lilies on a winter pond
            if ( depth > 0.7f && pads < 140 && i % 4 == 0 && j % 4 == 0 && patch > 0.55f && rng.uniform() < 0.5f )
            {
                for ( int k = 0; k < 1 + rng.below( 3 ); ++k, ++pads )
                {
                    const Vector3 c = { x + rng.range( -1.0f, 1.0f ), l + 0.012f, z + rng.range( -1.0f, 1.0f ) };
                    const float   r = rng.range( 0.22f, 0.45f ), notch = rng.range( 0.0f, 6.28f );
                    if ( fishLane( fishing, c.x, c.z ) ) continue;
                    const Color   pad = rng.uniform() < 0.5f ? Color{ 70, 124, 52, 255 } : Color{ 92, 140, 58, 255 };
                    for ( int s = 0; s < 12; ++s )
                    {
                        const float a0 = notch + 0.35f + ( 2.0f * Pi - 0.5f ) * s / 12, a1 = notch + 0.35f + ( 2.0f * Pi - 0.5f ) * ( s + 1 ) / 12;
                        lil.triangle( c, c + Vector3{ std::cos( a1 ) * r, 0, std::sin( a1 ) * r }, c + Vector3{ std::cos( a0 ) * r, 0, std::sin( a0 ) * r }, pad );
                    }
                    if ( rng.uniform() < 0.3f )
                    {
                        const Color petal = rng.uniform() < 0.5f ? Color{ 250, 246, 240, 255 } : Color{ 244, 186, 206, 255 };
                        lil.frustum( c, 0.07f, 0.05f, 0.1f, 7, petal, petal );
                        lil.frustum( c + Vector3{ 0, 0.02f, 0 }, 0.06f, 0.025f, 0.0f, 5, { 250, 210, 70, 255 }, { 250, 210, 70, 255 } );
                    }
                }
            }
        }
    m_lilies = lil.build();
}

void Scenery::buildSpots()
{
    const Terrain &t = *m_terrain;
    Rng            rng( t.hole().m_seed * 131u + 17u );
    // Where a vine or a wall may stand: rough, semirough, forest floor, out of bounds; never in play's mown grass, the
    // sand, the path or the water.
    auto free = [&]( float x, float z )
    {
        const SurfaceE s = t.surfaceAt( x, z );
        if ( s == SurfaceE::FAIRWAY || s == SurfaceE::TEE || s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE || s == SurfaceE::BUNKER ||
             s == SurfaceE::WATER || s == SurfaceE::PATH )
            return false;
        return t.waterLevelAt( x, z ) == Terrain::NoWater;
    };
    for ( const DecorSpotS &d : t.hole().m_decor )
    {
        const float   a = d.m_angle * DegToRad;
        const Vector2 f = { std::sin( a ), std::cos( a ) }, side = { f.y, -f.x };
        if ( d.m_kind == "vines" )
        {
            // A block of parallel rows along the spot's direction (a 16 m stretch of a terrace, 9 m deep: the courses
            // set the spots 16 m apart, their rows 9 m), each segment on the ground at its place (the rows step down
            // the slope like terraces).
            const int   rows = 4;
            const float spacing = 2.25f, seg = VineSeg, len = 16.0f;
            for ( int r = 0; r < rows; ++r )
                for ( float u = -len * 0.5f + seg * 0.5f; u < len * 0.5f; u += seg )
                {
                    const Vector2 c = d.m_pos + side * ( ( static_cast<float>( r ) - ( rows - 1 ) * 0.5f ) * spacing ) + f * u;
                    const Vector2 e0 = c - f * ( seg * 0.5f ), e1 = c + f * ( seg * 0.5f );
                    if ( !free( c.x, c.y ) || !free( e0.x, e0.y ) || !free( e1.x, e1.y ) || t.fairwayEdgeAt( c.x, c.y ) < 1.5f ) continue;
                    const float y = std::min( t.heightAt( e0.x, e0.y ), t.heightAt( e1.x, e1.y ) ) - 0.04f;
                    m_instances[VINE].push_back( MatrixMultiply( MatrixRotateY( a ), MatrixTranslate( c.x, y + VineTop, c.y ) ) );
                }
        }
        else if ( d.m_kind == "wall" )
        {
            // A low dry-stone wall a few metres long, its stones following the ground.
            const float seg = 2.0f, len = 12.0f;
            for ( float u = -len * 0.5f + seg * 0.5f; u < len * 0.5f; u += seg )
            {
                const Vector2 c = d.m_pos + f * u;
                const Vector2 e0 = c - f * ( seg * 0.5f ), e1 = c + f * ( seg * 0.5f );
                if ( !free( c.x, c.y ) ) continue;
                const float y = std::min( t.heightAt( e0.x, e0.y ), t.heightAt( e1.x, e1.y ) ) - 0.06f;
                m_instances[WALL].push_back( MatrixMultiply( MatrixRotateY( a + rng.range( -0.02f, 0.02f ) ), MatrixTranslate( c.x, y + WallTop, c.y ) ) );
            }
        }
        else if ( d.m_kind == "heather" )
        {
            // Extra heather cushions round the spot.
            for ( int k = 0; k < 30; ++k )
            {
                const float   r = 6.0f * std::sqrt( rng.uniform() ), an = rng.range( 0.0f, 6.28f );
                const Vector2 p = d.m_pos + Vector2{ std::cos( an ), std::sin( an ) } * r;
                const SurfaceE s = t.surfaceAt( p.x, p.y );
                if ( !free( p.x, p.y ) || s == SurfaceE::SEMIROUGH ) continue;
                const float h = rng.range( 0.35f, 0.6f );
                m_instances[HEATHER].push_back( MatrixMultiply( MatrixMultiply( MatrixScale( h * 2.0f, h, h * 2.0f ), MatrixRotateY( rng.range( 0.0f, 6.28f ) ) ),
                                                                MatrixTranslate( p.x, t.heightAt( p.x, p.y ) - 0.08f, p.y ) ) );
            }
        }
    }
}

void Scenery::buildLods()
{
    // The same trees from far away: the crowns of fewer, coarser blobs, the conifers of fewer, plainer tiers (about a
    // quarter of the triangles). Their own random numbers: the near trees stay exactly as they were.
    Rng            rng( 777 );
    const PaletteS pal = paletteFor( m_look, m_mood, m_season );
    const Color    bark = { 96, 74, 56, 255 }, barkTop = { 84, 66, 50, 255 };
    for ( int v = 0; v < 3; ++v )
    {
        MeshBuilder mb;
        if ( pal.m_bare )
        {
            const bool low = pal.m_cherries || ( pal.m_vineyard && v == 2 );
            mb.frustum( { 0, 0, 0 }, low ? 0.36f : 0.55f, low ? 0.045f : 0.04f, low ? 0.03f : 0.022f, 5, bark, barkTop );
            bareTree( mb, { 0, low ? 0.58f : 0.62f, 0 }, low ? 0.36f : 0.31f, pal.m_broadSquash[v], 5, barkTop, pal.m_twigLo, pal.m_twigHi, pal.m_snow, rng, true,
                      low ? 0.33f : 0.48f );
        }
        else if ( pal.m_cherries || ( pal.m_vineyard && v == 2 ) )
        {
            mb.frustum( { 0, 0, 0 }, 0.36f, 0.045f, 0.03f, 5, { 92, 66, 54, 255 }, { 80, 58, 48, 255 } );
            broadCrown( mb, { 0, 0.6f, 0 }, 0.36f, pal.m_broadSquash[v], 5, pal.m_broadLo[v], pal.m_broadHi[v], rng, true );
        }
        else
        {
            mb.frustum( { 0, 0, 0 }, 0.55f, 0.04f, 0.022f, 5, bark, barkTop );
            const float   radius = v == 2 ? 0.33f : 0.3f;
            const float   squash = pal.m_broadSquash[v];
            const Vector3 crown = { m_look.m_theme == ThemeE::LINKS ? 0.08f : 0.0f, ( v == 1 ? 0.66f : 0.62f ) - ( squash < 0.8f ? 0.08f : 0.0f ), 0 };
            broadCrown( mb, crown, radius * 1.04f, squash, 5, pal.m_broadLo[v], pal.m_broadHi[v], rng, true );
        }
        m_lod[BROAD_A + v] = mb.build();
    }
    if ( !pal.m_pines )
        for ( int v = 0; v < 2; ++v )
        {
            MeshBuilder mb;
            if ( pal.m_scots || ( pal.m_vineyard && v == 0 ) )
            {
                if ( pal.m_scots ) scotsPine( mb, pal, v, rng, true );
                else poplar( mb, pal, rng, true );
                m_lod[CONIFER_A + v] = mb.build();
                continue;
            }
            mb.frustum( { 0, 0, 0 }, 0.3f, 0.028f, 0.02f, 5, bark, barkTop );
            const int tiers = 4;
            for ( int k = 0; k < tiers; ++k )
            {
                const float f = static_cast<float>( k ) / tiers;
                const float y0 = 0.13f + f * 0.7f, hgt = k == tiers - 1 ? coniferTip( 6 + v ) - y0 : 0.3f - f * 0.1f;   // as tall as the near one (Christmas: the star's place)
                conTier( mb, y0, hgt, 0.25f * ( 1.0f - f * 0.75f ), 8, pal.m_conLo, pal.m_conHi, Color{ 22, 46, 30, 255 }, rng );
            }
            m_lod[CONIFER_A + v] = mb.build();
        }
    {
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.62f, 0.03f, 0.015f, 5, { 236, 232, 222, 255 }, { 232, 228, 218, 255 } );
        const Vector3 crown = { 0, 0.68f, 0 };
        if ( pal.m_bare ) bareTree( mb, crown, 0.2f, 1.4f, 4, { 210, 204, 196, 255 }, { 82, 64, 68, 255 }, { 150, 138, 144, 255 }, pal.m_snow, rng, true, 0.5f );
        for ( int k = 0; k < ( pal.m_bare ? 0 : 5 ); ++k )
        {
            const float   a = 2.0f * Pi * k / 5, rr = k == 0 ? 0.0f : 0.13f;
            const Vector3 c = crown + Vector3{ std::cos( a ) * rr, k == 0 ? 0.08f : rng.range( -0.15f, 0.1f ), std::sin( a ) * rr };
            blob( mb, c, k == 0 ? 0.14f : 0.11f, 1.35f, crown, 0.3f, pal.m_birchLo, pal.m_birchHi, rng, 4, 6 );
        }
        m_lod[BIRCH] = mb.build();
    }
    {
        MeshBuilder mb;
        if ( pal.m_vineyard ) willow( mb, pal, rng, true );
        else
        {
            mb.frustum( { 0, 0, 0 }, 0.55f, 0.04f, 0.022f, 5, bark, barkTop );
            broadCrown( mb, { 0, 0.62f, 0 }, 0.31f, m_look.m_theme == ThemeE::LINKS ? 0.7f : 1.0f, 5, pal.m_accentLo, pal.m_accentHi, rng, true );
        }
        m_lod[ACCENT] = mb.build();
    }
    {
        MeshBuilder   mb;
        const Vector3 c = { 0, 0.45f, 0 };
        if ( pal.m_scots ) juniper( mb, pal, rng, true );
        else blob( mb, c, 0.4f, 1.0f, c, 0.5f, pal.m_bushLo, pal.m_bushHi, rng, 4, 6 );
        for ( int k = 0; k < ( pal.m_scots ? 0 : 3 ); ++k )
        {
            const float a = 2.0f * Pi * k / 3 + 0.4f;
            blob( mb, c + Vector3{ std::cos( a ) * 0.24f, -0.06f, std::sin( a ) * 0.24f }, 0.26f, 1.0f, c, 0.5f, pal.m_bushLo, pal.m_bushHi, rng, 3, 5 );
        }
        m_lod[BUSH] = mb.build();
    }
}

void Scenery::buildCells()
{
    // Cells of 48 m over everything (the backdrop's woods too); the instance lists are emptied into them.
    const float                 size = 48.0f;
    std::map<long long, size_t> index;
    m_cells.clear();
    std::vector<Vector3>        lo, hi;
    for ( int k = 0; k < PROTO_COUNT; ++k )
    {
        if ( k == TUFT || k == FLOWERS || k == HEATHER ) continue;   // those live in m_tufts
        for ( const Matrix &m : m_instances[k] )
        {
            const long long ix = static_cast<long long>( std::floor( m.m12 / size ) ), iz = static_cast<long long>( std::floor( m.m14 / size ) );
            const long long key = ( ix + 100000 ) * 1000003LL + ( iz + 100000 );
            auto            it = index.find( key );
            size_t          c = 0;
            if ( it == index.end() )
            {
                c = m_cells.size();
                index[key] = c;
                m_cells.emplace_back();
                lo.push_back( { 1e9f, 1e9f, 1e9f } );
                hi.push_back( { -1e9f, -1e9f, -1e9f } );
            }
            else
                c = it->second;
            m_cells[c].m_at[k].push_back( m );
            // The tree's extent: its foot, its height (the scale's y column) and its crown's width.
            const float h = Vector3Length( { m.m4, m.m5, m.m6 } ), w = Vector3Length( { m.m0, m.m1, m.m2 } ) * 0.6f;
            lo[c] = Vector3Min( lo[c], { m.m12 - w, m.m13, m.m14 - w } );
            hi[c] = Vector3Max( hi[c], { m.m12 + w, m.m13 + h, m.m14 + w } );
        }
        m_instances[k].clear();
    }
    for ( size_t c = 0; c < m_cells.size(); ++c )
    {
        m_cells[c].m_centre = ( lo[c] + hi[c] ) * 0.5f;
        m_cells[c].m_radius = Vector3Distance( lo[c], hi[c] ) * 0.5f;
    }
}

void Scenery::drawTrees( Renderer &r, Vector3 eye, bool shadow, bool allFar ) const
{
    constexpr float FadeFrom = 0.84f;   // the leafy trees change over from this share of the distance on
    // Far versions from a distance that follows the quality (the Steam Deck and phones: sooner).
    const float lodTrees = ( m_quality >= 2 ? 140.0f : m_quality == 1 ? 95.0f : 65.0f ) * renderProfile().m_lod;
    for ( int k = 0; k < PROTO_COUNT; ++k ) m_drawNear[k].clear(), m_drawFar[k].clear();
    for ( const TreeCellS &c : m_cells )
    {
        if ( !r.inView( c.m_centre, c.m_radius ) ) continue;
        const float d = Vector3Distance( eye, c.m_centre );
        for ( int k = 0; k < PROTO_COUNT; ++k )
        {
            if ( c.m_at[k].empty() ) continue;
            if ( shadow && ( k == REED || k == BROAD_FAR || k == CONIFER_FAR || k == BLOSSOM_FAR || k == HEDGE || k == VINE_FAR ) ) continue;
            if ( shadow && m_leafy[k] )
            {
                // Tree by tree: a cell at the rim of the sun's box reaches far out of it.
                for ( const Matrix &m : c.m_at[k] )
                {
                    const float h = Vector3Length( { m.m4, m.m5, m.m6 } ), w = Vector3Length( { m.m0, m.m1, m.m2 } );
                    if ( k == VINE || r.inView( { m.m12, m.m13 + h * 0.5f, m.m14 }, h * 0.5f + w * 0.3f ) ) m_drawNear[k].push_back( m );
                }
                continue;
            }
            const bool  hasLod = m_lod[k].vertexCount > 0;
            const float lod = k == VINE ? lodTrees * 0.4f : lodTrees;   // the vine rows turn into plain strips sooner (there are thousands)
            if ( !hasLod || ( !allFar && d + c.m_radius < ( m_leafy[k] ? lod * FadeFrom : lod ) ) )
            {
                m_drawNear[k].insert( m_drawNear[k].end(), c.m_at[k].begin(), c.m_at[k].end() );
                continue;
            }
            if ( allFar || d - c.m_radius > lod )
            {
                m_drawFar[k].insert( m_drawFar[k].end(), c.m_at[k].begin(), c.m_at[k].end() );
                continue;
            }
            for ( const Matrix &m : c.m_at[k] )
            {
                const float at = Vector3Distance( eye, { m.m12, m.m13, m.m14 } );
                if ( m_leafy[k] && at > lod * FadeFrom && at < lod )
                {
                    // On the way from one version to the other both are drawn, each with a share of its clusters (the
                    // foliage's vertex stage reads it from the matrix' unused row).
                    Matrix      a = m, b = m;
                    const float f = ( lod - at ) / ( lod * ( 1.0f - FadeFrom ) );
                    a.m3 = f + 1e-4f, b.m3 = 1.0f - f + 1e-4f;
                    m_drawNear[k].push_back( a );
                    m_drawFar[k].push_back( b );
                    continue;
                }
                ( at < lod ? m_drawNear[k] : m_drawFar[k] ).push_back( m );
            }
        }
    }
    for ( int k = 0; k < PROTO_COUNT; ++k )
    {
        if ( m_leafy[k] )
        {
            if ( shadow )
            {
                // One version at every distance: a card for each crown, or plain cones without gaps.
                if ( m_solidShade[k] )
                    r.drawInstanced( m_shade[k], LitModeE::FOLIAGE, m_drawNear[k].data(), static_cast<int>( m_drawNear[k].size() ) );
                else
                    r.drawFoliage( m_shade[k], m_drawNear[k].data(), static_cast<int>( m_drawNear[k].size() ) );
                continue;
            }
            r.drawFoliage( m_trees[k], m_drawNear[k].data(), static_cast<int>( m_drawNear[k].size() ) );
            r.drawFoliage( m_lod[k], m_drawFar[k].data(), static_cast<int>( m_drawFar[k].size() ) );
            continue;
        }
        const LitModeE mode = k == WALL ? LitModeE::PLAIN : LitModeE::FOLIAGE;   // the walls are stone
        r.drawInstanced( m_trees[k], mode, m_drawNear[k].data(), static_cast<int>( m_drawNear[k].size() ) );
        r.drawInstanced( m_lod[k], mode, m_drawFar[k].data(), static_cast<int>( m_drawFar[k].size() ) );
    }
}

void Scenery::unload()
{
    if ( !m_ready ) return;
    for ( ChunkS &c : m_chunks ) UnloadMesh( c.m_mesh );
    m_chunks.clear();
    m_tufts.clear();
    m_grass.unload();
    for ( Mesh *m : { &m_water, &m_backdrop, &m_pole, &m_flag, &m_cup, &m_marker, &m_village, &m_lilies, &m_props, &m_sea, &m_windows, &m_lanterns,
                      &m_barge, &m_bargeLit } )
        if ( m->vertexCount > 0 ) UnloadMesh( *m );
    m_barge = m_bargeLit = {};
    m_bargePath.clear();
    for ( int k = 0; k < PROTO_COUNT; ++k )
    {
        if ( m_trees[k].vertexCount > 0 ) UnloadMesh( m_trees[k] );
        if ( m_lod[k].vertexCount > 0 ) UnloadMesh( m_lod[k] );
        if ( m_shade[k].vertexCount > 0 ) UnloadMesh( m_shade[k] );
        m_trees[k] = {};
        m_lod[k] = {};
        m_shade[k] = {};
        m_leafy[k] = m_solidShade[k] = false;
        m_instances[k].clear();
    }
    m_cells.clear();
    if ( m_mask.id > 0 ) UnloadTexture( m_mask );
    m_mask = {};
    m_water = m_backdrop = m_pole = m_flag = m_cup = m_marker = m_village = m_lilies = m_props = m_sea = m_windows = m_lanterns = {};
    m_glows.clear();
    m_glowSize.clear();
    m_seaLevel = -1e9f;
    m_pools.clear();
    m_ready = false;
}

void Scenery::draw( Renderer &r, const Camera3D &camera ) const
{
    if ( !m_ready ) return;
    const bool mirror = r.inReflection();
    if ( !r.inShadowPass() )
    {
        GroundLookS ground = paletteFor( m_look, m_mood, m_season ).m_ground;
        ground.m_flowDir = m_flowDir;
        ground.m_lawnSnow = m_lawnSnow || m_terrain->hole().m_garden ? ground.m_snow : 0.0f;
        r.setGroundLook( ground );
        const GreenS &g = m_terrain->hole().m_green;
        const float   sa = g.m_stripeAngle * DegToRad;
        r.setGround( m_mask, m_terrain->gridMin(), m_terrain->cell(), g.m_centre, { std::sin( sa ), std::cos( sa ) }, m_terrain->heightRange().x );
        // The blades and the plants among them first: they hide much of the ground close by.
        m_grass.bind( r );
        if ( !mirror && m_grass.on() ) m_grass.draw( r, camera ), drawPlants( r, camera );
        for ( const ChunkS &c : m_chunks )
        {
            // Only the chunks in view.
            const Vector3 centre = ( c.m_box.min + c.m_box.max ) * 0.5f;
            const float   radius = Vector3Length( c.m_box.max - c.m_box.min ) * 0.5f;
            if ( !r.inView( centre, radius ) ) continue;
            r.draw( c.m_mesh, LitModeE::GROUND );
        }
        r.draw( m_backdrop, LitModeE::TERRAIN );
        r.draw( m_village, LitModeE::PLAIN );
        r.draw( m_props, LitModeE::PLAIN );
        r.draw( m_windows, LitModeE::LAMP );
        if ( !mirror )
        {
            // Small things the water's mirror would not show (the lilies lie on the water, cut by its plane anyway).
            r.draw( m_cup, LitModeE::PLAIN, m_cupAt );
            for ( const Matrix &m : m_markers ) r.draw( m_marker, LitModeE::PLAIN, m );
            r.draw( m_lilies, LitModeE::PLAIN );
        }
    }
    r.draw( m_lanterns, LitModeE::PLAIN );
    if ( m_barge.vertexCount > 0 )
    {
        const Matrix at = bargeAt( GetTime() );
        r.draw( m_barge, LitModeE::PLAIN, at );
        if ( !r.inShadowPass() ) r.draw( m_bargeLit, LitModeE::LAMP, at );
    }
    // The trees (culled by cells, far ones in their far versions; the mirror takes the far versions throughout).
    drawTrees( r, camera.position, r.inShadowPass(), mirror );
    const float dusk = weatherNow().m_dusk;
    if ( !r.inShadowPass() && dusk > 0.05f && !m_glows.empty() )
    {
        // Warm halos round the lit windows and the lanterns as the evening comes.
        // A halo keeps to a modest size near the camera (a lantern beside the tee is a soft glow, not a fog).
        static std::vector<Color> cols;
        static std::vector<float> rads;
        const float               a = 150.0f * smooth01( ( dusk - 0.05f ) / 0.6f );
        cols.resize( m_glows.size() );
        rads.resize( m_glows.size() );
        for ( size_t i = 0; i < m_glows.size(); ++i )
        {
            const float d = Vector3Distance( camera.position, m_glows[i] );
            rads[i] = std::min( m_glowSize[i], 0.25f + d * 0.05f );
            cols[i] = { 255, 192, 112, static_cast<unsigned char>( a * ( 0.45f + 0.55f * smooth01( ( d - 6.0f ) / 30.0f ) ) ) };
        }
        r.drawSoftDots( m_glows.data(), cols.data(), rads.data(), static_cast<int>( m_glows.size() ) );
    }
    if ( !r.inShadowPass() && !mirror && !m_grass.on() ) drawPlants( r, camera );
    r.draw( m_pole, LitModeE::PLAIN, m_flagAt );
    r.draw(
        m_flag, LitModeE::CLOTH,
        MatrixMultiply( MatrixMultiply( MatrixTranslate( 0.012f, FlagHeight - 0.02f, 0 ), MatrixRotateY( m_flagYaw ) ),
                        m_flagAt ) );
}

void Scenery::drawPlants( Renderer &r, const Camera3D &camera ) const
{
    // Grass tufts, flowers and heather near the camera (less far on medium; none on low).
    const float   reach = ( m_quality >= 2 ? ( m_grass.on() ? 85.0f : 75.0f )
                            : m_grass.on() ? 50.0f
                                           : 40.0f ) *
                          renderProfile().m_tuftReach;
    const Vector2 eye = { camera.position.x, camera.position.z };
    // The cells in view gathered into one list per plant: three instanced draws instead of three a cell (each
    // draw uploads its own instance buffer).
    std::vector<Matrix> &tufts = m_drawNear[TUFT], &flowers = m_drawNear[FLOWERS], &heather = m_drawNear[HEATHER];
    tufts.clear(), flowers.clear(), heather.clear();
    std::vector<GrassRunS> runs[Grass::PlantKinds];
    for ( const TuftCellS &c : m_tufts )
    {
        if ( Vector2Distance( c.m_centre, eye ) > reach + 12.0f ) continue;
        const float y = m_terrain->heightAt( c.m_centre.x, c.m_centre.y );
        if ( !r.inView( { c.m_centre.x, y, c.m_centre.y }, 16.0f ) ) continue;
        if ( m_grass.on() )
        {
            for ( int k = 0; k < Grass::PlantKinds; ++k )
            {
                const GrassRunS &run = c.m_runs[k];
                if ( run.m_count == 0 ) continue;
                if ( !runs[k].empty() && runs[k].back().m_first + runs[k].back().m_count == run.m_first )
                    runs[k].back().m_count += run.m_count;
                else
                    runs[k].push_back( run );
            }
            continue;
        }
        tufts.insert( tufts.end(), c.m_at.begin(), c.m_at.end() );
        flowers.insert( flowers.end(), c.m_flowers.begin(), c.m_flowers.end() );
        heather.insert( heather.end(), c.m_heather.begin(), c.m_heather.end() );
    }
    const std::pair<int, const std::vector<Matrix> *> lists[3] = { { TUFT, &tufts },
                                                                   { FLOWERS, &flowers },
                                                                   { HEATHER, &heather } };
    int                                               kind = 0;
    for ( const auto &[proto, at] : lists )
    {
        if ( m_grass.on() )
            m_grass.drawPlants( r, kind, m_trees[proto], runs[kind] ), ++kind;
        else
            r.drawInstanced( m_trees[proto], LitModeE::FOLIAGE, at->data(), static_cast<int>( at->size() ) );
    }
}

void Scenery::reflect( Renderer &r, const Camera3D &camera, const LightS &light, float time, Vector3 wind ) const
{
    if ( !m_ready || r.quality() < 2 ) return;
    // The pond the camera looks at most: big, near the middle of the view, in front.
    const Vector3 fwd = Vector3Normalize( camera.target - camera.position );
    const Vector2 eye = { camera.position.x, camera.position.z };
    const Vector2 look = eye + Vector2Normalize( { fwd.x, fwd.z } ) * 60.0f;
    float       best = 0.0f, level = 0.0f;
    const float aspect = static_cast<float>( std::max( 1, GetRenderWidth() ) ) / static_cast<float>( std::max( 1, GetRenderHeight() ) );
    auto        consider = [&]( float lv, Vector2 centre, float area, float reach, float radius )
    {
        if ( camera.position.y < lv + 0.2f ) return;
        const Vector2 to = centre - eye;
        const float   d = Vector2Length( to );
        if ( d > reach + radius ) return;
        // Only water that is in the picture: the mirror pass is the costliest part of a frame.
        if ( !Renderer::sphereInView( camera, aspect, { centre.x, lv, centre.y }, radius ) ) return;
        const float score = std::sqrt( area ) / ( 30.0f + Vector2Distance( centre, look ) );
        if ( score > best ) best = score, level = lv;
    };
    for ( const PoolS &p : m_pools ) consider( p.m_level, p.m_centre, p.m_area, 320.0f, std::sqrt( p.m_area / Pi ) * 1.3f + 2.0f );
    if ( m_seaLevel > -1e8f && m_sea.vertexCount > 0 )
    {
        // The sea: its nearest point within reach and in the picture.
        const Vector2 nearest = { clampf( eye.x, m_seaBox.min.x, m_seaBox.max.x ), clampf( eye.y, m_seaBox.min.z, m_seaBox.max.z ) };
        if ( Vector2Distance( nearest, eye ) < 260.0f ) consider( m_seaLevel, Vector2Lerp( nearest, look, 0.3f ), 900.0f, 1e9f, 220.0f );
    }
    if ( best <= 0.0f ) return;
    r.reflectionPass( camera, light, time, wind, level, [&]( const Camera3D &mirrored ) { draw( r, mirrored ); } );
}

int Scenery::protoOf( const TreeS &t, bool vineyard, float accentShare ) const
{
    switch ( t.m_form )
    {
    case TreeFormE::BROAD:
        if ( !vineyard && hash2( t.m_pos.x, t.m_pos.z ) < birchShare( m_look.m_theme ) + accentShare ) return ACCENT;
        return BROAD_A + t.m_variant % 3;
    case TreeFormE::BIRCH: return BIRCH;
    case TreeFormE::CONIFER: return vineyard ? CONIFER_B : CONIFER_A + t.m_variant % 2;   // the vineyard's first is the poplar
    case TreeFormE::POPLAR: return CONIFER_A;
    case TreeFormE::WILLOW: return ACCENT;
    case TreeFormE::PINE:
    case TreeFormE::SEAPINE: return CONIFER_A + t.m_variant % 2;
    case TreeFormE::JUNIPER: return BUSH;
    }
    return BROAD_A;
}

int Scenery::prototypeOf( const TreeS &t ) const
{
    const PaletteS pal = paletteFor( m_look, m_mood, m_season );
    return protoOf( t, pal.m_vineyard, pal.m_accentShare );
}

std::vector<Vector3> Scenery::prototypeShape( int proto )
{
    if ( FoliageSpecS spec; foliageOf( proto, spec ) )
    {
        MeshBuilder mb;
        buildFoliage( mb, spec, FoliageDetailE::NEAR_VIEW );
        return foliageShape( mb );
    }
    m_capture = proto;
    m_captured.clear();
    buildTrees();
    m_capture = -1;
    return std::move( m_captured );
}

Matrix Scenery::bargeAt( double time ) const
{
    const std::vector<Vector3> &p = m_bargePath;
    std::vector<float>          acc( p.size(), 0.0f );
    for ( size_t k = 1; k < p.size(); ++k ) acc[k] = acc[k - 1] + Vector3Distance( p[k - 1], p[k] );
    const float len = acc.empty() ? 0.0f : acc.back();
    auto        at = [&]( float s )
    {
        s = clampf( s, 0.0f, len );
        size_t k = 1;
        while ( k + 1 < p.size() && acc[k] < s ) ++k;
        const float seg = std::max( acc[k] - acc[k - 1], 1e-3f );
        return Vector3Lerp( p[k - 1], p[k], clampf( ( s - acc[k - 1] ) / seg, 0.0f, 1.0f ) );
    };
    if ( p.size() < 2 ) return MatrixTranslate( 0.0f, -100.0f, 0.0f );
    // Up the river at a walker's pace, a slow turn about at the end, down again, a turn: the ends of its way kept
    // clear of the banks.
    const float  margin = std::min( 22.0f * m_bargeScale + 14.0f, len * 0.3f );
    const float  run = std::max( len - 2.0f * margin, 1.0f ), speed = 1.4f, pause = 16.0f;
    const double travel = run / speed, cycle = 2.0 * travel + 2.0 * pause;
    const float  ph = static_cast<float>( std::fmod( time + m_bargeScale * 97.0, cycle ) );
    const float  tr = static_cast<float>( travel );
    float        s = margin, turn = 0.0f;
    if ( ph < tr ) s = margin + ph * speed;
    else if ( ph < tr + pause ) s = len - margin, turn = smooth01( ( ph - tr ) / pause );
    else if ( ph < 2.0f * tr + pause ) s = len - margin - ( ph - tr - pause ) * speed, turn = 1.0f;
    else turn = 1.0f - smooth01( ( ph - 2.0f * tr - pause ) / pause );
    const Vector3 pos = at( s ), dir = at( s + 10.0f ) - at( s - 10.0f );
    const float   yaw = std::atan2( dir.x, dir.z ) + Pi * turn;   // its bow (+z) along the way, then back
    const float   bob = 0.04f * std::sin( static_cast<float>( time ) * 0.9f );
    return MatrixMultiply( MatrixMultiply( MatrixScale( m_bargeScale, m_bargeScale, m_bargeScale ), MatrixRotateY( yaw ) ),
                           MatrixTranslate( pos.x, pos.y + bob, pos.z ) );
}

void Scenery::drawWater( Renderer &r ) const
{
    if ( !m_ready || r.inShadowPass() ) return;
    // Water near the line of play while aiming: a brighter shore band (WaterHint.h), wider and brighter still when the
    // camera would not see the water well.
    r.setWaterHint( waterHint().m_near * ( waterHint().m_show ? 1.6f : 1.0f ) );
    r.draw( m_sea, LitModeE::WATER );
    r.draw( m_water, LitModeE::WATER );
}

}   // namespace evergreen
